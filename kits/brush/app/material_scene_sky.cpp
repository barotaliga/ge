// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// A 46 map as its materials draw it (material_scene.hpp): the sky box's faces a run shows, the
// clouds' coordinates, the fog on a frame, the sprites' quads, a patch's columns and what a run
// draws from an eye.
//
// ge:summary A 46 map's material scene: sky faces, clouds, fog on a frame, sprites, runs drawn
// ge:keywords material scene sky_faces cloud_coords fog_on_frame sprite_quad patch_columns
// ge:keywords run_drawn sky-box fog q3 sun moon sun_quad sun_direction
// ge:skill brush render
// ge:test tests/brush_material_scene_test.cpp
#include "brush/app/material_scene.hpp"

#include "brush/app/material_scene_internal.hpp"

namespace ge::brush::app {

using namespace detail::material_scene;

namespace detail::material_scene {

// A sight line in a face's own axes: across, up and out (out is the face's side of the box).
// A box face's frame as signed axes (1 x, 2 y, 3 z; minus: the other way): the way out through
// the face, then the ways its two coordinates grow.
constexpr int8_t kFaceFrame[6][3] = {{1, -2, 3},  {-1, 2, 3},  {2, 1, 3},
                                     {-2, -1, 3}, {3, -2, -1}, {-3, -2, 1}};
const int8_t* frame_of(int face) { return kFaceFrame[face < 0 || face > 5 ? 5 : face]; }
float along(const float v[3], int8_t axis) { return axis > 0 ? v[axis - 1] : -v[-axis - 1]; }

// `v` in a face's frame: across it both ways, then out through it.
void into_face(int face, const float v[3], float local[3]) {
  const int8_t* frame = frame_of(face);
  local[0] = along(v, frame[1]);
  local[1] = along(v, frame[2]);
  local[2] = along(v, frame[0]);
}

struct Corner {
  float at[3];
};

// `poly` cut to the half space where `side` is not negative. A polygon that reaches no more
// than a tenth of a unit across is left whole or dropped whole.
template <typename Side>
void keep_inside(std::vector<Corner>& poly, std::vector<Corner>& spare, Side side) {
  constexpr float kOn = 0.1f;
  bool inside = false, outside = false;
  for (const Corner& c : poly) {
    const float d = side(c.at);
    inside = inside || d > kOn;
    outside = outside || d < -kOn;
  }
  if (!outside) return;
  if (!inside) {
    poly.clear();
    return;
  }
  spare.clear();
  for (size_t i = 0; i < poly.size(); ++i) {
    const Corner& a = poly[i];
    const Corner& b = poly[(i + 1) % poly.size()];
    const float da = side(a.at), db = side(b.at);
    if (da >= -kOn) spare.push_back(a);
    if ((da > kOn && db < -kOn) || (da < -kOn && db > kOn)) {
      const float part = da / (da - db);
      Corner cut;
      for (int k = 0; k < 3; ++k) cut.at[k] = a.at[k] + part * (b.at[k] - a.at[k]);
      spare.push_back(cut);
    }
  }
  poly.swap(spare);
}

}  // namespace detail::material_scene

void sky_direction(int face, float s, float t, float out[3]) {
  const int8_t* frame = frame_of(face);
  const float parts[3] = {1, s, t};
  for (int k = 0; k < 3; ++k) {
    const int8_t axis = frame[k];
    out[axis > 0 ? axis - 1 : -axis - 1] = axis > 0 ? parts[k] : -parts[k];
  }
}

// What of one face a sky's triangles cover: across and up, each as a share of the way out.
struct Covered {
  float least[2] = {9999, 9999}, most[2] = {-9999, -9999};

  void take(const std::vector<Corner>& poly) {
    for (const Corner& c : poly) {
      if (c.at[2] < 0.001f) continue;
      for (int k = 0; k < 2; ++k) {
        const float share = c.at[k] / c.at[2];
        least[k] = std::min(least[k], share);
        most[k] = std::max(most[k], share);
      }
    }
  }

  // The cover in quarters of a face, a quarter at least each way; not drawn when it has none.
  SkyFace in_quarters() const {
    SkyFace face;
    face.drawn = true;
    for (int k = 0; k < 2; ++k) {
      const float from = std::floor(least[k] * 4), to = std::ceil(most[k] * 4);
      if (from >= to) face.drawn = false;
      face.lo[k] = std::clamp(int(from), -4, 4);
      face.hi[k] = std::clamp(int(to), -4, 4);
    }
    return face.drawn ? face : SkyFace{};
  }
};

void sky_faces(const MaterialScene& scene, const SceneRun& run, const float eye[3],
               SkyFace out[6]) {
  // A face's pyramid: no further across or up than out, either way.
  struct Wall {
    int axis;
    float way;
  };
  static constexpr Wall kPyramid[] = {{0, -1}, {0, 1}, {1, -1}, {1, 1}};
  Covered covered[6];
  std::vector<Corner> poly, spare;
  const uint32_t end = run.first + run.count;
  for (uint32_t first = run.first; first + 2 < end; first += 3) {
    float seen[3][3];  // the triangle's corners from the eye
    for (uint32_t corner = 0; corner < 3; ++corner) {
      const float* at = scene.vertices[scene.indices[first + corner]].pos;
      for (int k = 0; k < 3; ++k) seen[corner][k] = at[k] - eye[k];
    }
    for (int face = 0; face < 6; ++face) {
      poly.resize(3);
      for (size_t corner = 0; corner < 3; ++corner) into_face(face, seen[corner], poly[corner].at);
      for (const Wall& wall : kPyramid)
        keep_inside(poly, spare, [&](const float* v) { return v[2] + wall.way * v[wall.axis]; });
      covered[face].take(poly);
    }
  }
  for (int face = 0; face < 6; ++face) out[face] = covered[face].in_quarters();
}

void cloud_coords(const float dir[3], float cloud_height, float out[2]) {
  // Where the sight line leaves a ball `cloud_height` higher than the world's, the eye standing
  // on the world; then that point seen from the world's middle.
  constexpr float kWorld = 4096;
  const float x2 = dir[0] * dir[0], y2 = dir[1] * dir[1], z2 = dir[2] * dir[2];
  const float h = cloud_height, h2 = cloud_height * cloud_height;
  const float under = z2 * kWorld * kWorld + 2 * x2 * kWorld * h + x2 * h2 + 2 * y2 * kWorld * h +
                      y2 * h2 + 2 * z2 * kWorld * h + z2 * h2;
  const float reach =
      (1.0f / (2 * (x2 + y2 + z2))) * (-2 * dir[2] * kWorld + 2 * float(std::sqrt(under)));
  float v[3] = {dir[0] * reach, dir[1] * reach, dir[2] * reach + kWorld};
  const float len = float(std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]));
  if (len > 0) {
    v[0] /= len;
    v[1] /= len;
  }
  out[0] = float(core::libm::acos(double(std::clamp(v[0], -1.0f, 1.0f))));
  out[1] = float(core::libm::acos(double(std::clamp(v[1], -1.0f, 1.0f))));
}

void sun_direction(const Sun& sun, double out[3]) {
  constexpr double kDegree = 3.14159265358979323846 / 180.0;
  const double round = double(sun.degrees) * kDegree, up = double(sun.elevation) * kDegree;
  const double level = core::libm::cos(up);
  out[0] = core::libm::cos(round) * level;
  out[1] = core::libm::sin(round) * level;
  out[2] = core::libm::sin(up);
}

void sun_quad(const float eye[3], const double way[3], float away, SceneVertex out[4]) {
  int least = 0;
  for (int k = 1; k < 3; ++k) {
    if (std::fabs(way[k]) < std::fabs(way[least])) least = k;
  }
  const float dir[3] = {float(way[0]), float(way[1]), float(way[2])};
  float back[3], up[3];  // against the picture's way across, and up it
  for (int k = 0; k < 3; ++k) back[k] = (k == least ? 1.0f : 0.0f) - dir[k] * dir[least];
  const float reach = reach_of(back);
  for (float& part : back) part /= reach;
  square_to(dir, back, up);
  constexpr float kAcross[4] = {0, 1, 1, 0}, kDown[4] = {0, 0, 1, 1};
  const float half = away * kSunHalf;
  for (int c = 0; c < 4; ++c) {
    SceneVertex& v = out[c];
    v = {};
    for (int k = 0; k < 3; ++k) {
      v.pos[k] = eye[k] + dir[k] * away + half * (1 - 2 * kAcross[c]) * back[k] +
                 half * (1 - 2 * kDown[c]) * up[k];
      v.nrm[k] = -dir[k];
    }
    v.st[0] = v.lm[0] = kAcross[c];
    v.st[1] = v.lm[1] = kDown[c];
    std::memset(v.rgba, 255, 4);
  }
}

float fog_factor(float across, float down) {
  // Under the fog's surface by a share of the sight line; half a texel in before any fog shows.
  const float under = std::clamp((down - 1.0f / 32.0f) / (30.0f / 32.0f), 0.0f, 1.0f);
  const float depth = std::max(across - 1.0f / 512.0f, 0.0f) * under;
  // Cover grows as the square root of the depth, in 256 steps, and is whole at an eighth across.
  const int step = int(std::min(depth * 8.0f, 1.0f) * 255.0f);
  return float(std::sqrt(double(float(step) / 255.0f)));
}

namespace detail::material_scene {

float dot3(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

}  // namespace detail::material_scene

StageFog fog_on_frame(const SceneFog& fog, const float eye[3], const float forward[3],
                      const ScenePlace* place) {
  const ScenePlace world;
  const ScenePlace& at = place != nullptr ? *place : world;
  const float from_eye[3] = {at.origin[0] - eye[0], at.origin[1] - eye[1], at.origin[2] - eye[2]};
  StageFog f;
  // Both measures are the map's, written for a vertex in the model's own space.
  for (int k = 0; k < 3; ++k) f.distance[k] = dot3(at.axis[k], forward) * fog.scale;
  // Half a texel in: the eye's own plane reads the picture's first texel, no fog.
  f.distance[3] = dot3(from_eye, forward) * fog.scale + 1.0f / 512.0f;
  if (fog.has_surface) {
    for (int k = 0; k < 3; ++k) f.depth[k] = dot3(at.axis[k], fog.surface);
    f.depth[3] = fog.surface[3] + dot3(at.origin, fog.surface);
    f.eye_depth = dot3(eye, fog.surface) + fog.surface[3];
  }
  f.outside = f.eye_depth < 0 ? 1 : 0;
  return f;
}

void sprite_quad(const MaterialScene& scene, const SceneQuad& quad, int sprites,
                 const float forward[3], const float left[3], const float up[3],
                 SceneVertex out[4]) {
  if (size_t(quad.vertex) + 4 > scene.vertices.size()) return;
  const SceneVertex* in = &scene.vertices[quad.vertex];
  std::memcpy(out, in, 4 * sizeof(SceneVertex));
  if (sprites == 1) {
    // A square about the face's middle, as wide as the face's first corner is far from it.
    float mid[3], reach = 0;
    for (int k = 0; k < 3; ++k) {
      mid[k] = 0.25f * (in[0].pos[k] + in[1].pos[k] + in[2].pos[k] + in[3].pos[k]);
      reach += (in[0].pos[k] - mid[k]) * (in[0].pos[k] - mid[k]);
    }
    const float half = std::sqrt(reach) * 0.707f;
    constexpr float kLeft[4] = {1, -1, -1, 1}, kUp[4] = {1, 1, -1, -1};
    constexpr float kS[4] = {0, 1, 1, 0}, kT[4] = {0, 0, 1, 1};
    for (int c = 0; c < 4; ++c) {
      for (int k = 0; k < 3; ++k) {
        out[c].pos[k] = mid[k] + half * (kLeft[c] * left[k] + kUp[c] * up[k]);
        out[c].nrm[k] = -forward[k];
      }
      out[c].st[0] = out[c].lm[0] = kS[c];
      out[c].st[1] = out[c].lm[1] = kT[c];
      std::memcpy(out[c].rgba, in[0].rgba, 4);
    }
    return;
  }
  if (sprites != 2) return;
  // The face's two shortest edges are its ends; the line through their middles is its axis.
  constexpr int kEdge[6][2] = {{0, 1}, {0, 2}, {0, 3}, {1, 2}, {1, 3}, {2, 3}};
  int ends[2] = {0, 0};
  float shortest[2] = {999999.0f, 999999.0f};
  for (int e = 0; e < 6; ++e) {
    float sq = 0;
    for (int k = 0; k < 3; ++k) {
      const float d = in[kEdge[e][0]].pos[k] - in[kEdge[e][1]].pos[k];
      sq += d * d;
    }
    if (sq < shortest[0]) {
      ends[1] = ends[0];
      shortest[1] = shortest[0];
      ends[0] = e;
      shortest[0] = sq;
    } else if (sq < shortest[1]) {
      ends[1] = e;
      shortest[1] = sq;
    }
  }
  float mid[2][3];
  for (int j = 0; j < 2; ++j) {
    for (int k = 0; k < 3; ++k) {
      mid[j][k] = 0.5f * (in[kEdge[ends[j]][0]].pos[k] + in[kEdge[ends[j]][1]].pos[k]);
    }
  }
  const float axis[3] = {mid[1][0] - mid[0][0], mid[1][1] - mid[0][1], mid[1][2] - mid[0][2]};
  float across[3];
  square_to(axis, forward, across);
  if (const float reach = reach_of(across); reach > 0) {
    for (float& part : across) part /= reach;
  }
  for (int j = 0; j < 2; ++j) {
    const int a = kEdge[ends[j]][0], b = kEdge[ends[j]][1];
    // Which way the end runs in the face's own corner order says which way it opens.
    bool runs = false;
    for (int k = 0; k < 5; ++k) runs = runs || (quad.order[k] == a && quad.order[k + 1] == b);
    const float half = 0.5f * std::sqrt(shortest[j]) * (runs ? -1.0f : 1.0f);
    for (int k = 0; k < 3; ++k) {
      out[a].pos[k] = mid[j][k] + half * across[k];
      out[b].pos[k] = mid[j][k] - half * across[k];
    }
  }
}

bool patch_columns(const MaterialScene& scene, const ScenePatch& patch, const float eye[3],
                   const float ahead[3], std::vector<uint16_t>* out) {
  out->clear();
  if (patch.cols < 2 || size_t(patch.fine) + patch.cols > scene.patch_fine.size()) return true;
  float away = 0;
  for (int k = 0; k < 3; ++k) away += (patch.centre[k] - eye[k]) * ahead[k];
  const float clear = std::max(std::fabs(away) - patch.radius, 1.0f);
  const float budget = scene.look.patch_detail < 0 ? 0.0f : scene.look.patch_detail / clear;
  const float* level = &scene.patch_fine[patch.fine];
  for (uint16_t c = 0; c < patch.cols; ++c) {
    if (c == 0 || c + 1 == patch.cols || level[c] <= budget) out->push_back(c);
  }
  return out->size() == patch.cols;
}

RunDrawn run_drawn(const MaterialScene& scene, const SceneRun& run, const SceneSight* sight,
                   const float eye[3], const float ahead[3], std::vector<uint32_t>* out,
                   uint32_t* faces_out, bool patches_whole) {
  const size_t mark = out->size();
  // A material that moves its vertices draws outside its surfaces' boxes.
  const bool boxed = sight != nullptr && scene.materials[run.material].material.deforms.empty();
  const auto in_sight = [&](const SceneFace& face) {
    if (sight == nullptr) return true;
    if (sight->no_patches && face.patch >= 0) return false;
    if (!sight->seen.empty() &&
        (face.surface >= sight->seen.size() || !sight->seen[face.surface])) {
      return false;
    }
    for (int p = 0; boxed && p < sight->plane_count; ++p) {
      const float* plane = sight->planes[p];
      // The box's corner farthest along the plane's normal.
      float reach = -plane[3];
      for (int k = 0; k < 3; ++k) reach += plane[k] * (plane[k] > 0 ? face.hi[k] : face.lo[k]);
      if (reach < 0) return false;
    }
    return true;
  };
  std::vector<uint16_t> kept;
  uint32_t copied = run.first;  // the run's triangles before this are settled
  uint32_t left_out = 0;
  bool as_stored = true;
  const auto settle = [&](uint32_t upto) {
    out->insert(out->end(), scene.indices.begin() + copied, scene.indices.begin() + upto);
  };
  for (uint32_t f = 0; f < run.face_count; ++f) {
    const SceneFace& face = scene.faces[run.first_face + f];
    const bool seen = in_sight(face);
    const ScenePatch* patch =
        seen && !patches_whole && face.patch >= 0 ? &scene.patches[size_t(face.patch)] : nullptr;
    if (seen && (patch == nullptr || patch_columns(scene, *patch, eye, ahead, &kept))) continue;
    settle(face.first);
    if (patch != nullptr) patch_mesh_indices(kept, patch->cols, patch->rows, patch->vertex, out);
    left_out += seen ? 0 : 1;
    copied = face.first + face.count;
    as_stored = false;
  }
  if (faces_out != nullptr) *faces_out += left_out;
  if (as_stored) return RunDrawn::whole;
  settle(run.first + run.count);
  if (out->size() == mark) return RunDrawn::none;
  return RunDrawn::listed;
}

}  // namespace ge::brush::app
