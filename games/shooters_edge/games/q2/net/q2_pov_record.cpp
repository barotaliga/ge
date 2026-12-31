// Every player's own Quake II client recording, written by the server (q2_pov_record.hpp).
//
// ge:summary Every player's own Quake II client recording (.dm2), written live by the server
// ge:keywords sv_demo_pov pov client-recording per-player dm2 q2
// ge:skill net shooter replay
// ge:test tests/shooters_edge_q2_pov_record_test.cpp
#include "shooters_edge/games/q2/net/q2_pov_record.hpp"

#include <filesystem>
#include <memory>
#include <utility>

#include "shooters_edge/classic/recorded_start.hpp"
#include "shooters_edge/games/q2/client/q2_demo_dm2.hpp"
#include "shooters_edge/games/q2/client/q2_demo_hidden.hpp"
#include "shooters_edge/server/rules_runner.hpp"

namespace shooters_edge::net {

namespace {

void put_u32(std::vector<uint8_t>& b, uint32_t v) {
  for (int k = 0; k < 4; k++) b.push_back(static_cast<uint8_t>(v >> (8 * k)));
}

// `payload` into the seat's file with what is ours hidden (q2_demo_hidden.hpp). A payload the
// reader refuses goes in as it was sent.
void put_shared(Q2PovSeat& seat, std::span<const uint8_t> payload) {
  if (!seat.reader) {
    seat.reader = std::make_unique<client::Demo>();
    client::q2_stream_begin(*seat.reader);
  }
  client::Demo& d = *seat.reader;
  std::vector<client::DemoSpan> spans;
  client::q2_scratch_clear(d);
  d.bytes.clear();
  d.pos = 0;
  put_u32(d.bytes, static_cast<uint32_t>(payload.size()));
  d.bytes.insert(d.bytes.end(), payload.begin(), payload.end());
  d.spans = &spans;
  std::string error;
  client::DemoRead got = client::DemoRead::frame;
  while (got == client::DemoRead::frame) got = client::next_q2(d, error);
  d.spans = nullptr;
  if (got != client::DemoRead::error) {
    client::q2_shared_block(payload, spans, {}, d.state.protocol, seat.bytes);
    return;
  }
  put_u32(seat.bytes, static_cast<uint32_t>(payload.size()));
  seat.bytes.insert(seat.bytes.end(), payload.begin(), payload.end());
}

}  // namespace

void q2_pov_set(Q2NetServer& s, bool on, const std::string& dir) {
  if (!on) {
    if (s.pov)  // each open file ended; the recorder stays for the files still due
      for (int i = 0; i < sh::kMaxClients; i++) q2_pov_end(s, i);
    if (s.pov) s.pov->on = false;
    return;
  }
  if (!s.pov) s.pov = std::make_shared<Q2PovRecorder>();
  s.pov->on = true;
  s.pov->files.name_template = s.cfg.demo_name_pov;
  s.pov->files.dir = dir;
}

void q2_pov_sent(Q2NetServer& s, int slot, std::span<const uint8_t> payload) {
  if (!s.pov || !s.pov->on) return;
  const Q2NetClient& c = s.clients[slot];
  Q2PovSeat& seat = s.pov->seats[slot];
  if (seat.on && seat.userid != c.userid) q2_pov_end(s, slot);
  if (!seat.on) {
    // Only a connection seen from its first packet, on protocol 34's classic channel.
    if (c.ch.outgoing_sequence > 2 || c.ch.carried || c.ch.fragments || c.wire.opt.protocol != 34 ||
        c.stage == Q2Slot::zombie)
      return;
    seat = Q2PovSeat{};
    seat.on = true;
    seat.userid = c.userid;
    seat.started_unix = s.cfg.unix_time ? s.cfg.unix_time() : 0;
    seat.map = s.rules != nullptr ? (**s.rules).map_name : "";
    seat.player = client::pov_plain(c.name);
  }
  if (payload.empty()) return;  // a keep-alive: no block in the client's file either
  put_shared(seat, payload);
  if (seat.blocks++ == 0 && seat.started_unix > 0)  // when it began, after the server's hello
    client::q2_line_block(ge::classic::recorded_start_line(seat.started_unix), seat.bytes);
}

void q2_pov_end(Q2NetServer& s, int slot) {
  if (!s.pov) return;
  Q2PovSeat& seat = s.pov->seats[slot];
  if (!seat.on) return;
  put_u32(seat.bytes, 0xFFFFFFFFu);  // the end mark
  ge::replay::DemoNameFacts f;
  f.unix_s = seat.started_unix;
  f.utc_offset_s = seat.started_unix > 0 ? ge::replay::local_utc_offset(seat.started_unix) : 0;
  f.map = seat.map;
  f.game = "q2";
  f.pov = seat.player;
  client::pov_add_side(f, seat.player, "");  // the seat itself, as it joined
  for (int i = 0; i < sh::kMaxClients; i++) {
    const Q2NetClient& c = s.clients[i];
    if (i == slot || c.stage == Q2Slot::free || c.stage == Q2Slot::dummy || c.spectator ||
        c.name.empty())
      continue;
    client::pov_add_side(f, client::pov_plain(c.name), "");
  }
  const int64_t now = s.cfg.unix_time ? s.cfg.unix_time() : 0;
  client::pov_add_left(f, s.pov->files.left, seat.started_unix, now);
  if (!s.clients[slot].spectator) client::pov_left(s.pov->files.left, seat.player, "", now);
  client::pov_files_write(s.pov->files, slot, client::pov_stem(s.pov->files, f), ".dm2",
                          std::move(seat.bytes));
  seat = Q2PovSeat{};
}

bool q2_pov_take(Q2NetServer& s, std::string& path) {
  return s.pov && client::pov_files_take(s.pov->files, path);
}

}  // namespace shooters_edge::net
