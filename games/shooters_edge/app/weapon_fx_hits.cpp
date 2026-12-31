// Shooter's Edge's enhanced hits (weapon_fx.hpp): a round's hit on a wall or a floor, blood's
// spray, a bolt's hit and its sparks' light, a shot's glow and glowing trail.
//
// ge:summary Shooter's Edge's enhanced hits: wall and floor hits, blood spray, bolt hits, shot
// ge:summary glows
// ge:keywords weapon-fx hit wall-hit floor blood-spray bolt-hit spark-light shot-glow glow-trail
// ge:skill render shooter
// ge:test tests/shooters_edge_weapon_fx_test.cpp
#include "shooters_edge/app/weapon_fx.hpp"

#include <algorithm>
#include <cmath>

#include "core/prng.hpp"
#include "shooters_edge/app/weapon_fx_internal.hpp"

namespace shooters_edge::effects {

using ge::core::Rng;
using gr::Particle;

using namespace detail::weapon_fx;

namespace {

constexpr double kBoltFullCd = 2500;  // a bolt light's candela at a level of 1
// The world's lights grow with the square of nearness, so a lamp on the wall burns it white and
// hides the bolt's fingers and its burn there: the landing's stands this far off the wall, back
// up the bolt, and a bolt shorter than kBoltFullM has less glowing air to light with.
constexpr double kBoltLandLampM = 1.5;
constexpr double kBoltFullM = 6;

}  // namespace

void blood_spray(const BloodHit& h, uint32_t seed, Particles* births) {
  if (births == nullptr) return;
  Rng r = ge::core::make_rng(seed ^ 0xb100d5u);
  double dir[3] = {h.dir[0], h.dir[1], h.dir[2]};
  const double dl = std::sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
  for (double& c : dir) c = dl > 1e-9 ? c / dl : 0;
  if (dl <= 1e-9) dir[1] = 1;
  // Across the blow, level: a blade's sweep goes this way.
  double side[3] = {-dir[2], 0, dir[0]};
  const double sl = std::sqrt(side[0] * side[0] + side[2] * side[2]);
  if (sl > 1e-6) {
    side[0] /= sl;
    side[2] /= sl;
  } else {
    side[0] = 1;
  }
  const bool lit = h.light[0] >= 0;
  constexpr float kSeen = 3.0f;  // as the walls' debris: a surface as the world pass shows it
  const float lum = 0.2126f * kBloodRgb[0] + 0.7152f * kBloodRgb[1] + 0.0722f * kBloodRgb[2];
  const auto colour = [&](Particle& q, float dark) {
    q.albedo = lum * dark;
    for (int i = 0; i < 3; ++i) q.tint[i] = kBloodRgb[i] / lum;
    q.floor_y = static_cast<float>(h.floor_y);
    if (!lit) return;
    for (int i = 0; i < 3; ++i) q.tint[i] = kBloodRgb[i] * dark * h.light[i] * kSeen;
    q.kelvin = -1;
    q.cool_s = 0;
  };
  // `n` drops along `axis` (unit) spread by `cone`, at `lo`..`hi` m/s, `size` m across at most.
  const double* from = h.at;  // where the drops being thrown leave the body
  // How many of `n` drops this much blood throws (none at 0, at least one of any above it).
  const auto many = [&](int n) {
    if (h.amount <= 0 || n <= 0) return 0;
    return std::max(1, static_cast<int>(std::lround(n * h.amount)));
  };
  const auto throw_drops = [&](const double axis[3], int n, double cone, double lo, double hi,
                               double size, float dark) {
    for (int i = 0, m = many(n); i < m; ++i) {
      double d[3];
      unit(r, d);
      for (int k = 0; k < 3; ++k) d[k] = axis[k] + cone * d[k];
      const double l = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
      for (double& c : d) c /= l > 1e-9 ? l : 1;
      Particle q = at(from);
      set_v(q, d, rnd(r, lo, hi));
      q.v[1] += float(rnd(r, 0.2, 0.9));  // a little up: it arcs before it falls
      q.life = float(rnd(r, 0.9, 1.6));
      q.size = float(size * rnd(r, 0.35, 1.0));
      q.fall = 1;
      q.drag = 0.25f;
      q.streak = 0.012f;
      q.opacity = 1;
      colour(q, dark);
      births->push_back(q);
    }
  };
  // The mist: fine drops that hang a moment where the blow went in.
  const auto mist = [&](const double axis[3], int n, double speed, float dark) {
    for (int i = 0, m = many(n); i < m; ++i) {
      double d[3];
      unit(r, d);
      for (int k = 0; k < 3; ++k) d[k] = 0.6 * axis[k] + d[k];
      Particle q = at(from);
      set_v(q, d, speed * rnd(r, 0.3, 1.0));
      q.life = float(rnd(r, 0.25, 0.55));
      q.size = float(rnd(r, 0.012, 0.03));
      q.fall = 0.35f;
      q.drag = 3.0f;
      q.grow = 0.06f;
      q.opacity = 0.55f;
      colour(q, dark);
      births->push_back(q);
    }
  };
  // The pour: drops let go at the wound with almost no speed, a little out from the body, that
  // run down it and fall.
  const auto pour = [&](int n, float dark) {
    for (int i = 0, m = many(n); i < m; ++i) {
      Particle q = at(from);
      const double back_x = rnd(r, 0.05, 0.25), off_x = rnd(r, -0.08, 0.08);
      const double down = rnd(r, 0.1, 0.5);
      const double back_z = rnd(r, 0.05, 0.25), off_z = rnd(r, -0.08, 0.08);
      const double d[3] = {-dir[0] * back_x + off_x, -down, -dir[2] * back_z + off_z};
      for (int k = 0; k < 3; ++k) q.v[k] = float(d[k]);
      q.life = float(rnd(r, 1.0, 1.8));
      q.size = float(rnd(r, 0.008, 0.02));
      q.fall = 1;
      q.drag = 0.2f;
      q.streak = 0.02f;
      q.opacity = 1;
      colour(q, dark);
      births->push_back(q);
    }
  };
  const double back[3] = {-dir[0], -dir[1], -dir[2]};
  const int count = std::clamp(h.count, 1, 12);
  // Out of the exit, along the line: the most blood, the heaviest drops, the furthest.
  const auto out_of_exit = [&](int drops, double cone, double lo, double hi, double size) {
    if (!h.through) return;
    from = h.exit;
    throw_drops(dir, drops, cone, lo, hi, size, 1.0f);
    mist(dir, drops / 2, 1.8, 1.0f);
    from = h.at;
  };
  switch (h.by) {
    case BloodBy::any:
    case BloodBy::pellet:
      for (int p = 0; p < count; ++p) {
        mist(back, 5, 0.9, 1.0f);
        throw_drops(back, 2, 0.7, 0.6, 1.4, 0.012, 1.0f);
        pour(2, 1.0f);
        if (h.through) out_of_exit(6, 0.4, 2.0, 4.5, 0.028);
      }
      if (!h.through) throw_drops(dir, 2 * count, 0.6, 0.4, 1.2, 0.015, 1.0f);  // off the skin
      break;
    case BloodBy::nail:
      for (int p = 0; p < count; ++p) {
        mist(back, 4, 0.8, 1.0f);
        throw_drops(back, 2, 0.5, 0.5, 1.2, 0.01, 1.0f);
        if (h.through) {
          out_of_exit(14, 0.2, 3.5, 6.5, 0.026);
          pour(3, 1.0f);
        } else {
          pour(7, 1.0f);
        }
      }
      break;
    case BloodBy::blade: {
      const double sweep[3] = {side[0] + 0.3 * dir[0], 0.25, side[2] + 0.3 * dir[2]};
      const double other[3] = {-side[0] * 0.5 + 0.3 * dir[0], 0.25, -side[2] * 0.5 + 0.3 * dir[2]};
      throw_drops(sweep, 18, 0.3, 2.0, 4.5, 0.03, 1.0f);
      throw_drops(other, 6, 0.4, 1.0, 2.0, 0.02, 1.0f);
      mist(sweep, 8, 1.5, 1.0f);
      pour(10, 1.0f);
      break;
    }
    case BloodBy::arc: {
      const double up[3] = {0, 1, 0};
      throw_drops(back, 4, 0.8, 0.5, 1.5, 0.012, 0.55f);
      mist(up, 10, 0.8, 0.6f);
      break;
    }
    case BloodBy::drip:
      pour(1, 1.0f);
      break;
    case BloodBy::blast:
      throw_drops(dir, 28, 0.8, 2.5, 6.5, 0.035, 1.0f);
      throw_drops(dir, 10, 1.2, 1.0, 3.0, 0.02, 0.9f);
      mist(dir, 16, 2.5, 1.0f);
      break;
  }
}

void bolt_hit(const double p[3], const double n[3], uint32_t seed, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  for (int i = 0; i < 6; ++i) {
    double d[3];
    unit(r, d);
    away_from(n, d);
    // Hotter than any fire: a blue-white that holds while it flies.
    const double life = rnd(r, 0.08, 0.2);
    Particle s = ember(p, d, rnd(r, 3, 9), 9000, 0.5, life, r);
    s.size = 0.015f;
    s.streak = 0.03f;
    s.fall = 0.5f;
    out->push_back(s);
  }
}

bool spark_light(const double at[3], double age, Light* out) {
  if (age < 0 || age >= kSparkLightS) return false;
  const double left = 1 - age / kSparkLightS;
  for (int k = 0; k < 3; ++k) out->pos[k] = at[k];
  out->radius = 1.5;
  constexpr double kSpark[3] = {1.0, 0.82, 0.55};  // hot steel's spark, about 2400 K
  for (int k = 0; k < 3; ++k) out->colour[k] = 0.9 * left * left * kSpark[k];
  out->casts = true;
  return true;
}

int bolt_lights(const gr::BeamShot& shot, double t_s, Light* out) {
  gr::LocalLight ll[gr::kBeamLights];
  const int n = gr::beam_lights(bolt_look(), shot, t_s, ll);
  double way[3], len2 = 0, into = 0;  // back up the bolt; how squarely it left the wall, by length
  for (int k = 0; k < 3; ++k) {
    way[k] = shot.from[k] - shot.to[k];
    len2 += way[k] * way[k];
    into += way[k] * shot.normal[k];
  }
  const double air = std::min(1.0, std::sqrt(len2) / kBoltFullM);
  for (int i = 0; i < n; ++i) {
    Light& d = out[i];
    const bool root = i == 0, land = i == n - 1;
    for (int k = 0; k < 3; ++k) d.pos[k] = ll[i].position[k];
    if (land && into > 1e-6) {
      const double back = std::min(kBoltLandLampM / into, 0.6);
      for (int k = 0; k < 3; ++k) d.pos[k] = shot.to[k] + way[k] * back;
    }
    d.radius = kBoltReachM;
    double level = std::min(static_cast<double>(ll[i].candela) / kBoltFullCd, 1.5);
    if (!root && !land) level *= air;
    for (int k = 0; k < 3; ++k) d.colour[k] = level * ll[i].colour[k];
    d.boost = kBoltBoost;
    // The light where it lands casts the walls' shadows (at the high shadow stop): the room's
    // pillars and ledges thrown across it, swinging as the beam sweeps.
    d.casts = land;
  }
  return n;
}

Light shot_glow(const double p[3], const float rgb[3], double radius_m, double level, int entity) {
  Light l;
  for (int k = 0; k < 3; ++k) l.pos[k] = p[k];
  l.radius = radius_m;
  for (int k = 0; k < 3; ++k) l.colour[k] = level * rgb[k];
  l.entity = entity;
  l.group = kLightShot;
  l.casts = true;
  return l;
}

}  // namespace shooters_edge::effects
