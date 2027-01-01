// A recorded match through one player's eyes (rtcw_tv_eye.hpp).
//
// ge:summary Return to Castle Wolfenstein's replay file to and from dm_60: the board, the makers
// ge:keywords rtcw tv eye demo-convert dm_60 scores-line board instantiate
// ge:skill net replay gen3
// ge:test tests/rtcw_tv_node_test.cpp
#include "shooters_edge/games/rtcw/net/rtcw_tv_eye.hpp"

#include <algorithm>
#include <memory>
#include <optional>

#include "gen3/oob.hpp"
#include "gen3/tv_demo_impl.hpp"
#include "shooters_edge/client/tv/gen3_live_eye.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_match_eyes.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_dedicated.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_server_game.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match.hpp"

namespace shooters_edge::net {

namespace g3 = ge::gen3;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;

namespace {

RtcwBoardRow row_of(const RtcwTvState& match, size_t slot) {
  constexpr int32_t kOut = -2;  // waits with no life left
  const gc::RtcwPlayerState& ps = match.players[slot].state;
  RtcwBoardRow row{.slot = int32_t(slot),
                   .score = ps.persistant[sv::kRtcwKeptScore],
                   .powers = match.entities[slot].present ? match.entities[slot].state.powerups : 0,
                   .play_as = ps.stats[gc::kRtcwStatPlayerClass],
                   .lives = ps.persistant[sv::kRtcwMpKeptLives],
                   .side = ps.persistant[sv::kRtcwKeptTeam]};
  if (row.lives == 0 && (ps.move_flags & gc::kRtcwFlagLimbo) != 0) row.lives = kOut;
  return row;
}

const bool g_handed_over = client::RtcwDemoEyes::hand_over(&rtcw_replay_eye, &rtcw_live_eye);

std::string counted(const g3::TvDemoNotes& n) {
  return std::to_string(n.snapshots) + " snapshots, " + std::to_string(n.lines) + " lines and " +
         std::to_string(n.levels) + " levels of player " + std::to_string(n.player);
}

// The release whose match the replay file or the growing broadcast `stream` holds; nothing until
// its first keyframe is there.
std::optional<RtcwRelease> release_in(std::span<const uint8_t> stream) {
  ge::replay::StreamReader reader;
  std::string ignored;
  if (!ge::replay::is_stream(stream) || !ge::replay::read_stream_header(stream, reader, ignored))
    return std::nullopt;
  ge::replay::Block block;
  while (ge::replay::next_block(reader, block, ignored))
    for (const ge::replay::Chunk& c : block.chunks)
      if (c.track == ge::server::kRecordKeyframeTrack) return rtcw_told_release(c.bytes);
  return std::nullopt;
}

bool of_campaign(std::span<const uint8_t> replay) {
  return release_in(replay) == RtcwRelease::kSingle;
}

// A broadcast's eye, which knows whose match it is only once the first keyframe has come.
struct EitherEye final : client::LiveEye {
  std::unique_ptr<client::LiveEye> eye;
  int wanted = -1;
  bool more(std::span<const uint8_t> stream, std::vector<uint8_t>& out,
            std::string& error) override {
    if (eye == nullptr) {
      const std::optional<RtcwRelease> release = release_in(stream);
      if (!release) return true;
      if (*release == RtcwRelease::kSingle)
        eye = std::make_unique<client::Gen3LiveEye<RtcwSpTvEye>>();
      else
        eye = std::make_unique<client::Gen3LiveEye<RtcwTvEye>>();
      if (wanted >= 0) eye->follow(wanted);
    }
    return eye->more(stream, out, error);
  }
  int64_t blocks() const override { return eye ? eye->blocks() : 0; }
  void follow(int slot) override {
    wanted = slot;
    if (eye) eye->follow(slot);
  }
  int following() const override { return eye ? eye->following() : -1; }
  int64_t ahead_ms(int64_t stream_ms) const override { return eye ? eye->ahead_ms(stream_ms) : 0; }
};

template <class Eye>
int exported(std::span<const uint8_t> in, int pov, std::vector<DemoPiece>& out,
             std::string& error) {
  std::vector<g3::TvDemoPiece> made;
  std::vector<int> players;
  std::string why;
  if (!ge::replay::is_stream(in) || !g3::tv_demo_players<Eye>(in, players, why)) return 0;
  if (!g3::tv_demo_export<Eye>(in, pov < 0 ? g3::kEveryPlayer : pov, made, error)) return -1;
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

}  // namespace

const ge::server::ServerGame& RtcwTvEye::program() { return rtcw_server_game(); }

int rtcw_replay_eye(std::span<const uint8_t> replay, int player, std::vector<uint8_t>& out,
                    std::vector<ge::gen3::TvClockStep>& clock, std::string& error) {
  return of_campaign(replay)
             ? client::gen3_replay_eye<RtcwSpTvEye>(replay, player, out, clock, error)
             : client::gen3_replay_eye<RtcwTvEye>(replay, player, out, clock, error);
}

std::unique_ptr<client::LiveEye> rtcw_live_eye(std::span<const uint8_t> stream) {
  // Whose broadcast it is, the kit's reader says; which release's, the first keyframe.
  if (client::gen3_live_eye<RtcwTvEye>(stream, kRtcwRecorded) == nullptr) return nullptr;
  return std::make_unique<EitherEye>();
}

std::string RtcwTvEye::scores_line(Told& told, const RtcwTvState& match) {
  Told board;
  for (size_t slot = 0; slot < match.players.size(); ++slot)
    if (match.players[slot].present) board.rows.push_back(row_of(match, slot));
  if (board.rows.size() < 2) return {};  // one player's own recording: its lines have the board
  std::ranges::stable_sort(board.rows, std::ranges::greater{}, &RtcwBoardRow::score);

  constexpr size_t kSideScores = 6, kLongest = 1000;
  for (size_t side = 0; side < board.sides.size(); ++side)
    board.sides[side] = g3::packet_number(match.strings[kSideScores + side]);

  if (board == told) return {};
  told = board;

  std::string rows;
  size_t many = 0;
  for (const RtcwBoardRow& r : board.rows) {
    std::string line;
    for (const int32_t n : {r.slot, r.score, 0, 0, 0, r.powers, r.play_as, r.lives})
      line.append(" ").append(std::to_string(n));
    if (rows.size() + line.size() > kLongest - 40) break;
    rows += line;
    ++many;
  }
  std::string whole = "scores " + std::to_string(many);
  for (const int32_t n : board.sides) whole.append(" ").append(std::to_string(n));
  return whole + rows;
}

int rtcw_demo_convert(std::span<const uint8_t> in, std::string_view to_ext, int pov,
                      std::vector<uint8_t>& out, std::string& said, std::string& error) {
  g3::TvDemoNotes notes;
  std::vector<g3::TvClockStep> clock;
  const bool campaign = to_ext == "dm_49";
  if (campaign || to_ext == "dm_60") {
    const bool ours = ge::replay::is_stream(in) && of_campaign(in) == campaign;
    const int made = ours ? rtcw_replay_eye(in, pov, out, clock, error) : 0;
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
  return of_campaign(in) ? exported<RtcwSpTvEye>(in, pov, out, error)
                         : exported<RtcwTvEye>(in, pov, out, error);
}

}  // namespace shooters_edge::net
