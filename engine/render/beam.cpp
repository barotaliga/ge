// The beam's presets and knobs, its level by strike, the channel's walk, its lights and burns.
//
// ge:summary Lightning beam definitions: presets, knobs, level, channel walk, lights, burns
// ge:keywords render beam lightning presets knobs strike channel walk fork lights burns ember
// ge:skill render
// ge:test tests/render_beam_test.cpp
#include "render/beam.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/prng.hpp"

namespace ge::render {

namespace {

namespace libm = core::libm;
constexpr double kTau = 6.28318530717958647692;
// No fork leaves the channel this near its source: by the eye a short fork fills the view.
constexpr double kForkFrom = 1.5;
// A hit that moved further than this between two frames jumped (to another wall): a new line.
constexpr double kLineJumpM = 2.5;
// A hit that stays within this of where it came to rest is held still.
constexpr double kStillM = 0.05;
// A line finished at its face's edge (`finish`): laid on to it once it is this far short.
constexpr double kFinishM = 0.01;
// The light at the hit stands this far off the surface.
constexpr double kHitLampM = 0.45;
// A finger's joints, and how far off the surface it runs.
constexpr int kFingerSteps = 4;
constexpr double kFingerLiftM = 0.012;

// A stream for one draw site: the shot's seed, the strike and a purpose mixed into one seed.
core::Rng stream(uint32_t seed, int64_t strike, uint32_t purpose) {
  uint32_t h = seed * 0x9e3779b1u;
  h ^= static_cast<uint32_t>(strike) * 0x85ebca77u + 0x165667b1u;
  h ^= static_cast<uint32_t>(static_cast<uint64_t>(strike) >> 32) * 0xc2b2ae3du;
  h ^= purpose * 0x27d4eb2fu;
  h ^= h >> 15;
  h *= 0x2c1b3c6du;
  h ^= h >> 12;
  return core::make_rng(h);
}

double kick(core::Rng& r) { return core::next(r) * 2 - 1; }

struct Frame3 {
  double dir[3], u[3], v[3];
  double len;
};

// The beam's axis and two directions across it, the same way every time.
bool axis_of(const BeamShot& shot, Frame3& f) {
  double d[3];
  for (int k = 0; k < 3; ++k) d[k] = shot.to[k] - shot.from[k];
  f.len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
  if (f.len < 1e-3) return false;
  for (int k = 0; k < 3; ++k) f.dir[k] = d[k] / f.len;
  const double up[3] = {0, 1, 0}, side[3] = {1, 0, 0};
  const double* a = std::abs(f.dir[1]) > 0.9 ? side : up;
  f.u[0] = a[1] * f.dir[2] - a[2] * f.dir[1];
  f.u[1] = a[2] * f.dir[0] - a[0] * f.dir[2];
  f.u[2] = a[0] * f.dir[1] - a[1] * f.dir[0];
  const double n = std::sqrt(f.u[0] * f.u[0] + f.u[1] * f.u[1] + f.u[2] * f.u[2]);
  for (double& c : f.u) c /= n;
  f.v[0] = f.dir[1] * f.u[2] - f.dir[2] * f.u[1];
  f.v[1] = f.dir[2] * f.u[0] - f.dir[0] * f.u[2];
  f.v[2] = f.dir[0] * f.u[1] - f.dir[1] * f.u[0];
  return true;
}

bool push(BeamShape& out, const float a[3], const float b[3], float wa, float wb, float glow,
          float sa, float sb, float cool = 0) {
  if (out.count >= kMaxBeamSegments) return false;
  BeamSegment& s = out.seg[out.count++];
  for (int k = 0; k < 3; ++k) {
    s.a[k] = a[k];
    s.b[k] = b[k];
  }
  s.width_a = wa;
  s.width_b = wb;
  s.glow = glow;
  s.s_a = sa;
  s.s_b = sb;
  s.cool = cool;
  return true;
}

// A fork off point `p` (relative to the origin) at `s` along the beam: a short walk heading off
// the beam's way and out to one side, thinning and dimming to its tip.
void fork_from(const BeamLook& look, const Frame3& f, const float p[3], float s, float width,
               core::Rng& r, BeamShape& out) {
  const double ang = core::next(r) * kTau;
  const double ca = libm::cos(ang), sa = libm::sin(ang);
  double head[3];
  for (int k = 0; k < 3; ++k) head[k] = f.dir[k] * 0.55 + (f.u[k] * ca + f.v[k] * sa) * 0.85;
  const double hn = std::sqrt(head[0] * head[0] + head[1] * head[1] + head[2] * head[2]);
  const double step = std::max(0.05, look.step_m * 0.45);
  const int steps = std::clamp(static_cast<int>(std::ceil(look.fork_m / step)), 2, 12);
  float at[3] = {p[0], p[1], p[2]};
  for (int i = 1; i <= steps; ++i) {
    double next[3];
    for (int k = 0; k < 3; ++k) {
      const double ku = kick(r), kv = kick(r), kd = kick(r);
      next[k] =
          at[k] + (head[k] / hn) * step + (f.u[k] * ku + f.v[k] * kv + f.dir[k] * kd) * step * 0.6;
    }
    const float b[3] = {static_cast<float>(next[0]), static_cast<float>(next[1]),
                        static_cast<float>(next[2])};
    const float t0 = static_cast<float>(i - 1) / static_cast<float>(steps);
    const float t1 = static_cast<float>(i) / static_cast<float>(steps);
    if (!push(out, at, b, width * (1 - 0.7f * t0), width * (1 - 0.7f * t1), 0.55f * (1 - t0),
              s + static_cast<float>(step) * static_cast<float>(i - 1),
              s + static_cast<float>(step) * static_cast<float>(i))) {
      return;
    }
    for (int k = 0; k < 3; ++k) at[k] = b[k];
  }
}

// One strike's channel along the beam, as it stood at `t_s`: `cool` 0 the one struck now, with its
// forks; above, a path it left.
void strike_channel(const BeamLook& look, const BeamShot& shot, const Frame3& f, int64_t strike,
                    double t_s, float cool, BeamShape& out) {
  const double step = std::max(0.05, static_cast<double>(look.step_m));
  const int n = std::max(2, static_cast<int>(std::ceil(f.len / step)));
  const double ds = f.len / n;
  const int fils = std::clamp(static_cast<int>(std::lround(look.filaments)), 1, kBeamFilaments);
  // Several filaments share the beam's light: each a little thinner, the glow theirs together.
  const float width = fils > 1 ? 0.75f : 1.0f;
  // The ends ease in over this far, so the channel leaves the source and lands on the hit.
  const double ease = std::min(f.len * 0.5, 1.5 * step);
  const double spin = static_cast<double>(look.spin_hz) * (t_s - shot.born_s);
  for (int fil = 0; fil < fils; ++fil) {
    core::Rng r = stream(shot.seed, strike, 16 + static_cast<uint32_t>(fil));
    const double phase = kTau * fil / fils;
    double ox = 0, oy = 0;
    float prev[3] = {0, 0, 0};
    for (int i = 1; i <= n; ++i) {
      const double s = ds * i;
      ox = (ox + kick(r) * look.wander * ds) * (1 - look.pull);
      oy = (oy + kick(r) * look.wander * ds) * (1 - look.pull);
      const double e = i == n ? 0 : std::min(1.0, std::min(s, f.len - s) / std::max(ease, 1e-6));
      double hx = 0, hy = 0;
      if (look.braid_m > 0) {  // one filament winds round the axis too: a coil
        const double a = kTau * (look.twist * s + spin) + phase;
        hx = look.braid_m * libm::cos(a);
        hy = look.braid_m * libm::sin(a);
      }
      float p[3];
      for (int k = 0; k < 3; ++k) {
        p[k] = static_cast<float>(f.dir[k] * s + f.u[k] * (ox + hx) * e + f.v[k] * (oy + hy) * e);
      }
      if (!push(out, prev, p, width, width, 1.0f, static_cast<float>(s - ds), static_cast<float>(s),
                cool)) {
        return;
      }
      if (i < n - 1 && s > kForkFrom && core::chance(r, look.fork_chance) && cool == 0) {
        // Its own stream, so a path gone cold keeps the shape it had without its forks.
        core::Rng own = stream(shot.seed, strike, 64 + static_cast<uint32_t>(fil * 1024 + i));
        fork_from(look, f, p, static_cast<float>(s), width * 0.6f, own, out);
      }
      for (int k = 0; k < 3; ++k) prev[k] = p[k];
    }
  }
}

// The fingers that run out from the hit over the surface it lands on.
void crawl_from(const BeamLook& look, const BeamShot& shot, const Frame3& f, BeamShape& out) {
  const int fingers = std::clamp(static_cast<int>(std::lround(look.crawl)), 0, kBeamFingers);
  if (fingers == 0 || look.crawl_m <= 0) return;
  // Two directions in the face's plane.
  const double* n = shot.normal;
  const double up[3] = {0, 1, 0}, side[3] = {1, 0, 0};
  const double* a = std::abs(n[1]) > 0.9 ? side : up;
  double u[3] = {a[1] * n[2] - a[2] * n[1], a[2] * n[0] - a[0] * n[2], a[0] * n[1] - a[1] * n[0]};
  const double un = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
  if (un < 1e-6) return;
  for (double& c : u) c /= un;
  const double v[3] = {n[1] * u[2] - n[2] * u[1], n[2] * u[0] - n[0] * u[2],
                       n[0] * u[1] - n[1] * u[0]};
  core::Rng r = stream(shot.seed, out.strike, 40);
  const double turn = core::next(r);
  for (int i = 0; i < fingers; ++i) {
    // Spread round the hit, each its own reach: a few long, most short.
    double way = kTau * (turn + (i + 0.7 * kick(r)) / fingers);
    const double q = core::next(r);
    const double reach = look.crawl_m * (0.35 + 0.65 * q * q);
    const double step = reach / kFingerSteps;
    float at[3];
    for (int k = 0; k < 3; ++k) at[k] = static_cast<float>(f.dir[k] * f.len + n[k] * kFingerLiftM);
    for (int j = 0; j < kFingerSteps; ++j) {
      way += 0.9 * kick(r);
      const double cu = libm::cos(way) * step, cv = libm::sin(way) * step;
      const float b[3] = {static_cast<float>(at[0] + u[0] * cu + v[0] * cv),
                          static_cast<float>(at[1] + u[1] * cu + v[1] * cv),
                          static_cast<float>(at[2] + u[2] * cu + v[2] * cv)};
      const float t0 = static_cast<float>(j) / kFingerSteps;
      const float t1 = static_cast<float>(j + 1) / kFingerSteps;
      const float s = static_cast<float>(f.len + step * j);
      if (!push(out, at, b, 0.5f * (1 - 0.7f * t0), 0.5f * (1 - 0.7f * t1), 0.7f * (1 - 0.8f * t0),
                s, s + static_cast<float>(step))) {
        return;
      }
      for (int k = 0; k < 3; ++k) at[k] = b[k];
    }
  }
}

}  // namespace

std::string_view beam_look_name(int index) {
  static constexpr std::string_view kNames[kBeamLooks] = {"arc", "bolt", "braid"};
  return index >= 0 && index < kBeamLooks ? kNames[index] : std::string_view{};
}

bool beam_look(std::string_view name, BeamLook& out) {
  BeamLook l;  // the defaults are the arc
  if (name == "arc") {
    l.step_m = 0.8f;  // the crinkle draws what is finer
    l.wander = 0.12f;
    l.crinkle_m = 0.028f;
    l.pull = 0.5f;
    l.fork_chance = 0.03f;
    l.fork_m = 0.25f;
    l.strike_hz = 30;
    l.core_m = 0.06f;
    l.glow_m = 0.26f;
    l.glow_cd = 120;
    l.flicker = 0.25f;
    l.shimmer = 0.4f;
  } else if (name == "bolt") {
    l.step_m = 0.4f;
    l.wander = 0.45f;
    l.pull = 0.32f;
    l.fork_chance = 0.06f;
    l.fork_m = 0.6f;
    l.strike_hz = 14;
    l.crinkle_m = 0.05f;
    l.afterglow_s = 0.12f;
    l.crawl = 8;
    l.crawl_m = 0.6f;
    l.core_m = 0.04f;
    l.glow_m = 0.22f;
    l.core_cd = 9e4f;
    l.glow_cd = 100;
    l.core_rgb[0] = 0.92f;
    l.core_rgb[1] = 0.92f;
    l.core_rgb[2] = 1.0f;
    l.glow_rgb[0] = 0.6f;
    l.glow_rgb[1] = 0.55f;
    l.glow_rgb[2] = 1.0f;
    l.flash = 1.4f;
    l.flash_s = 0.02f;
    l.flicker = 0.45f;
    l.shimmer = 0.2f;
    l.light_rgb[0] = 0.7f;
    l.light_rgb[1] = 0.68f;
    l.light_rgb[2] = 1.0f;
  } else if (name == "braid") {
    l.step_m = 0.12f;  // fine enough for the helix: a quarter turn takes three steps
    l.wander = 0.16f;
    l.pull = 0.25f;
    l.filaments = 3;
    l.braid_m = 0.05f;
    l.twist = 0.7f;
    l.spin_hz = 2.5f;
    l.fork_chance = 0.01f;
    l.fork_m = 0.35f;
    l.strike_hz = 40;
    l.crinkle_m = 0.012f;
    l.afterglow_s = 0;  // the rope is its own motion
    l.crawl = 5;
    l.core_m = 0.022f;
    l.glow_m = 0.3f;
    l.core_cd = 5e4f;
    l.glow_cd = 110;
    l.core_rgb[0] = 0.8f;
    l.core_rgb[1] = 0.95f;
    l.core_rgb[2] = 1.0f;
    l.glow_rgb[0] = 0.3f;
    l.glow_rgb[1] = 0.65f;
    l.glow_rgb[2] = 1.0f;
    l.flicker = 0.2f;
    l.shimmer = 0.55f;
    l.light_rgb[0] = 0.45f;
    l.light_rgb[1] = 0.75f;
    l.light_rgb[2] = 1.0f;
  } else {
    return false;
  }
  out = l;
  return true;
}

BeamLook wet_beam(const BeamLook& dry) {
  BeamLook l = dry;
  l.core_m *= 0.7f;
  l.glow_m *= 2.4f;
  l.core_cd *= 0.5f;
  l.core_keys *= 0.5f;
  l.glow_cd *= 1.6f;
  l.glow_keys *= 1.6f;
  const float glow[3] = {0.25f, 0.75f, 0.95f};
  for (int k = 0; k < 3; ++k) {
    l.glow_rgb[k] = glow[k];
    l.light_rgb[k] = 0.5f * (l.light_rgb[k] + glow[k]);
  }
  l.fork_chance = std::min(0.5f, dry.fork_chance * 6 + 0.12f);
  l.fork_m *= 1.6f;
  l.crinkle_m *= 1.5f;
  l.crawl = std::min(static_cast<float>(kBeamFingers), dry.crawl * 1.5f);
  l.crawl_m *= 1.5f;
  l.afterglow_s *= 0.4f;  // water takes the heat at once
  l.ember_s *= 0.15f;
  return l;
}

const BeamKnob* beam_knobs() {
  static constexpr BeamKnob kKnobs[kBeamKnobs] = {
      {"step_m", &BeamLook::step_m, 0.05f, 4},
      {"wander", &BeamLook::wander, 0, 2},
      {"pull", &BeamLook::pull, 0, 1},
      {"filaments", &BeamLook::filaments, 1, kBeamFilaments},
      {"braid_m", &BeamLook::braid_m, 0, 1},
      {"twist", &BeamLook::twist, 0, 10},
      {"spin_hz", &BeamLook::spin_hz, -20, 20},
      {"fork_chance", &BeamLook::fork_chance, 0, 0.5f},
      {"fork_m", &BeamLook::fork_m, 0.1f, 5},
      {"strike_hz", &BeamLook::strike_hz, 0, 120},
      {"crinkle_m", &BeamLook::crinkle_m, 0, 0.5f},
      {"afterglow_s", &BeamLook::afterglow_s, 0, 1},
      {"crawl", &BeamLook::crawl, 0, static_cast<float>(kBeamFingers)},
      {"crawl_m", &BeamLook::crawl_m, 0, 3},
      {"core_m", &BeamLook::core_m, 0.002f, 0.5f},
      {"glow_m", &BeamLook::glow_m, 0.01f, 3},
      {"core_cd", &BeamLook::core_cd, 0, 1e7f},
      {"glow_cd", &BeamLook::glow_cd, 0, 1e6f},
      {"core_keys", &BeamLook::core_keys, 0, 1000},
      {"glow_keys", &BeamLook::glow_keys, 0, 100},
      {"flash", &BeamLook::flash, 0, 4},
      {"flash_s", &BeamLook::flash_s, 0.001f, 0.2f},
      {"flicker", &BeamLook::flicker, 0, 1},
      {"shimmer", &BeamLook::shimmer, 0, 1},
      {"attack_s", &BeamLook::attack_s, 0.001f, 1},
      {"release_s", &BeamLook::release_s, 0.001f, 2},
      {"light_cd", &BeamLook::light_cd, 0, 1e6f},
      {"light_every_m", &BeamLook::light_every_m, 0.5f, 50},
      {"hit_cd", &BeamLook::hit_cd, 0, 1e6f},
      {"root_cd", &BeamLook::root_cd, 0, 1e6f},
      {"line_m", &BeamLook::line_m, 0.01f, 1},
      {"line_piece_m", &BeamLook::line_piece_m, 0.02f, 2},
      {"line_most_m", &BeamLook::line_most_m, 0.05f, 4},
      {"melt_after_s", &BeamLook::melt_after_s, 0, 5},
      {"melt_every_s", &BeamLook::melt_every_s, 0.01f, 2},
      {"melt_m", &BeamLook::melt_m, 0.02f, 2},
      {"melt_most_m", &BeamLook::melt_most_m, 0.02f, 4},
      {"melt_grow_s", &BeamLook::melt_grow_s, 0.05f, 30},
      {"ember_s", &BeamLook::ember_s, 0, 20},
      {"ember_cd", &BeamLook::ember_cd, 0, 1e5f},
  };
  return kKnobs;
}

bool set_beam_knob(BeamLook& look, std::string_view name, float value) {
  const BeamKnob* k = beam_knobs();
  for (int i = 0; i < kBeamKnobs; ++i) {
    if (k[i].name == name) {
      look.*(k[i].field) = std::clamp(value, k[i].lo, k[i].hi);
      return true;
    }
  }
  return false;
}

int64_t beam_strike(const BeamLook& look, const BeamShot& shot, double t_s) {
  if (look.strike_hz <= 0 || t_s <= shot.born_s) return 0;
  return static_cast<int64_t>(std::floor((t_s - shot.born_s) * look.strike_hz));
}

float beam_level(const BeamLook& look, const BeamShot& shot, double t_s) {
  if (t_s < shot.born_s) return 0;
  const double age = t_s - shot.born_s;
  double level = std::min(1.0, age / std::max(1e-4, static_cast<double>(look.attack_s)));
  if (shot.end_s >= 0 && t_s > shot.end_s) {
    const double gone = (t_s - shot.end_s) / std::max(1e-4, static_cast<double>(look.release_s));
    if (gone >= 1) return 0;
    level *= (1 - gone) * (1 - gone);
  }
  const int64_t k = beam_strike(look, shot, t_s);
  core::Rng r = stream(shot.seed, k, 1);
  level *= 1 + look.flicker * kick(r);
  const double into = look.strike_hz > 0 ? age - static_cast<double>(k) / look.strike_hz : age;
  level *= 1 + look.flash * libm::exp(-into / std::max(1e-4, static_cast<double>(look.flash_s)));
  return static_cast<float>(std::max(0.0, level));
}

void build_beam(const BeamLook& look, const BeamShot& shot, double t_s, BeamShape& out) {
  out.count = out.main = 0;
  out.length_m = 0;
  for (int k = 0; k < 3; ++k) out.origin[k] = shot.from[k];
  out.level = beam_level(look, shot, t_s);
  out.strike = beam_strike(look, shot, t_s);
  Frame3 f;
  if (out.level <= 0 || !axis_of(shot, f)) return;
  out.length_m = f.len;
  strike_channel(look, shot, f, out.strike, t_s, 0, out);
  out.main = out.count;
  if (shot.lands) crawl_from(look, shot, f, out);
  // The paths it left, the last first: what goes when the segments run out is the coldest.
  if (look.strike_hz <= 0 || look.afterglow_s <= 0) return;
  for (int e = 1; e <= kBeamEchoes && e <= out.strike; ++e) {
    const double left = shot.born_s + static_cast<double>(out.strike - e + 1) / look.strike_hz;
    const double cool = (t_s - left) / look.afterglow_s;
    if (cool >= 1) break;
    strike_channel(look, shot, f, out.strike - e, left,
                   static_cast<float>(std::clamp(cool, 0.004, 0.996)), out);
  }
}

int beam_lights(const BeamLook& look, const BeamShot& shot, double t_s, LocalLight* out) {
  const float level = beam_level(look, shot, t_s);
  Frame3 f;
  if (level <= 0 || !axis_of(shot, f)) return 0;
  const int along =
      std::clamp(static_cast<int>(std::lround(f.len / std::max(0.5f, look.light_every_m))), 1,
                 kBeamLights - 2);
  auto lamp = [&](LocalLight& l, const double at[3], float cd, float radius, const float rgb[3]) {
    l = LocalLight{};
    for (int k = 0; k < 3; ++k) {
      l.position[k] = at[k];
      l.colour[k] = rgb[k];
    }
    l.candela = cd;
    l.radius_m = radius;
    // Its light falls to half a lux at the end of its reach.
    l.range_m = std::clamp(std::sqrt(cd / 0.5f), 2.0f, 40.0f);
    l.flicker = Flicker::steady;
  };
  int n = 0;
  if (look.root_cd > 0) {
    // The arc's root at the muzzle: what lights the thing that fires it.
    const double at[3] = {shot.from[0] + f.dir[0] * 0.06, shot.from[1] + f.dir[1] * 0.06,
                          shot.from[2] + f.dir[2] * 0.06};
    lamp(out[n++], at, look.root_cd * level, 0.05f, look.light_rgb);
  }
  const float share = look.light_cd * level / static_cast<float>(along);
  const float soft = static_cast<float>(f.len / along * 0.5);
  for (int i = 0; i < along; ++i) {
    const double s = f.len * (i + 0.5) / along;
    const double at[3] = {shot.from[0] + f.dir[0] * s, shot.from[1] + f.dir[1] * s,
                          shot.from[2] + f.dir[2] * s};
    lamp(out[n++], at, share, soft, look.light_rgb);
  }
  if (look.hit_cd > 0) {
    // Off the surface, so the room round the hit takes it and the wall is not burnt white, which
    // would hide the fingers and the burn on it.
    const double at[3] = {shot.to[0] + shot.normal[0] * kHitLampM,
                          shot.to[1] + shot.normal[1] * kHitLampM,
                          shot.to[2] + shot.normal[2] * kHitLampM};
    const float warm[3] = {0.5f + 0.5f * look.light_rgb[0], 0.5f + 0.5f * look.light_rgb[1],
                           0.5f + 0.5f * look.light_rgb[2]};
    lamp(out[n++], at, look.hit_cd * level, 0.1f, warm);
  }
  return n;
}

bool beam_burns(const BeamLook& look, const BeamShot& shot, double t_s, BurnTrail& trail,
                BeamBurn& out, bool finish) {
  if (t_s < shot.born_s || (shot.end_s >= 0 && t_s > shot.end_s)) return false;
  double d[3];
  double dist2 = 0, off = 0, same = 0;
  for (int k = 0; k < 3; ++k) {
    d[k] = shot.to[k] - trail.last_at[k];
    dist2 += d[k] * d[k];
    off += d[k] * shot.normal[k];
    same += shot.normal[k] * trail.last_n[k];
  }
  // First landing, or a jump off the face it was burning (another wall, round a corner, a ledge's
  // far side): the line starts again where it lands now.
  if (!trail.any || same < 0.95 || std::abs(off) > look.line_m || dist2 > kLineJumpM * kLineJumpM) {
    trail.any = true;
    for (int k = 0; k < 3; ++k) {
      trail.last_at[k] = trail.rest_at[k] = shot.to[k];
      trail.last_n[k] = shot.normal[k];
    }
    trail.still_s = t_s;
    trail.melt_s = -1;
    return false;
  }
  out = BeamBurn{};
  for (int k = 0; k < 3; ++k) out.normal[k] = shot.normal[k];
  out.born_s = t_s;
  const double dist = std::sqrt(dist2);
  // Still: the hit has stayed within kStillM of where it came to rest (a hand's shake); further,
  // it rests anew there.
  double moved2 = 0;
  for (int k = 0; k < 3; ++k)
    moved2 += (shot.to[k] - trail.rest_at[k]) * (shot.to[k] - trail.rest_at[k]);
  if (moved2 > kStillM * kStillM) {
    for (int k = 0; k < 3; ++k) trail.rest_at[k] = shot.to[k];
    trail.still_s = t_s;
    trail.melt_s = -1;
  }
  const bool settled = t_s - trail.still_s >= look.melt_after_s;
  // Settled short of a piece's length: the line is laid on to where it rests, the melt's place.
  if (dist >= look.line_piece_m || (settled && dist > 0.5 * look.line_m) ||
      (finish && dist > kFinishM)) {
    // A piece of line on toward the hit, at most `line_most_m` of it, each end reaching half its
    // width past its point so the next piece overlaps it.
    const double step = std::min(dist, static_cast<double>(look.line_most_m));
    core::Rng r = stream(shot.seed, trail.count, 7);
    for (int k = 0; k < 3; ++k) {
      const double end = trail.last_at[k] + d[k] * (step / dist);
      out.at[k] = 0.5 * (trail.last_at[k] + end);
      out.along[k] = d[k] / dist;
      trail.last_at[k] = end;
    }
    out.size_m = look.line_m * (0.9 + 0.2 * core::next(r));
    out.length_m = step + look.line_m;
    out.variant = static_cast<uint32_t>(core::next(r) * 1024);
    ++trail.count;
    return true;
  }
  // Held on the spot: after a moment the wall melts, the pool pressed again larger every so often.
  const double held = t_s - trail.still_s - look.melt_after_s;
  if (held < 0) return false;
  if (trail.melt_s >= 0 && t_s - trail.melt_s < look.melt_every_s) return false;
  if (trail.melt_s < 0) ++trail.melts;
  trail.melt_s = t_s;
  core::Rng r = stream(shot.seed, trail.melts, 11);  // one pool's own shape as it grows
  const double grow = std::clamp(held / std::max(look.melt_grow_s, 1e-3f), 0.0, 1.0);
  for (int k = 0; k < 3; ++k) out.at[k] = trail.last_at[k];
  out.size_m = look.melt_m + (look.melt_most_m - look.melt_m) * grow;
  out.spin_rad = core::next(r) * kTau;
  out.variant = static_cast<uint32_t>(core::next(r) * 1024);
  out.melt = trail.melts;
  return true;
}

float ember_level(const BeamLook& look, double age_s) {
  if (age_s < 0 || look.ember_s <= 0) return 0;
  const double x = age_s / look.ember_s;
  if (x >= 1) return 0;
  return static_cast<float>(look.ember_cd * (1 - x) * (1 - x) * (1 - x));
}

}  // namespace ge::render
