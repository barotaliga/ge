// The flames in the wind of what goes by (passing_flames.hpp).
//
// ge:summary The fires' passers followed and their air put to the flames
// ge:keywords passing_flames pass_flames by_fire air_body blast wake
// ge:skill shooter render water
// ge:test tests/shooters_edge_passing_flames_test.cpp
#include "shooters_edge/client/world/passing_flames.hpp"

#include <algorithm>
#include <cmath>

#include "bsp/survey.hpp"
#include "wind/sources.hpp"

namespace shooters_edge::client {

namespace {

namespace ba = ge::bsp::app;
namespace gw = ge::wind;

constexpr double kGapS = 0.25;       // a clock further on than this is a jump: nobody ran
constexpr double kSmoothS = 0.03;    // a speed settles in this: places come a hair uneven
constexpr double kStillMs = 0.4;     // slower than this nothing is stirred (a bobbing item)
constexpr double kFastestMs = 120;   // faster is a teleport
constexpr double kPersonM = 0.96;    // kPerson's size: the cube root of his box
constexpr double kLeastBall = 0.02;  // m: a nail moves no air
constexpr double kBlastFreshS = 2;   // a blast's wind is over after this
constexpr double kStandOffM = 0.25;  // both ends of a line are this far off their walls

double away2(const double a[3], const double b[3]) {
  double d2 = 0;
  for (int k = 0; k < 3; ++k) d2 += (a[k] - b[k]) * (a[k] - b[k]);
  return d2;
}

// Whether the air between `from` and `to` (world m) is open: no wall of the map's stands there.
bool open_air(const ba::Scene& scene, const double from[3], const double to[3]) {
  const double way = std::sqrt(away2(from, to));
  if (way < 3 * kStandOffM) return true;
  const double off = kStandOffM / way;
  double a[3], b[3];  // map units, z up
  constexpr int kAxis[3] = {0, 2, 1};
  for (int k = 0; k < 3; ++k) {
    const int w = kAxis[k];
    a[k] = (from[w] + (to[w] - from[w]) * off) / ge::bsp::kUnitM;
    b[k] = (to[w] + (from[w] - to[w]) * off) / ge::bsp::kUnitM;
  }
  return ge::bsp::line_clear(scene.map, a, b);
}

// Whether a fire within reach of `at` has nothing but air before it.
bool faces_fire(const ba::Scene& scene, const ba::FireLook& look, const double at[3]) {
  for (const ba::PointLight& l : scene.lights) {
    if (l.fire == ba::Fire::none) continue;
    double gas[3];
    ba::fire_middle(l, look.bonfires, gas);
    if (away2(gas, at) < 2 * kByFireM * kByFireM && open_air(scene, at, gas)) return true;
  }
  return false;
}

void follow(PassingFlames& s, const ba::Scene& scene, const ba::FireLook& look, const FigureBox& f,
            double dt, double t_s) {
  const uint32_t id = uint32_t(f.entity) * 2 + (f.crate ? 1 : 0);
  double place[3];
  for (int k = 0; k < 3; ++k) place[k] = f.placed ? f.place[k] : (f.lo[k] + f.hi[k]) / 2;
  if (!by_fire(scene, place)) return;
  auto track = std::find_if(s.tracks.begin(), s.tracks.end(),
                            [&](const PassingFlames::Track& k) { return k.id == id; });
  if (track == s.tracks.end()) {
    const std::optional<gw::Body> body = air_body(f);
    if (!body) return;
    PassingFlames::Track fresh{.id = id, .body = *body};
    std::copy(place, place + 3, fresh.place);
    fresh.up = (f.lo[1] + f.hi[1]) / 2 - place[1];
    fresh.seen = true;
    s.tracks.push_back(fresh);
    return;
  }
  if (track->seen) return;  // drawn twice
  track->seen = true;
  double v[3], fast2 = 0;
  for (int k = 0; k < 3; ++k) {
    v[k] = (place[k] - track->place[k]) / dt;
    fast2 += v[k] * v[k];
    track->place[k] = place[k];
  }
  if (fast2 > kFastestMs * kFastestMs) {
    track->runs = false;
    return;
  }
  const double take = track->runs ? 1 - std::exp(-dt / kSmoothS) : 1;
  for (int k = 0; k < 3; ++k) track->v[k] += (v[k] - track->v[k]) * take;
  track->runs = true;
  const double still[3] = {0, 0, 0};
  if (away2(track->v, still) < kStillMs * kStillMs) return;
  const double middle[3] = {place[0], place[1] + track->up, place[2]};
  if (!faces_fire(scene, look, middle)) return;
  gw::pass_body(s.air, id, track->body, middle, track->v, t_s);
}

struct Asked {
  const PassingFlames* s;
  const ba::Scene* scene;
  double t;
};

// The air at the middle of a flame: the passers' and the blasts'.
void air_at(const void* ctx, const double at[3], double out[3]) {
  const Asked& q = *static_cast<const Asked*>(ctx);
  const gw::Air w = gw::passing_at(q.s->air, at[0], at[1], at[2], q.t);
  out[0] = w.x, out[1] = w.y, out[2] = w.z;
  for (const PassingFlames::Burst& b : q.s->bursts) {
    if (away2(b.at, at) > kBlastWindM * kBlastWindM) continue;
    gw::Source blast;
    blast.kind = gw::SourceKind::blast;
    blast.x = b.at[0], blast.y = b.at[1], blast.z = b.at[2];
    blast.radius = 1;
    blast.strength = kBlastWind;
    blast.t0 = b.t;
    const gw::Air a = gw::source_at(blast, at[0], at[1], at[2], q.t);
    if (std::fabs(a.x) + std::fabs(a.z) < gw::kPassingLeast) continue;
    if (!open_air(*q.scene, b.at, at)) continue;
    out[0] += a.x, out[1] += a.y, out[2] += a.z;
  }
  const double most = std::hypot(out[0], out[2]);
  if (most > kMostFlameWind)
    for (int k = 0; k < 3; ++k) out[k] *= kMostFlameWind / most;
}

}  // namespace

bool by_fire(const ba::Scene& scene, const double at[3]) {
  for (const ba::PointLight& l : scene.lights)
    if (l.fire != ba::Fire::none && away2(l.pos, at) < kByFireM * kByFireM) return true;
  return false;
}

std::optional<gw::Body> air_body(const FigureBox& f) {
  if (!f.matter || *f.matter == ge::water::Matter::energy) return std::nullopt;
  if (f.player) return kPerson;
  std::array<double, 3> side;
  for (size_t k = 0; k < 3; ++k) side[k] = std::max(double{f.hi[k]} - double{f.lo[k]}, 0.0);
  const double tall = side[1];
  std::sort(side.begin(), side.end());
  if (f.crate || *f.matter != ge::water::Matter::flesh || side[2] < 0.7) {
    // As a ball as thick as it is, not as long: a rocket flies nose first.
    const double r = std::sqrt(side[0] * side[1]) / 2;
    if (r < kLeastBall) return std::nullopt;
    return gw::ball_body(r);
  }
  const double size = std::cbrt(side[0] * side[1] * side[2]) / kPersonM;
  gw::Body b;
  b.radius = kPerson.radius * size;
  b.half_height = std::max(tall / 2 - b.radius, 0.0);
  b.drag_m2 = kPerson.drag_m2 * size * size;
  return b;
}

void pass_flames(PassingFlames& s, const ba::Scene& scene, const ba::FireLook& look,
                 std::span<const FigureBox> figures, std::span<const LiquidStrike> strikes,
                 double t_s) {
  const double dt = t_s - s.t;
  if (dt == 0) return;
  if (dt < 0) s = {};
  const bool runs = dt > 0 && dt <= kGapS;
  s.t = t_s;
  if (!runs) s.tracks.clear();
  for (PassingFlames::Track& k : s.tracks) k.seen = false;
  for (const FigureBox& f : figures) follow(s, scene, look, f, dt, t_s);
  std::erase_if(s.tracks, [](const PassingFlames::Track& k) { return !k.seen; });
  std::erase_if(s.bursts, [&](const PassingFlames::Burst& b) { return t_s - b.t > kBlastFreshS; });
  for (const LiquidStrike& k : strikes) {
    if (!k.blast) continue;
    const bool told = std::any_of(s.bursts.begin(), s.bursts.end(),
                                  [&](const PassingFlames::Burst& b) { return b.key == k.key; });
    if (told) continue;
    s.bursts.push_back({k.key, {k.to[0], k.to[1], k.to[2]}, t_s});
  }
  if (!s.air.paths.empty()) gw::settle(s.air, t_s);
  if (s.air.paths.empty() && s.bursts.empty() && s.bends.empty()) return;
  const Asked asked{&s, &scene, t_s};
  ba::bend_fires(scene, look, air_at, &asked, std::clamp(dt, 0.0, kGapS), s.bends);
}

}  // namespace shooters_edge::client
