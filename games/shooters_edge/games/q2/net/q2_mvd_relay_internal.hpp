// Quake II's multiview relay, the parts its files share: the limits, the byte writers, the
// channels' and connections' helpers and the calls one file makes into another. Not part of
// the public API (q2_mvd_relay.hpp).
//
// ge:summary Quake II's relay: the helpers and cross-file calls of q2_mvd_relay.cpp and its pieces
// ge:keywords mvd relay relay-helpers
// ge:skill net shooter replay
// ge:test tests/shooters_edge_q2_mvd_relay_test.cpp
#pragma once

#include "shooters_edge/games/q2/net/q2_mvd_relay.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <utility>

#include "core/inflate.hpp"
#include "shooters_edge/games/q2/client/q2_demo_mvd2.hpp"
#include "shooters_edge/games/q2/net/q2_mvd_server.hpp"
#include "shooters_edge/games/q2/server/q2_mvd2.hpp"

namespace shooters_edge::net {
namespace gn = ge::net;
namespace sv = shooters_edge::server;

namespace detail::q2_mvd_relay {
constexpr double kFrame = 0.1;          // a stream's frame, s
constexpr double kMostBackoff = 18000;  // 5 hours
constexpr size_t kChunk = 32768;

inline std::string addr_text(const gn::Address& a) { return gn::to_string(a); }

// A length in words: "0 secs", "1 min, 5 secs", "2 hours".
inline std::string time_words(double seconds) {
  int64_t s = static_cast<int64_t>(seconds);
  const int64_t days = s / 86400, hours = s / 3600 % 24, mins = s / 60 % 60;
  s %= 60;
  std::string t;
  const auto part = [&t](int64_t n, const char* one) {
    if (n == 0) return;
    if (!t.empty()) t += ", ";
    t += std::to_string(n) + " " + one + (n == 1 ? "" : "s");
  };
  part(days, "day");
  part(hours, "hour");
  part(mins, "min");
  part(s, "sec");
  return t.empty() ? "0 secs" : t;
}

inline void put_u16(std::vector<uint8_t>& b, uint32_t v) {
  b.push_back(static_cast<uint8_t>(v));
  b.push_back(static_cast<uint8_t>(v >> 8));
}
inline void put_u32(std::vector<uint8_t>& b, uint32_t v) {
  put_u16(b, v & 0xFFFF);
  put_u16(b, v >> 16);
}
inline void put_str(std::vector<uint8_t>& b, const std::string& s) {
  b.insert(b.end(), s.begin(), s.end());
  b.push_back(0);
}

inline Q2GtvConn* conn_of(Q2Relay& r, int id) {
  for (Q2GtvConn& c : r.conns)
    if (c.id == id) return &c;
  return nullptr;
}

inline void conn_say(Q2Relay& r, const Q2GtvConn& c, const std::string& text) {
  relay::say(r, "[" + c.name + "] " + text);
}

inline void chan_say(Q2Relay& r, const Q2Channel& c, const std::string& text) {
  relay::say(r, "[" + c.name + "] " + text);
}

inline void send(Q2GtvConn& c, uint8_t op, const std::vector<uint8_t>& payload, double now) {
  std::vector<uint8_t> m;
  put_u16(m, static_cast<uint32_t>(payload.size() + 1));
  m.push_back(op);
  m.insert(m.end(), payload.begin(), payload.end());
  gn::tcp_send_bytes(c.stream, m.data(), m.size());
  c.sent = now;
}

// The frames the channel waits for before playing at first: `tv_waitdelay` in frames.
inline int wait_frames(const Q2Relay& r) { return std::max(0, r.cfg.wait_delay) * 10; }

void destroy_channel(Q2Relay& r, int id, const std::string& why);

inline void close_rec(Q2Channel& c) {
  if (c.rec == nullptr) return;
  if (c.rec_gz) {
    std::vector<uint8_t> tail;
    ge::core::deflate_finish(c.gz, tail);
    std::fwrite(tail.data(), 1, tail.size(), c.rec);
  }
  std::fclose(c.rec);
  c.rec = nullptr;
}

inline void rec_write(Q2Channel& c, const std::vector<uint8_t>& bytes) {
  if (c.rec == nullptr) return;
  if (!c.rec_gz) {
    std::fwrite(bytes.data(), 1, bytes.size(), c.rec);
    return;
  }
  std::vector<uint8_t> z;
  ge::core::deflate_sync(c.gz, bytes, z);
  std::fwrite(z.data(), 1, z.size(), c.rec);
}

// One block (its length taken off) in a file's form: the length, then the bytes.
inline std::vector<uint8_t> framed(const std::vector<uint8_t>& block) {
  std::vector<uint8_t> b;
  put_u16(b, static_cast<uint32_t>(block.size()));
  b.insert(b.end(), block.begin(), block.end());
  return b;
}

inline bool is_gamestate(const std::vector<uint8_t>& block) {
  return !block.empty() && (block[0] & 0x1F) == sv::kMv2ServerData;
}

inline Q2Channel& make_channel(Q2Relay& r, int id, const std::string& name, int conn) {
  auto c = std::make_unique<Q2Channel>();
  c->id = id;
  c->name = name;
  c->conn = conn;
  c->target = wait_frames(r);
  const int units = std::clamp(r.cfg.buffer_size, 2, 256);
  c->most = size_t(units) * kChunk;
  std::string error;
  client::ConvertOptions o;
  o.pov = -2;  // reads only
  o.no_end = true;
  client::convert_begin(c->base, client::DemoFormat::q2_multiview, client::DemoFormat::q2, o,
                        error);
  const uint8_t magic[] = {'M', 'V', 'D', '2'};
  client::convert_feed(c->base, magic);
  r.channels.push_back(std::move(c));
  return *r.channels.back();
}

void destroy_conn(Q2Relay& r, Q2GtvConn& g, const std::string& why);

// A block read in: the reader takes a gamestate at once; after the first, everything waits in
// the delay buffer.
inline void take_block(Q2Relay& r, Q2Channel& c, std::vector<uint8_t> block) {
  if (!c.have_state) {
    if (!is_gamestate(block)) return;  // nothing to read it against yet
    relay::feed(r, c, block);
    c.have_state = true;
    c.state = Q2ChanState::wait;
    c.target = wait_frames(r);
    relay::listed(r);
    return;
  }
  if (c.buffered + block.size() > c.most) {
    if (c.state == Q2ChanState::wait) {
      if (Q2GtvConn* g = conn_of(r, c.conn))
        destroy_conn(r, *g, "Delay buffer overflowed in waiting state");
      return;
    }
    chan_say(r, c, "<warn> Delay buffer overflowed!");
    relay::tell(r, c.id, "Delay buffer overflowed!");
    c.buffer.clear();
    c.buffered = 0;
    c.state = Q2ChanState::wait;
    c.target = 50;
    if (Q2GtvConn* g = conn_of(r, c.conn); g != nullptr && g->state == Q2GtvState::reading) {
      conn_say(r, *g, "-=- Sending stream stop request...");
      send(*g, kGtvStreamStop, {}, r.now);
      g->state = Q2GtvState::suspending;
    }
    return;
  }
  c.buffered += block.size();
  c.buffer.push_back(std::move(block));
}

struct Opts {
  std::map<char, std::string> given;
  std::vector<std::string> rest;
  std::string bad;  // an option given a bad value, or not known
  bool help = false;
};

void drop_conn(Q2Relay& r, Q2GtvConn& g, const std::string& why);
bool dial(Q2Relay& r, Q2GtvConn& g);
void hello(Q2GtvConn& g, const Q2Relay& r, double now);
void read_conn(Q2Relay& r, Q2GtvConn& g);
void run_conn(Q2Relay& r, Q2GtvConn& g);
bool open_file(Q2Relay& r, Q2Channel& c, const std::string& path);
bool block_at(const std::vector<uint8_t>& data, size_t& pos, std::vector<uint8_t>& block);
bool next_block(Q2Channel& c, std::vector<uint8_t>& block);
bool next_file(Q2Relay& r, Q2Channel& c);
void play_file(Q2Relay& r, Q2Channel& c);
void play_stream(Q2Relay& r, Q2Channel& c);
Opts parse_opts(const std::vector<std::string>& w, const std::string& takes,
                const std::map<std::string, char>& longs);
Q2Channel* pick_channel(Q2Relay& r, const std::string& arg, std::string& out);
Q2GtvConn* pick_conn(Q2Relay& r, const std::string& arg, std::string& out);
const char* state_word(Q2GtvState s);
std::string demos_dir(const Q2Relay& r);
void cmd_connect(Q2Relay& r, const std::vector<std::string>& w, gn::Transport* port,
                 std::string& out);
void cmd_play(Q2Relay& r, const std::vector<std::string>& w, gn::Transport* port, double now,
              std::string& out);
bool parse_time(const std::string& t, int64_t& frames);
void seek_to(Q2Relay& r, Q2Channel& c, int64_t target, std::string& out);
void cmd_seek(Q2Relay& r, const std::vector<std::string>& w, std::string& out);
void cmd_record(Q2Relay& r, const std::vector<std::string>& w, std::string& out);

}  // namespace detail::q2_mvd_relay

}  // namespace shooters_edge::net
