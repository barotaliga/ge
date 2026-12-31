// A QUAKE III ARENA CLIENT'S RECORDING (`.dm_68` and its kin) CUT TO A STRETCH OF ITS TIME
// (client/demos/demo_trim.hpp).
//
// THE OPENING is one message: the game state as the client had it then (every settings string as
// last changed, the baselines), just as a recording started in the middle of a match begins. The
// boards the server had last sent go in the first message kept, as commands numbered between the
// game state's and the message's own.
//
// THE SNAPSHOTS are changes from one the client had; one after the start that changes one from
// before it is written from nothing. Every other message is the recording's own bytes.
//
// ge:summary A Quake III recording cut to a stretch: game state as it stood, first snapshots whole
// ge:keywords trim cut dm_68 q3_trim opening gamestate snapshot delta scores server-command
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_trim_test.cpp
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <string>
#include <string_view>

#include "shooters_edge/classic/recorded_start.hpp"
#include "shooters_edge/client/demos/demo_trim.hpp"
#include "shooters_edge/games/q3/client/q3_demo_dm68.hpp"

namespace shooters_edge::client {

namespace {

using Buffer = std::vector<uint8_t>;

// The commands that stand until the next of their kind.
constexpr std::array<std::string_view, 2> kBoards = {"scores", "tinfo"};

std::string_view first_word(std::string_view line) { return line.substr(0, line.find(' ')); }

using Boards = std::map<std::string_view, std::string>;

// The message last read, its snapshot from nothing. The first one kept gets `boards` before its own
// commands, numbered up to `known`, the last command before it, and no command sent again (null:
// any later message).
bool write_whole(const net::Q3ServerStream& stream, const net::Q3MessageNews& news,
                 const Boards* boards, int32_t known, Buffer& out) {
  Buffer room(ge::gen3::kMaxMessage + 4);
  ge::gen3::BitWriter w{room};
  w.write_long(stream.command_acknowledged);
  if (boards != nullptr) {
    int32_t number = known - static_cast<int32_t>(boards->size());
    for (const auto& [word, line] : *boards) net::q3_write_server_command(w, ++number, line);
  }
  for (int32_t c = news.first_sent; c <= news.last_sent; c++)
    if (boards == nullptr || c > known) net::q3_write_server_command(w, c, stream.command(c));
  const net::Q3Snapshot& snap = stream.newest;
  std::vector<net::Q3EntityState> now(static_cast<size_t>(snap.entity_count));
  for (int i = 0; i < snap.entity_count; i++) now[static_cast<size_t>(i)] = stream.entity(snap, i);
  net::q3_write_snapshot(
      w, {snap.server_time, snap.flags, {snap.areas, snap.area_bytes}, &snap.player, now}, nullptr,
      0, stream.game.baselines);
  w.write_byte(ge::gen3::kSvcEnd);
  if (w.overflowed) return false;
  room.resize(w.size());
  out = std::move(room);
  return true;
}

}  // namespace

bool q3_trim(const std::vector<uint8_t>& recording, const TrimRange& range,
             std::vector<uint8_t>& out, std::string& error) {
  const auto from_ms = static_cast<int32_t>(std::lround(range.clock_s * 1000));
  const auto to_ms = static_cast<int32_t>(std::lround(range.end_s * 1000));
  Q3DemoReader d;
  d.file = recording;
  out.clear();
  Boards boards;
  std::string pieces, began;  // the recording's own line about its start
  int32_t kept_from = -1;     // the first message kept
  for (;;) {
    const size_t block = d.at;
    // The state before the message, for the game state the opening tells.
    const int32_t commands_before = d.stream.command_sequence;
    const Q3DemoRead read = q3_demo_next(d, error);
    if (read == Q3DemoRead::error) return false;
    if (read == Q3DemoRead::end) break;
    const bool shown =
        d.news.snapshot_valid && (d.stream.newest.flags & ge::gen3::kSnapNotActive) == 0;
    const int32_t time = shown ? d.stream.newest.server_time : 0;
    if (d.news.game_state) {
      pieces.clear(), boards.clear();
      std::string date;
      const std::string_view message{reinterpret_cast<const char*>(recording.data()) + block + 8,
                                     d.at - block - 8};
      if (ge::classic::read_game_state_start(message, date))
        began.assign(ge::classic::kRecordedStart).append(date) += '\n';
    }
    const bool starts = kept_from < 0 && (range.first <= 0 || (shown && time >= from_ms));
    if (starts) {
      kept_from = d.sequence;
      if (range.first > 0) {
        // The strings are as they stood before this message: its own commands change them again.
        net::Q3GameState game = d.stream.game;
        game.command_sequence = commands_before - static_cast<int32_t>(boards.size());
        Buffer room(ge::gen3::kMaxMessage + 4);
        ge::gen3::BitWriter w{room};
        w.write_long(d.stream.command_acknowledged);
        net::q3_write_game_state(w, game);
        w.write_byte(ge::gen3::kSvcEnd);
        if (w.overflowed) {
          error = "its game state does not fit a message";
          return false;
        }
        const size_t opening = out.size();
        q3_demo_append(out, d.sequence - 1, {room.data(), w.size()});
        ge::classic::mark_game_state_start(out, opening, began);
      }
    }
    if (kept_from >= 0) {
      const net::Q3Snapshot& snap = d.stream.newest;
      const bool from_before =
          range.first > 0 && shown &&
          (starts || (snap.delta_message > 0 && snap.delta_message < kept_from));
      Buffer whole;
      if (from_before &&
          write_whole(d.stream, d.news, starts ? &boards : nullptr, commands_before, whole))
        q3_demo_append(out, d.sequence, whole);
      else
        out.insert(out.end(), recording.begin() + static_cast<std::ptrdiff_t>(block),
                   recording.begin() + static_cast<std::ptrdiff_t>(d.at));
    }
    for (int32_t c = d.news.first_command; c <= d.news.last_command; c++) {
      std::string line = d.stream.command(c);
      if (net::q3_take_string_command(d.stream.game, pieces, line) >= 0) continue;
      const auto board = std::ranges::find(kBoards, first_word(line));
      if (board != kBoards.end()) boards[*board] = std::move(line);
    }
    if (shown && time >= to_ms) break;
  }
  q3_demo_end(out);
  return true;
}

}  // namespace shooters_edge::client
