// Return to Castle Wolfenstein's round end (rtcw_match_round.hpp).
//
// ge:summary Return to Castle Wolfenstein's round: the clock, lives, the end's camera, the scores
// ge:keywords rtcw match round timelimit_hit intermission winner-camera next-round scores line
// ge:skill shooter
// ge:test tests/rtcw_match_round_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_match_round.hpp"

#include <algorithm>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "shooters_edge/games/rtcw/defs/rtcw_mp_classes.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_bodies.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_log.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_script.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_stage.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kTextSideScores = 6;  // the Axis' score, the Allies' in the next
constexpr int32_t kTextEnding = 14;     // hushes the players' voices
constexpr double kMinute = 60000;
constexpr int32_t kShownMs = 10000;

// The camera the end is seen from: the first when it is the winner's, else the one after it.
const RtcwSpot* camera(const RtcwGameRules& r) {
  const int32_t wanted = rtcw_match_winner(r) == 0 ? 1 : 2;
  const RtcwSpot* first = nullptr;
  for (const RtcwSpot& s : r.spots) {
    if (s.class_name != "info_player_intermission") continue;
    if (first || (s.spawnflags & wanted) != 0) return &s;
    first = &s;
  }
  return first;
}

void show_end(RtcwGameRules& r) {
  RtcwRound& round = r.match.round;
  round.shown_ms = r.game.level_time;
  const RtcwSpot* from = camera(r);
  if (!from) from = rtcw_pick_spot(r, "info_player_deathmatch", false);
  if (from) {
    round.view_from = from->origin;
    round.view_angles = from->angles;
  }
  for (int32_t slot = 0; slot < int32_t(r.seats.size()); ++slot)
    if (r.seats[size_t(slot)].state == RtcwSeatState::kPlaying) rtcw_match_show_end(r, slot);
  for (int32_t slot = 0; slot < int32_t(r.seats.size()); ++slot)
    if (r.seats[size_t(slot)].state != RtcwSeatState::kEmpty) rtcw_match_tell_scores(r, slot);
}

// The clock ran out: the map has its say, then it is over.
void time_is_up(RtcwGameRules& r) {
  if (r.set.foreign) {
    // Nothing was fought over but each other: the side with more kills has won, and a tie is
    // fought on until one has.
    const auto& kills = r.match.scores;
    if (kills[0] == kills[1]) return;
    rtcw_match_set_winner(r, kills[0] > kills[1] ? 0 : 1);
  }
  if (rtcw_match_winner(r) == -1) return;
  const std::array<int32_t, 2>& held = r.match.round.held;
  if (r.set.game_type == gc::kRtcwGameCaptureHold && held[0] != held[1])
    rtcw_match_set_winner(r, held[0] > held[1] ? 0 : 1);
  r.match.calls.push_back({"game_manager", "timelimit_hit"});
  rtcw_match_script_frame(r);
  r.out.push_back({-1, "print \"Timelimit hit.\n\""});
  rtcw_match_end_round(r, "Timelimit hit.");
}

// Whether every player of `team` waits with no life left.
bool spent(const RtcwGameRules& r, int32_t team) {
  int32_t in = 0, out = 0;
  for (int slot = 0; slot < int(r.seats.size()); ++slot) {
    const RtcwSeat& seat = r.seats[size_t(slot)];
    if (seat.state != RtcwSeatState::kPlaying || seat.team != team) continue;
    ++in;
    out +=
        rtcw_match_in_limbo(r, slot) && r.match.players[size_t(slot)].kept[kRtcwMpKeptLives] == 0;
  }
  return in > 0 && out >= in;
}

void look_for_survivors(RtcwGameRules& r) {
  if (!rtcw_lives_counted(r.set)) return;
  const auto fighting = std::ranges::count_if(r.seats, [](const RtcwSeat& s) {
    return s.state == RtcwSeatState::kPlaying &&
           (s.team == kRtcwTeamAxis || s.team == kRtcwTeamAllies);
  });
  if (fighting < 2) return;
  const bool axis = spent(r, kRtcwTeamAxis);
  if (!axis && !spent(r, kRtcwTeamAllies)) return;
  rtcw_match_set_winner(r, axis ? 1 : 0);
  rtcw_match_end_round(r, axis ? "Axis team eliminated." : "Allied team eliminated.");
}

// One player's part of the scoreboard line, for a reader of `team`.
std::string score_of(const RtcwGameRules& r, int slot, int32_t team) {
  const RtcwSeat& seat = r.seats[size_t(slot)];
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const RtcwMatchPlayer& f = r.match.players[size_t(slot)];
  const bool watches = f.watching != RtcwWatching::kNone;
  const bool waits = rtcw_match_in_limbo(r, slot);
  const bool in = seat.state == RtcwSeatState::kPlaying;
  const auto kept = [&](int32_t n) { return watches ? f.kept[size_t(n)] : ps.persistant[n]; };
  constexpr int32_t kNone = -2, kNotIn = -1, kMostPing = 999;
  int32_t lives = kept(kRtcwMpKeptLives);
  const bool down = rtcw_match_at_end(r) && ps.stats[gc::kRtcwStatHealth] <= 0;
  if (lives == 0 && (waits || down)) lives = kNone;
  const int32_t numbers[] = {slot,
                             kept(kRtcwKeptScore),
                             in ? std::min(seat.ping, kMostPing) : kNotIn,
                             (r.game.level_time - f.entered_at) / int32_t(kMinute),
                             0,
                             r.game.ents[size_t(slot)].s.powerups,
                             seat.team == team ? f.play_as : 0,
                             lives};
  std::string line;
  for (const int32_t n : numbers) line.append(" ").append(std::to_string(n));
  return line;
}

}  // namespace

std::vector<int> rtcw_match_ranks(const RtcwGameRules& r) {
  std::vector<int> order;
  for (int slot = 0; slot < int(r.seats.size()); ++slot)
    if (r.seats[size_t(slot)].state != RtcwSeatState::kEmpty) order.push_back(slot);
  const auto rank = [&](int slot) {
    const RtcwSeat& seat = r.seats[size_t(slot)];
    const RtcwMatchPlayer& f = r.match.players[size_t(slot)];
    const bool coming = seat.state != RtcwSeatState::kPlaying;
    const bool watches = seat.team == kRtcwTeamSpectator;
    const int32_t score = f.watching != RtcwWatching::kNone
                              ? f.kept[size_t(kRtcwKeptScore)]
                              : r.game.clients[size_t(slot)].persistant[kRtcwKeptScore];
    return std::tuple(coming, watches, watches ? f.entered_at : -score);
  };
  std::ranges::stable_sort(order, {}, rank);
  return order;
}

void rtcw_match_end_round(RtcwGameRules& r, std::string_view why) {
  RtcwRound& round = r.match.round;
  if (round.ended || !rtcw_match_fought(r)) return;
  round.ended = true;
  round.number = r.rounds.second ? 2 : 1;
  rtcw_match_logs_end(r, why);
  rtcw_set_text(r, kTextEnding, "1");
  if (r.set.game_type != gc::kRtcwGameStopwatch) return;
  const bool held = rtcw_match_winner(r) == rtcw_match_defender(r);
  const double took = (r.game.level_time - r.game.start_time) / kMinute;
  const double to_beat = held ? round.limit_minutes : took;
  r.rounds.next_limit = r.rounds.second ? 0 : to_beat;
  r.rounds.second = !r.rounds.second;
  r.rounds.swap = r.rounds.second || r.set.swaps_always;  // each side has its turn
}

const RtcwSpot* rtcw_match_view(const RtcwGameRules& r) {
  for (const RtcwSpot& s : r.spots)
    if (s.class_name == "info_player_intermission" && s.spawnflags == 0) return &s;
  return camera(r);
}

bool rtcw_match_at_end(const RtcwGameRules& r) { return r.match.round.shown_ms != 0; }

void rtcw_match_show_end(RtcwGameRules& r, int32_t slot) {
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  RtcwMatchPlayer& f = r.match.players[size_t(slot)];
  if (f.watching == RtcwWatching::kFollow) {
    // Its own state again, not that of the one it watched.
    const auto health = rtcw_match_in_limbo(r, slot) ? 0 : ps.stats[gc::kRtcwStatHealth];
    std::ranges::copy(f.kept, std::begin(ps.persistant));
    ps.client = slot;
    ps.stats[gc::kRtcwStatHealth] = health;
    f.follows = -1;
  }
  const RtcwRound& round = r.match.round;
  RtcwEnt& e = r.game.ents[size_t(slot)];
  for (int i = 0; i < 3; ++i) {
    ps.origin[i] = e.s.origin[i] = (&round.view_from.x)[i];
    ps.view_angles[i] = (&round.view_angles.x)[i];
  }
  ps.move_type = gc::kRtcwMoveIntermission;
  ps.entity_flags = 0;
  e.s.flags = e.s.type = e.s.model = e.s.loop_sound = e.s.event = 0;
  std::ranges::fill(e.s.events, 0);
  e.r.contents = 0;
}

void rtcw_match_tell_scores(RtcwGameRules& r, int32_t slot) {
  constexpr size_t kMost = 32, kLongest = 1024;
  std::string board;
  size_t n = 0;
  // Classes are told of one's own side; whoever watches a player is told what that one is.
  const int32_t followed = r.match.players[size_t(slot)].follows;
  const int32_t side = r.seats[size_t(followed >= 0 ? followed : slot)].team;
  for (const int who : rtcw_match_ranks(r)) {
    const std::string line = score_of(r, who, side);
    if (n == kMost || board.size() + line.size() > kLongest) break;
    board += line;
    ++n;
  }
  r.out.push_back({slot, "scores " + std::to_string(n) + " " + std::to_string(r.match.scores[0]) +
                             " " + std::to_string(r.match.scores[1]) + board});
}

void rtcw_match_round_frame(RtcwGameRules& r) {
  for (int32_t side = 0; side < 2; ++side)
    rtcw_set_text(r, kTextSideScores + side, std::to_string(r.match.scores[size_t(side)]));
  RtcwRound& round = r.match.round;
  const int32_t now = r.game.level_time;
  if (round.shown_ms != 0) {
    if (now >= round.shown_ms + kShownMs) round.over = true;
    return;
  }
  if (round.ended) return show_end(r);
  if (!rtcw_match_fought(r)) return;
  if (round.limit_minutes > 0 && now - r.game.start_time >= round.limit_minutes * kMinute) {
    time_is_up(r);
    if (round.ended) return;
  }
  look_for_survivors(r);
}

}  // namespace shooters_edge::server
