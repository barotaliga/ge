// Quake II's gibs (q2_gibs.hpp).
//
// ge:summary Quake II's gibs thrown, moved, rowed and gone
// ge:keywords q2 gibs throw spin toss bounce rows
// ge:skill shooter
// ge:test tests/shooters_edge_q2_gibs_test.cpp
#include "shooters_edge/games/q2/server/q2_gibs.hpp"

#include <algorithm>
#include <initializer_list>
#include <string>

#include "bsp/trace.hpp"
#include "core/prng.hpp"

namespace shooters_edge::server {

namespace {

namespace gibs = ge::classic::q2_gibs;  // the pieces and their throw, as any rules throw them
using gibs::kPieceModels;
static_assert(gibs::kPieces == kSqGibModels);

constexpr int32_t kWorldMask = sh::kSqSolid | sh::kSqWindow;
constexpr int kGibEffect = 2;  // the gib bit: a client draws a blood trail behind it

float uniform(Q2Server& s, float lo, float hi) {
  return static_cast<float>(ge::core::range(s.rng, lo, hi));
}

// The server's random numbers as the shared throw draws them.
auto draws(Q2Server& s) {
  return [&s](float lo, float hi) { return uniform(s, lo, hi); };
}

}  // namespace

void gibs_precache(Q2Server& s) {
  for (int k = 0; k < kSqGibModels; k++) {
    const auto found = std::find(s.models.begin(), s.models.end(), kPieceModels[k]);
    if (found != s.models.end()) {
      s.gib_models[k] = static_cast<int>(found - s.models.begin());
      continue;
    }
    s.models.emplace_back(kPieceModels[k]);
    s.gib_models[k] = static_cast<int>(s.models.size()) - 1;
  }
}

void gibs_put(Q2Server& s, const Q2Gib& g) {
  s.gibs[s.next_gib] = g;
  s.next_gib = (s.next_gib + 1) % kQ2Gibs;
}

void gibs_throw(Q2Server& s, const SqGibThrow& t) {
  gibs::apart(t.set, {t.lo, t.hi, t.velocity, t.damage}, draws(s),
              [&s](gibs::Piece piece, const gibs::Line& line, const gibs::Thrown& from) {
                Q2Gib g;
                g.live = true;
                g.model = s.gib_models[piece];
                g.metal = line.metal;
                g.origin = from.origin;
                g.velocity = from.velocity;
                g.spin = from.spin;
                g.dies_at = s.level_time + double(from.lasts);
                gibs_put(s, g);
              });
}

void gibs_frame(Q2Server& s) {
  const float gravity = static_cast<float>(s.cvars.find("sv_gravity")->number);
  const float point[3] = {0, 0, 0};
  for (Q2Gib& g : s.gibs) {
    if (!g.live) continue;
    if (s.level_time + 0.001 >= g.dies_at) {
      g.live = false;
      continue;
    }
    if (g.resting) continue;
    q2_hold_speed(s, g.velocity);
    g.velocity.z -= gravity * s.step;
    g.angles = g.angles + g.spin * s.step;
    const sh::Vec3f to = g.origin + g.velocity * s.step;
    const float a[3] = {g.origin.x, g.origin.y, g.origin.z}, b[3] = {to.x, to.y, to.z};
    const ge::bsp::Trace t = s.tracer->trace(a, b, point, point, kWorldMask);
    if (t.start_solid || t.all_solid) {  // stuck in the world: it lies where it is
      g.velocity = g.spin = {};
      g.resting = true;
      continue;
    }
    g.origin = {t.end[0], t.end[1], t.end[2]};
    if (t.fraction >= 1) continue;
    // Clipped against what it met: flesh loses its push into the surface, metal bounces half.
    const sh::Vec3f n{t.plane.n[0], t.plane.n[1], t.plane.n[2]};
    const float back = sh::dot(g.velocity, n) * (g.metal ? 1.5f : 1.0f);
    g.velocity = g.velocity - n * back;
    for (float* c : {&g.velocity.x, &g.velocity.y, &g.velocity.z})
      if (*c > -0.1f && *c < 0.1f) *c = 0;
    if (n.z > 0.7f && (!g.metal || g.velocity.z < 60)) {  // a floor: it lies there
      g.velocity = g.spin = {};
      g.resting = true;
    }
  }
}

void gibs_clear(Q2Server& s) {
  for (Q2Gib& g : s.gibs) g = Q2Gib{};
  s.next_gib = 0;
}

void gibs_rows(Q2Server& s, size_t first) {
  RulesWorld& w = s.world;
  if (w.entities.size() < first + kQ2Gibs) return;
  for (int k = 0; k < kQ2Gibs; k++) {
    const Q2Gib& g = s.gibs[k];
    WorldEntity& e = w.entities[first + size_t(k)];
    e = WorldEntity{};
    if (!g.live) continue;
    e.free = false;
    e.origin = g.origin;
    e.velocity = g.velocity;
    e.angles = g.angles;
    e.modelindex = g.model;
    e.skin = g.skin;
    e.effects = g.debris ? 0 : kGibEffect;
  }
}

int gibs_part_model(Q2Server& s, int part) {
  constexpr const char* kParts[3] = {"models/objects/gibs/arm/tris.md2",
                                     "models/objects/gibs/leg/tris.md2",
                                     "models/objects/gibs/head/tris.md2"};
  const std::string name = kParts[std::clamp(part, 0, 2)];
  const auto found = std::find(s.models.begin(), s.models.end(), name);
  if (found != s.models.end()) return static_cast<int>(found - s.models.begin());
  s.models.push_back(name);
  return static_cast<int>(s.models.size()) - 1;
}

void gibs_part(Q2Server& s, int part, sh::Vec3f at, sh::Vec3f angles, sh::Vec3f velocity) {
  Q2Gib& g = s.gibs[s.next_gib];
  s.next_gib = (s.next_gib + 1) % kQ2Gibs;
  g = Q2Gib{};
  g.live = true;
  g.model = gibs_part_model(s, part);
  g.origin = at;
  g.angles = angles;
  g.velocity = velocity;
  g.spin = {uniform(s, 0, 200), uniform(s, 0, 200), uniform(s, 0, 200)};
  g.dies_at = s.level_time + 30;
}

void gibs_debris(Q2Server& s, int model, sh::Vec3f at, sh::Vec3f velocity, float factor) {
  Q2Gib& g = s.gibs[s.next_gib];
  s.next_gib = (s.next_gib + 1) % kQ2Gibs;
  g = Q2Gib{};
  g.live = true;
  g.debris = true;
  g.metal = true;
  g.model = model;
  g.origin = at;
  const sh::Vec3f r{uniform(s, -1, 1), uniform(s, -1, 1), uniform(s, -1, 1)};
  g.velocity = velocity + sh::Vec3f{100 * r.x, 100 * r.y, 100 + 100 * r.z} * factor;
  g.spin = {uniform(s, 0, 600), uniform(s, 0, 600), uniform(s, 0, 600)};
  g.dies_at = s.level_time + 5 + double(uniform(s, 0, 5));
}

sh::Vec3f gibs_head_throw(Q2Server& s, sh::Vec3f velocity, int damage) {
  return velocity + gibs::throw_of(damage, draws(s));
}

void gibs_player_head(const Q2Server& s, int slot, int& model, int& skin) {
  const bool skull = s.players[slot].skull;
  model = s.gib_models[skull ? gibs::kSkull : gibs::kHead];
  skin = skull ? 0 : 1;
}

}  // namespace shooters_edge::server
