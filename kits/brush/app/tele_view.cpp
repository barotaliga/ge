// The other side through a teleporter (tele_view.hpp).
//
// ge:summary Which teleporter panel a frame looks through, and the eye at its far side
// ge:keywords teleporter teleport-view other-side r_teleports_view portal panel
// ge:skill brush render
// ge:test tests/brush_material_portal_test.cpp
#include "brush/app/tele_view.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "brush/app/draw_data.hpp"
#include "brush/map.hpp"

namespace ge::brush::app {

namespace {

constexpr float kTeleSightStep = 8;  // units out of a panel its cluster is read at

// How far a point lies outside a box, map units (0 inside).
float outside(const float lo[3], const float hi[3], const float p[3]) {
  float sum = 0;
  for (int k = 0; k < 3; ++k) {
    const float d = p[k] < lo[k] ? lo[k] - p[k] : p[k] > hi[k] ? p[k] - hi[k] : 0;
    sum += d * d;
  }
  return std::sqrt(sum);
}

// `v` turned about the map's up by the turn whose cosine and sine are `c` and `s`.
void turned(const float v[3], double c, double s, float out[3]) {
  const double x = v[0], y = v[1];
  out[0] = float(c * x - s * y);
  out[1] = float(s * x + c * y);
  out[2] = v[2];
}

}  // namespace

PortalView tele_through(const TeleDoor& door, const SceneEye& eye) {
  const float* n = door.portal.plane;
  const float* look = door.place.look;
  // The turn taking the panel's normal onto the arrival's look turned about, both level.
  const double mx = -double(look[0]), my = -double(look[1]);
  const double nl = std::sqrt(double(n[0]) * n[0] + double(n[1]) * n[1]);
  const double ml = std::sqrt(mx * mx + my * my);
  const double den = nl * ml > 0 ? nl * ml : 1;
  const double c = (double(n[0]) * mx + double(n[1]) * my) / den;
  const double s = (double(n[0]) * my - double(n[1]) * mx) / den;
  PortalView view;
  float from[3];
  for (int k = 0; k < 3; ++k) from[k] = eye.at[k] - door.portal.middle[k];
  turned(from, c, s, view.eye.at);
  for (int k = 0; k < 3; ++k) view.eye.at[k] += door.place.camera[k];
  turned(eye.ahead, c, s, view.eye.ahead);
  turned(eye.left, c, s, view.eye.left);
  turned(eye.up, c, s, view.eye.up);
  float keep_d = 0;
  for (int k = 0; k < 3; ++k) {
    view.keep[k] = look[k];
    keep_d += look[k] * door.place.camera[k];
    view.sight_from[k] = door.place.camera[k];
  }
  view.keep[3] = keep_d;
  return view;
}

bool tele_door(std::span<const Portal> panels, std::span<const TeleWay> ways, const SceneEye& eye,
               float reach, float fov_cos, const Map* sight, TeleDoor* out) {
  float best = reach;
  bool found = false;
  const auto cluster_at = [sight](const float p[3]) {
    const size_t leaf = std::min<size_t>(leaf_at(*sight, p), sight->leaves.size() - 1);
    return sight->leaves[leaf].cluster;
  };
  const int32_t from = sight != nullptr && !sight->leaves.empty() ? cluster_at(eye.at) : -1;
  for (size_t p = 0; p < panels.size(); ++p) {
    const Portal& panel = panels[p];
    // The engine's x, y and z are the map's x, z and y, a unit kUnitM of its metres.
    const float middle[3] = {float(panel.centre[0] / kUnitM), float(panel.centre[2] / kUnitM),
                             float(panel.centre[1] / kUnitM)};
    float normal[3] = {float(panel.normal[0]), float(panel.normal[2]), float(panel.normal[1])};
    float to[3], ahead = 0, dist = 0;
    for (int k = 0; k < 3; ++k) {
      to[k] = middle[k] - eye.at[k];
      ahead += to[k] * eye.ahead[k];
      dist += to[k] * to[k];
    }
    dist = std::sqrt(dist);
    // A round one faces the eye wherever it stands round it.
    const float level = std::sqrt(to[0] * to[0] + to[1] * to[1]);
    if (panel.round && level > 0) {
      normal[0] = -to[0] / level;
      normal[1] = -to[1] / level;
      normal[2] = 0;
    }
    float toward = 0;
    for (int k = 0; k < 3; ++k) toward -= to[k] * normal[k];
    // Its face toward the eye, and its middle within the frame's widest angle or the eye at it.
    const float half = 0.5f * float(std::hypot(panel.width, panel.height) / kUnitM);
    if (toward <= 0 || dist >= best || (dist > half && ahead < fov_cos * dist)) continue;
    int way = -1;
    float nearest = kTeleWayNear;
    for (size_t w = 0; w < ways.size(); ++w) {
      const float off = outside(ways[w].lo, ways[w].hi, middle);
      if (off < nearest) {
        nearest = off;
        way = int(w);
      }
    }
    if (way < 0) continue;
    if (sight != nullptr && from >= 0) {  // a step out of its face, toward the eye
      const float out_of[3] = {middle[0] + kTeleSightStep * normal[0],
                               middle[1] + kTeleSightStep * normal[1],
                               middle[2] + kTeleSightStep * normal[2]};
      if (!cluster_sees(*sight, from, cluster_at(out_of))) continue;
    }
    best = dist;
    found = true;
    TeleDoor& d = *out;
    d.panel = int(p);
    d.way = way;
    d.portal = {};
    float plane_d = 0;
    for (int k = 0; k < 3; ++k) {
      d.portal.plane[k] = normal[k];
      d.portal.middle[k] = middle[k];
      plane_d += normal[k] * middle[k];
    }
    d.portal.plane[3] = plane_d;
    const TeleWay& to_way = ways[size_t(way)];
    d.place = {};
    d.place.mirror = false;
    for (int k = 0; k < 3; ++k) {
      d.place.origin[k] = middle[k];
      d.place.camera[k] = to_way.eye[k];
      d.place.look[k] = to_way.look[k];
    }
  }
  return found;
}

void tele_oblique(const float plane[4], const float eye_m[3], float view_proj[16],
                  float inverse[16]) {
  // The plane as the matrix sees a point: relative to the eye.
  const double rel[4] = {plane[0], plane[1], plane[2],
                         double(plane[0]) * eye_m[0] + double(plane[1]) * eye_m[1] +
                             double(plane[2]) * eye_m[2] + plane[3]};
  // Depth row = w row less the slope times the plane: depth <= w exactly where the plane keeps.
  double m[16];
  for (int i = 0; i < 16; ++i) m[i] = view_proj[i];
  for (int col = 0; col < 4; ++col) m[col * 4 + 2] = m[col * 4 + 3] - kTeleObliqueSlope * rel[col];
  for (int i = 0; i < 16; ++i) view_proj[i] = float(m[i]);
  // Undone by elimination: the matrix beside the unit one, rows swept until the left is the unit
  // and the right its undoing. a[r][c] is row r, column c (the array holds columns).
  double a[4][8];
  for (int r = 0; r < 4; ++r)
    for (int c = 0; c < 4; ++c) {
      a[r][c] = m[c * 4 + r];
      a[r][4 + c] = r == c ? 1.0 : 0.0;
    }
  for (int lead = 0; lead < 4; ++lead) {
    int best = lead;
    for (int r = lead + 1; r < 4; ++r)
      if (std::abs(a[r][lead]) > std::abs(a[best][lead])) best = r;
    if (std::abs(a[best][lead]) < 1e-12) return;  // no undoing: the old inverse stays
    if (best != lead)
      for (int c = 0; c < 8; ++c) std::swap(a[lead][c], a[best][c]);
    const double scale = 1.0 / a[lead][lead];
    for (int c = 0; c < 8; ++c) a[lead][c] *= scale;
    for (int r = 0; r < 4; ++r) {
      if (r == lead || a[r][lead] == 0) continue;
      const double f = a[r][lead];
      for (int c = 0; c < 8; ++c) a[r][c] -= f * a[lead][c];
    }
  }
  for (int r = 0; r < 4; ++r)
    for (int c = 0; c < 4; ++c) inverse[c * 4 + r] = float(a[r][4 + c]);
}

}  // namespace ge::brush::app
