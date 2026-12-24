// Quake III Arena's dead as meshes of its drawer's list (q3_fallen.hpp): built when a body moved or
// tore, else only lit.
//
// ge:summary Quake III Arena's fallen bodies drawn: whole and cut surfaces, stumps, kept at rest
// ge:keywords ragdoll fallen q3 q3-fallen stump flesh placed-mesh entity-light kept
// ge:skill render shooter
// ge:test tests/shooters_edge_q3_things_test.cpp
#include <algorithm>
#include <bit>
#include <utility>

#include "assets/image.hpp"
#include "detail/vec.hpp"
#include "prof/zones.hpp"
#include "ragdoll/carve.hpp"
#include "shooters_edge/q3/client/q3_fallen.hpp"

namespace shooters_edge::client {

namespace ba = ge::brush::app;
namespace ca = ge::classic::app;
namespace rg = ge::ragdoll;
using ge::core::Vec3;
using ge::shooter::Vec3f;

namespace {

constexpr std::string_view kFlesh = "fallen/flesh";  // no file: rg::flesh_texture
constexpr float kBodyRadius = 40;                    // units: what of it a fog volume may hold
constexpr float kEyeSlack = 8;  // units: an eye on a leaf's edge sees from both sides

// What a body's cuts and stumps come to over its figure's own mesh, at most. Torn at every joint
// the game's own figures come to 7,094 vertices and 32,670 indices (visor's), and a mod's may to
// more.
constexpr Q3ThingSize kTornRoom{1, 12000, 56000};

bool same_light(const ba::EntityLight& a, const ba::EntityLight& b) {
  for (int k = 0; k < 3; ++k)
    if (std::bit_cast<uint32_t>(a.ambient[k]) != std::bit_cast<uint32_t>(b.ambient[k]) ||
        std::bit_cast<uint32_t>(a.directed[k]) != std::bit_cast<uint32_t>(b.directed[k]) ||
        std::bit_cast<uint32_t>(a.toward[k]) != std::bit_cast<uint32_t>(b.toward[k]) ||
        a.ambient_bytes[k] != b.ambient_bytes[k])
      return false;
  return true;
}

}  // namespace

void Q3Fallen::read(const ThingsRead& r) {
  const ba::PictureSource pictures = [&](std::string_view name, ge::assets::Image* out) {
    if (!name.starts_with(kFlesh)) return (*r.pictures)(name, out);
    out->width = out->height = rg::kFleshSize;
    out->rgba = rg::flesh_texture();
    return true;
  };
  flesh_ = int32_t(ba::add_entity_material(*r.scene, *r.book, pictures, kFlesh));
}

Q3ThingSize Q3Fallen::room(const Q3ThingSize& figure) {
  Q3ThingSize one = figure.times(2);  // its surfaces, and the cut triangles of each
  one += kTornRoom;
  return one.times(uint32_t(kFallenPlaces));
}

// The triangles of `b` as it is torn now, gathered into one mesh a material, and what each vertex
// is a copy of.
void Q3Fallen::build(const Fallen& b, const Look& look, Kept& k) const {
  const FallenShape& s = k.shape;
  const std::vector<uint32_t>& tris = b.makeup->tris;
  k.parts.clear();
  k.of.clear();
  k.indices.clear();
  for (const Surface& from : look.surfaces) {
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
      Kept::Part p{look.surfaces[f].material, uint32_t(k.of.size()), 0, uint32_t(k.indices.size()),
                   0};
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
void Q3Fallen::place(const Fallen& b, Kept& k) {
  carry_fallen(b, k.shape, pose_);
  const auto set = [&](ba::SceneVertex& out, const Vec3& at, const Vec3& normal) {
    const Vec3f p = q3_to_map(out_of_body(b, at));
    const Vec3 n = way_out(normal);
    out.pos[0] = p.x, out.pos[1] = p.y, out.pos[2] = p.z;
    out.nrm[0] = float(n.x), out.nrm[1] = float(n.z), out.nrm[2] = float(n.y);
  };
  for (size_t v = 0; v < k.of.size(); ++v)
    set(k.vertices[v], pose_.at[k.of[v]], pose_.normal[k.of[v]]);
  for (size_t v = k.of.size(); v < k.vertices.size(); ++v)
    set(k.vertices[v], pose_.inner[v - k.of.size()], pose_.inner_normal[v - k.of.size()]);
}

void Q3Fallen::draw(const ThingsFrame& f, ca::Q3MeshList& list, const ba::MeshRoom& most,
                    const ca::Q3FrameEyes& eyes, int32_t own, bool own_shown) {
  drawn_.clear();
  if (!on_) return;
  GE_ZONE("world.fallen.draw");
  constexpr float kAxis[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
  kept_.resize(bodies_.bodies.size());
  ge::brush::clusters_seen_from(*f.map, eyes.eye.at, kEyeSlack, sight_);
  if (eyes.through != nullptr) {
    ge::brush::clusters_seen_from(*f.map, eyes.through->at, kEyeSlack, sight_through_);
    for (size_t i = 0; i < sight_.size(); ++i) sight_[i] |= sight_through_[i];
  }
  for (size_t i = 0; i < bodies_.bodies.size(); ++i) {
    const Fallen& b = bodies_.bodies[i];
    if (!b.used || b.look >= looks_.size()) continue;
    const bool his = b.entity > 0 && b.entity - 1 == own && !own_shown;
    if (his && eyes.through == nullptr) continue;
    // One in a room no view sees into is left as it was, however it moved, till it is seen.
    if (!fallen_in_sight(b, *f.map, sight_)) continue;
    Kept& k = kept_[i];
    const bool cut = cut_fallen(b, k.shape);
    if (cut) build(b, looks_[b.look], k);
    const bool moved = cut || k.moved != b.moved;
    if (moved) place(b, k);
    k.moved = b.moved;
    const Vec3f mid = q3_to_map(fallen_middle(b));
    const float at[3] = {mid.x, mid.y, mid.z};
    const ba::EntityLight light =
        ba::entity_light(f.map->light_grid, *f.look, at, kAxis, list.lights);
    if (moved || !same_light(k.light, light))
      for (ba::SceneVertex& v : k.vertices) ba::lit_colour(light, v.nrm, v.rgba);
    k.light = light;

    const ba::MeshRoom have = list.room();
    if (have.meshes + k.parts.size() > most.meshes ||
        have.vertices + k.vertices.size() > most.vertices ||
        have.indices + k.indices.size() > most.indices)
      continue;
    Drawn d{uint32_t(list.size()), uint32_t(k.parts.size()), b.entity - 1, b.serial};
    ba::PlacedMesh mesh;
    mesh.shown = his ? 2 : 0;
    if (list.casts) {
      mesh.cast = uint32_t(list.size()) + 1;
      std::copy_n(light.toward, 3, mesh.light_from);
    }
    if (!list.fogs.empty()) mesh.fog = ba::fog_around(list.fogs, at, kBodyRadius);
    for (const Kept::Part& p : k.parts) {
      mesh.material = p.material;
      const ca::Q3MeshList::Open open = list.add(mesh, p.vertices, p.indices);
      std::copy_n(k.vertices.begin() + std::ptrdiff_t(p.first_vertex), p.vertices,
                  open.vertices.begin());
      std::copy_n(k.indices.begin() + std::ptrdiff_t(p.first_index), p.indices,
                  open.indices.begin());
    }
    drawn_.push_back(d);
  }
}

}  // namespace shooters_edge::client
