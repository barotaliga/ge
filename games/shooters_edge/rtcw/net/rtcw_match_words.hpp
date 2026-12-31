// A MATCH IN THE WORDS OF DEMO METADATA: how the standard (docs/demo-metadata) names the kinds of
// match, the sides, the classes and the weapons, and the members of our own for what it has no name
// for. The reader of a recording (client/rtcw_metadata.hpp) and the server that makes one
// (rtcw_match_report.hpp) write by the same words, so a match is found by them whoever wrote it.
//
// ge:summary Return to Castle Wolfenstein's modes, sides, classes, weapons as demo metadata names them
// ge:keywords rtcw demo-metadata mode_name weapon-names x_ge_class x_ge_objectives x_ge_round
// ge:skill shooter replay
// ge:test tests/rtcw_metadata_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "replay/metadata.hpp"

namespace shooters_edge::net {

inline constexpr std::array<std::string_view, 2> kRtcwSideWords = {"Axis", "Allies"};
inline constexpr std::array<std::string_view, 4> kRtcwClassWords = {"soldier", "medic", "engineer",
                                                                    "lieutenant"};
inline constexpr std::string_view kRtcwMoreClass = "x_ge_class", kRtcwMoreRound = "x_ge_round",
                                  kRtcwMoreObjectives = "x_ge_objectives";

struct RtcwModeWords {
  std::string_view mode, name;  // the standard's word, and the game's own
};
RtcwModeWords rtcw_mode_words(int32_t game_type);

// The weapon of a match's cause of death (the multiplayer release's number); "" for one that is no
// player's weapon.
std::string_view rtcw_metadata_weapon(int32_t cause);

// Each objective's name with the side that holds it: 0 the Axis, 1 the Allies, else no one.
using RtcwHeldObjectives = std::vector<std::pair<std::string, int32_t>>;
ge::core::JsonNode rtcw_objectives_told(const RtcwHeldObjectives& all);

// The member `key` of our own, set or replaced.
void rtcw_set_more(ge::replay::metadata::More& more, std::string_view key,
                   ge::core::JsonNode value);

}  // namespace shooters_edge::net
