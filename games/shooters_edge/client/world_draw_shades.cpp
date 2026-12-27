// THE GAME'S OWN THINGS IN THE LIVING LIGHT (world_draw_internal.hpp, r_living): a game that draws
// its figures, items and shots with the map's materials (world_things.hpp) has each stand in the
// living light as our models do, so the lamps and the moment's lights (a blast, a gun's flash, a
// bolt) throw its shadow on the map. Its pictures keep the game's own light.
//
// ge:summary A game's own figures, items and shots throw shadows in the living light (r_living)
// ge:keywords living-shades r_living shadow figure item shot flash blast stand_things_living
// ge:keywords encode_things_living add_living_shades q3 materials_casters
// ge:skill render brush shooter
// ge:test tests/brush_living_shades_test.cpp
#include <algorithm>
#include <cmath>
#include <span>

#include "brush/app/living_shades.hpp"
#include "gpu/device.hpp"
#include "prof/zones.hpp"
#include "shooters_edge/client/figures_living.hpp"
#include "shooters_edge/client/world_draw_internal.hpp"

namespace shooters_edge::client::detail::world_draw {

namespace {

// Their numbers among the living light's figures: past every entity our own models carry.
constexpr int kThingKeys = 1 << 20;
// How far beside a body its shade on the ground reaches, of how far a wall shades a floor
// (r_ao_radius).
constexpr double kGroundReach = 0.7;

bool models_in_tiles(const WorldModels& m) {
  return m.has_morph && m.living_made && !m.living.staged.empty();
}

// How far a thing's farthest corner is from its box's middle, m: a figure that holds a gun out
// fills little of its box, and a flash near him is outside his round and throws his shadow.
float round_of(const ba::CasterBox& b, std::span<const float> corners) {
  float most = 0;
  for (size_t i = b.first; i < size_t(b.first) + b.count; ++i) {
    float far = 0;
    for (size_t k = 0; k < 3; ++k) {
      const float off = corners[i * 3 + k] - 0.5f * (b.lo[k] + b.hi[k]);
      far += off * off;
    }
    most = std::max(most, far);
  }
  return std::sqrt(most);
}

}  // namespace

bool living_shades_due(const WorldDraw& f) {
  return f.bsp.living && f.bsp.living->made &&
         (!f.ground_shades.made || (f.materials && !f.living_shades.made));
}

void add_living_shades(ge::gpu::Device& d, WorldDraw& f) {
  if (!living_shades_due(f)) return;
  ba::create_ground_shades(d, f.pipelines, f.bsp.living->relight, f.ground_shades);
  if (f.materials) ba::create_living_shades(d, f.pipelines, f.living_shades);
}

void read_things_living(WorldDraw& f, const double eye[3]) {
  f.casters.clear();
  f.caster_boxes.clear();
  if (!f.materials || (f.picture && !f.picture->draw_entities)) return;
  GE_ZONE("living.things");
  materials_casters(*f.materials, eye, kCasterReachM, f.casters, f.caster_boxes);
}

void stand_things_living(WorldDraw& f) {
  f.shade_bodies.clear();
  if (!f.living_shades.made) return;
  int nameless = 0;
  for (const ba::CasterBox& b : f.caster_boxes) {
    const int key = b.owner >= 0 ? kThingKeys + b.owner : -kThingKeys - ++nameless;
    f.shade_bodies.push_back(
        {living_figure(f.models.in_living, key, b.lo, b.hi, nullptr, round_of(b, f.casters)),
         b.first, b.count});
  }
}

void prepare_ground_living(ge::gpu::Device& d, WorldDraw& f, const ba::Options& o) {
  if (!f.bsp.living) return;
  ba::BspLiving& l = *f.bsp.living;
  const std::vector<gr::RelightFigure>& mine = f.models.in_living.figures;
  // The map's own doors and lifts, numbered before the figures, keep no light off a floor that
  // the map's light does not know of.
  const auto first = static_cast<uint32_t>(l.figures.size() - mine.size());
  // It is a figure's shadow as the lamps' are: none with r_shadows_live 0, where a game's own round
  // one is back and a ruleset wants nothing to come round a corner before the player who throws it.
  const bool cast = f.stops.shadows != look::Stop::off;
  ba::prepare_ground_shades(d, f.ground_shades, l.relight, mine, f.models.in_living.feet, first,
                            f.staged, f.targets.depth_view,
                            {.strength = cast ? static_cast<float>(o.ground_shade) : 0.0f,
                             .reach_m = static_cast<float>(o.ao_radius_m * kGroundReach)});
}

void prepare_things_living(ge::gpu::Device& d, WorldDraw& f) {
  if (!f.bsp.living) return;
  ba::prepare_living_shades(d, f.living_shades, f.bsp.living->relight, f.shade_bodies, f.casters);
}

void encode_things_living(WorldDraw& f, wgpu::CommandEncoder& encoder) {
  if (!f.bsp.living || !f.living_shades.made) return;
  ba::encode_living_shades(f.living_shades, f.bsp.living->relight, f.pipelines, f.rec, encoder,
                           models_in_tiles(f.models));
}

}  // namespace shooters_edge::client::detail::world_draw
