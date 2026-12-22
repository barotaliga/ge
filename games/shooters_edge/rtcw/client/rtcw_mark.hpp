// A MARK ON A RETURN TO CASTLE WOLFENSTEIN MAP: every flat face a mark reaches takes a whole square
// of its own, lying on it undistorted, so a burn in a corner is as round on each of the walls.
//
// - A face takes it when the mark's middle is within half its side of the face's plane, unless
//   the middle is behind a face turned the mark's way, or the face looks away from it by more than
//   120 degrees. The square's middle there is where a line along the mark's own way meets the face.
// - Curved patches take the square as it was pressed, up to half its side deep.
// - Surfaces no shot marks take none.
//
// ge:summary A mark cut to a Return to Castle Wolfenstein map, a square to each face it reaches
// ge:keywords rtcw return-to-castle-wolfenstein mark decal bullet-hole burn cut_rtcw_mark faces
// ge:skill render
// ge:test tests/rtcw_mark_test.cpp
#pragma once

#include <cstdint>

#include "brush/map.hpp"
#include "brush/mark_cut.hpp"

namespace shooters_edge::client {

// The mark of half side `half` at `at`, pressed against `way`, into `out` (cleared first): how many
// pieces.
uint32_t cut_rtcw_mark(const ge::brush::Map& map, const float (&at)[3], const float (&way)[3],
                       float turn, float half, ge::brush::MarkCut* out);

}  // namespace shooters_edge::client
