// The dead as meshes of a material drawer's list (fallen_meshes.hpp).
//
// ge:summary Fallen bodies' meshes: whole and cut surfaces, stumps, kept at rest, lit again
// ge:keywords ragdoll fallen fallen-meshes stump flesh placed-mesh entity-light kept
// ge:skill render shooter
// ge:test tests/shooters_edge_fallen_meshes_test.cpp
#include "shooters_edge/client/figures/fallen_meshes.hpp"

#include <algorithm>
#include <bit>
#include <span>
#include <utility>

#include "assets/image.hpp"
#include "detail/vec.hpp"
#include "prof/zones.hpp"
#include "ragdoll/carve.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/client/figures/model_filters.hpp"

namespace shooters_edge::client {

namespace ba = ge::bsp::app;
namespace rg = ge::ragdoll;
using ge::core::Vec3;
using ge::shooter::Vec3f;

namespace {

constexpr std::string_view kFlesh = "fallen/flesh";  // no file: rg::flesh_texture
constexpr float kEyeSlack = 8;  // units: an eye on a leaf's edge sees from both sides

bool same_light(const ba::EntityLight& a, const ba::EntityLight& b) {
  for (int k = 0; k < 3; ++k)
    if (std::bit_cast<uint32_t>(a.ambient[k]) != std::bit_cast<uint32_t>(b.ambient[k]) ||
        std::bit_cast<uint32_t>(a.directed[k]) != std::bit_cast<uint32_t>(b.directed[k]) ||
        std::bit_cast<uint32_t>(a.toward[k]) != std::bit_cast<uint32_t>(b.toward[k]) ||
        a.ambient_bytes[k] != b.ambient_bytes[k])
      return false;
  return true;
}

// A place of the world (metres, y up) in the map's units and axes.
Vec3f in_map(const Vec3& w) {
  constexpr double kUnit = ge::bsp::kUnitM;
  return {float(w.x / kUnit), float(w.z / kUnit), float(w.y / kUnit)};
}

}  // namespace

void FallenMeshes::read(const ThingsRead& r) {
  const ba::PictureSource pictures = [&](std::string_view name, ge::assets::Image* out) {
    if (!name.starts_with(kFlesh)) return (*r.pictures)(name, out);
    out->width = out->height = rg::kFleshSize;
    out->rgba = rg::flesh_texture();
    return true;
  };
  flesh_ = int32_t(ba::add_entity_material(*r.scene, *r.book, pictures, kFlesh));
}

ba::MeshRoom FallenMeshes::room(const ba::MeshRoom& figure, const FallenMeshRules& rules,
                                uint32_t over) {
  // Its surfaces, the cut triangles of each, and what it is torn into.
  const auto all = [&](uint32_t one, uint32_t torn) {
    return (one * 2 + torn) * (1 + over) * uint32_t(kFallenPlaces);
  };
  return {all(figure.meshes, 1), all(figure.vertices, rules.torn_vertices),
          all(figure.indices, rules.torn_indices)};
}

// The triangles of `b` as it is torn now, gathered into one mesh a material, and what each vertex
// is a copy of.
void FallenMeshes::build(const Fallen& b, const FallenDress& dress, Kept& k) const {
  const FallenLookMeshes& look = *dress.look;
  const auto left_out = [&](size_t f) {
    return f < dress.left_out.size() && dress.left_out[f] != 0;
  };
  const FallenShape& s = k.shape;
  const std::vector<uint32_t>& tris = b.makeup->tris;
  k.parts.clear();
  k.of.clear();
  k.indices.clear();
  for (size_t f = 0; f < look.surfaces.size(); ++f) {
    if (left_out(f)) continue;
    const FallenLookMeshes::Surface& from = look.surfaces[f];
    k.parts.push_back({from.material, uint32_t(k.of.size()), from.vertices,
                       uint32_t(k.indices.size()), from.indices});
    for (uint32_t v = 0; v < from.vertices; ++v) k.of.push_back(from.first_vertex + v);
    for (uint32_t i = 0; i < from.indices; ++i) {
      const uint32_t at = from.first_index + i;
      // One a cut goes through is folded away: its pieces follow.
      const bool cut = s.torn() && s.through[at / 3] != 0;
      k.indices.push_back(tris[cut ? at / 3 * 3 : at] - from.first_vertex);
    }
  }
  if (s.torn()) {
    std::vector<uint32_t> here(b.makeup->carving.verts + b.makeup->carving.cut.size(), ~0u);
    for (size_t f = 0; f < look.surfaces.size(); ++f) {
      if (left_out(f)) continue;
      FallenLookMeshes::Surface p{look.surfaces[f].material, uint32_t(k.of.size()), 0,
                                  uint32_t(k.indices.size()), 0};
      for (size_t t = 0; t < s.index.source.size(); ++t) {
        const uint32_t source = s.index.source[t];
        if (s.through[source] == 0 || look.surface_of[source] != int32_t(f)) continue;
        for (size_t c = 0; c < 3; ++c) {
          const uint32_t v = s.index.skin[t * 3 + c];
          if (here[v] == ~0u || here[v] < p.first_vertex) {
            here[v] = uint32_t(k.of.size());
            k.of.push_back(v);
          }
          k.indices.push_back(here[v] - p.first_vertex);
        }
      }
      p.vertices = uint32_t(k.of.size()) - p.first_vertex;
      p.indices = uint32_t(k.indices.size()) - p.first_index;
      if (p.indices > 0) k.parts.push_back(p);
    }
  }
  const auto skin = uint32_t(k.of.size());
  if (s.torn() && !s.stump_index.empty() && flesh_ >= 0) {
    k.parts.push_back({uint32_t(flesh_), skin, uint32_t(s.stumps.size()),
                       uint32_t(k.indices.size()), uint32_t(s.stump_index.size())});
    k.indices.insert(k.indices.end(), s.stump_index.begin(), s.stump_index.end());
  }
  k.vertices.assign(skin + (s.torn() ? s.stumps.size() : 0), {});
  const rg::Carving& g = b.makeup->carving;
  for (uint32_t v = 0; v < skin; ++v) {
    float* st = k.vertices[v].st;
    if (k.of[v] < g.verts) {
      st[0] = look.st[size_t(k.of[v]) * 2];
      st[1] = look.st[size_t(k.of[v]) * 2 + 1];
      continue;
    }
    const rg::CutVertex& cut = g.cut[k.of[v] - g.verts];
    st[0] = st[1] = 0;
    for (size_t c = 0; c < 3; ++c)
      for (size_t a = 0; a < 2; ++a) st[a] += cut.weight[c] * look.st[size_t(cut.of[c]) * 2 + a];
  }
  std::vector<float> inner;
  stump_corners(b, s, inner);
  for (size_t v = skin; v < k.vertices.size(); ++v) {
    k.vertices[v].st[0] = inner[(v - skin) * 2];
    k.vertices[v].st[1] = inner[(v - skin) * 2 + 1];
  }
}

// Its vertices where they are now.
void FallenMeshes::place(const Fallen& b, Kept& k) {
  carry_fallen(b, k.shape, pose_);
  const auto set = [&](ba::SceneVertex& out, const Vec3& at, const Vec3& normal) {
    const Vec3f p = in_map(out_of_body(b, at));
    const Vec3 n = way_out(normal);
    out.pos[0] = p.x, out.pos[1] = p.y, out.pos[2] = p.z;
    out.nrm[0] = float(n.x), out.nrm[1] = float(n.z), out.nrm[2] = float(n.y);
  };
  for (size_t v = 0; v < k.of.size(); ++v)
    set(k.vertices[v], pose_.at[k.of[v]], pose_.normal[k.of[v]]);
  for (size_t v = k.of.size(); v < k.vertices.size(); ++v)
    set(k.vertices[v], pose_.inner[v - k.of.size()], pose_.inner_normal[v - k.of.size()]);
}

void FallenMeshes::draw(const Frame& at_frame,
                        const std::function<FallenDress(const Fallen&)>& dress) {
  const auto& [f, bodies, list, most, eyes, own, own_shown, ambient] = at_frame;
  drawn_.clear();
  GE_ZONE("world.fallen.draw");
  ModelFilters hides;
  if (f.picture != nullptr)
    hides.gibs = f.picture->gib_filter, hides.still_bodies = f.picture->dead_body_filter;
  constexpr float kAxis[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
  kept_.resize(bodies.bodies.size());
  ge::bsp::clusters_seen_from(*f.map, eyes.eye.at, kEyeSlack, sight_);
  if (eyes.through != nullptr) {
    ge::bsp::clusters_seen_from(*f.map, eyes.through->at, kEyeSlack, sight_through_);
    for (size_t i = 0; i < sight_.size(); ++i) sight_[i] |= sight_through_[i];
  }
  for (size_t i = 0; i < bodies.bodies.size(); ++i) {
    const Fallen& b = bodies.bodies[i];
    if (!b.used || fallen_hidden(hides, b.burst, bodies.t - b.born_t)) continue;
    const FallenDress worn = dress(b);
    if (worn.look == nullptr) continue;
    const bool his = b.entity > 0 && b.entity - 1 == own && !own_shown;
    if (his && eyes.through == nullptr) continue;
    // One in a room no view sees into is left as it was, however it moved, till it is seen.
    if (!fallen_in_sight(b, *f.map, sight_)) continue;
    Kept& k = kept_[i];
    const bool cut = cut_fallen(b, k.shape) || k.look != worn.look ||
                     !std::ranges::equal(k.left_out, worn.left_out);
    if (cut) build(b, worn, k);
    k.look = worn.look;
    k.left_out.assign(worn.left_out.begin(), worn.left_out.end());
    const bool moved = cut || k.moved != b.moved;
    if (moved) place(b, k);
    k.moved = b.moved;
    const Vec3f mid = in_map(fallen_middle(b));
    const float at[3] = {mid.x, mid.y, mid.z};
    const float lit_at[3] = {at[0], at[1], at[2] + rules_.light_up};
    ba::EntityLight light = ba::entity_light(f.map->light_grid, *f.look, lit_at, kAxis, list.lights,
                                             rules_.least_light);
    if (ambient >= 0) {
      std::fill_n(light.ambient, 3, ambient);
      std::fill_n(light.ambient_bytes, 3, uint8_t(std::min(ambient, 255.0f)));
    }
    if (moved || !same_light(k.light, light))
      for (ba::SceneVertex& v : k.vertices) ba::lit_colour(light, v.nrm, v.rgba);
    k.light = light;

    const auto fits = [&] {
      const ba::MeshRoom have = list.room();
      return have.meshes + k.parts.size() <= most.meshes &&
             have.vertices + k.vertices.size() <= most.vertices &&
             have.indices + k.indices.size() <= most.indices;
    };
    if (!fits()) continue;
    drawn_.push_back({uint32_t(list.size()), uint32_t(k.parts.size()), b.entity - 1, b.serial});
    ba::PlacedMesh mesh;
    mesh.shown = his ? 2 : 0;
    mesh.least_light = rules_.least_light;
    mesh.keeps_light = ambient >= 0;  // a night sight's
    mesh.light = light;
    mesh.lit = true;
    std::copy_n(light.toward, 3, mesh.light_from);
    if (list.casts) mesh.cast = uint32_t(list.size()) + 1;
    if (!list.fogs.empty()) mesh.fog = ba::fog_around(list.fogs, at, rules_.fog_radius);
    for (const FallenLookMeshes::Surface& p : k.parts) {
      mesh.material = p.material;
      list.add(mesh, std::span(k.vertices).subspan(p.first_vertex, p.vertices),
               std::span(k.indices).subspan(p.first_index, p.indices));
    }
    mesh.cast = 0;  // what plays over him throws no shadow of its own
    for (const FallenOver& over : worn.over) {
      if (!fits()) break;
      over_ = k.vertices;
      for (ba::SceneVertex& v : over_) std::copy_n(over.colour, 4, v.rgba);
      mesh.material = over.material;
      std::copy_n(over.rise, 3, mesh.rise);
      for (const FallenLookMeshes::Surface& p : k.parts)
        list.add(mesh, std::span(over_).subspan(p.first_vertex, p.vertices),
                 std::span(k.indices).subspan(p.first_index, p.indices));
    }
  }
}

}  // namespace shooters_edge::client
