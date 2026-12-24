// The bodies of gpu_rtcw_fallen.hpp as meshes: gathered again when one tears, moved when it moves,
// lit every frame.
//
// ge:summary Return to Castle Wolfenstein's fallen bodies as meshes: skin by material, stumps, fire
// ge:keywords rtcw ragdoll fallen stump flesh placed-mesh flames rtcw_fallen
// ge:skill render shooter
// ge:test tests/rtcw_looks_test.cpp
#include <algorithm>
#include <span>

#include "assets/image.hpp"
#include "prof/zones.hpp"
#include "ragdoll/carve.hpp"
#include "shooters_edge/rtcw/client/gpu_rtcw_fallen.hpp"
#include "shooters_edge/rtcw/client/rtcw_night.hpp"

namespace shooters_edge::client {

namespace ba = ge::brush::app;
namespace g3 = ge::gen3;
namespace rg = ge::ragdoll;
using ge::core::Vec3;

namespace {

constexpr std::string_view kFlesh = "fallen/flesh";  // no file: rg::flesh_texture
constexpr float kBall = 48;                          // units: the ball a body's fog is picked by
constexpr float kSlack = 8;    // units: an eye on a leaf's edge sees from both sides
constexpr float kLitOver = 8;  // units over its middle a body's light is read

// The cuts and the stumps of one body torn at every joint, over its figure's own meshes.
constexpr ba::MeshRoom kTorn{1, 16000, 72000};

void to_map(const Vec3& at, float (&out)[3]) {
  constexpr double kUnitM = ge::brush::kUnitM;
  out[0] = float(at.x / kUnitM), out[1] = float(at.z / kUnitM), out[2] = float(at.y / kUnitM);
}

}  // namespace

void RtcwFallen::read(const ThingsRead& r, const RtcwMaterialRows* materials) {
  materials_ = materials;
  const ba::PictureSource pictures = [&r](std::string_view name, ge::assets::Image* out) {
    if (!name.starts_with(kFlesh)) return (*r.pictures)(name, out);
    out->width = out->height = rg::kFleshSize;
    out->rgba = rg::flesh_texture();
    return true;
  };
  flesh_ = ba::add_entity_material(*r.scene, *r.book, pictures, kFlesh);
}

ba::MeshRoom RtcwFallen::room(const ba::MeshRoom& figure) {
  constexpr auto kPlaces = uint32_t(kFallenPlaces);
  return {kPlaces * (figure.meshes + kTorn.meshes), kPlaces * (figure.vertices + kTorn.vertices),
          kPlaces * (figure.indices + kTorn.indices), 0, true};
}

// `b`'s triangles as it is torn now, a mesh for each of its figure's surfaces, and its stumps'.
void RtcwFallen::build(const Fallen& b, Kept& k) const {
  const FallenShape& s = k.shape;
  const Look& look = looks_[b.look / 2];
  const bool bare = (b.look & 1) != 0;
  const rg::Carving& carving = b.makeup->carving;
  const std::span<const uint32_t> skin = skin_triangles(b, s);
  k.meshes.clear(), k.of.clear(), k.indices.clear();
  std::vector<std::vector<uint32_t>> triangles(look.surfaces.size());
  for (uint32_t t = 0; t < skin.size() / 3; ++t)
    triangles[look.surface_of[s.torn() ? s.index.source[t] : t]].push_back(t);
  std::vector<uint32_t> here(carving.verts + carving.cut.size());
  for (size_t n = 0; n < triangles.size(); ++n) {
    const auto row = materials_->find(look.surfaces[n].material);
    if ((bare && look.surfaces[n].hat) || triangles[n].empty() || row == materials_->end() ||
        row->second == g3::kNoMaterial)
      continue;
    Mesh& mesh = k.meshes.emplace_back(Mesh{.material = row->second,
                                            .first_vertex = uint32_t(k.of.size()),
                                            .first_index = uint32_t(k.indices.size())});
    std::ranges::fill(here, ~0u);
    for (const size_t t : triangles[n])
      for (size_t c = 0; c < 3; ++c) {
        uint32_t& at = here[skin[t * 3 + c]];
        if (at == ~0u) at = mesh.vertices++, k.of.push_back(skin[t * 3 + c]);
        k.indices.push_back(at);
      }
    mesh.indices = uint32_t(k.indices.size()) - mesh.first_index;
  }
  k.vertices.assign(k.of.size(), {});
  for (size_t v = 0; v < k.of.size(); ++v) {
    float* st = k.vertices[v].st;
    if (k.of[v] < carving.verts) {
      std::copy_n(&look.st[size_t(k.of[v]) * 2], 2, st);
      continue;
    }
    const rg::CutVertex& cut = carving.cut[k.of[v] - carving.verts];
    for (size_t c = 0; c < 3; ++c)
      for (size_t i = 0; i < 2; ++i) st[i] += cut.weight[c] * look.st[size_t(cut.of[c]) * 2 + i];
  }
  if (!s.torn() || s.stump_index.empty() || flesh_ == g3::kNoMaterial) return;
  k.meshes.push_back({flesh_, uint32_t(k.of.size()), uint32_t(s.stumps.size()),
                      uint32_t(k.indices.size()), uint32_t(s.stump_index.size())});
  k.indices.insert(k.indices.end(), s.stump_index.begin(), s.stump_index.end());
  std::vector<float> st;
  stump_corners(b, s, st);
  for (size_t v = 0; v < s.stumps.size(); ++v)
    std::copy_n(&st[v * 2], 2, k.vertices.emplace_back().st);
}

void RtcwFallen::place(const Fallen& b, Kept& k) {
  carry_fallen(b, k.shape, pose_);
  for (size_t v = 0; v < k.vertices.size(); ++v) {
    const size_t inner = v - std::min(v, k.of.size());
    const bool skin = v < k.of.size();
    to_map(out_of_body(b, skin ? pose_.at[k.of[v]] : pose_.inner[inner]), k.vertices[v].pos);
    const Vec3 n = way_out(skin ? pose_.normal[k.of[v]] : pose_.inner_normal[inner]);
    float* nrm = k.vertices[v].nrm;
    nrm[0] = float(n.x), nrm[1] = float(n.z), nrm[2] = float(n.y);
  }
}

void RtcwFallen::draw(const ThingsFrame& f, g3::MeshList& list, const g3::FrameEyes& eyes,
                      const ba::MeshRoom& most, int32_t own, bool night,
                      std::span<const RtcwFallenSkin> skins) {
  if (!on_) return;
  GE_ZONE("world.fallen.draw");
  kept_.resize(bodies_.bodies.size());
  ge::brush::clusters_seen_from(*f.map, eyes.eye.at, kSlack, sight_);
  if (eyes.through != nullptr) {
    ge::brush::clusters_seen_from(*f.map, eyes.through->at, kSlack, through_);
    for (size_t n = 0; n < sight_.size(); ++n) sight_[n] |= through_[n];
  }
  ba::MeshRoom used{};
  const auto fits = [&](const Kept& k) {
    ba::MeshRoom with = used;
    with.meshes += uint32_t(k.meshes.size());
    with.vertices += uint32_t(k.vertices.size());
    with.indices += uint32_t(k.indices.size());
    const bool can = with.meshes <= most.meshes && with.vertices <= most.vertices &&
                     with.indices <= most.indices;
    if (can) used = with;
    return can;
  };
  for (size_t n = 0; n < kept_.size(); ++n) {
    const Fallen& b = bodies_.bodies[n];
    if (!b.used || !fallen_in_sight(b, *f.map, sight_)) continue;
    const bool his = b.entity > 0 && b.entity - 1 == own;
    if (his && eyes.through == nullptr) continue;
    Kept& k = kept_[n];
    const bool torn = cut_fallen(b, k.shape);
    if (torn) build(b, k);
    if (torn || k.moved != b.moved) place(b, k);
    k.moved = b.moved;
    if (!fits(k)) continue;

    float lit[3];
    to_map(fallen_middle(b), lit);
    lit[2] += kLitOver;
    constexpr float kAxes[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    ba::EntityLight light =
        ba::entity_light(f.map->light_grid, *f.look, lit, kAxes, list.lights, 0);
    if (night) rtcw_night_light(light);
    for (ba::SceneVertex& v : k.vertices) ba::lit_colour(light, v.nrm, v.rgba);

    ba::PlacedMesh mesh;
    mesh.shown = his ? uint8_t{2} : uint8_t{0};
    std::copy_n(light.toward, 3, mesh.light_from);
    if (!list.fogs.empty()) mesh.fog = ba::fog_around(list.fogs, lit, kBall);
    const auto add = [&] {
      for (const Mesh& m : k.meshes) {
        ba::PlacedMesh part = mesh;
        if (part.material == g3::kNoMaterial) part.material = m.material;
        list.add(part, std::span(k.vertices).subspan(m.first_vertex, m.vertices),
                 std::span(k.indices).subspan(m.first_index, m.indices));
      }
    };
    mesh.material = g3::kNoMaterial;
    drawn_.push_back({uint32_t(list.size()), uint32_t(k.meshes.size()), b.entity - 1});
    add();
    for (const RtcwFallenSkin& skin : skins) {
      if (skin.entity != b.entity - 1 || !fits(k)) continue;
      mesh.material = skin.material;
      std::ranges::copy(skin.colour, std::begin(mesh.colour));
      std::ranges::copy(skin.rise, std::begin(mesh.rise));
      for (ba::SceneVertex& v : k.vertices) std::ranges::copy(skin.colour, std::begin(v.rgba));
      add();
    }
  }
}

}  // namespace shooters_edge::client
