// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// A 46 map as its materials draw it, the parts its files share (material_scene.hpp): the wave
// table's steps, the never-drawn flag and the stage helpers the scene's builder and the frame
// call. Not part of the public API.
//
// ge:summary A 46 map's material scene: the helpers material_scene*.cpp share
// ge:keywords material scene material-scene stage-helpers wave-table
// ge:skill brush render
// ge:test tests/brush_material_scene_test.cpp
#pragma once

#include "brush/app/material_scene.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <optional>
#include <tuple>
#include <unordered_map>
#include <utility>

#include "brush/patch_mesh.hpp"
#include "brush/patch_seams.hpp"
#include "core/libm/libm.hpp"

namespace ge::brush::app {
namespace detail::material_scene {
constexpr int kSteps = 1024;            // a wave table's steps a cycle
constexpr uint32_t kNeverDrawn = 0x80;  // the 46 family's surface flag: the compiler's own faces

using Texels = std::vector<uint8_t>;  // RGBA8, rows from the top
// The vector square to `a` and `b`, right-handed, in the numbers' own width.
template <typename T>
inline void square_to(const T a[3], const T b[3], T out[3]) {
  for (int k = 0; k < 3; ++k) {
    const int next = (k + 1) % 3, last = (k + 2) % 3;
    out[k] = a[next] * b[last] - a[last] * b[next];
  }
}

// How far `arrow` reaches from its start.
template <typename T>
inline T reach_of(const T arrow[3]) {
  T squares = 0;
  for (int k = 0; k < 3; ++k) squares += arrow[k] * arrow[k];
  return std::sqrt(squares);
}

float clamped(float v);
float along(const float v[3], int8_t axis);
float dot3(const float a[3], const float b[3]);

}  // namespace detail::material_scene

}  // namespace ge::brush::app
