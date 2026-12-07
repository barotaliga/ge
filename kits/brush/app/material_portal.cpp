// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// The view through a portal or a mirror (material_portal.hpp).
//
// ge:summary The eye through a portal or mirror surface: the seen test, the two frames, the carry
// ge:keywords portal mirror portal_view portal_seen through across turned_about clip-plane q3
// ge:skill brush render
// ge:test tests/brush_material_portal_test.cpp
#include "brush/app/material_portal.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "core/libm/libm.hpp"

namespace ge::brush::app {
namespace {

using Vec = double[3];

double dot(const double a[3], const double b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

void cross(const double a[3], const double b[3], double out[3]) {
  for (int k = 0; k < 3; ++k) {
    const int next = (k + 1) % 3, last = (k + 2) % 3;
    out[k] = a[next] * b[last] - a[last] * b[next];
  }
}

void widen(const float v[3], double out[3]) {
  for (int k = 0; k < 3; ++k) out[k] = v[k];
}

void narrow(const double v[3], float out[3]) {
  for (int k = 0; k < 3; ++k) out[k] = float(v[k]);
}

// A place to measure from and three axes to measure along.
struct Frame {
  Vec origin = {};
  double axis[3][3] = {};
};

// `v` as `from` measures it, laid out along `to`'s axes.
void relaid(const double v[3], const Frame& from, const Frame& to, double out[3]) {
  const double along[3] = {dot(v, from.axis[0]), dot(v, from.axis[1]), dot(v, from.axis[2])};
  for (int k = 0; k < 3; ++k) {
    out[k] = along[0] * to.axis[0][k] + along[1] * to.axis[1][k] + along[2] * to.axis[2][k];
  }
}

void across_wide(const double v[3], double out[3]) {
  // The map axis `v` leans least along (the first of equals).
  int least = 0;
  for (int k = 1; k < 3; ++k) {
    if (std::fabs(v[k]) < std::fabs(v[least])) least = k;
  }
  const double lean = v[least] / dot(v, v);
  double length_sq = 0;
  for (int k = 0; k < 3; ++k) {
    out[k] = (k == least ? 1.0 : 0.0) - lean * v[k];
    length_sq += out[k] * out[k];
  }
  const double length = std::sqrt(length_sq);
  for (int k = 0; k < 3; ++k) out[k] = length > 0 ? out[k] / length : 0;
}

void turned_wide(const double axis[3], const double v[3], double degrees, double out[3]) {
  constexpr double kDeg = 3.14159265358979323846 / 180.0;
  const double c = core::libm::cos(degrees * kDeg), s = core::libm::sin(degrees * kDeg);
  double side[3];
  cross(axis, v, side);
  const double kept = dot(axis, v) * (1.0 - c);
  for (int k = 0; k < 3; ++k) out[k] = v[k] * c + side[k] * s + axis[k] * kept;
}

}  // namespace

void across(const float v[3], float out[3]) {
  Vec wide, made;
  widen(v, wide);
  across_wide(wide, made);
  narrow(made, out);
}

void turned_about(const float axis[3], const float v[3], float degrees, float out[3]) {
  Vec about, from, made;
  widen(axis, about);
  widen(v, from);
  turned_wide(about, from, degrees, made);
  narrow(made, out);
}

bool portal_seen(const MaterialScene& scene, const ScenePortal& portal, const float eye[3],
                 const float rows[4][4], bool mirror) {
  if (portal.count < 3 || size_t(portal.first) + portal.count > scene.indices.size()) return false;
  const uint32_t* corner = &scene.indices[portal.first];
  // Off one side of the picture, every corner of it: not on the frame.
  unsigned off_every = ~0u;
  for (uint32_t i = 0; i < portal.count; ++i) {
    const float* p = scene.vertices[corner[i]].pos;
    float clip[4];
    for (int row = 0; row < 4; ++row) {
      clip[row] = rows[row][0] * p[0] + rows[row][1] * p[1] + rows[row][2] * p[2] + rows[row][3];
    }
    unsigned off = 0;
    if (clip[0] >= clip[3]) off |= 1u;
    if (clip[0] <= -clip[3]) off |= 2u;
    if (clip[1] >= clip[3]) off |= 4u;
    if (clip[1] <= -clip[3]) off |= 8u;
    if (clip[2] >= clip[3]) off |= 16u;
    if (clip[2] <= 0) off |= 32u;
    off_every &= off;
  }
  if (off_every != 0) return false;
  // A triangle faces the eye when its first corner's normal leans toward it; the nearest first
  // corner is how far the surface is.
  bool faced = false;
  double nearest_sq = std::numeric_limits<double>::max();
  for (uint32_t i = 0; i + 2 < portal.count; i += 3) {
    const SceneVertex& first = scene.vertices[corner[i]];
    Vec to, normal;
    for (int k = 0; k < 3; ++k) to[k] = double(first.pos[k]) - eye[k];
    widen(first.nrm, normal);
    nearest_sq = std::min(nearest_sq, dot(to, to));
    faced = faced || dot(to, normal) < 0;
  }
  if (!faced) return false;
  return mirror || nearest_sq <= double(portal.range) * portal.range;
}

const PortalPlace* place_at(const ScenePortal& portal, std::span<const PortalPlace> places) {
  const PortalPlace* found = nullptr;
  double found_sq = 0;
  for (const PortalPlace& place : places) {
    double off = -double(portal.plane[3]), away_sq = 0;
    for (int k = 0; k < 3; ++k) {
      off += double(place.origin[k]) * portal.plane[k];
      const double away = double(place.origin[k]) - portal.middle[k];
      away_sq += away * away;
    }
    if (off > 64 || off < -64) continue;
    if (found == nullptr || away_sq < found_sq) found = &place, found_sq = away_sq;
  }
  return found;
}

PortalView through(const ScenePortal& portal, const PortalPlace& place, const SceneEye& eye,
                   float seconds) {
  Vec normal;
  widen(portal.plane, normal);
  // The surface's frame: its normal, a vector across it, and the third square to both.
  Frame surface;
  std::copy_n(normal, 3, surface.axis[0]);
  across_wide(normal, surface.axis[1]);
  cross(surface.axis[0], surface.axis[1], surface.axis[2]);
  Frame camera;
  PortalView view;
  view.mirrored = place.mirror;
  if (place.mirror) {
    // The same frame with its normal turned about: what comes toward the glass goes back out.
    for (int k = 0; k < 3; ++k) {
      surface.origin[k] = camera.origin[k] = normal[k] * portal.plane[3];
      camera.axis[0][k] = -normal[k];
      camera.axis[1][k] = surface.axis[1][k];
      camera.axis[2][k] = surface.axis[2][k];
    }
  } else {
    Vec stood, look;
    widen(place.origin, stood);
    widen(place.look, look);
    widen(place.camera, camera.origin);
    const double off = dot(stood, normal) - portal.plane[3];
    for (int k = 0; k < 3; ++k) surface.origin[k] = stood[k] - off * normal[k];
    // The camera looks back out of the surface: its frame's first axis is against its look.
    Vec level;
    for (int k = 0; k < 3; ++k) camera.axis[0][k] = -look[k];
    across_wide(look, level);
    const double angle = place.turn == PortalTurn::spin ? double(seconds) * place.spin
                         : place.turn == PortalTurn::sway
                             ? place.roll + core::libm::sin(double(seconds) * 3.0) * 4.0
                             : double(place.roll);
    turned_wide(camera.axis[0], level, angle, camera.axis[1]);
    cross(camera.axis[0], camera.axis[1], camera.axis[2]);
  }
  Vec at, from_surface, carried;
  widen(eye.at, at);
  for (int k = 0; k < 3; ++k) from_surface[k] = at[k] - surface.origin[k];
  relaid(from_surface, surface, camera, carried);
  for (int k = 0; k < 3; ++k) view.eye.at[k] = float(carried[k] + camera.origin[k]);
  const float* const axes_in[3] = {eye.ahead, eye.left, eye.up};
  float* const axes_out[3] = {view.eye.ahead, view.eye.left, view.eye.up};
  for (int a = 0; a < 3; ++a) {
    Vec axis;
    widen(axes_in[a], axis);
    relaid(axis, surface, camera, carried);
    narrow(carried, axes_out[a]);
  }
  // Only what lies on the far side of the camera's plane from its first axis is drawn.
  for (int k = 0; k < 3; ++k) view.keep[k] = float(-camera.axis[0][k]);
  view.keep[3] = float(-dot(camera.origin, camera.axis[0]));
  return view;
}

bool portal_view(const MaterialScene& scene, std::span<const PortalPlace> places,
                 const SceneEye& eye, const float rows[4][4], float seconds, PortalView* out,
                 std::span<const uint8_t> seen) {
  for (size_t p = 0; p < scene.portals.size(); ++p) {
    const ScenePortal& portal = scene.portals[p];
    if (!seen.empty() && (portal.surface >= seen.size() || seen[portal.surface] == 0)) continue;
    const PortalPlace* place = place_at(portal, places);
    if (!portal_seen(scene, portal, eye.at, rows, place != nullptr && place->mirror)) continue;
    if (place == nullptr) continue;
    *out = through(portal, *place, eye, seconds);
    std::copy_n(place->mirror ? place->origin : place->camera, 3, out->sight_from);
    out->portal = uint32_t(p);
    return true;
  }
  return false;
}

}  // namespace ge::brush::app
