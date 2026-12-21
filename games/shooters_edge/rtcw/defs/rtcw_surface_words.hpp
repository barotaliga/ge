// Return to Castle Wolfenstein's surface words: the words a material script's `surfaceparm` may
// name and the surface flags and contents each one sets, for each release. Multiplayer lacks the
// two the campaign's characters read (`ai_nosight`, `clipshot`). Handed to the material reader
// (brush::MaterialOptions::surface_words) wherever the game's scripts are read.
//
// ge:summary Return to Castle Wolfenstein's surface words for material scripts, by release
// ge:keywords rtcw surfaceparm surface-words surface-flags contents material-script
// ge:skill classic
// ge:test tests/rtcw_surface_words_test.cpp
#pragma once

#include <span>

#include "brush/material.hpp"
#include "shooters_edge/rtcw/defs/rtcw_release.hpp"

namespace ge::classic {

std::span<const ge::brush::SurfaceWord> rtcw_surface_words(RtcwRelease release);

}  // namespace ge::classic
