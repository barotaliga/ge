// RETURN TO CASTLE WOLFENSTEIN'S SURFACES: the flags a map's texture carries that say what it is
// made of and what may be left on it, the same in both releases.
//
// ge:summary Return to Castle Wolfenstein's surface flags: sky, bare, metal, wood, glass, earth
// ge:keywords rtcw surface-flags sky no-impact no-marks metal wood ceramic glass grass gravel snow
// ge:skill classic render
// ge:test tests/rtcw_hits_test.cpp
#pragma once

#include <cstdint>

namespace ge::classic {

inline constexpr int32_t kRtcwSurfSky = 0x4;
inline constexpr int32_t kRtcwSurfNoImpact = 0x10;  // what strikes it leaves nothing
inline constexpr int32_t kRtcwSurfNoMarks = 0x20;
inline constexpr int32_t kRtcwSurfCeramic = 0x40;
inline constexpr int32_t kRtcwSurfMetal = 0x1000;
inline constexpr int32_t kRtcwSurfWood = 0x40000;
inline constexpr int32_t kRtcwSurfGrass = 0x80000;
inline constexpr int32_t kRtcwSurfGravel = 0x100000;
inline constexpr int32_t kRtcwSurfGlass = 0x200000;
inline constexpr int32_t kRtcwSurfSnow = 0x400000;

}  // namespace ge::classic
