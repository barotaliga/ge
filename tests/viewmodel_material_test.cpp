// The held skin's material on the CPU (engine/viewmodel/material.hpp, held.cpp's conversion): a
// kept glTF material becomes the skin's with its factors in; a material without either picture
// leaves the skin plain; the fine normal leans the way its picture says whichever way the
// coordinates or the triangle's edges run; metal has no diffuse and shows its colour in what it
// reflects; the occlusion dims the even light and never the light of a lamp; a skin's own light
// goes past white; `DrawLit::material` off draws the colour alone.
//
// ge:summary Tests for the held skin's material: conversion, fine normals, metal, occlusion, glow
// ge:keywords test viewmodel material held_from_model bump_normal shade_material read_material
// ge:keywords normal-map mirrored-uv metalness occlusion emissive
// ge:skill render testing
#include <cmath>
#include <vector>

#include "assets/model.hpp"
#include "check.hpp"
#include "viewmodel/held.hpp"
#include "viewmodel/material.hpp"
#include "viewmodel/raster.hpp"

namespace {

namespace a = ge::assets;
namespace vm = ge::viewmodel;

bool near(double x, double y, double eps = 1e-4) { return std::fabs(x - y) <= eps; }

a::Image picture(uint8_t r, uint8_t g, uint8_t b) {
  const uint8_t texel[4] = {r, g, b, 255};
  a::Image i{2, 2, std::vector<uint8_t>(16)};
  for (size_t k = 0; k < i.rgba.size(); ++k) i.rgba[k] = texel[k % 4];
  return i;
}

// A square facing the eye 1 m off, its picture the right way up.
a::Model plate() {
  a::Model m;
  m.joints.push_back({"root", -1, {}, {}});
  a::Mesh q;
  q.name = "plate";
  q.positions = {-1, -1, 1, -1, 1, 1, 1, 1, 1, 1, -1, 1};
  q.normals = {0, 0, -1, 0, 0, -1, 0, 0, -1, 0, 0, -1};
  q.joints.assign(size_t{4} * a::kJointsPerVertex, 0);
  q.weights.assign(size_t{4} * a::kJointsPerVertex, 0);
  for (size_t v = 0; v < 4; ++v) q.weights[v * a::kJointsPerVertex] = 1;
  q.parts.assign(4, 0);
  q.uv = {0, 1, 0, 0, 1, 0, 1, 1};
  q.indices = {0, 1, 2, 0, 2, 3};
  m.meshes.push_back(q);
  a::Material mat;
  mat.name = "steel";
  mat.texture = 0;
  mat.normal = 1;
  mat.surface = 2;
  mat.glow = 3;
  mat.occlusion = true;
  mat.rough = 0.5f;
  mat.glow_rgb[0] = 4;
  m.materials.push_back(mat);
  m.images = {picture(200, 200, 200), picture(192, 128, 255), picture(100, 200, 255),
              picture(0, 0, 0)};
  return m;
}

vm::MaterialPoint point(float metal, float occ) {
  vm::MaterialPoint p;
  p.albedo[0] = 0.8f;
  p.albedo[1] = 0.4f;
  p.albedo[2] = 0.1f;
  p.metal = metal;
  p.occ = occ;
  return p;
}

}  // namespace

TEST(a_kept_material_becomes_the_skins) {
  a::Model m = plate();
  const vm::Skin s = vm::held_from_model(m).skin;
  CHECK(s.has_material());
  CHECK(s.surface.rgba[0] == 100 && s.surface.rgba[1] == 100 && s.surface.rgba[2] == 255);
  CHECK(s.normal.rgba[0] == 192 && s.emissive_rgb[0] == 4 && !s.emissive.rgba.empty());
  m.materials[0].occlusion = false;
  m.materials[0].normal_scale = 0.5f;
  const vm::Skin open = vm::held_from_model(m).skin;
  CHECK(open.surface.rgba[0] == 255 && open.normal.rgba[0] == 160 && open.normal.rgba[1] == 128);
  m.materials[0].normal = m.materials[0].surface = -1;
  const vm::Skin plain = vm::held_from_model(m).skin;
  CHECK(!plain.has_material() && plain.emissive.rgba.empty() && !plain.image.rgba.empty());
}

TEST(the_fine_normal_leans_the_way_the_picture_says) {
  const float bump[3] = {0.6f, 0, 0.8f}, up[3] = {0, 0.6f, 0.8f}, n[3] = {0, 0, -1};
  const float e1[3] = {1, 0, 0}, e2[3] = {0, 1, 0};
  const float right[2] = {1, 0}, down[2] = {0, 1}, left[2] = {-1, 0}, rise[2] = {0, -1};
  float out[3];
  // u to the right, v down: the bump leans right, and the picture's up is up.
  vm::bump_normal(bump, n, e1, e2, right, rise, out);
  CHECK(near(out[0], 0.6) && near(out[1], 0) && near(out[2], -0.8));
  vm::bump_normal(up, n, e1, e2, right, rise, out);
  CHECK(near(out[0], 0) && near(out[1], 0.6) && near(out[2], -0.8));
  // The edges the other way round, or a picture laid flipped: the same rule.
  vm::bump_normal(bump, n, e2, e1, rise, right, out);
  CHECK(near(out[0], 0.6) && near(out[2], -0.8));
  vm::bump_normal(bump, n, e1, e2, left, rise, out);
  CHECK(near(out[0], -0.6) && near(out[2], -0.8));
  vm::bump_normal(up, n, e1, e2, right, down, out);
  CHECK(near(out[1], -0.6));
  // No coordinates: the smooth normal.
  const float none[2] = {0, 0};
  vm::bump_normal(bump, n, e1, e2, none, none, out);
  CHECK(out[2] == -1);
}

TEST(metal_shows_its_colour_in_what_it_reflects_and_occlusion_spares_the_lamps) {
  vm::Lighting even;
  even.ambient[0] = even.ambient[1] = even.ambient[2] = 1;
  even.floor = 0;
  const float p[3] = {0, 0, 1}, n[3] = {0, 0, -1};
  float wood[3], metal[3], shut[3], open[3];
  vm::shade_material(even, point(0, 1), p, n, n, wood);
  vm::shade_material(even, point(1, 1), p, n, n, metal);
  CHECK(wood[0] > 0.6f && wood[0] < 0.9f);
  CHECK(metal[0] > 3 * metal[2] && metal[0] < 1);  // tinted, no brighter than the room
  vm::shade_material(even, point(0, 0), p, n, n, shut);
  CHECK(shut[0] < 0.01f);
  // A lamp straight ahead of the face, nothing else: the occlusion does not touch it.
  vm::Lighting lamp;
  lamp.floor = 0;
  lamp.direct[0] = lamp.direct[1] = lamp.direct[2] = 1;
  lamp.toward[1] = 0;
  lamp.toward[2] = -1;
  vm::shade_material(lamp, point(0, 1), p, n, n, open);
  vm::shade_material(lamp, point(0, 0), p, n, n, shut);
  CHECK(open[0] > 0.7f && near(open[0], shut[0]));
}

TEST(a_material_is_drawn_as_one_only_when_asked) {
  const vm::HeldModel m = vm::held_from_model(plate());
  const float black[3] = {0, 0, 0};
  float shown[2] = {0, 0};
  for (const bool material : {false, true}) {
    vm::ViewTarget t = vm::make_target(8, 8, 1, black);
    vm::DrawLit d;
    d.positions = m.frames[0].positions;
    d.normals = m.frames[0].normals;
    d.indices = m.indices;
    d.uv = m.uv;
    d.skin = &m.skin;
    d.material = material;
    vm::Lighting l;
    l.ambient[0] = l.ambient[1] = l.ambient[2] = 1;
    vm::draw_lit(t, d, l);
    shown[material ? 1 : 0] = t.rgb[(size_t{4} * 8 + 4) * 3];
  }
  CHECK(near(shown[0], a::srgb_to_linear(200) * 0.8, 1e-3));  // the colour under the even light
  CHECK(shown[1] < shown[0] * 0.8f && shown[1] > 0.02f);      // occluded metal, reflecting
}
