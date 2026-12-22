// WHICH LIGHT CAN REACH A FACE (the modern look's faces parted by their light, bsp_cull.hpp's
// FaceClass): the sky by the map's own visibility, worked out once at the load, and the moment's
// lights by a face's box, each frame. A face no light of a kind can reach is drawn by a shader
// that holds none of that light's code: the code costs every pixel that runs the shader, lit by it
// or not (docs/perf.md). Both answers err toward yes, so a face is never drawn without a light it
// would have shown.
//
// ge:summary Which light can reach a map's face: the sky by the visibility, a light by its box
// ge:keywords box_may_show kinds_may_show sky_shown over_shown
// ge:keywords face reach sky-seen faces_seeing_sky light_reaches_face face-class cull pvs
// ge:skill brush render
// ge:test tests/brush_face_reach_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "brush/map.hpp"

namespace ge::brush::app {

// For each surface of `map`, 1 when the sky may light it: a leaf that marks it sees a leaf that
// marks a sky surface (`sky`: 1 a surface drawn as sky) or lies in a liquid (its surface hides the
// sky from the visibility, never from the light), or no leaf marks it (a door's, a lift's faces).
// All 0 on a map with no sky; all 1 on one with a sky and no visibility.
std::vector<uint8_t> faces_seeing_sky(const Map& map, std::span<const uint8_t> sky);

// Whether a light at `at` (metres) reaching `reach` can fall on a face in the box `lo`..`hi`;
// `plane` (null: none): the plane the face is lit on one side of, its unit normal then minus its
// distance: a light behind it lights nothing of the face.
bool light_reaches_face(const float at[3], float reach, const float lo[3], const float hi[3],
                        const float* plane);

// Whether the box `lo`..`hi` (metres) can be on screen: false only when it lies wholly past one of
// the view's `planes` (render/view.hpp's CameraMatrices, camera-relative) from `eye`, by more than
// the picture's jitter moves an edge.
bool box_may_show(const float planes[5][4], const double eye[3], const float lo[3],
                  const float hi[3]);

}  // namespace ge::brush::app
