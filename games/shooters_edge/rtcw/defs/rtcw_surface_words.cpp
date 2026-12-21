// Copyright (C) 1999-2010 id Software LLC, a ZeniMax Media company. (GPL-3.0-or-later)
// (the surface words' flags and contents: data the map format and the scripts fix)
//
// Return to Castle Wolfenstein's surface words (rtcw_surface_words.hpp).
//
// ge:summary Return to Castle Wolfenstein's surface words for material scripts, by release
// ge:keywords rtcw surfaceparm surface-words surface-flags contents
// ge:skill classic
// ge:test tests/rtcw_surface_words_test.cpp
#include "shooters_edge/rtcw/defs/rtcw_surface_words.hpp"

#include <cstddef>

namespace ge::classic {
namespace {

// The words both releases read, by name: word, surface flags, contents.
constexpr ge::brush::SurfaceWord kWords[] = {
    {"alphashadow", 0x10000, 0},
    {"areaportal", 0, 0x8000},
    {"carpetsteps", 0x2000000, 0},
    {"ceramic", 0x40, 0},
    {"clipmissile", 0, 0x80},
    {"clusterportal", 0, 0x100000},
    {"detail", 0, 0x8000000},
    {"donotenter", 0, 0x200000},
    {"donotenterlarge", 0, 0x400000},
    {"fog", 0, 0x40},
    {"glass", 0x200000, 0},
    {"grasssteps", 0x80000, 0},
    {"gravelsteps", 0x100000, 0},
    {"hint", 0x100, 0},
    {"ladder", 0x8, 0},
    {"lava", 0, 0x8},
    {"lightfilter", 0x8000, 0},
    {"metal", 0x1000, 0},
    {"metalsteps", 0x1000, 0},
    {"monsterclip", 0, 0x20000},
    {"monsterslick", 0x4000000, 0},
    {"monsterslickeast", 0x20000000, 0},
    {"monsterslicknorth", 0x10000000, 0},
    {"monsterslicksouth", 0x40000000, 0},
    {"monsterslickwest", 0x8000000, 0},
    {"nodamage", 0x1, 0},
    {"nodlight", 0x20000, 0},
    {"nodraw", 0x80, 0},
    {"nodrop", 0, 0x80000000},
    {"noimpact", 0x10, 0},
    {"nolightmap", 0x400, 0},
    {"nomarks", 0x20, 0},
    {"nonsolid", 0x4000, 0},
    {"nosteps", 0x2000, 0},
    {"origin", 0, 0x1000000},
    {"playerclip", 0, 0x10000},
    {"pointlight", 0x800, 0},
    {"roofsteps", 0x800000, 0},
    {"rubble", 0x1000000, 0},
    {"sky", 0x4, 0},
    {"slag", 0, 0x10},  // the slime contents under the campaign's own name
    {"slick", 0x2, 0},
    {"snowsteps", 0x400000, 0},
    {"structural", 0, 0x10000000},
    {"trans", 0, 0x20000000},
    {"water", 0, 0x20},
    {"woodsteps", 0x40000, 0},
    // The campaign's alone: what its characters cannot see through, and what stops bullets.
    {"ai_nosight", 0, 0x1000},
    {"clipshot", 0, 0x2000},
};
constexpr size_t kCampaignOnly = 2;

}  // namespace

std::span<const ge::brush::SurfaceWord> rtcw_surface_words(RtcwRelease release) {
  const std::span<const ge::brush::SurfaceWord> all(kWords);
  return release == RtcwRelease::kSingle ? all : all.first(all.size() - kCampaignOnly);
}

}  // namespace ge::classic
