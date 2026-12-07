// THE MATCH STRATEGY a side followed, read off what it did over the next minute (docs/goals/M82.md
// § M82h, "strategy above objectives"): the labels a strategy head learns from, so no one has to
// type them. A side is a team in a team match, or one player in a duel.
//
// At each moment the side's CONTROL is its share of the key areas held by anyone (roles.hpp's
// `player_roles`: an area a member held over the last window counts for his side), 0.5 when no one
// holds any. Over the minute ahead:
// - HOLD: the side had control (half or more) and still has it at the minute's end
// - RETAKE: it lacked control and has it at the minute's end
// - TRADE: it lacks control at the minute's end and took as many frags as the other side or more
// - GIVE: it lacks control at the minute's end and took fewer (it gave ground and lost the trade)
// "At the minute's end" is the mean control over its last `end_s`, so a moment's flicker does not
// decide it. A moment with less than the minute recorded after it has no label.
//
// What a side should do NOW (keep control, push to retake, trade for frags, run the clock) is what
// the head learns from these labels and the match inputs (mode, lead, time left, the team's words).
//
// Pure and deterministic.
//
// ge:summary The match strategy a side followed (hold, retake, trade, give) labelled off the next minute
// ge:keywords match-strategy strategy-label hold retake trade give control frags side m82h
// ge:skill shooterbots bots
// ge:test tests/shooterbots_match_strategy_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace ge::shooterbots {

enum class MatchStrategy : uint8_t { hold, retake, trade, give, none };
constexpr int kMatchStrategies = 4;  // the labels a head picks among (`none` is no label)
const char* match_strategy_name(MatchStrategy s);

// One side at one moment, sampled at a steady step (the same times for both sides).
struct SideMoment {
  double t = 0;          // s
  float control = 0.5f;  // the side's share of the held key areas, 0..1
  int32_t frags = 0;     // the side's frags so far
};

struct StrategyRules {
  double ahead_s = 60;  // how far ahead a moment's strategy is read
  double end_s = 20;    // the control at the end: its mean over this last part of the minute
};

// Each moment's label for `mine` against `theirs` (sampled alike).
std::vector<MatchStrategy> match_strategies(std::span<const SideMoment> mine,
                                            std::span<const SideMoment> theirs,
                                            const StrategyRules& rules = {});

}  // namespace ge::shooterbots
