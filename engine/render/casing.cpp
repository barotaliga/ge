// A spent case's looks, and its flight solved through the game's world.
//
// ge:summary Spent case looks and the flight solver: drag arcs, bounces, the slide to a stop
// ge:keywords render casing looks brass hull solver arcs trace bounce slide ledge fly_casing
// ge:skill render
// ge:test tests/render_casing_test.cpp
#include "render/casing.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace ge::render {

namespace {

constexpr std::array<CasingLook, 5> kLooks{{
    {.id = "case.pistol", .length_m = 0.024f, .radius_m = 0.0058f, .rim = 1.04f},
    {.id = "case.rifle",
     .length_m = 0.058f,
     .radius_m = 0.0066f,
     .rim = 1.05f,
     .neck = 0.68f,
     .neck_at = 0.74f},
    {.id = "case.heavy",
     .length_m = 0.099f,
     .radius_m = 0.0102f,
     .rim = 1.06f,
     .neck = 0.68f,
     .neck_at = 0.76f,
     .restitution = 0.34f},
    {.id = "case.shell",
     .length_m = 0.066f,
     .radius_m = 0.0102f,
     .rim = 1.1f,
     .base = 0.26f,
     .restitution = 0.3f,
     .friction = 0.35f,
     .slide_mps2 = 4},
    {.id = "case.steel",
     .length_m = 0.058f,
     .radius_m = 0.0066f,
     .rim = 1.05f,
     .neck = 0.68f,
     .neck_at = 0.74f,
     .metal = {0.52f, 0.5f, 0.46f}},
}};

constexpr double kGravity = 9.81;
constexpr double kAirTau = 2.4, kWaterTau = 0.055;  // s
constexpr double kStep = 1.0 / 30;                  // the traces' chords, s
constexpr double kFlyS = 4;                         // let go if it has met no floor by then
constexpr double kFloorUp = 0.7;
constexpr double kHeard = 0.45;  // m/s into the surface: slower makes no sound and no bounce
constexpr double kStopped = 0.05;

struct V {
  double x = 0, y = 0, z = 0;
};
V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V operator*(V a, double k) { return {a.x * k, a.y * k, a.z * k}; }
double dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
double len(V a) { return std::sqrt(dot(a, a)); }
V unit(V a, V none) {
  const double l = len(a);
  return l > 1e-9 ? a * (1 / l) : none;
}
V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
V vec(const double a[3]) { return {a[0], a[1], a[2]}; }
V vec(const float a[3]) { return {a[0], a[1], a[2]}; }
void put(float o[3], V a) {
  o[0] = static_cast<float>(a.x);
  o[1] = static_cast<float>(a.y);
  o[2] = static_cast<float>(a.z);
}
void put(double o[3], V a) {
  o[0] = a.x;
  o[1] = a.y;
  o[2] = a.z;
}

double dealt(uint32_t seed, uint32_t salt) {
  uint32_t x = (seed ^ salt) * 747796405u + 2891336453u;
  x = ((x >> ((x >> 28u) + 4u)) ^ x) * 277803737u;
  return static_cast<double>(((x >> 22u) ^ x) & 0xffffu) / 65535.0;
}

// The fall with drag: where, and how fast.
V fall(V p, V v, double tau, double t) {
  const V steady{0, -kGravity * tau, 0};
  return p + (v - steady) * (tau * (1 - std::exp(-t / tau))) + steady * t;
}
V falling(V v, double tau, double t) {
  const V steady{0, -kGravity * tau, 0};
  return steady + (v - steady) * std::exp(-t / tau);
}
V turned(V a, V axis, double by) {
  const double c = std::cos(by), s = std::sin(by);
  return a * c + cross(axis, a) * s + axis * (dot(axis, a) * (1 - c));
}

struct World {
  CasingTrace trace;
  void* world;
  bool operator()(V from, V to, CasingTouch& touch) const {
    double a[3], b[3];
    put(a, from);
    put(b, to);
    return trace != nullptr && trace(world, a, b, touch);
  }
};

}  // namespace

std::span<const CasingLook> casing_looks() { return kLooks; }

const CasingLook* casing_look(std::string_view id) {
  for (const CasingLook& l : kLooks) {
    if (l.id == id) return &l;
  }
  return nullptr;
}

CasingFlight fly_casing(const CasingThrow& t, CasingTrace trace, void* world, double epoch) {
  const CasingLook& look = t.look != nullptr ? *t.look : kLooks[0];
  const World meets{trace, world};
  const double tau = t.wet ? kWaterTau : kAirTau;
  const double radius = look.radius_m * t.scale;
  CasingFlight f;
  GpuCasing& g = f.record;
  g = {};
  V p = vec(t.at), v = vec(t.vel);
  V way = unit(vec(t.way), {1, 0, 0});
  V axis = unit(vec(t.spin), {0, 1, 0});
  double rate = len(vec(t.spin)) * (t.wet ? 0.15 : 1.0);
  double at_s = 0;
  uint32_t n = 0;
  bool lies = false;

  while (n < kCasingArcs - 1 && at_s < kFlyS) {
    GpuCasingArc& a = g.arcs[n++];
    put(a.p, p);
    a.from_s = static_cast<float>(at_s);
    put(a.v, v);
    a.rate = static_cast<float>(rate);
    put(a.way, way);
    put(a.axis, axis);
    // Chord by chord until it meets something.
    CasingTouch touch;
    bool met = false;
    double s = 0;
    V was = p;
    while (at_s + s < kFlyS) {
      const V next = fall(p, v, tau, s + kStep);
      const V along = next - was;
      const double l = len(along);
      const V dir = unit(along, {0, -1, 0});
      if (meets(was, next + dir * radius, touch)) {
        s += kStep * std::clamp((len(vec(touch.at) - was) - radius) / std::max(l, 1e-9), 0.0, 1.0);
        met = true;
        break;
      }
      was = next;
      s += kStep;
    }
    at_s += s;
    if (!met) break;
    const V hit = falling(v, tau, s);
    V normal = unit(vec(touch.normal), {0, 1, 0});
    if (dot(normal, hit) > 0) normal = normal * -1;
    way = turned(way, axis, rate * s);
    p = vec(touch.at) + normal * radius;
    const double into = -dot(hit, normal);
    const V along = hit + normal * into;
    const bool floor = normal.y >= kFloorUp;
    a.floor_x = static_cast<float>(normal.x);
    a.floor_z = static_cast<float>(normal.z);
    if (into >= kHeard && f.landing_count < kCasingArcs) {
      CasingLanding& heard = f.landings[f.landing_count++];
      heard.at_s = t.born_s + at_s;
      put(heard.at, p);
      heard.speed = into;
      heard.face = touch.face;
      heard.bounce = f.landing_count;
    }
    if (floor && (into < kHeard || n == kCasingArcs - 1)) {
      // THE SLIDE: laid along the floor, stopping short of a wall and of an edge.
      GpuCasingArc& last = g.arcs[n++];
      V go = along;
      double speed = len(go);
      double far = speed * speed / (2 * look.slide_mps2);
      const V dir = unit(go, {1, 0, 0});
      CasingTouch other;
      if (far > 1e-4 && meets(p, p + dir * (far + radius), other))
        far = std::max(len(vec(other.at) - p) - radius, 0.0);
      for (int k = 0; k < 4 && far > 1e-3; ++k) {
        const V end = p + dir * far;
        if (meets(end, end - normal * (radius * 2 + 0.02), other)) break;
        far = k == 3 ? 0 : far * 0.5;
      }
      if (speed < kStopped || far < 1e-3) speed = far = 0;
      go = dir * speed;
      const double lasts = speed > 0 ? 2 * far / speed : 0;
      put(last.p, p);
      last.from_s = static_cast<float>(at_s);
      put(last.v, go);
      last.rate = static_cast<float>(lasts);
      put(last.way, way);
      const V down = unit(way - normal * dot(way, normal), cross(normal, {0.31, 0.2, 0.93}));
      put(last.axis, unit(down, {1, 0, 0}));  // the way it comes to lie
      last.floor_x = static_cast<float>(normal.x);
      last.floor_z = static_cast<float>(normal.z);
      f.still_s = t.born_s + at_s + lasts;
      lies = true;
      break;
    }
    v = along * (1 - look.friction) + normal * (std::max(into, 0.15) * look.restitution);
    // The blow deals it a new tumble: end over end mostly, faster off a harder one.
    const V dealt_axis{dealt(t.seed, 31 * n) - 0.5, 0.6 * (dealt(t.seed, 31 * n + 1) - 0.5),
                       dealt(t.seed, 31 * n + 2) - 0.5};
    axis = unit(cross(way, unit(dealt_axis, {0, 0, 1})), {0, 0, 1});
    rate = std::min(rate * 0.45 + into * (9 + 14 * dealt(t.seed, 31 * n + 3)), 75.0) *
           (t.wet ? 0.12 : 1.0);
  }

  if (!lies) f.still_s = t.born_s + at_s;
  g.arc_count = n | (lies ? 0u : kCasingFalls);
  g.over = static_cast<float>(f.still_s - t.born_s + (lies ? t.life_s : 0));
  g.born = static_cast<float>(t.born_s - epoch);
  g.tau_s = static_cast<float>(tau);
  V to = vec(t.toward);
  const double share = std::clamp(len(to), 0.35, 0.85);
  put(g.to, unit(to, {0.35, 0.88, 0.32}));
  g.share = static_cast<float>(share);
  for (int k = 0; k < 3; ++k) {
    g.light[k] = t.light[k];
    g.metal[k] = look.metal[k];
    g.hull[k] = look.hull[k];
  }
  g.length_m = look.length_m * t.scale;
  g.radius_m = static_cast<float>(radius);
  g.rim = look.rim;
  g.neck = look.neck;
  g.neck_at = look.neck_at;
  g.base = look.base;
  return f;
}

void casing_at(const GpuCasing& c, double age_s, double at[3], double way[3]) {
  const uint32_t n = c.arc_count & 0xffu;
  uint32_t k = 0;
  while (k + 1 < n && age_s >= c.arcs[k + 1].from_s) ++k;
  const GpuCasingArc& a = c.arcs[k];
  const double s = std::max(age_s - a.from_s, 0.0);
  if (k + 1 == n && (c.arc_count & kCasingFalls) == 0) {
    const double lasts = a.rate, u = std::min(s, lasts);
    put(at, vec(a.p) + vec(a.v) * (lasts > 0 ? u - u * u / (2 * lasts) : 0));
    const double x = std::clamp(s / 0.09, 0.0, 1.0);
    put(way, unit(vec(a.way) * (1 - x) + vec(a.axis) * x, vec(a.axis)));
    return;
  }
  put(at, fall(vec(a.p), vec(a.v), c.tau_s, s));
  put(way, turned(vec(a.way), vec(a.axis), a.rate * s));
}

}  // namespace ge::render
