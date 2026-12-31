// Quake II's multiview relay, its sources (q2_mvd_relay.hpp): the upstream GTV connections and
// their backoff, played files and their blocks, and the network channels' delay buffers.
//
// ge:summary Quake II's relay: upstream GTV connections, played files, channels' delay buffers
// ge:keywords mvd relay gtv backoff delay-buffer mvdplay stream-start stream-stop
// ge:skill net shooter replay
// ge:test tests/shooters_edge_q2_mvd_relay_test.cpp
#include "shooters_edge/games/q2/net/q2_mvd_relay_internal.hpp"

namespace shooters_edge::net {

using namespace detail::q2_mvd_relay;

namespace detail::q2_mvd_relay {

// --- the upstream ---

void drop_conn(Q2Relay& r, Q2GtvConn& g, const std::string& why) {
  conn_say(r, g, "<warn> " + why);
  const bool was_up = g.state != Q2GtvState::connecting && g.state != Q2GtvState::disconnected;
  gn::tcp_close(g.stream);
  if (!was_up) {
    g.backoff += 15;
  } else {
    relay::tell(r, g.id, "Lost connection to the game server!");
    g.backoff = g.hello ? 5 : g.backoff + 30;
  }
  g.backoff = std::min(g.backoff, kMostBackoff);
  g.state = Q2GtvState::disconnected;
  g.magic = g.hello = g.suspended = false;
  g.in.clear();
  g.retry_at = r.now + g.backoff;
  conn_say(r, g, "-=- Reconnecting in " + time_words(g.backoff) + ".");
}

// Marked for removal; its channel plays out what it holds.
void destroy_conn(Q2Relay& r, Q2GtvConn& g, const std::string& why) {
  conn_say(r, g, "=X= " + why);
  if (Q2Channel* c = relay::channel(r, g.id); c != nullptr && c->have_state)
    relay::tell(r, g.id, "Disconnected from the game server!");
  gn::tcp_close(g.stream);
  g.retry_at = -1;
}

bool dial(Q2Relay& r, Q2GtvConn& g) {
  std::string error;
  g.stream = gn::TcpStream{};
  if (!gn::tcp_connect(g.stream, g.addr, &error)) return false;
  g.state = Q2GtvState::connecting;
  g.heard = r.now;
  return true;
}

void hello(Q2GtvConn& g, const Q2Relay& r, double now) {
  std::vector<uint8_t> h;
  put_u16(h, kGtvProtocol);
  put_u32(h, kGtfStringCmds);  // no deflate: the relay reads the stream as it is
  put_u32(h, 0);
  put_str(h, g.user.empty() ? r.cfg.username : g.user);
  put_str(h, g.pass.empty() ? r.cfg.upstream_password : g.pass);
  put_str(h, r.cfg.version);
  send(g, kGtvHello, h, now);
}

void read_conn(Q2Relay& r, Q2GtvConn& g) {
  gn::tcp_pump(g.stream);
  if (g.state == Q2GtvState::connecting) {
    if (g.stream.connecting) return;
    if (g.stream.closed) return drop_conn(r, g, "Unable to connect to " + addr_text(g.addr));
    conn_say(r, g, "-=- Connected to the game server!");
    const uint8_t magic[] = {'M', 'V', 'D', '2'};
    gn::tcp_send_bytes(g.stream, magic, sizeof magic);
    g.state = Q2GtvState::preparing;
    g.heard = r.now;
  }
  const size_t got = gn::tcp_take_bytes(g.stream, g.in);
  if (got > 0) {
    g.heard = r.now;
    g.bytes_in += got;
  }
  size_t at = 0;
  if (!g.magic) {
    if (g.in.size() < 4) {
      if (g.stream.closed) drop_conn(r, g, "Server has closed connection.");
      return;
    }
    if (std::memcmp(g.in.data(), "MVD2", 4) != 0) return destroy_conn(r, g, "Not a MVD/GTV stream");
    g.magic = true;
    at = 4;
    conn_say(r, g, "-=- Sending client hello...");
    hello(g, r, r.now);
  }
  while (g.retry_at >= 0 && g.in.size() - at >= 2) {
    const size_t len = g.in[at] | size_t(g.in[at + 1]) << 8;
    if (len == 0) {
      g.in.clear();
      return drop_conn(r, g, "End of MVD/GTV stream");
    }
    if (len > kGtvServerMost) return destroy_conn(r, g, "Oversize message");
    if (g.in.size() - at - 2 < len) break;
    const uint8_t op = g.in[at + 2];
    std::vector<uint8_t> payload(g.in.begin() + std::ptrdiff_t(at + 3),
                                 g.in.begin() + std::ptrdiff_t(at + 2 + len));
    at += 2 + len;
    switch (op) {
      case kGtsHello: {
        if (g.hello) return destroy_conn(r, g, "Duplicated server hello");
        if (payload.size() < 4) return destroy_conn(r, g, "Read past end of message");
        g.flags = payload[0] | uint32_t(payload[1]) << 8 | uint32_t(payload[2]) << 16 |
                  uint32_t(payload[3]) << 24;
        g.hello = true;
        g.state = Q2GtvState::connected;
        conn_say(r, g, "-=- Server hello done.");
        if (!r.spawned && r.port != nullptr) q2_relay_spawn(r, *r.port, r.now);
        if (Q2Channel* c = relay::channel(r, g.id); c != nullptr && c->have_state)
          relay::tell(r, g.id, "Restored connection to the game server!");
        break;
      }
      case kGtsPong:
        break;
      case kGtsStreamStart:
        if (g.state != Q2GtvState::waiting)
          return destroy_conn(
              r, g, "Unexpected stream start ack in state " + std::to_string(int(g.state)));
        g.state = Q2GtvState::reading;
        conn_say(r, g, "-=- Stream start ack received.");
        break;
      case kGtsStreamStop:
        if (g.state != Q2GtvState::suspending)
          return destroy_conn(
              r, g, "Unexpected stream stop ack in state " + std::to_string(int(g.state)));
        g.state = Q2GtvState::connected;
        conn_say(r, g, "-=- Stream stop ack received.");
        break;
      case kGtsStreamData: {
        if (g.state == Q2GtvState::suspending) break;  // after a stop asked: discarded
        if (g.state != Q2GtvState::reading)
          return destroy_conn(r, g, "Unexpected stream data packet");
        if (payload.empty()) {
          if (!g.suspended) conn_say(r, g, "-=- Stream suspended by server.");
          g.suspended = true;
          break;
        }
        if (g.suspended) conn_say(r, g, "-=- Stream resumed by server.");
        g.suspended = false;
        Q2Channel* c = relay::channel(r, g.id);
        if (c == nullptr) c = &make_channel(r, g.id, g.name, g.id);
        take_block(r, *c, std::move(payload));
        break;
      }
      case kGtsError:
        return destroy_conn(r, g, "Server side error occurred.");
      case kGtsBadRequest:
        return destroy_conn(r, g, "Server refused to process our request.");
      case kGtsNoAccess:
        return destroy_conn(r, g,
                            "You don't have permission to access MVD/GTV stream on this server.");
      case kGtsDisconnect:
        return destroy_conn(r, g, "Server has been shut down.");
      case kGtsReconnect:
        g.in.clear();
        return drop_conn(r, g, "Server has been restarted.");
      default:
        return destroy_conn(r, g, "Unknown command byte");
    }
  }
  if (g.retry_at < 0 || g.state == Q2GtvState::disconnected) return;
  g.in.erase(g.in.begin(), g.in.begin() + std::ptrdiff_t(std::min(at, g.in.size())));
  if (g.stream.closed) return drop_conn(r, g, "Server has closed connection.");
}

void run_conn(Q2Relay& r, Q2GtvConn& g) {
  if (g.state == Q2GtvState::disconnected) {
    if (r.now < g.retry_at) return;
    conn_say(r, g, "-=- Attempting to reconnect to " + g.typed + "...");
    if (!dial(r, g)) drop_conn(r, g, "Unable to connect to " + addr_text(g.addr));
    return;
  }
  read_conn(r, g);
  if (g.retry_at < 0 || g.state == Q2GtvState::disconnected) return;
  if (r.cfg.timeout > 0 && r.now - g.heard > std::min(r.cfg.timeout, 2073600.0))
    return drop_conn(r, g, "Server connection timed out.");
  if (g.state == Q2GtvState::connected && r.active) {
    const Q2Channel* c = relay::channel(r, g.id);
    const int count = std::max(10, (c != nullptr ? c->target : wait_frames(r)) / 2);
    std::vector<uint8_t> p;
    put_u16(p, static_cast<uint32_t>(count));
    conn_say(r, g, "-=- Sending stream start request...");
    send(g, kGtvStreamStart, p, r.now);
    g.state = Q2GtvState::waiting;
  } else if (g.state == Q2GtvState::reading && !r.active) {
    conn_say(r, g, "-=- Sending stream stop request...");
    send(g, kGtvStreamStop, {}, r.now);
    g.state = Q2GtvState::suspending;
  }
  if (g.hello && r.now - g.sent >= 60) send(g, kGtvPing, {}, r.now);
}

// --- played files ---

bool open_file(Q2Relay& r, Q2Channel& c, const std::string& path) {
  std::FILE* f = std::fopen(path.c_str(), "rb");
  if (f == nullptr) {
    destroy_channel(r, c.id, "Couldn't open " + path + ": No such file or directory");
    return false;
  }
  std::vector<uint8_t> bytes;
  uint8_t buf[65536];
  size_t n = 0;
  while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) bytes.insert(bytes.end(), buf, buf + n);
  std::fclose(f);
  if (bytes.size() >= 2 && bytes[0] == 0x1F && bytes[1] == 0x8B) {
    auto plain = ge::core::inflate_gzip(bytes);
    if (!plain) {
      destroy_channel(r, c.id, "Couldn't read " + path + ": Invalid data");
      return false;
    }
    bytes = std::move(*plain);
  }
  if (bytes.size() < 7 || std::memcmp(bytes.data(), "MVD2", 4) != 0 ||
      (bytes[6] & 0x1F) != sv::kMv2ServerData) {
    destroy_channel(r, c.id, "First message of " + path + " does not contain gamestate");
    return false;
  }
  c.data = std::move(bytes);
  c.pos = 4;
  c.snaps.clear();
  chan_say(r, c, "-=- Reading from " + path);
  return true;
}

// The next block of the file, or false at its end.
bool block_at(const std::vector<uint8_t>& data, size_t& pos, std::vector<uint8_t>& block) {
  if (pos + 2 > data.size()) return false;
  const size_t len = data[pos] | size_t(data[pos + 1]) << 8;
  if (len == 0 || pos + 2 + len > data.size()) return false;
  block.assign(data.begin() + std::ptrdiff_t(pos + 2),
               data.begin() + std::ptrdiff_t(pos + 2 + len));
  pos += 2 + len;
  return true;
}

bool next_block(Q2Channel& c, std::vector<uint8_t>& block) {
  return block_at(c.data, c.pos, block);
}

// The next file of the play list, or false when the list has ended.
bool next_file(Q2Relay& r, Q2Channel& c) {
  c.file_at++;
  if (c.file_at >= c.files.size()) {
    c.looped++;
    if (c.loops > 0 && c.looped >= c.loops) {
      destroy_channel(r, c.id, "End of play list reached");
      return false;
    }
    c.file_at = 0;
  }
  return open_file(r, c, c.files[c.file_at]);
}

void play_file(Q2Relay& r, Q2Channel& c) {
  if (c.paused || r.now < c.next) return;
  c.next = std::max(c.next + kFrame, r.now - kFrame);
  std::vector<uint8_t> block;
  for (;;) {
    if (!next_block(c, block)) {
      if (!next_file(r, c)) return;
      continue;
    }
    const bool level = is_gamestate(block);
    if (c.skip > 0 && !level) continue;
    if (level && c.skip > 0) c.skip--;
    if (c.skip > 0) continue;
    break;
  }
  if (is_gamestate(block)) c.level_frame = c.frame;
  relay::feed(r, c, block);
  if (!c.have_state) {
    c.have_state = true;
    c.state = Q2ChanState::read;
    relay::listed(r);
  }
  c.frame++;
  if (r.cfg.snaps > 0 && (c.frame - c.level_frame) % (int64_t(r.cfg.snaps) * 10) == 0) {
    Q2Snap s;
    s.pos = c.pos;
    s.frame = c.frame;
    if (client::convert_fork(c.base, s.base)) c.snaps.push_back(std::move(s));
  }
}

// --- network channels ---

void play_stream(Q2Relay& r, Q2Channel& c) {
  if (!c.have_state || r.now < c.next) return;
  c.next = std::max(c.next + kFrame, r.now - kFrame);
  Q2GtvConn* g = conn_of(r, c.conn);
  const bool streaming = g != nullptr && g->state == Q2GtvState::reading;
  if (c.state == Q2ChanState::wait) {
    const bool by_count = static_cast<int>(c.buffer.size()) >= c.target;
    const bool by_fill = c.buffered * 100 >= c.most * size_t(std::max(0, r.cfg.wait_percent));
    const bool any = !streaming && !c.buffer.empty();
    if (!streaming && c.buffer.empty()) return destroy_channel(r, c.id, "Ran out of buffers");
    if (!by_count && !by_fill && !any) return;
    chan_say(r, c,
             by_count || any ? "-=- Waiting finished, reading..."
                             : "-=- Buffering finished, reading...");
    relay::tell(r, c.id, "Streaming resumed.");
    c.state = Q2ChanState::read;
  }
  if (c.buffer.empty()) {
    if (g == nullptr) return destroy_channel(r, c.id, "End of MVD stream reached");
    if (!streaming) return destroy_channel(r, c.id, "Ran out of buffers");
    chan_say(r, c, "-=- Buffering data...");
    relay::tell(r, c.id, "Buffering data, please wait...");
    c.target = std::min(50 + 5 * c.underflows, wait_frames(r));
    c.underflows++;
    c.state = Q2ChanState::wait;
    send(*g, kGtvPing, {}, r.now);
    return;
  }
  std::vector<uint8_t> block = std::move(c.buffer.front());
  c.buffer.pop_front();
  c.buffered -= block.size();
  if (is_gamestate(block)) c.level_frame = c.frame;
  relay::feed(r, c, block);
  c.frame++;
}

void destroy_channel(Q2Relay& r, int id, const std::string& why) {
  for (size_t i = 0; i < r.channels.size(); i++) {
    Q2Channel& c = *r.channels[i];
    if (c.id != id) continue;
    chan_say(r, c, "=X= " + why);
    relay::tell(r, c.id, why);
    relay::evict(r, c);
    close_rec(c);
    r.channels.erase(r.channels.begin() + std::ptrdiff_t(i));
    relay::listed(r);
    return;
  }
}

}  // namespace detail::q2_mvd_relay

}  // namespace shooters_edge::net
