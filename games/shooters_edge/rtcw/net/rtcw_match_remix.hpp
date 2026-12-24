// THE OTHER CLASSIC GAMES' MAPS ON A MATCH'S SERVER (classic remix): the settings that say whether
// they are played and where those games are installed, named as on every other game's server, and
// the file of a map out of the first install that holds it. Off (the default), a match knows this
// game's own maps and nothing else.
//
// ge:summary Return to Castle Wolfenstein's match server: the other games' maps, by setting
// ge:keywords rtcw remix cr_enabled cr_expansions fs_basedir_q1 fs_basedir_q2 fs_basedir_q3
// ge:keywords other-game-map rtcw_other_maps_bind rtcw_other_map
// ge:skill net classic variables
// ge:test tests/rtcw_match_dedicated_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "console/cvar.hpp"

namespace shooters_edge::net {

struct RtcwOtherMaps {
  static constexpr std::array<std::string_view, 3> kGames = {"q1", "q2", "q3"};
  bool on = false;                        // cr_enabled
  bool expansions = true;                 // cr_expansions: their mission packs' maps too
  std::array<std::string, 3> installs{};  // fs_basedir_<game>, in kGames' order
};

// The settings, bound to `to` (which outlives `cvars`).
void rtcw_other_maps_bind(ge::console::Cvars& cvars, RtcwOtherMaps& to);
// The file of the map `name` out of another game's install into `bytes`; false when none has it,
// or the other games' maps are not played.
bool rtcw_other_map(const RtcwOtherMaps& from, const std::string& name,
                    std::vector<uint8_t>& bytes);

}  // namespace shooters_edge::net
