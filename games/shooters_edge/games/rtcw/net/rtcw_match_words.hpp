// A MATCH IN THE WORDS OF DEMO METADATA: how the standard (docs/demo-metadata) names the kinds of
// match, the sides, the classes and the weapons, and what it says of a stopwatch's round and of the
// map's objectives. The reader of a recording (client/rtcw_metadata.hpp) and the server that makes
// one (rtcw_match_report.hpp) write by the same words, so a match is found by them whoever wrote
// it.
//
// ge:summary Return to Castle Wolfenstein's modes, sides, classes, weapons in metadata words
// ge:keywords rtcw demo-metadata mode_name weapon-names objective-done round beat_ms
// ge:skill shooter replay
// ge:test tests/rtcw_metadata_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "replay/metadata.hpp"

namespace shooters_edge::net {

// As its server's status names them too: a recording's players are listed by that.
inline constexpr std::array<std::string_view, 2> kRtcwSideWords = {"axis", "allies"};
inline constexpr std::array<std::string_view, 4> kRtcwClassWords = {"soldier", "medic", "engineer",
                                                                    "lieutenant"};

struct RtcwModeWords {
  std::string_view mode, name;  // the standard's word, and the game's own
};
RtcwModeWords rtcw_mode_words(int32_t game_type);

// The weapon of a match's cause of death (the multiplayer release's number); "" for one that is no
// player's weapon.
std::string_view rtcw_metadata_weapon(int32_t cause);

// Round `number` (from 1) of a stopwatch's two, fought for `limit_minutes`. A second round is
// fought for the time the first took. A first that nobody won early leaves the map's own limit,
// which is a whole number of minutes and no time to beat.
ge::replay::metadata::Round rtcw_round_told(int32_t number, double limit_minutes);

// An objective of the map through a round. A side: 0 the Axis, 1 the Allies, -1 no one.
struct RtcwTask {
  std::array<std::string, 2> brief;        // as each side is told it
  std::optional<int32_t> began;            // who held it when the round began, where that was seen
  int32_t holder = -1;                     // who holds it now
  std::optional<int64_t> changed_ms = {};  // when the holder last changed
};
// THE TASK is to take it from the side that began with it. One that nobody began with is the
// attackers' to take where the two sides are told different things of it, and else, as a flag of a
// match for flags (`defender` -1), anyone's: it is then the task of the side that holds it.
ge::replay::metadata::Objective rtcw_objective_told(const RtcwTask& task, int32_t defender);
// Who defends for `rtcw_objective_told`: the map's `defender`, or -1 in a match for flags.
int32_t rtcw_task_defender(int32_t game_type, int32_t defender);

}  // namespace shooters_edge::net
