// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in this engine's structure, names and number rules.
//
// The classic picture's moving lights on a 46 map (material_light.hpp).
//
// ge:summary The moving lights' walk of a 46 map's tree, a brush model's marks, the blob picture
// ge:keywords material moving-light dynamic-light walk_world_lights mark_model_lights
// ge:keywords takes_moving_lights light_picture light-memory q3
// ge:skill brush render
// ge:test tests/brush_material_light_test.cpp
#include "brush/app/material_light.hpp"

#include <algorithm>
#include <cmath>

namespace ge::brush::app {

namespace {

constexpr uint32_t kNoDynamicLight = 0x20000, kSkySurface = 0x4;
// A flat face is turned away only past this many units behind its plane.
constexpr float kFaceSlack = 8;

float dot3(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

CoordsFrom coords_of(const Layer& layer) {
  if (layer.coords != CoordsFrom::unset) return layer.coords;
  return layer.lightmap ? CoordsFrom::lightmap : CoordsFrom::texture;
}

// The lights of `bits` that still reach `s`: a flat face by its plane, a patch by its box.
uint32_t reaching(const LightSurface& s, uint32_t bits, std::span<const MovingLight> lights) {
  if (s.kind != SurfaceKind::planar && s.kind != SurfaceKind::patch) return bits;
  uint32_t left = bits;
  for (size_t i = 0; i < lights.size(); ++i) {
    const uint32_t bit = 1u << i;
    if ((bits & bit) == 0) continue;
    const MovingLight& light = lights[i];
    bool reaches = true;
    if (s.kind == SurfaceKind::planar) {
      const float off = dot3(light.origin, s.plane) - s.plane[3];
      reaches = !(off < -light.radius || off > light.radius);
    } else {
      for (int k = 0; k < 3 && reaches; ++k) {
        reaches =
            !(light.origin[k] - light.radius > s.hi[k] || light.origin[k] + light.radius < s.lo[k]);
      }
    }
    if (!reaches) left &= ~bit;
  }
  return left;
}

// Whether a box (its corners `placed` in the map) lies wholly outside one of the view's edges.
bool off_picture(const float corners[8][3], const float edges[4][4]) {
  for (int e = 0; e < 4; ++e) {
    bool inside = false;
    for (int c = 0; c < 8 && !inside; ++c) inside = dot3(corners[c], edges[e]) - edges[e][3] > 0;
    if (!inside) return true;
  }
  return false;
}

void box_corners(const float lo[3], const float hi[3], const ScenePlace* place, float out[8][3]) {
  for (int c = 0; c < 8; ++c) {
    const float local[3] = {(c & 1) != 0 ? hi[0] : lo[0], (c & 2) != 0 ? hi[1] : lo[1],
                            (c & 4) != 0 ? hi[2] : lo[2]};
    for (int k = 0; k < 3; ++k) {
      out[c][k] = place == nullptr
                      ? local[k]
                      : place->origin[k] + local[0] * place->axis[0][k] +
                            local[1] * place->axis[1][k] + local[2] * place->axis[2][k];
    }
  }
}

// Whether a surface in the view is left out of its draws: a flat face seen from behind (by
// more than the slack), anything else when its box is off the picture. `eye` is in the
// surface's model's space, `place` where that model stands.
bool turned_away(const LightSurface& s, const float eye[3], const ScenePlace* place,
                 const float edges[4][4]) {
  if (s.kind == SurfaceKind::planar) {
    if (s.cull == Cull::none) return false;
    const float side = dot3(eye, s.plane);
    return s.cull == Cull::front ? side < s.plane[3] - kFaceSlack : side > s.plane[3] + kFaceSlack;
  }
  float corners[8][3];
  box_corners(s.lo, s.hi, place, corners);
  return off_picture(corners, edges);
}

}  // namespace

LightBlend light_blend(const MovingLight& light) {
  if (light.darkens) return {Factor::zero, Factor::one_minus_src_colour};
  if (light.additive) return {Factor::one, Factor::one};
  return {};
}

ScenePicture light_picture() {
  constexpr int kSide = 16;
  ScenePicture p;
  p.width = p.height = kSide;
  p.clamp = true;
  std::vector<uint8_t> texels(size_t(kSide) * kSide * 4, 255);
  const float middle = (kSide - 1) * 0.5f;
  for (int y = 0; y < kSide; ++y) {
    for (int x = 0; x < kSide; ++x) {
      const float far_sq =
          (middle - float(x)) * (middle - float(x)) + (middle - float(y)) * (middle - float(y));
      auto level = int(4000 / far_sq);
      if (level > 255) level = 255;
      if (level < 75) level = 0;
      uint8_t* texel = &texels[(size_t(y) * kSide + size_t(x)) * 4];
      texel[0] = texel[1] = texel[2] = uint8_t(level);
    }
  }
  p.levels.push_back(std::move(texels));
  return p;
}

bool takes_moving_lights(const Material& m) {
  if (m.sky || m.sort > sort_class::kOpaque || m.drawn() == 0) return false;
  // A material drawn by one stage alone, with nothing that moves or offsets it, is drawn by a
  // shorter road that asks nothing of its script's surface words: one lit by the grid, or a
  // picture under its lightmap.
  if (m.drawn() == 1 && !m.polygon_offset && m.deforms.empty()) {
    const Stage& s = m.stages[0];
    const bool as_written = s.alpha == AlphaFrom::identity;
    const bool textured = coords_of(s.layers[0]) == CoordsFrom::texture;
    if (as_written && textured && m.combine == Combine::none &&
        s.colour == ColourFrom::diffuse_light) {
      return true;
    }
    if (as_written && textured && m.combine != Combine::none && s.colour == ColourFrom::identity &&
        coords_of(s.layers[1]) == CoordsFrom::lightmap) {
      return true;
    }
  }
  return (m.surface_flags & (kNoDynamicLight | kSkySurface)) == 0;
}

std::vector<LightSurface> light_surfaces(const Map& map, const MaterialScene& scene) {
  std::vector<LightSurface> out(map.surfaces.size());
  for (const SceneRun& run : scene.runs) {
    const Cull cull = scene.materials[run.material].material.cull;
    for (uint32_t f = run.first_face; f < run.first_face + run.face_count; ++f) {
      const SceneFace& face = scene.faces[f];
      if (face.surface >= out.size()) continue;
      LightSurface& s = out[face.surface];
      const Surface& from = map.surfaces[face.surface];
      s.cull = cull;
      s.kind = from.kind;
      std::copy_n(face.lo, 3, s.lo);
      std::copy_n(face.hi, 3, s.hi);
      const bool flat = dot3(from.normal, from.normal) > 0 && face.count > 0;
      if (s.kind == SurfaceKind::planar && flat) {
        std::copy_n(from.normal, 3, s.plane);
        s.plane[3] = dot3(scene.vertices[scene.indices[face.first]].pos, from.normal);
      } else if (s.kind == SurfaceKind::planar) {
        s.kind = SurfaceKind::mesh;  // no plane to ask: it keeps every light
      }
    }
  }
  return out;
}

void view_edges(const SceneEye& eye, float fov_x, float fov_y, float out[4][4]) {
  constexpr float kHalfDegree = 3.14159265358979323846f / 360.0f;
  const float half[2] = {fov_x * kHalfDegree, fov_y * kHalfDegree};
  const float* across[2] = {eye.left, eye.up};
  for (int e = 0; e < 4; ++e) {
    const float lean = std::sin(half[e / 2]);
    const float out_by = std::cos(half[e / 2]) * (e % 2 == 0 ? 1.0f : -1.0f);
    for (int k = 0; k < 3; ++k) out[e][k] = eye.ahead[k] * lean + across[e / 2][k] * out_by;
    out[e][3] = dot3(eye.at, out[e]);
  }
}

void into_place(const ScenePlace& place, const float at[3], float out[3]) {
  const float from[3] = {at[0] - place.origin[0], at[1] - place.origin[1], at[2] - place.origin[2]};
  for (int k = 0; k < 3; ++k) out[k] = dot3(from, place.axis[k]);
}

void walk_world_lights(const LightView& view, std::span<const LightSurface> surfaces,
                       std::span<const MovingLight> lights, LightMemory* memory,
                       std::vector<LightTurn>* turns) {
  const Map& map = *view.map;
  turns->assign(map.surfaces.size(), LightTurn::unseen);
  if (memory->held.size() != map.surfaces.size()) memory->held.assign(map.surfaces.size(), 0);
  if (map.models.empty() || surfaces.size() < map.surfaces.size()) return;
  lights = lights.first(std::min(lights.size(), kMostMovingLights));
  const uint32_t every_light =
      lights.size() >= 32 ? ~0u : (uint32_t(1) << uint32_t(lights.size())) - 1;

  const int32_t from = view.leaf < map.leaves.size() ? map.leaves[view.leaf].cluster : -1;
  const bool every_leaf = view.whole || from < 0 || map.pvs.empty();
  const auto area_open = [&](int32_t a) {
    return a >= 0 && size_t(a) / 8 < view.areas.size() &&
           ((view.areas[size_t(a) / 8] >> (a % 8)) & 1) != 0;
  };
  const auto in_view = [&](const Leaf& leaf) {
    if (!every_leaf && !cluster_sees(map, from, leaf.cluster)) return false;
    if (!view.whole && !view.areas.empty() && (leaf.solid || !area_open(leaf.area))) return false;
    // Its box wholly behind one of the picture's edges: the corner farthest along the edge's
    // normal is still behind it.
    for (int e = 0; e < 4; ++e) {
      float far = 0;
      for (int k = 0; k < 3; ++k) {
        far += view.edges[e][k] * (view.edges[e][k] >= 0 ? leaf.maxs[k] : leaf.mins[k]);
      }
      if (far < view.edges[e][3]) return false;
    }
    return true;
  };

  // Down the tree, the front side of each node first, the lights kept on each side they reach.
  struct Step {
    int32_t at;
    uint32_t lights;
  };
  std::vector<Step> todo{{map.models[0].head_node, every_light}};
  if (map.nodes.empty()) todo[0].at = -1;
  size_t steps = 0;
  const size_t most_steps = (map.nodes.size() + map.leaves.size()) * 2 + 2;
  while (!todo.empty() && steps++ < most_steps) {
    const Step step = todo.back();
    todo.pop_back();
    if (step.at >= 0) {
      if (size_t(step.at) >= map.nodes.size()) continue;
      const Node& node = map.nodes[size_t(step.at)];
      const Plane& plane = map.planes[node.plane];
      uint32_t side[2] = {0, 0};
      for (size_t i = 0; i < lights.size(); ++i) {
        if ((step.lights >> i & 1) == 0) continue;
        const float off = dot3(lights[i].origin, plane.n) - plane.d;
        if (off > -lights[i].radius) side[0] |= 1u << i;
        if (off < lights[i].radius) side[1] |= 1u << i;
      }
      todo.push_back({node.child[1], side[1]});
      todo.push_back({node.child[0], side[0]});
      continue;
    }
    const auto index = size_t(-(int64_t(step.at) + 1));
    if (index >= map.leaves.size()) continue;
    const Leaf& leaf = map.leaves[index];
    if (!in_view(leaf)) continue;
    for (uint32_t k = leaf.first_mark; k < leaf.first_mark + leaf.marks; ++k) {
      if (k >= map.marks.size()) break;
      const uint32_t s = map.marks[k];
      if (s >= turns->size() || (*turns)[s] != LightTurn::unseen) continue;
      if (turned_away(surfaces[s], view.eye, nullptr, view.edges)) {
        (*turns)[s] = LightTurn::culled;
        continue;
      }
      (*turns)[s] = LightTurn::plain;
      if (step.lights == 0) continue;  // what it held stays
      const uint32_t left = reaching(surfaces[s], step.lights, lights);
      memory->held[s] = left;
      if (left != 0) (*turns)[s] = LightTurn::lit;
    }
  }
}

void mark_model_lights(const LightView& view, uint32_t model, const ScenePlace& place,
                       std::span<const LightSurface> surfaces, std::span<const MovingLight> lights,
                       LightMemory* memory, std::vector<LightTurn>* turns) {
  const Map& map = *view.map;
  if (model == 0 || model >= map.models.size() || turns->size() != map.surfaces.size() ||
      memory->held.size() != map.surfaces.size() || surfaces.size() < map.surfaces.size()) {
    return;
  }
  const Model& m = map.models[model];
  float corners[8][3];
  box_corners(m.mins, m.maxs, &place, corners);
  if (off_picture(corners, view.edges)) return;
  lights = lights.first(std::min(lights.size(), kMostMovingLights));
  // Every light whose radius reaches the model's box, by its place in the model's space.
  uint32_t near = 0;
  for (size_t i = 0; i < lights.size(); ++i) {
    float at[3];
    into_place(place, lights[i].origin, at);
    bool reaches = true;
    for (int k = 0; k < 3 && reaches; ++k) {
      reaches = !(at[k] - m.maxs[k] > lights[i].radius || m.mins[k] - at[k] > lights[i].radius);
    }
    if (reaches) near |= 1u << i;
  }
  float eye[3];
  into_place(place, view.eye, eye);
  const size_t end =
      std::min<size_t>(size_t{m.first_surface} + m.surface_count, map.surfaces.size());
  for (size_t s = m.first_surface; s < end; ++s) {
    memory->held[s] = near;
    if (turned_away(surfaces[s], eye, &place, view.edges)) {
      (*turns)[s] = LightTurn::culled;
      continue;
    }
    (*turns)[s] = LightTurn::plain;
    if (near == 0) continue;
    // Asked about the frame's first light alone, by its place in the map.
    const uint32_t left = reaching(surfaces[s], 1, lights.first(1));
    memory->held[s] = left;
    if (left != 0) (*turns)[s] = LightTurn::lit;
  }
}

}  // namespace ge::brush::app
