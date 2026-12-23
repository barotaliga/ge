// ONE LIGHT ROUND A BEND. A curved wall is many narrow flat faces, each on a plane of its own with
// its own tiles. What is matched to a lightmap tile by tile (Spec::mood) comes out a little
// different on each, and the curve then shows as bands. Corners of tiles round a gentle bend share
// what they were given, so the curve reads as one wall; a flat wall and a sharp edge are left
// alone.
//
// ge:summary Shares the mood's gain and leftover light between tile corners round a gentle bend
// ge:keywords relight bend curve facets bands patch smooth gain mood tile-corners
// ge:skill render
// ge:test tests/relight_field_test.cpp
#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <span>
#include <vector>

#include "relight/field.hpp"

namespace ge::relight {

// Corners within `reach` (m) of each other, turned up to about 37 degrees apart, take one another's
// `gain` and `left` (one each a node), the nearer the more. A corner with no such neighbour on
// another plane keeps its own. The same bits on any number of workers.
void share_round_bends(std::span<const Node> nodes, double reach, size_t workers,
                       const std::atomic<bool>* stop, std::vector<float>& gain,
                       std::vector<std::array<float, 3>>& left);

}  // namespace ge::relight
