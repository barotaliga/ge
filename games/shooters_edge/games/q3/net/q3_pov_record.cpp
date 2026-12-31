// Every player's own Quake III Arena client recording, written by the server (q3_pov_record.hpp).
//
// ge:summary Every player's own Quake III Arena client recording (.dm_68), written by the server
// ge:keywords sv_demo_pov pov client-recording per-player dm_68 q3
// ge:skill net shooter replay
// ge:test tests/shooters_edge_q3_pov_record_test.cpp
#include "shooters_edge/games/q3/net/q3_pov_record.hpp"

#include <cstdlib>
#include <utility>

#include "gen3/oob.hpp"
#include "shooters_edge/classic/recorded_start.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"

namespace shooters_edge::net {

namespace {

void put_word(std::vector<uint8_t>& b, int32_t v) {
  for (int shift = 0; shift < 32; shift += 8) b.push_back(uint8_t(uint32_t(v) >> shift));
}

void end_seat(Q3PovRecorder& r, int slot) {
  if (slot < 0 || size_t(slot) >= r.seats.size() || !r.seats[size_t(slot)].on) return;
  Q3PovSeat& seat = r.seats[size_t(slot)];
  put_word(seat.bytes, -1);  // the end mark: two words of -1
  put_word(seat.bytes, -1);
  ge::replay::DemoNameFacts f;
  f.unix_s = seat.started_unix;
  f.utc_offset_s = seat.started_unix > 0 ? ge::replay::local_utc_offset(seat.started_unix) : 0;
  f.map = seat.map;
  f.game = "q3";
  f.pov = seat.player;
  if (r.end != nullptr) {
    const std::vector<std::string>& cs = r.end->game.strings;
    // Team play from the team modes on (g_gametype 3 and up); a player's team is his `t`.
    f.teams =
        std::atoi(ge::gen3::packet_info_value(cs[size_t(server::kQ3CsServerInfo)], "g_gametype")
                      .c_str()) >= 3;
    const auto team_of = [&cs](size_t n) -> std::string {
      if (size_t(server::kQ3CsPlayers) + n >= cs.size()) return {};
      const std::string t = ge::gen3::packet_info_value(cs[size_t(server::kQ3CsPlayers) + n], "t");
      return t == "1" ? "red" : t == "2" ? "blue" : "";
    };
    client::pov_add_side(f, seat.player, team_of(size_t(slot)));  // the seat itself first
    for (size_t n = 0; n < r.end->slots.size(); n++) {
      const Q3ServerSlot& s = r.end->slots[n];
      if (int(n) == slot || s.state < Q3SlotState::connected || s.name.empty()) continue;
      if (size_t(server::kQ3CsPlayers) + n < cs.size() &&
          ge::gen3::packet_info_value(cs[size_t(server::kQ3CsPlayers) + n], "t") == "3")
        continue;  // a spectator: on no side
      client::pov_add_side(f, client::pov_plain(s.name), team_of(n));
    }
    const int64_t now = r.unix_time ? r.unix_time() : 0;
    client::pov_add_left(f, r.files.left, seat.started_unix, now);
    if (size_t(server::kQ3CsPlayers) + size_t(slot) >= cs.size() ||
        ge::gen3::packet_info_value(cs[size_t(server::kQ3CsPlayers) + size_t(slot)], "t") != "3")
      client::pov_left(r.files.left, seat.player, team_of(size_t(slot)), now);
  } else {
    client::pov_add_side(f, seat.player, "");
  }
  client::pov_files_write(r.files, slot, client::pov_stem(r.files, f), ".dm_68",
                          std::move(seat.bytes));
  seat = Q3PovSeat{};
}

void sent(Q3PovRecorder& r, const Q3ServerEnd& end, int slot, int32_t sequence,
          std::span<const uint8_t> message) {
  if (slot < 0 || size_t(slot) >= end.slots.size()) return;
  if (r.seats.size() < end.slots.size()) r.seats.resize(end.slots.size());
  Q3PovSeat& seat = r.seats[size_t(slot)];
  const Q3ServerSlot& s = end.slots[size_t(slot)];
  if (!seat.on) {
    // A file begins at a connection's game state, as the client's own recording does.
    if (!r.on || sequence != s.game_state_message) return;
    seat.on = true;
    seat.started_unix = r.unix_time ? r.unix_time() : 0;
    seat.map = r.map_name ? r.map_name() : "";
    seat.player = client::pov_plain(s.name);
  }
  put_word(seat.bytes, sequence);
  put_word(seat.bytes, int32_t(message.size()));
  seat.bytes.insert(seat.bytes.end(), message.begin(), message.end());
  if (seat.blocks++ == 0 && seat.started_unix > 0)  // the game state says when it began
    ge::classic::mark_game_state_start(seat.bytes, 0,
                                       ge::classic::recorded_start_line(seat.started_unix));
}

}  // namespace

void q3_pov_attach(Q3PovRecorder& r, Q3ServerEnd& end) {
  Q3PovRecorder* rec = &r;
  const Q3ServerEnd* e = &end;
  r.end = &end;
  end.on_sent = [rec, e](int slot, int32_t sequence, std::span<const uint8_t> message) {
    sent(*rec, *e, slot, sequence, message);
  };
  end.on_gone = [rec](int slot) { end_seat(*rec, slot); };
}

void q3_pov_end_all(Q3PovRecorder& r) {
  for (size_t n = 0; n < r.seats.size(); n++) end_seat(r, int(n));
}

bool q3_pov_take(Q3PovRecorder& r, std::string& path) {
  return client::pov_files_take(r.files, path);
}

}  // namespace shooters_edge::net
