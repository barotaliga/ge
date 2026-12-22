// WHAT A BROKEN THING COMES APART INTO: the models of its bits, one row each. A breakable of the
// map falls apart by its stuff and its mass (more and larger bits the heavier it was) and its bits
// wear the picture it was drawn with where the map asks for that; a table or a chair flies to
// shards. They tumble, bounce a little, lie and go (rtcw_hits.hpp's pieces).
//
//   for (std::string_view name : kRtcwDebrisModels) open(name);    // at load
//   if (piece.model >= 0) draw(debris[piece.model], piece.wears);  // each frame
//
// ge:summary The models of debris and shards, row by row
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_debris debris shard breakable model-list
// ge:keywords client
// ge:skill render
// ge:test tests/rtcw_debris_test.cpp
#pragma once

#include <array>
#include <string_view>

namespace shooters_edge::client {

inline constexpr auto kRtcwDebrisModels = std::to_array<std::string_view>({
    "models/gibs/wood/wood1.md3",
    "models/gibs/wood/wood2.md3",
    "models/gibs/wood/wood3.md3",
    "models/gibs/wood/wood4.md3",
    "models/gibs/wood/wood5.md3",
    "models/gibs/wood/wood6.md3",
    "models/mapobjects/debris/brick1.md3",
    "models/mapobjects/debris/brick2.md3",
    "models/mapobjects/debris/brick3.md3",
    "models/mapobjects/debris/brick4.md3",
    "models/mapobjects/debris/brick5.md3",
    "models/mapobjects/debris/brick6.md3",
    "models/mapobjects/debris/rubble1.md3",
    "models/mapobjects/debris/rubble2.md3",
    "models/mapobjects/debris/rubble3.md3",
    "models/shards/fabric1.md3",
    "models/shards/fabric2.md3",
    "models/shards/fabric3.md3",
    // Shards, two of each stuff.
    "models/shards/glass1.md3",
    "models/shards/glass2.md3",
    "models/shards/wood1.md3",
    "models/shards/wood2.md3",
    "models/shards/metal1.md3",
    "models/shards/metal2.md3",
    "models/shards/ceramic1.md3",
    "models/shards/ceramic2.md3",
    // No bit of anything: the flash at the mouth of a level's mortar, there for one picture.
    "models/weapons2/machinegun/mg42_flash.md3",
    // What guns throw out (rtcw_spent.hpp).
    "models/weapons2/shells/m_shell.md3",
    "models/weapons2/shells/pf_shell.md3",
    "models/weapons2/shells/sm_shell.md3",
});
inline constexpr size_t kRtcwMortarFlash = kRtcwDebrisModels.size() - 4;
inline constexpr size_t kRtcwSpentCase = kRtcwMortarFlash + 1, kRtcwSpentTube = kRtcwSpentCase + 1,
                        kRtcwSpentSmallCase = kRtcwSpentTube + 1;

}  // namespace shooters_edge::client
