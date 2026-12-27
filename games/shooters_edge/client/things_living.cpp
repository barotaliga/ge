// The frame's things grouped into the living light's figures (things_living.hpp).
//
// ge:summary Defines lit_things and thing_key: a game's own meshes grouped by what they are part of
// ge:keywords r_living living-light things lit_things thing_key grouping box
// ge:skill render shooter
// ge:test tests/shooters_edge_things_living_test.cpp
#include "shooters_edge/client/things_living.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "brush/app/grid_light.hpp"
#include "brush/app/material_draw.hpp"
#include "brush/app/material_living.hpp"
#include "brush/map.hpp"
#include "prof/zones.hpp"

namespace shooters_edge::client {

namespace ba = ge::brush::app;

namespace {

// Loose meshes whose places are this near each other are parts of one thing (map units).
constexpr float kOneThing = 24;

bool about_one_place(const ba::PlacedMesh& a, const ba::PlacedMesh& b) {
  float far2 = 0;
  for (int k = 0; k < 3; ++k) {
    const float d = a.place.origin[k] - b.place.origin[k];
    far2 += d * d;
  }
  return a.shown == b.shown && far2 <= kOneThing * kOneThing;
}

// The box round the meshes of `t` that take light, in the engine's axes; false: none does.
bool lit_box(std::span<const ba::PlacedMesh> meshes, const ba::MaterialScene& scene, LitThing* t) {
  std::array<float, 3> lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f};  // map units
  bool lit = false;
  for (const ba::PlacedMesh& mesh : meshes.subspan(t->first, t->count)) {
    if (!ba::takes_grid_light(scene.materials[mesh.material])) continue;
    lit = lit || !mesh.vertices.empty();
    for (const ba::SceneVertex& v : mesh.vertices) {
      for (size_t k = 0; k < 3; ++k) {
        const float at = mesh.place.origin[k] + mesh.place.axis[0][k] * v.pos[0] +
                         mesh.place.axis[1][k] * v.pos[1] + mesh.place.axis[2][k] * v.pos[2];
        lo[k] = std::min(lo[k], at);
        hi[k] = std::max(hi[k], at);
      }
    }
  }
  constexpr std::array<size_t, 3> kEngineAxis = {0, 2, 1};  // the map's axis under each of ours
  for (size_t k = 0; k < 3 && lit; ++k) {
    t->lo[k] = lo[kEngineAxis[k]] * float(ge::brush::kUnitM);
    t->hi[k] = hi[kEngineAxis[k]] * float(ge::brush::kUnitM);
  }
  return lit;
}

// The share of the one-sided light a round thing takes over the side it lights, and light off a
// shown value.
constexpr float kRoundShare = 0.5f, kShownPower = 2.2f;

}  // namespace

int thing_key(std::span<const ThingsCaster> casters, size_t which) {
  const auto owner = [](const ThingsCaster& c) { return c.entity >= 0 ? c.entity : c.thing; };
  const int32_t mine = owner(casters[which]);
  const bool first = mine >= 0 && std::ranges::none_of(casters.first(which), [&](const auto& c) {
                       return owner(c) == mine;
                     });
  return first ? kThingKeys + mine : -kThingKeys - 1 - int(which);
}

void lit_things(const ThingsDrawn& drawn, const ba::MaterialScene& scene,
                std::vector<LitThing>& out) {
  GE_ZONE("living.lit_things");
  out.clear();
  const auto size = uint32_t(drawn.meshes.size());
  thread_local std::vector<uint8_t> taken;
  taken.assign(size, 0);
  const auto add = [&](LitThing t) {
    if (t.count == 0 || t.first >= size || t.count > size - t.first) return;
    std::fill_n(taken.begin() + t.first, t.count, uint8_t{1});
    if (lit_box(drawn.meshes, scene, &t)) out.push_back(t);
  };
  LitThing held;
  held.first = drawn.held_first;
  held.count = drawn.held_count;
  held.key = kHeldKey;
  held.held = true;
  add(held);
  for (size_t c = 0; c < drawn.casters.size(); ++c) {
    LitThing t;
    t.first = drawn.casters[c].first;
    t.count = drawn.casters[c].count;
    t.key = thing_key(drawn.casters, c);
    t.casts = true;
    add(t);
  }
  int loose = 0;
  for (uint32_t m = 0; m < size;) {
    if (taken[m] != 0) {
      ++m;
      continue;
    }
    LitThing t;
    t.first = m;
    while (m < size && taken[m] == 0 && about_one_place(drawn.meshes[t.first], drawn.meshes[m]))
      ++m;
    t.count = m - t.first;
    t.key = -2 * kThingKeys - ++loose;
    add(t);
  }
}

void own_light(const ge::brush::LightGrid& grid, const ba::MaterialLook& look, LitThing& t) {
  constexpr float kAxis[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
  constexpr std::array<size_t, 3> kMapAxis = {0, 2, 1};
  float at[3];
  for (size_t k = 0; k < 3; ++k)
    at[kMapAxis[k]] = 0.5f * (t.lo[k] + t.hi[k]) / float(ge::brush::kUnitM);
  const ba::EntityLight l = ba::entity_light(grid, look, at, kAxis);
  const float shown = float(1 << std::clamp(look.display_bits, 0, 8)) / 255;
  for (size_t k = 0; k < 3; ++k)
    t.own[k] = std::pow(
        std::clamp((l.ambient[k] + kRoundShare * l.directed[k]) * shown, 0.0f, 1.0f), kShownPower);
}

}  // namespace shooters_edge::client
