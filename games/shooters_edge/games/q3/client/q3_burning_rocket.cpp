// QUAKE III ARENA'S ROCKET IN THE MODERN LOOK (q3_thing_read.hpp): the body the shared motor flame
// burns behind, without the fire the file paints behind it.
//
// ge:summary Quake III's rocket for r_trails: its painted fire left out, as long as other games'
// ge:keywords q3 rocket q3_burning_rocket q3_stand_rocket r_trails exhaust rockfls rockflar
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_things_test.cpp
#include <algorithm>
#include <cstdint>
#include <limits>

#include "shooters_edge/games/q3/client/q3_thing_read.hpp"

namespace shooters_edge::client {

namespace {

// Where the other games' rockets end behind and before their middle, map units: the shared flame's
// nozzle is told for that (app/weapon_fx.hpp's kNozzleM).
constexpr float kTail = -9.8f, kNose = 8.5f;
// A body from half as long as theirs up is made as long; past it, it is no rocket: left alone.
constexpr float kMostGrown = 2;

// The two pictures of fire behind the body.
bool painted_fire(const ge::morph::Surface& s) { return s.name == "flash" || s.name == "flare"; }

}  // namespace

bool q3_stand_rocket(ge::classic::content::Q3Model& model) {
  float tail = std::numeric_limits<float>::max(), nose = std::numeric_limits<float>::lowest();
  for (const ge::morph::Model& level : model.levels) {
    if (level.frames.empty()) return false;
    for (const ge::morph::Surface& s : level.surfaces) {
      if (painted_fire(s)) continue;
      for (uint32_t v = s.first_vertex; v < s.first_vertex + s.vertex_count; ++v) {
        tail = std::min(tail, level.frames[0].positions[size_t(v) * 3]);
        nose = std::max(nose, level.frames[0].positions[size_t(v) * 3]);
      }
    }
  }
  if (nose <= tail) return false;
  const float grown = (kNose - kTail) / (nose - tail);
  if (grown > kMostGrown || grown * kMostGrown < 1) return false;
  const float moved = kTail - tail * grown;
  for (ge::morph::Model& level : model.levels) {
    for (ge::morph::Frame& f : level.frames) {
      for (size_t v = 0; v < f.positions.size(); ++v)
        f.positions[v] = f.positions[v] * grown + (v % 3 == 0 ? moved : 0);
      for (size_t k = 0; k < 3; ++k) {
        const float by = k == 0 ? moved : 0;
        f.min[k] = f.min[k] * grown + by;
        f.max[k] = f.max[k] * grown + by;
        f.middle[k] = f.middle[k] * grown + by;
      }
      f.radius *= grown;
    }
  }
  return true;
}

bool q3_burning_rocket(const ThingsRead& r, Q3Thing& out) {
  std::string why;
  if (!ge::classic::content::open_q3_model(*r.files, "models/ammo/rocket/rocket.md3", out.model,
                                           why))
    return false;
  if (!q3_stand_rocket(out.model)) return false;
  out.look = ge::classic::app::q3_model_look(*r.scene, *r.book, *r.pictures, out.model, nullptr);
  for (size_t l = 0; l < out.model.levels.size(); ++l) {
    const std::vector<ge::morph::Surface>& surfaces = out.model.levels[l].surfaces;
    for (size_t s = 0; s < surfaces.size(); ++s)
      if (painted_fire(surfaces[s])) out.look.rows[l][s] = ge::classic::app::kQ3NoMaterial;
  }
  return true;
}

}  // namespace shooters_edge::client
