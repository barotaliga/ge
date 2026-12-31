// The things in a map's slime told to the acid, and the acid heard (world_extras.hpp's acid_extras
// and hear_extras): the renderer's liquids handed to acid_things.hpp and acid_ear.hpp and back.
//
// ge:summary The window's slime: contacts noted, craters and crowns; slime and lava on the synth
// ge:keywords acid_extras hear_extras hear_lava find_slimes
// ge:keywords bend_extras extras_fire_near extras_liquid_near acid slime contacts plunge
// ge:skill render shooter water
#include <algorithm>
#include <cmath>
#include <vector>

#include "bsp/survey.hpp"
#include "shooters_edge/client/effects/acid_strikes.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/sound/room_ear.hpp"
#include "shooters_edge/client/world/world_extras_internal.hpp"

namespace shooters_edge::client {

namespace ba = ge::bsp::app;
namespace gr = ge::render;

namespace {

constexpr double kLavaReachM = 40;  // a thing in or over a lava farther from the eye is not told

// This frame's pools of `kind` as the renderer draws them.
void pools_of(const WorldExtras& x, ba::Kind kind, std::vector<AcidPool>& pools) {
  pools.clear();
  for (size_t i = 0; i < x.liquids.bodies.size() && i < x.liquid_kinds.size(); ++i) {
    const gr::Liquids::Slot& s = x.liquids.bodies[i];
    if (x.liquid_kinds[i] != kind || s.hidden) continue;
    AcidPool p;
    p.body = int(i);
    std::copy(s.staged.box, s.staged.box + 4, p.box);
    p.level = s.staged.info[0];
    p.floor = s.floor;
    p.moves = x.liquid_moves[i] != 0;
    pools.push_back(p);
  }
}

// The lava round the ear, off the lakes prepare_extras has just stepped.
void hear_lava(WorldExtras& x, ge::audio::Synth& synth, const gr::FrameView& view, double dt,
               bool on, float volume) {
  if (!on || x.lavas.empty()) {
    hush_lava(x.lava_ears);
    return;
  }
  thread_local std::vector<LavaHeardLake> lakes;
  lakes.resize(x.liquids.lava.lakes.size());
  for (size_t i = 0; i < lakes.size(); ++i)
    lakes[i] = {&x.liquids.lava.lakes[i].lake, gr::lava_places(x.liquids, int(i))};
  LavaHeard h;
  h.map = &x.scene->map;
  h.pools = x.lavas;
  h.lakes = lakes;
  std::copy(view.eye, view.eye + 3, h.eye);
  h.heading = view.heading;
  h.now_s = view.time_s;
  h.dt = dt;
  h.level = volume;
  hear_lava_world(x.lava_ears, synth, h);
}

}  // namespace

void find_pools(WorldExtras& x) {
  x.pools.clear();
  x.lavas.clear();
  if (x.on->slime) pools_of(x, ba::kSlime, x.pools);
  if (x.on->lava) pools_of(x, ba::kLava, x.lavas);
}

bool extras_liquid_near(const void* p, const double at[3]) {
  // A figure's origin over or under a slime or a lava by less than these, m: a tall one's feet
  // reach it, a dropped one is about to.
  constexpr double kOverM = 3, kUnderM = 3, kBesideM = 1;
  const WorldExtras& x = *static_cast<const WorldExtras*>(p);
  if (extras_water_near(p, at)) return true;
  const double far = std::hypot(at[0] - x.eye[0], at[1] - x.eye[1], at[2] - x.eye[2]);
  const auto by = [&](const AcidPool& b) {
    return at[0] >= b.box[0] - kBesideM && at[0] <= b.box[2] + kBesideM &&
           at[2] >= b.box[1] - kBesideM && at[2] <= b.box[3] + kBesideM &&
           at[1] <= b.level + kOverM && at[1] >= b.level - kUnderM;
  };
  return (far <= kAcidReachM && std::any_of(x.pools.begin(), x.pools.end(), by)) ||
         (far <= kLavaReachM && std::any_of(x.lavas.begin(), x.lavas.end(), by));
}

namespace {

// The map asked for `x`'s pools.
AcidMap map_of(const WorldExtras& x) {
  AcidMap map;
  map.ctx = &x;
  map.wet = [](const void* ctx, const double at[3]) {
    const auto& e = *static_cast<const WorldExtras*>(ctx);
    // The map's own cells hold no pool that moves: it is its box.
    const auto in = [&](const AcidPool& p) {
      return p.moves && at[1] <= p.level && at[1] >= p.floor && at[0] >= p.box[0] &&
             at[0] <= p.box[2] && at[2] >= p.box[1] && at[2] <= p.box[3];
    };
    if (std::any_of(e.pools.begin(), e.pools.end(), in) ||
        std::any_of(e.lavas.begin(), e.lavas.end(), in))
      return true;
    const ge::bsp::Map& m = e.scene->map;
    const double u = ge::bsp::kUnitM;
    const float p[3] = {float(at[0] / u), float(at[2] / u), float(at[1] / u)};
    // In what holds it too: a thing lying on its floor.
    return ge::bsp::cell_at(m, p) != ge::bsp::Cell::empty;
  };
  map.clear = [](const void* ctx, const double from[3], const double to[3]) {
    const double way[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
    const double far = std::hypot(way[0], way[1], way[2]);
    if (far < 1) return true;  // a round's own point
    const double dir[3] = {way[0] / far, way[1] / far, way[2] / far};
    const ge::audio::RayHit hit =
        bsp_ray(static_cast<const WorldExtras*>(ctx)->scene->map, from, dir, far);
    return !hit.hit || hit.distance_m > far - 0.3;
  };
  return map;
}

// The things in the lava: what goes in breaks the crust and throws drops of the melt, what comes
// out of it (a ball hurled up on a map's fire spout) heaves it, a shot or a blast opens it, and
// what lies in it is carried, the plates parting round it. The players are plunge_waders'.
void lava_things(WorldExtras& x, const AcidMap& map, std::span<const FigureBox> figures,
                 std::span<const LiquidStrike> strikes, double t_s) {
  if (x.lavas.empty() || !x.on->wade) {
    x.molten = {};
    return;
  }
  // A ball out of the lava heaves it half again a wader's stride; one coming down hits it harder.
  constexpr double kOutStrength = 1.5, kDownStrength = 2.5;
  watch_acid(x.molten, x.lavas, map, figures, strikes, x.eye, t_s);
  const auto wades = [&](uint64_t id) {
    return std::any_of(x.waders.begin(), x.waders.end(),
                       [id](const gr::LiquidWader& w) { return acid_id(w.id, 0) == id; });
  };
  for (const ge::water::Contact& c : x.molten.contacts)
    if (c.id != 0 && c.body >= 0 && !wades(c.id))
      gr::touch_lava_body(x.liquids, c.body,
                          {.x = c.x,
                           .z = c.z,
                           .vx = std::clamp(c.vx, -8.0, 8.0),
                           .vz = std::clamp(c.vz, -8.0, 8.0),
                           .radius = std::max(c.radius, 0.1),
                           .strength = std::clamp(c.depth / 0.3, 0.1, 1.0)});
  for (const AcidEntry& e : x.molten.entries) {
    if (e.wades || (e.id != 0 && wades(e.id))) continue;
    const bool ball = e.matter == ge::water::Matter::stone;
    const double strength = ball && e.id != 0 ? (e.out ? kOutStrength : kDownStrength) : e.strength;
    gr::plunge_liquid(x.liquids, x.wading, e.at[0], e.at[1], e.at[2], t_s, e.out,
                      std::min(strength, gr::kPlungeMost), false);
    if (!e.out)
      x.splashes.push_back({e.body,
                            {e.at[0], e.at[1], e.at[2]},
                            e.seed,
                            std::clamp(ball ? 1.0 : e.strength, 0.05, 1.0)});
  }
}

}  // namespace

void acid_extras(WorldExtras& x, std::span<const FigureBox> figures, const FxFrame& fx,
                 std::span<const LiquidStrike> own, double t_s) {
  if (x.pools.empty()) x.acid = {};
  if (x.lavas.empty()) x.molten = {};
  if (x.pools.empty() && x.lavas.empty()) return;
  const AcidMap map = map_of(x);
  thread_local std::vector<LiquidStrike> strikes;
  acid_strikes(fx, t_s, strikes);
  strikes.insert(strikes.end(), own.begin(), own.end());
  lava_things(x, map, figures, strikes, t_s);
  if (x.pools.empty()) return;
  watch_acid(x.acid, x.pools, map, figures, strikes, x.eye, t_s);
  for (const ge::water::Contact& c : x.acid.contacts)
    ge::water::note_contact(x.liquids.contacts, c, t_s);
  for (const AcidEntry& e : x.acid.entries) {
    if (!e.wades)
      gr::plunge_liquid(x.liquids, x.wading, e.at[0], e.at[1], e.at[2], t_s, e.out,
                        std::min(e.strength, gr::kPlungeMost), false);
    if (!e.out)
      x.splashes.push_back(
          {e.body, {e.at[0], e.at[1], e.at[2]}, e.seed, std::clamp(e.strength, 0.05, 1.0)});
  }
  x.heard_t = t_s;
}

bool extras_fire_near(const void* p, const double at[3]) {
  constexpr double kSeenM = 40;  // a flame farther from the eye bends by less than a pixel or two
  const WorldExtras& x = *static_cast<const WorldExtras*>(p);
  const double far = std::hypot(at[0] - x.eye[0], at[1] - x.eye[1], at[2] - x.eye[2]);
  return x.bends && far <= kSeenM && by_fire(*x.scene, at);
}

void bend_extras(WorldExtras& x, std::span<const FigureBox> figures, const FxFrame& fx,
                 std::span<const LiquidStrike> own, bool on, double t_s) {
  x.bends = on;
  if (!on) {
    x.passing = {};
    x.fire_look.bends = {};
    return;
  }
  thread_local std::vector<LiquidStrike> strikes;
  acid_strikes(fx, t_s, strikes);
  strikes.insert(strikes.end(), own.begin(), own.end());
  pass_flames(x.passing, *x.scene, x.fire_look, figures, strikes, t_s);
  x.fire_look.bends = x.passing.bends;
}

void hear_extras(WorldExtras& x, ge::audio::Synth& synth, const gr::FrameView& view, double dt,
                 bool on, float volume) {
  hear_lava(x, synth, view, dt, on, volume);
  if (!on || x.pools.empty()) {
    hush_acid(x.ears);
    return;
  }
  thread_local std::vector<ge::water::Contact> eaten;
  thread_local std::vector<AcidBurst> bursts;
  eaten.clear();
  bursts.clear();
  AcidHeard h;
  h.acid = 0;
  for (const AcidPool& p : x.pools)
    h.acid = std::max(h.acid, x.liquids.bodies[size_t(p.body)].acid);
  for (const ge::water::Contact& c : ge::water::contacts_at(x.liquids.contacts, view.time_s))
    if (c.body >= 0 && size_t(c.body) < x.liquid_kinds.size() &&
        x.liquid_kinds[size_t(c.body)] == ba::kSlime)
      eaten.push_back(c);
  for (const gr::SlimeBurst& b : x.liquids.slime.bursts)
    bursts.push_back({{b.x, b.y, b.z}, b.radius});
  h.map = &x.scene->map;
  h.pools = x.pools;
  h.contacts = eaten;
  h.bursts = bursts;
  std::copy(view.eye, view.eye + 3, h.eye);
  h.heading = view.heading;
  h.now_s = view.time_s;
  h.dt = dt;
  h.level = volume;
  hear_acid_world(x.ears, synth, h);
}

}  // namespace shooters_edge::client
