// The multiview recording's records (demo.hpp): the format told by its first record, then each
// record walked and its messages read for the player the view rides. The messages themselves are
// the multiplayer protocol's (q1_demo_client.cpp).
//
// A RECORD is a milliseconds byte (the time since the record before it: 0 under 2 ms, 255 over
// 255, so the clock is their sum and not exact), a type byte (the kind in the low 3 bits, a
// player in the high 5) and a body:
//
// | Kind | Body | Read |
// | --- | --- | --- |
// | 0 command | a client's command: the server does not write them | refused |
// | 1 read | i32 length, messages | always |
// | 2 set | two i32 | skipped |
// | 3 multiple | u32 player mask, i32 length, messages | when the mask has the tracked player; mask
// 0 is the recorder's own data, which no client sees, skipped | | 4 single | i32 length, messages
// for that player | for the tracked player | | 5 stats | i32 length, that player's stats | always,
// into that player's stats | | 6 all | i32 length, messages for everyone | always |
//
// A FRAME is every record from one with milliseconds that are not 0 to the next such record: the
// stats that changed, the players and the entity list, then what was sent to everyone. The
// recording ends with a disconnect.
//
// ge:summary The multiview recording's records walked into frames for the tracked player
// ge:keywords multiview mvd record milliseconds multiple single stats all hidden track
// ge:keywords next_multiview player-mask
// ge:skill shooter
// ge:test tests/shooters_edge_demo_test.cpp
#include <algorithm>
#include <array>
#include <span>
#include <string>
#include <string_view>

#include "shooters_edge/classic/vweps.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/q1/client/q1_demo.hpp"

namespace shooters_edge::client {

namespace {

using Record = MvdRecord;
constexpr int kCommand = MvdRecord::kCommand, kRead = MvdRecord::kRead,
              kMultiple = MvdRecord::kMultiple, kSingle = MvdRecord::kSingle,
              kStats = MvdRecord::kStats, kAll = MvdRecord::kAll;

std::string at_offset(size_t pos) { return " at byte " + std::to_string(pos); }

// The team lines at the head of a record sent to one player (a stuffed text each, the team
// overlay's): taken into the view's book whoever they were for, so a watcher sees every team told.
void take_team_lines(DemoState& s, std::span<const uint8_t> body) {
  constexpr uint8_t kStuffText = 9;
  size_t at = 0;
  while (at < body.size() && body[at] == kStuffText) {
    const auto* from = body.data() + at + 1;
    const auto* end = std::find(from, body.data() + body.size(), uint8_t{0});
    if (end == body.data() + body.size()) return;
    const auto mate = ge::shooter::parse_team_info(
        std::string_view(reinterpret_cast<const char*>(from), static_cast<size_t>(end - from)));
    if (!mate) return;
    s.team.take(*mate, s.time);
    at = static_cast<size_t>(end - body.data()) + 1;
  }
}

// A record no client sees: blocks of a length, a kind and their bytes, copied to whoever asked. A
// block that runs past its record ends the walk: nothing the picture needs is lost.
void take_hidden(std::vector<HiddenBlock>& into, std::span<const uint8_t> body) {
  constexpr size_t kHead = 6;
  while (body.size() >= kHead) {
    DemoMsg head{body.first(kHead)};
    const auto size = static_cast<uint32_t>(head.i32());
    const auto kind = static_cast<uint16_t>(head.u16());
    body = body.subspan(kHead);
    if (size > body.size()) return;
    into.push_back({kind, {body.begin(), body.begin() + static_cast<std::ptrdiff_t>(size)}});
    body = body.subspan(size);
  }
}

}  // namespace

DemoRead next_multiview(Demo& d, std::string& error) {
  const std::span<const uint8_t> b(d.bytes);
  DemoState& s = d.state;
  for (;;) {
    if (d.pos >= b.size()) {
      if (d.pending == 0) return DemoRead::end;
      d.pending = 0;
      return DemoRead::frame;
    }
    Record r;
    const size_t rec = d.pos;
    if (!mvd_record_at(b, rec, r)) {
      const int kind = rec + 1 < b.size() ? b[rec + 1] & 7 : kAll;
      if (kind == kCommand || kind > kAll) {
        error =
            "the record kind " + std::to_string(kind) + at_offset(rec) +
            (kind == kCommand ? " is a client's command, which a multiview recording has none of"
                              : " is not one of the format's 1..6") +
            ": the file is damaged";
        return DemoRead::error;
      }
      // Cut short inside a record; a live broadcast's rest is still to come.
      if (d.pending == 0 || d.growing) return DemoRead::end;
      d.pending = 0;
      d.pos = b.size();
      return DemoRead::frame;
    }
    if (r.ms != 0 && d.pending > 0) {  // the next frame starts here
      d.pending = 0;
      return DemoRead::frame;
    }
    d.pos = r.next;
    d.pending++;
    d.records++;
    s.time += r.ms / 1000.0;
    bool read = false;
    int stats_of = -1;
    switch (r.kind) {
      case kRead:
      case kAll:
        read = true;
        break;
      case kMultiple:
        if (r.mask == 0) {
          d.hidden++;
          if (d.hidden_blocks != nullptr) take_hidden(*d.hidden_blocks, b.subspan(r.body, r.size));
        }
        read = (d.every_player && r.mask != 0) ||
               (s.player >= 0 && s.player < 32 && (r.mask >> s.player & 1u) != 0);
        break;
      case kSingle:
        read = d.every_player || r.target == s.player;
        stats_of = r.target;
        break;
      case kStats:
        read = true;
        stats_of = r.target;
        break;
      default:
        break;  // set: nothing the view needs
    }
    if (!read) {
      // Another player's team lines are a spectator's too: every line any player was sent.
      if (r.kind == kSingle) take_team_lines(s, b.subspan(r.body, r.size));
      continue;
    }
    // A player's own records write his stats, not the view's.
    std::array<int32_t, kStatCount> view_stats{};
    std::copy(s.stats, s.stats + kStatCount, view_stats.begin());
    if (stats_of >= 0) {
      const auto& st = d.player_stats[static_cast<size_t>(stats_of)];
      std::copy(st.begin(), st.end(), s.stats);
    }
    DemoMsg m{b.subspan(r.body, r.size)};
    const int levels_before = s.levels;
    const bool ok = read_client_messages(d, m, error);
    if (s.levels != levels_before) d.level_from = rec;
    if (stats_of >= 0) {
      std::copy(s.stats, s.stats + kStatCount,
                d.player_stats[static_cast<size_t>(stats_of)].begin());
      // His visible weapon on the fixed list (demo_vweps): the one his view model names.
      const int32_t weapon = s.stats[kStatWeapon];
      if (static_cast<size_t>(stats_of) < s.players.size())
        s.players[static_cast<size_t>(stats_of)].vwep =
            weapon > 0 && static_cast<size_t>(weapon) < s.models.size()
                ? ge::classic::vwep_of_view_model(s.models[static_cast<size_t>(weapon)])
                : 0;
      std::copy(view_stats.begin(), view_stats.end(), s.stats);
    }
    if (!ok) {
      error += " (in the record" + at_offset(rec) + ")";
      return DemoRead::error;
    }
    if (d.ended) return DemoRead::end;
  }
}

}  // namespace shooters_edge::client
