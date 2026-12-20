// RETURN TO CASTLE WOLFENSTEIN'S CONTENTS: the bits a brush, a surface's volume or an entity
// carries, and the masks a trace asks with. Most are the generation's own (kits/gen3/contents.hpp);
// the game adds its own between them, and the single player release two more that its AI and its
// bullets read.
//
// ge:summary Return to Castle Wolfenstein's contents bits and trace masks, both releases
// ge:keywords rtcw contents mask solid body corpse player-clip monster-clip missile-clip mover
// ge:keywords do-not-enter ai-no-sight clip-shot mask-shot mask-player-solid
// ge:skill classic shooter
// ge:test tests/rtcw_space_test.cpp
#pragma once

#include <cstdint>

#include "gen3/contents.hpp"

namespace ge::classic {

inline constexpr int32_t kRtcwSolid = ge::gen3::kContentsSolid, kRtcwLava = ge::gen3::kContentsLava,
                         kRtcwSlime = ge::gen3::kContentsSlime,
                         kRtcwWater = ge::gen3::kContentsWater, kRtcwFog = ge::gen3::kContentsFog,
                         kRtcwPlayerClip = ge::gen3::kContentsPlayerClip,
                         kRtcwMonsterClip = ge::gen3::kContentsMonsterClip,
                         kRtcwTeleporter = ge::gen3::kContentsTeleporter,
                         kRtcwJumpPad = ge::gen3::kContentsJumpPad,
                         kRtcwBody = ge::gen3::kContentsBody,
                         kRtcwCorpse = ge::gen3::kContentsCorpse,
                         kRtcwTrigger = ge::gen3::kContentsTrigger;
inline constexpr int32_t kRtcwLightGrid = 0x4,  // a volume the light grid is worked out over
    kRtcwMissileClip = 0x80,                    // stops thrown and fired missiles alone
    kRtcwItem = 0x100,                          // an item's box
    kRtcwAiNoSight = 0x1000,                    // single player: the casts cannot see through it
    kRtcwClipShot = 0x2000,                     // single player: bullets stop here
    kRtcwMover = 0x4000,                        // a moving brush model
    kRtcwDoNotEnter = 0x200000,                 // the casts keep out
    kRtcwDoNotEnterLarge = 0x400000;            // the large casts keep out

inline constexpr int32_t kRtcwMaskSolid = kRtcwSolid;
inline constexpr int32_t kRtcwMaskPlayerSolid = kRtcwSolid | kRtcwPlayerClip | kRtcwBody;
inline constexpr int32_t kRtcwMaskDeadSolid = kRtcwSolid | kRtcwPlayerClip;
inline constexpr int32_t kRtcwMaskWater = kRtcwWater | kRtcwLava | kRtcwSlime;
inline constexpr int32_t kRtcwMaskOpaque = kRtcwSolid | kRtcwLava;  // slime is seen through
// A shot: the single player release's bullets also stop at the brushes marked for them.
constexpr int32_t rtcw_mask_shot(bool single) {
  return kRtcwSolid | kRtcwBody | kRtcwCorpse | (single ? kRtcwClipShot : 0);
}
constexpr int32_t rtcw_mask_missile_shot(bool single) {
  return rtcw_mask_shot(single) | kRtcwMissileClip;
}
// Single player: what a cast's line of sight is stopped by.
inline constexpr int32_t kRtcwMaskAiSight = kRtcwSolid | kRtcwAiNoSight;

}  // namespace ge::classic
