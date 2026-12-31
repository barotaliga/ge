// Return to Castle Wolfenstein's match stages (rtcw_match_stage.hpp).
//
// ge:summary Return to Castle Wolfenstein's warmup and its count, waiting for players, restarts
// ge:keywords rtcw match warmup countdown gamestate waiting restart swap sides server-orders
// ge:skill shooter
// ge:test tests/rtcw_match_stage_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_match_stage.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "gen3/oob.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_gate.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kTextGreeting = 4, kTextCount = 5, kTextStage = 36;

// How many are in and on a side.
int32_t players_in(const RtcwGameRules& r) {
  return int32_t(std::ranges::count_if(r.seats, [](const RtcwSeat& s) {
    return s.state == RtcwSeatState::kPlaying &&
           (s.team == kRtcwTeamAxis || s.team == kRtcwTeamAllies);
  }));
}

void tell_stage(RtcwGameRules& r) {
  const RtcwRounds& k = r.rounds;
  rtcw_set_text(r, kTextStage,
                "\\g_nextTimeLimit\\" +
                    (k.next_limit > 0 ? std::to_string(k.next_limit) : std::string("0")) +
                    "\\g_currentRound\\" + (k.second ? "1" : "0") + "\\gamestate\\" +
                    std::to_string(int32_t(k.stage)));
}

// Whether a restart takes a match from `now` to `next`.
bool leads_to(RtcwStage now, RtcwStage next) {
  if (now == RtcwStage::kWaiting || now == RtcwStage::kShown) return next == RtcwStage::kWarmup;
  return now != next || next == RtcwStage::kFight;
}

// What is asked for, as it comes out: an end shown is followed by a warmup.
RtcwStage meant(const RtcwRounds& k, RtcwStage asked) {
  return k.stage == RtcwStage::kShown && asked == RtcwStage::kFight ? RtcwStage::kWarmup : asked;
}

void say(RtcwGameRules& r, std::string_view words) {
  r.out.push_back({-1, "print \"" + std::string(words) + "\n\""});
}

void start_match(RtcwGameRules& r) {
  if (!r.set.hold_sides) return say(r, "g_noTeamSwitching not activated.");
  if (players_in(r) <= 1) return say(r, "Not enough playing clients to start match.");
  if (r.rounds.stage == RtcwStage::kFight) return say(r, "Match is already in progress.");
  if (r.rounds.stage == RtcwStage::kWaiting) rtcw_match_ask_restart(r, RtcwStage::kWarmup);
}

void forget_first_round(RtcwGameRules& r) {
  if (r.set.game_type != gc::kRtcwGameStopwatch) return;
  r.rounds.second = false;
  r.rounds.next_limit = 0;
}

void reset_match(RtcwGameRules& r) {
  forget_first_round(r);
  const bool enough = r.set.least_players > 1 && players_in(r) >= r.set.least_players;
  rtcw_match_ask_restart(r, !r.set.hold_sides || enough ? RtcwStage::kWarmup : RtcwStage::kWaiting);
}

void swap_teams(RtcwGameRules& r) {
  if (r.rounds.stage == RtcwStage::kWaiting)
    return say(r, "Match must be in progress to swap teams.");
  forget_first_round(r);
  if (rtcw_match_ask_restart(r, RtcwStage::kWarmup)) r.rounds.swap = true;
}

}  // namespace

void rtcw_match_stage_opens(RtcwGameRules& r) {
  RtcwRounds& k = r.rounds;
  const RtcwStage asked = meant(k, std::exchange(k.asked, RtcwStage::kFight));
  if (k.stage == RtcwStage::kNew)
    k.stage = r.set.hold_sides ? RtcwStage::kWaiting : RtcwStage::kWarmup;
  else if (leads_to(k.stage, asked))
    k.stage = asked;
  if (k.stage == RtcwStage::kWarmup && r.set.warmup_s < 0) k.stage = RtcwStage::kFight;
  if (std::exchange(k.swap, false)) {
    for (RtcwSeat& seat : r.seats) {
      if (seat.team == kRtcwTeamAxis)
        seat.team = kRtcwTeamAllies;
      else if (seat.team == kRtcwTeamAllies)
        seat.team = kRtcwTeamAxis;
    }
  }
  rtcw_set_text(r, kTextCount, "");
  rtcw_set_text(r, kTextGreeting, r.set.motd);
  tell_stage(r);
}

bool rtcw_match_ask_restart(RtcwGameRules& r, RtcwStage next) {
  if (!leads_to(r.rounds.stage, meant(r.rounds, next))) return false;
  r.rounds.asked = next;
  r.match.round.over = true;
  return true;
}

bool rtcw_match_fought(const RtcwGameRules& r) {
  return r.game.single() || r.rounds.stage == RtcwStage::kFight;
}

void rtcw_match_stage_frame(RtcwGameRules& r) {
  constexpr int32_t kShortest = 5, kShortestShown = 7;
  RtcwRounds& k = r.rounds;
  if (r.match.round.over) return;  // the server is about to start it again
  if (r.match.round.shown_ms != 0) {
    k.stage = RtcwStage::kShown;
    return tell_stage(r);
  }
  const int32_t in = players_in(r);
  if (r.set.hold_sides && k.stage != RtcwStage::kWaiting && in <= 1) {
    rtcw_match_ask_restart(r, RtcwStage::kWaiting);
    return;
  }
  if (k.stage == RtcwStage::kWaiting && r.set.least_players > 1 && in >= r.set.least_players) {
    rtcw_match_ask_restart(r, RtcwStage::kWarmup);
    return;
  }
  if (k.stage == RtcwStage::kWarmup) {
    const int32_t s = r.set.warmup_s < kShortest ? kShortestShown : r.set.warmup_s + 1;
    r.match.count_ends_ms = r.game.level_time + s * 1000;
    rtcw_set_text(r, kTextCount, std::to_string(r.match.count_ends_ms));
    k.stage = RtcwStage::kCounting;
  }
  tell_stage(r);
  if (r.match.count_ends_ms != 0 && r.game.level_time > r.match.count_ends_ms)
    rtcw_match_ask_restart(r, RtcwStage::kFight);
}

bool rtcw_match_ordered(RtcwGameRules& r, const std::vector<std::string_view>& words) {
  if (words.empty()) return false;
  const auto is = [&](std::string_view word) { return ge::gen3::same_word(words[0], word); };
  if (is("map_restart"))
    rtcw_match_ask_restart(r, RtcwStage::kFight);
  else if (is("start_match"))
    start_match(r);
  else if (is("reset_match"))
    reset_match(r);
  else if (is("swap_teams"))
    swap_teams(r);
  else
    return rtcw_match_gate_ordered(r, words);
  return true;
}

}  // namespace shooters_edge::server
