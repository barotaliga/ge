// THE GAME'S OWN THINGS IN THE LIVING LIGHT (world_draw_internal.hpp, r_living): a game that draws
// its figures, items and shots with the map's materials (world_things.hpp) has each stand in the
// living light as our models do: the lamps and the moment's lights (a blast, a gun's flash, a
// bolt) throw its shadow on the map, and light it at the pixel where its materials ask for the
// game's own light (things_living.hpp).
//
// ge:summary A game's own figures, items and shots lit and casting in the living light (r_living)
// ge:keywords living-shades r_living shadow figure item shot flash blast stand_things_living
// ge:keywords encode_things_living add_living_shades q3 materials_casters stand_held_living
// ge:skill render bsp shooter
// ge:test tests/bsp_living_shades_test.cpp
#include <algorithm>
#include <cmath>
#include <span>
#include <vector>

#include "bsp/app/living_shades.hpp"
#include "gpu/device.hpp"
#include "prof/zones.hpp"
#include "shooters_edge/client/figures/figures_living.hpp"
#include "shooters_edge/client/world/world_draw_internal.hpp"

namespace shooters_edge::client::detail::world_draw {

namespace {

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
         (!f.ground_shades.made || !f.living_shades.made ||
          (f.materials && materials_living_due(*f.materials, f.bsp.living->relight)));
}

void add_living_shades(ge::gpu::Device& d, WorldDraw& f) {
  if (!living_shades_due(f)) return;
  ba::create_ground_shades(d, f.pipelines, f.bsp.living->relight, f.ground_shades);
  ba::create_living_shades(d, f.pipelines, f.living_shades);
  if (f.materials) add_materials_living(d, f.pipelines, *f.materials, f.bsp.living->relight);
}

void read_things_living(WorldDraw& f, const double eye[3]) {
  f.casters.clear();
  f.caster_boxes.clear();
  f.caster_keys.clear();
  f.things_lit.clear();
  if (!f.materials || (f.picture && !f.picture->draw_entities)) return;
  GE_ZONE("living.things");
  materials_casters(*f.materials, eye, kCasterReachM, f.casters, f.caster_boxes, &f.caster_keys);
  materials_lit(*f.materials, f.things_lit);
}

void stand_held_living(WorldDraw& f) {
  f.things_figures.assign(f.things_lit.size(), -1);
  for (size_t t = 0; t < f.things_lit.size(); ++t) {
    const LitThing& it = f.things_lit[t];
    if (!it.held) continue;
    // It stands inside its bearer's own round: no figure's shadow on it.
    f.things_figures[t] =
        living_figure(f.models.in_living, it.key, it.lo, it.hi, nullptr, 0, false, false);
    least_living_light(f.models.in_living, it.key, it.own);
  }
}

// What the map's fires burn on (bsp/app/fire_holders.hpp), after every figure. A part of the level,
// so not living_figure's: it casts where the figures may not (r_shadows_live 0).
static void stand_holders_living(WorldDraw& f, std::span<const Placed> placed,
                                 const double eye[3]) {
  FiguresLiving& in = f.models.in_living;
  f.holders_from = in.figures.size();
  if (in.world == nullptr || !f.living_shades.made) return;
  const ba::BspLiving& l = *in.world;
  ba::find_fire_holders(f.fire_holders, l, f.scene);
  std::vector<float> body, stood;
  for (const Placed& p : placed) {
    if (!holds_flame(f.models, p)) continue;
    double at[3];
    ge::bsp::to_engine(&p.origin.x, at);
    const int32_t lamp = ba::fire_without_model(f.fire_holders, l, at);
    if (lamp < 0) continue;
    holder_triangles(f.models, p, body);
    stood.clear();
    placed_in_world(f.models, p, true, body, stood);
    ba::hold_fire(f.fire_holders, l, f.scene, static_cast<uint32_t>(lamp), stood);
  }
  ba::stand_fire_holders(f.fire_holders, l, eye, static_cast<uint32_t>(l.figures.size()),
                         in.figures, f.shade_bodies, f.casters);
}

void stand_things_living(WorldDraw& f, std::span<const Placed> placed, const double eye[3]) {
  f.shade_bodies.clear();
  f.holders_from = f.models.in_living.figures.size();
  if (!f.living_shades.made) return;
  for (size_t c = 0; c < f.caster_boxes.size() && c < f.caster_keys.size(); ++c) {
    const ba::CasterBox& b = f.caster_boxes[c];
    f.shade_bodies.push_back({living_figure(f.models.in_living, f.caster_keys[c], b.lo, b.hi,
                                            nullptr, round_of(b, f.casters)),
                              b.first, b.count});
  }
  // One asked for already (a caster within reach) is the same figure; the others throw no shadow.
  for (size_t t = 0; t < f.things_lit.size() && t < f.things_figures.size(); ++t) {
    const LitThing& it = f.things_lit[t];
    if (it.held) continue;
    f.things_figures[t] =
        living_figure(f.models.in_living, it.key, it.lo, it.hi, nullptr, 0, false);
    least_living_light(f.models.in_living, it.key, it.own);
  }
  if (f.materials) materials_lit_by(*f.materials, f.things_lit, f.things_figures);
  // r_shadows_live 0: no figure throws a shadow or stands in one; what the fires burn on does.
  if (f.stops.shadows == look::Stop::off)
    for (gr::RelightFigure& it : f.models.in_living.figures) it.radius = 0, it.shaded = false;
  stand_holders_living(f, placed, eye);
}

void prepare_ground_living(ge::gpu::Device& d, WorldDraw& f, const ba::Options& o) {
  if (!f.bsp.living) return;
  ba::BspLiving& l = *f.bsp.living;
  const std::vector<gr::RelightFigure>& mine = f.models.in_living.figures;
  // The fires' holders after them hang where the map's own light knows them.
  const std::span<const gr::RelightFigure> stand =
      std::span(mine).first(std::min(f.holders_from, mine.size()));
  // The map's own doors and lifts, numbered before the figures, keep no light off a floor that
  // the map's light does not know of.
  const auto first = static_cast<uint32_t>(l.figures.size() - mine.size());
  // It is a figure's shadow as the lamps' are: none with r_shadows_live 0, where a game's own round
  // one is back and a ruleset wants nothing to come round a corner before the player who throws it.
  const bool cast = f.stops.shadows != look::Stop::off;
  ba::prepare_ground_shades(d, f.ground_shades, l.relight, stand, f.models.in_living.feet, first,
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
