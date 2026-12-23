// A recorded match through one player's eyes (rtcw_tv_eye.hpp).
//
// ge:summary Return to Castle Wolfenstein's replay file to and from dm_60: the board, the makers
// ge:keywords rtcw tv eye demo-convert dm_60 scores-line board instantiate
// ge:skill net replay gen3
// ge:test tests/rtcw_tv_node_test.cpp
#include "shooters_edge/rtcw/net/rtcw_tv_eye.hpp"

#include <algorithm>
#include <memory>

#include "gen3/oob.hpp"
#include "gen3/tv_demo_impl.hpp"
#include "shooters_edge/client/gen3_live_eye.hpp"
#include "shooters_edge/rtcw/client/rtcw_demo.hpp"
#include "shooters_edge/rtcw/client/rtcw_match_eyes.hpp"
#include "shooters_edge/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/rtcw/net/rtcw_server_game.hpp"
#include "shooters_edge/rtcw/server/rtcw_match.hpp"

namespace shooters_edge::net {

namespace g3 = ge::gen3;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;

namespace {

// One row of the board, as a player on the row's own side reads it.
struct BoardRow {
  int32_t slot = 0, score = 0, powers = 0, play_as = 0, lives = 0, side = 0;
};

BoardRow row_of(const RtcwTvState& match, size_t slot) {
  constexpr int32_t kOut = -2;  // waits with no life left
  const gc::RtcwPlayerState& ps = match.players[slot].state;
  BoardRow row{.slot = int32_t(slot),
               .score = ps.persistant[sv::kRtcwKeptScore],
               .powers = match.entities[slot].present ? match.entities[slot].state.powerups : 0,
               .play_as = ps.stats[gc::kRtcwStatPlayerClass],
               .lives = ps.persistant[sv::kRtcwMpKeptLives],
               .side = ps.persistant[sv::kRtcwKeptTeam]};
  if (row.lives == 0 && (ps.move_flags & gc::kRtcwFlagLimbo) != 0) row.lives = kOut;
  return row;
}

std::string with_players(std::string why, std::span<const int> players) {
  why += "; the match holds players";
  for (const int p : players) why.append(" ").append(std::to_string(p));
  return why;
}

int recording_of(std::span<const uint8_t> match, int slot, std::vector<uint8_t>& out,
                 std::string& error) {
  std::vector<int> players;
  std::string why;
  if (!g3::tv_demo_players<RtcwTvEye>(match, players, why)) return 0;
  g3::TvDemoNotes notes;
  if (!players.empty() && g3::tv_to_demo<RtcwTvEye>(match, slot, out, notes, error)) return 1;
  error = players.empty() ? "nobody plays in this match" : with_players(error, players);
  return -1;
}

const bool g_handed_over = [] {
  client::rtcw_match_eyes() = {.recording = recording_of, .live = [](std::span<const uint8_t> s) {
                                 return client::gen3_live_eye<RtcwTvEye>(s, "rtcw");
                               }};
  return true;
}();

std::string counted(const g3::TvDemoNotes& n) {
  return std::to_string(n.snapshots) + " snapshots, " + std::to_string(n.lines) + " lines and " +
         std::to_string(n.levels) + " levels of player " + std::to_string(n.player);
}

}  // namespace

const ge::server::ServerGame& RtcwTvEye::program() { return rtcw_server_game(); }

std::string RtcwTvEye::scores_line(std::vector<std::pair<int32_t, int32_t>>& told,
                                   const RtcwTvState& match) {
  std::vector<BoardRow> board;
  for (size_t slot = 0; slot < match.players.size(); ++slot)
    if (match.players[slot].present) board.push_back(row_of(match, slot));
  if (board.size() < 2) return {};  // one player's own recording: its lines have the board
  std::ranges::stable_sort(board, std::ranges::greater{}, &BoardRow::score);

  std::vector<std::pair<int32_t, int32_t>> now;
  now.reserve(board.size());
  for (const BoardRow& r : board)
    now.emplace_back(r.score, r.slot | r.play_as << 8 | r.side << 12 | (r.lives & 0xffff) << 16);
  if (now == told) return {};
  told = std::move(now);

  constexpr size_t kSideScores = 6, kLongest = 1000;
  std::string rows;
  size_t many = 0;
  for (const BoardRow& r : board) {
    std::string line;
    for (const int32_t n : {r.slot, r.score, 0, 0, 0, r.powers, r.play_as, r.lives})
      line.append(" ").append(std::to_string(n));
    if (rows.size() + line.size() > kLongest - 40) break;
    rows += line;
    ++many;
  }
  std::string whole = "scores " + std::to_string(many);
  for (const size_t side : {kSideScores, kSideScores + 1})
    whole.append(" ").append(std::to_string(g3::packet_number(match.strings[side])));
  return whole + rows;
}

int rtcw_demo_convert(std::span<const uint8_t> in, std::string_view to_ext, int pov,
                      std::vector<uint8_t>& out, std::string& said, std::string& error) {
  g3::TvDemoNotes notes;
  if (to_ext == "dm_60") {
    const int made = ge::replay::is_stream(in) ? recording_of(in, pov, out, error) : 0;
    if (made > 0) said = "one player's view of the match written as a recording";
    return made;
  }
  client::RtcwDemoFacts facts;
  std::string why;
  if (to_ext != "ged" || !client::is_rtcw_demo(in) ||
      !client::rtcw_demo_facts<RtcwMpRecords>(in, facts, why))
    return 0;
  if (!g3::tv_from_demo<RtcwTvEye>(in, out, notes, error)) return -1;
  said = "a player's recording as a replay file: " + counted(notes);
  return 1;
}

int rtcw_demo_export(std::span<const uint8_t> in, int pov, std::vector<DemoPiece>& out,
                     std::string& error) {
  std::vector<g3::TvDemoPiece> made;
  std::vector<int> players;
  std::string why;
  if (!ge::replay::is_stream(in) || !g3::tv_demo_players<RtcwTvEye>(in, players, why)) return 0;
  if (!g3::tv_demo_export<RtcwTvEye>(in, pov < 0 ? g3::kEveryPlayer : pov, made, error)) return -1;
  for (g3::TvDemoPiece& m : made)
    out.push_back({.name = std::move(m.name),
                   .map = std::move(m.map),
                   .level = m.level,
                   .player = m.player,
                   .player_name = std::move(m.player_name),
                   .frames = m.notes.snapshots,
                   .bytes = std::move(m.bytes)});
  return int(made.size());
}

}  // namespace shooters_edge::net
