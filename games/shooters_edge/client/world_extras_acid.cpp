// The things in a map's slime told to the acid, and the acid heard (world_extras.hpp's acid_extras
// and hear_extras): the renderer's liquids handed to acid_things.hpp and acid_ear.hpp and back.
//
// ge:summary The window's slime: contacts noted, craters and crowns, the bed on the synth
// ge:keywords acid_extras hear_extras find_slimes extras_liquid_near acid slime contacts plunge
// ge:skill render shooter water
#include <algorithm>
#include <cmath>
#include <vector>

#include "brush/survey.hpp"
#include "shooters_edge/client/acid_strikes.hpp"
#include "shooters_edge/client/room_ear.hpp"
#include "shooters_edge/client/world_extras_internal.hpp"
#include "shooters_edge/client/world_fx.hpp"

namespace shooters_edge::client {

namespace ba = ge::brush::app;
namespace gr = ge::render;

void find_slimes(WorldExtras& x) {
  x.pools.clear();
  if (!x.on->slime) return;
  for (size_t i = 0; i < x.liquids.bodies.size() && i < x.liquid_kinds.size(); ++i) {
    const gr::Liquids::Slot& s = x.liquids.bodies[i];
    if (x.liquid_kinds[i] != ba::kSlime || s.hidden) continue;
    AcidPool p;
    p.body = int(i);
    std::copy(s.staged.box, s.staged.box + 4, p.box);
    p.level = s.staged.info[0];
    p.floor = s.floor;
    x.pools.push_back(p);
  }
}

bool extras_liquid_near(const void* p, const double at[3]) {
  // A figure's origin over or under a slime by less than these, m: a tall one's feet reach it, a
  // dropped one is about to.
  constexpr double kOverM = 3, kUnderM = 3, kBesideM = 1;
  const WorldExtras& x = *static_cast<const WorldExtras*>(p);
  if (extras_water_near(p, at)) return true;
  if (!x.on->slime ||
      std::hypot(at[0] - x.eye[0], at[1] - x.eye[1], at[2] - x.eye[2]) > kAcidReachM)
    return false;
  return std::any_of(x.pools.begin(), x.pools.end(), [&](const AcidPool& b) {
    return at[0] >= b.box[0] - kBesideM && at[0] <= b.box[2] + kBesideM &&
           at[2] >= b.box[1] - kBesideM && at[2] <= b.box[3] + kBesideM &&
           at[1] <= b.level + kOverM && at[1] >= b.level - kUnderM;
  });
}

void acid_extras(WorldExtras& x, std::span<const FigureBox> figures, const FxFrame& fx,
                 std::span<const LiquidStrike> own, double t_s) {
  if (x.pools.empty()) {
    x.acid = {};
    return;
  }
  AcidMap map;
  map.ctx = &x.scene->map;
  map.wet = [](const void* ctx, const double at[3]) {
    const auto& m = *static_cast<const ge::brush::Map*>(ctx);
    const double u = ge::brush::kUnitM;
    const float p[3] = {float(at[0] / u), float(at[2] / u), float(at[1] / u)};
    // In what holds it too: a thing lying on its floor.
    return ge::brush::cell_at(m, p) != ge::brush::Cell::empty;
  };
  map.clear = [](const void* ctx, const double from[3], const double to[3]) {
    const double way[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
    const double far = std::hypot(way[0], way[1], way[2]);
    if (far < 1) return true;  // a round's own point
    const double dir[3] = {way[0] / far, way[1] / far, way[2] / far};
    const ge::audio::RayHit hit = bsp_ray(*static_cast<const ge::brush::Map*>(ctx), from, dir, far);
    return !hit.hit || hit.distance_m > far - 0.3;
  };
  thread_local std::vector<LiquidStrike> strikes;
  acid_strikes(fx, t_s, strikes);
  strikes.insert(strikes.end(), own.begin(), own.end());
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

void hear_extras(WorldExtras& x, ge::audio::Synth& synth, const gr::FrameView& view, double dt,
                 bool on, float volume) {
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
