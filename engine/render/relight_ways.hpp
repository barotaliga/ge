// Which figures stand which way from a lamp: every way out of it laid on a square of 16 x 16 cells
// (the sphere folded onto a square), each cell naming the lamp's pairs whose cone comes near it, a
// bit each. A lit pixel looks its own cell up and asks those figures alone for their shadow: in
// most of a room none stands that way, and the pixel is done with one read.
//
// ge:summary The figures that stand each way from a lamp, a bit each on a folded sphere of cells
// ge:keywords relight figure shadow octahedral direction-map cell mask cone cull pair lamp
// ge:skill render
// ge:test tests/render_relight_ways_test.cpp
#pragma once
#include <cstdint>
#include <span>

namespace ge::render {

inline constexpr uint32_t kRelightWaySide =
    16;  // cells a side: relight_types.wgsl's kRelightWaySide
inline constexpr uint32_t kRelightWays = kRelightWaySide * kRelightWaySide;
inline constexpr uint32_t kRelightWayPairs = 32;  // the pairs a lamp can name, a bit each

// The cell a way out of the lamp falls in (any length but 0): the shader's `relight_way`.
uint32_t relight_way(const float way[3]);

// Sets `bit` in every cell a way within the cone round `axis` (unit), `tangent` that of its half
// angle, can fall in. A cell beside it may be set too, none that is touched is left out.
void mark_relight_ways(std::span<uint32_t, kRelightWays> cells, const double axis[3],
                       double tangent, uint32_t bit);

}  // namespace ge::render
