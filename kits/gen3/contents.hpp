// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// THE CONTENTS BITS of this generation's maps (version 46 brushes) as every game on it reads them:
// solid, the three liquids, fog, the clips for players, monsters and bots, teleporters and jump
// pads, triggers and the no-drop mark. The bodies' bits (`kContentsBody`, `kContentsCorpse`) are
// set by the games' rules on their entities, never by a brush. A game names them as its own
// (Quake III Arena's `kQ3Solid` ... in q3/defs/q3_defs.hpp are these).
//
// THE SURFACE FLAGS a game's rules read off what a trace hit, the same in every game: no damage
// from a fall, slippery, sky, climbable, no blast from a missile, no marks, metal or no footsteps.
// The bits past them are each game's (flesh, dust, its own footsteps). Every word a material
// script may give a surface, read or not, is in the brush kit's table (brush/material_general.cpp).
//
// ge:summary This generation's brush contents bits and the surface flags its games share
// ge:keywords contents solid water lava slime fog player-clip bot-clip teleporter jump-pad body
// ge:keywords corpse trigger no-drop brush-contents
// ge:keywords surface-flags slick ladder no-damage no-impact no-marks footsteps sky
// ge:skill gen3 brush
#pragma once

#include <cstdint>

namespace ge::gen3 {

inline constexpr int32_t kContentsSolid = 0x1, kContentsLava = 0x8, kContentsSlime = 0x10,
                         kContentsWater = 0x20, kContentsFog = 0x40, kContentsPlayerClip = 0x10000,
                         kContentsMonsterClip = 0x20000, kContentsTeleporter = 0x40000,
                         kContentsJumpPad = 0x80000, kContentsBotClip = 0x400000,
                         kContentsBody = 0x2000000, kContentsCorpse = 0x4000000,
                         kContentsTrigger = 0x40000000;
inline constexpr uint32_t kContentsNoDrop = 0x80000000u;
inline constexpr int32_t kContentsLiquids = kContentsWater | kContentsLava | kContentsSlime;

inline constexpr int32_t kSurfNoDamage = 0x1, kSurfSlick = 0x2, kSurfSky = 0x4, kSurfLadder = 0x8,
                         kSurfNoImpact = 0x10, kSurfNoMarks = 0x20, kSurfMetalSteps = 0x1000,
                         kSurfNoSteps = 0x2000;

}  // namespace ge::gen3
