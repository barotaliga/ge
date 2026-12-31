// WHAT AN EXPLOSION IS SHAPED BY (render/blast_room.hpp, render/blast_nature.hpp): the room round
// it felt once, as it goes off, through the map's walls and its brush models (a door, a lift) where
// they stand, and the players and monsters by it; each billow laid round the ball feels its own.
//
// NOBODY OUT OF SIGHT IS TOLD OF. A body shapes a blast only where a clear line runs from the blast
// to it, never through a wall. With r_explosions_bend 1, as every competition ruleset has it, only
// the level does: a blast seen past a corner is the same whether or not somebody stands beside it.
//
// ITS SEED IS WHAT THE SERVER SENT (`sent_seed`): the place in the wire's eighths of a unit and how
// many went off on that very spot before it this level. No game of the series sends every viewer
// the moment of a blast alike, so the clock is not in it.
//
// ge:summary The room and the bodies an explosion bends to, and its seed from what was sent
// ge:keywords blast_room feel_room explosion-room blast-seed sent_seed r_explosions_bend fairness
// ge:keywords room_feeler brush-model door bodies monster line-of-sight billow
// ge:skill render shooter
// ge:test tests/shooters_edge_blast_room_test.cpp
#include <algorithm>
#include <cmath>
#include <vector>

#include "bsp/trace.hpp"
#include "core/math.hpp"
#include "render/blast_nature.hpp"
#include "render/blast_room.hpp"
#include "shooter/hull.hpp"
#include "shooters_edge/client/effects/world_fx_internal.hpp"
#include "shooters_edge/client/view/view.hpp"

namespace shooters_edge::client {

namespace gr = ge::render;

namespace detail::world_fx {

namespace {

constexpr float kPlayerRadiusU = 16, kPlayerHalfU = 12;  // his spine's half, the caps beyond it
constexpr float kPlayerMidU = 4;                         // his middle over his origin
constexpr double kLargestBodyM = 1.2;                    // the widest a monster is taken to be
constexpr double kBesideWall = 0.85;  // a billow past a wall is laid this share of the way to it

// A brush model by the blast: its number in the map and where it stands (map units).
struct Mover {
  uint32_t model = 0;
  sh::Vec3f origin;
};

struct Level {
  const LoadedMap* map = nullptr;
  ge::bsp::BrushTracer* brushes = nullptr;  // a map of brushes'; null: clip hulls
  std::vector<Mover> movers;
};

// The nearest solid from `from` to `to` (map units) through one brush model standing at `o`.
bool meet(const Level& l, uint32_t model, const sh::Vec3f& o, const sh::Vec3f& from,
          const sh::Vec3f& to, float* fraction, sh::Vec3f* normal) {
  const sh::Vec3f a = {from.x - o.x, from.y - o.y, from.z - o.z},
                  b = {to.x - o.x, to.y - o.y, to.z - o.z};
  if (l.brushes != nullptr) {
    constexpr int32_t kSolid = 1;  // both brush families' solid contents
    const float s[3] = {a.x, a.y, a.z}, e[3] = {b.x, b.y, b.z}, point[3] = {0, 0, 0};
    const ge::bsp::Trace tr = l.brushes->trace(s, e, point, point, kSolid, model);
    if (tr.start_solid || tr.fraction >= *fraction) return false;
    *fraction = tr.fraction;
    *normal = {tr.plane.n[0], tr.plane.n[1], tr.plane.n[2]};
    return true;
  }
  const auto& models = l.map->bsp.world.models;
  if (model >= models.size()) return false;
  const sh::HullTrace tr = sh::trace_hull(models[model].hulls[0], a, b);
  if (tr.startsolid || tr.fraction >= *fraction) return false;
  *fraction = tr.fraction;
  *normal = tr.plane.normal;
  return true;
}

// The level's nearest surface along `dir` from `from` (engine m) within `reach` m.
bool trace_level(const Level& l, const double from[3], const double dir[3], double reach,
                 gr::RoomHit& hit) {
  const sh::Vec3f a = map_point({from[0], from[1], from[2]});
  const sh::Vec3f b =
      map_point({from[0] + dir[0] * reach, from[1] + dir[1] * reach, from[2] + dir[2] * reach});
  float fraction = 1;
  sh::Vec3f normal{};
  bool met = meet(l, 0, {}, a, b, &fraction, &normal);
  for (const Mover& m : l.movers) met = meet(l, m.model, m.origin, a, b, &fraction, &normal) || met;
  if (!met) return false;
  hit.dist = double(fraction) * reach;
  engine_dir(normal, hit.normal);
  return true;
}

// The brush models within `reach_u` of `at`, off the frame's list. One turned about its axis is
// taken as built.
void list_movers(const FxScene& l, const FxState& s, const sh::Vec3f& at, float reach_u,
                 std::vector<Mover>& out) {
  if (s.models == nullptr) return;
  const std::vector<uint32_t>& brush_of = s.models->brush_of;
  const auto& boxes = l.map->bsp.map.models;
  const auto off = [](float p, float lo, float hi) { return std::max({lo - p, p - hi, 0.0f}); };
  for (const Placed& p : l.models) {
    if (p.modelindex <= 0 || size_t(p.modelindex) >= brush_of.size()) continue;
    const uint32_t n = brush_of[size_t(p.modelindex)];
    if (n == 0 || n >= boxes.size()) continue;
    const ge::bsp::Model& b = boxes[n];
    const sh::Vec3f& o = p.origin;
    if (off(at.x, b.mins[0] + o.x, b.maxs[0] + o.x) > reach_u ||
        off(at.y, b.mins[1] + o.y, b.maxs[1] + o.y) > reach_u ||
        off(at.z, b.mins[2] + o.z, b.maxs[2] + o.z) > reach_u)
      continue;
    out.push_back({n, o});
  }
}

gr::BlastBody standing(const sh::Vec3f& origin, double radius_m, double half_m) {
  gr::BlastBody b;
  put(engine_point({origin.x, origin.y, origin.z + kPlayerMidU}), b.at);
  b.radius = radius_m;
  b.half_height = half_m;
  return b;
}

// The players and monsters standing within `reach_m` of `at` with nothing of the level between.
void list_bodies(const FxScene& l, const FxState& s, const Level& level, const double at[3],
                 double reach_m, std::vector<gr::BlastBody>& out) {
  constexpr double kUnit = ge::bsp::kUnitM;
  const auto take = [&](const gr::BlastBody& b) {
    double to[3];
    for (int k = 0; k < 3; ++k) to[k] = b.at[k] - at[k];
    const double far = ge::core::hypot3(to[0], to[1], to[2]);
    if (far > reach_m + b.radius + b.half_height) return;
    gr::RoomHit hit;
    if (far > 1e-3) {
      for (double& v : to) v /= far;
      if (trace_level(level, at, to, far, hit)) return;
    }
    out.push_back(b);
  };
  const double r = kPlayerRadiusU * kUnit, h = kPlayerHalfU * kUnit;
  for (const Body& b : l.bodies)
    if (b.alive) take(standing(b.origin, r, h));
  if (l.bodies.empty())  // a game's own figures, players all
    for (const Placed& p : l.game_bodies) take(standing(p.origin, r, h));
  if (s.models == nullptr) return;
  for (const Placed& p : l.models) {
    if (p.modelindex <= 0 || size_t(p.modelindex) >= s.models->kinds.size()) continue;
    const ModelKind& k = s.models->kinds[size_t(p.modelindex)];
    if (k.kin == nullptr || k.player || k.figure) continue;  // no monster
    if (p.frame >= 0 && size_t(p.frame) < k.death_step.size() && k.death_step[size_t(p.frame)] != 0)
      continue;  // falling or fallen
    // As broad as its model at rest, where that was measured (its shadow's).
    const auto wide = s.models->radius.find(k.first);
    const double broad = wide == s.models->radius.end()
                             ? r
                             : std::clamp(0.5 * double(wide->second), r, kLargestBodyM);
    take(standing(p.origin, broad, std::max(h, 0.5 * broad)));
  }
}

}  // namespace

uint32_t sent_seed(std::span<const sh::Vec3f> before, const sh::Vec3f& at) {
  const auto wire = [](float v) { return static_cast<int32_t>(v * 8); };  // toward 0, as sent
  int32_t sent[4] = {wire(at.x), wire(at.y), wire(at.z), 0};
  for (const sh::Vec3f& b : before)
    if (wire(b.x) == sent[0] && wire(b.y) == sent[1] && wire(b.z) == sent[2]) ++sent[3];
  return gr::blast_seed(sent);
}

fx::FeelBall room_feeler(const FxScene& l, FxState& s, const double at[3]) {
  if (l.map == nullptr || s.on.explosions_bend <= 0) return {};
  Level level;
  level.map = l.map;
  if (l.map->bsp.world.models.empty()) {
    const ge::bsp::Map& m = l.map->bsp.map;
    if (m.family != ge::bsp::Family::v38 && m.family != ge::bsp::Family::v46) return {};
    if (s.limb_map != &m || s.limb_brushes == nullptr) {
      s.limb_brushes = std::make_shared<ge::bsp::BrushTracer>(m);
      s.limb_map = &m;
    }
    level.brushes = s.limb_brushes.get();
  }
  constexpr float kMoversWithinU = 400;
  list_movers(l, s, map_point({at[0], at[1], at[2]}), kMoversWithinU, level.movers);
  std::vector<gr::BlastBody> bodies;
  constexpr double kBodiesWithinM = 6;
  if (s.on.explosions_bend > 1) list_bodies(l, s, level, at, kBodiesWithinM, bodies);
  return
      [level = std::move(level), bodies = std::move(bodies)](gr::Blast& b, const double from[3]) {
        // One laid round the ball stays on its side of a wall.
        double way[3];
        for (int k = 0; k < 3; ++k) way[k] = b.at[k] - from[k];
        const double out = ge::core::hypot3(way[0], way[1], way[2]);
        gr::RoomHit wall;
        if (out > 1e-6) {
          for (double& v : way) v /= out;
          if (trace_level(level, from, way, out / kBesideWall, wall)) {
            const double keep = std::min(out, wall.dist * kBesideWall);
            for (int k = 0; k < 3; ++k) b.at[k] = from[k] + way[k] * keep;
          }
        }
        b.room = gr::feel_room(
            b.at, b.on_surface ? b.normal : nullptr, gr::look_of(b).radius_m * b.scale,
            [&](const double f[3], const double d[3], double reach, gr::RoomHit& hit) {
              return trace_level(level, f, d, reach, hit);
            },
            bodies);
      };
}

}  // namespace detail::world_fx

}  // namespace shooters_edge::client
