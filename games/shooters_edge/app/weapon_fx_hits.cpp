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
#include "render/impact.hpp"
#include "shooters_edge/app/weapon_fx_internal.hpp"

namespace shooters_edge::effects {

using ge::core::Rng;
using gr::Particle;

using namespace detail::weapon_fx;

namespace {

constexpr double kBoltFullCd = 2500;  // a bolt light's candela at a level of 1

}  // namespace

// A floor's hit: the least lean of its debris toward the round's glance, the grit in the ring
// thrown out low round the hole (a pellet's), and the dust puffs lifted.
constexpr double kFloorGlance = 0.65;

constexpr double kFloorRing = 14;

constexpr int kFloorPuffs = 3;

void hit(const WallHit& w, uint32_t seed, Particles* births) {
  const gr::ImpactLook* look = gr::impact_look_for(w.surface);
  if (look == nullptr || births == nullptr) return;  // the sky
  const gr::ImpactLook& k = *look;
  gr::Impact h;
  for (int i = 0; i < 3; ++i) {
    h.at[i] = w.at[i];
    h.normal[i] = w.normal[i];
    h.dir[i] = w.dir[i];
  }
  h.look = look;
  // About the rounds' own size: a nail's bite a little deeper than a pellet's.
  static const gr::ImpactRound kNail = {"se.round.nail", 1.2, 1.0};
  static const gr::ImpactRound kPellet = {"se.round.pellet", 0.9, 0.35};
  h.round = w.nail ? &kNail : &kPellet;
  h.seed = seed;
  // THE WALL'S OWN COLOUR (kHueKept of its hue): what comes off it reads as the wall broken. Greys
  // read blue beside a warm wall in the picture, and even the texture's mean is paler than the
  // wall as drawn, so all of the hue is kept.
  const bool coloured = w.colour[0] >= 0;
  const float lum =
      coloured ? 0.2126f * w.colour[0] + 0.7152f * w.colour[1] + 0.0722f * w.colour[2] : 0;
  constexpr float kHueKept = 1.0f;
  const auto paint = [&](Particle& q) {
    q.floor_y = static_cast<float>(w.floor_y);
    if (!coloured || lum <= 1e-4f) return;
    q.albedo = std::clamp(lum, 0.06f, 0.8f);
    for (int i = 0; i < 3; ++i) q.tint[i] = 1 + kHueKept * (std::min(w.colour[i] / lum, 2.0f) - 1);
  };
  // Of the engine's burst for the surface, only what is not dust: a nail's sparks off metal and a
  // splash's beads. Its chips and its grit are thrown below as the wall's own debris.
  std::vector<gr::Spark> thrown(gr::impact_births_max(k, gr::round_of(h)));
  const size_t n = gr::impact_births(h, thrown);
  for (size_t i = 0; i < n; ++i) {
    Particle q = gr::spark_particle(thrown[i]);
    if (thrown[i].kind == gr::SparkKind::spark) {
      if (w.surface != "metal" || !w.nail) continue;  // sparks only from a nail off metal
      q.floor_y = static_cast<float>(w.floor_y);
      q.bounce = 0.25f;
    } else if (thrown[i].kind == gr::SparkKind::drop) {
      q.floor_y = static_cast<float>(w.floor_y);
    } else {
      continue;
    }
    births->push_back(q);
  }
  if (w.surface == "liquid") return;  // water splashes; it has no wall to break
  // A FRESH BREAK is paler than the weathered face it came out of: its whiteness lifted by `by`,
  // clamped. Where the face's baked light at the hit is known, the piece SHINES in it
  // (render/particles.hpp's negative `kelvin`: its tint as seen, steady) as the wall round the hole
  // does, so it reads as the wall's own stuff and not as soot in the particles' dim indoor light.
  // The wall as the world pass draws it is about three times its texture's mean under its
  // lightmap's light (the enhanced texels, the light's overbright and the picture's key): measured
  // on e1m1's walls from se-weapon-fx's side camera, the pieces read darker than soot without it.
  constexpr float kWallSeen = 3.0f;
  constexpr float kShadowed = 0.35f;  // a piece seen on its dark side
  const bool lit = w.light[0] >= 0;
  const auto fresh = [&](Particle& q, float by) {
    q.albedo = std::clamp(q.albedo * by, 0.1f, 0.85f);
    if (!lit) return;
    for (int i = 0; i < 3; ++i) q.tint[i] *= q.albedo * w.light[i] * kWallSeen;
    q.kelvin = -1;
    q.cool_s = 0;
  };
  // THE DEBRIS, torn out of the hole along the burst's axis (the normal leaning toward the round's
  // glance), all of it falling on ballistic arcs: no dust hangs in the air and nothing grows.
  // A FLOOR'S hit is met at a glance far more often than a wall's (the round comes down at it from
  // a standing eye): what it tears up is kicked on ahead, low, along the round's way off it.
  const bool floor = w.normal[1] > 0.7;
  double axis[3];
  gr::impact_axis(h, floor ? std::max(0.5 * k.ricochet, kFloorGlance) : 0.5 * k.ricochet, axis);
  Rng r = ge::core::make_rng(seed ^ 0x5bd1e995u);
  const double bite = w.nail ? 1.25 : 1.0;
  const auto out_of_hole = [&](double spread, double speed) {
    double d[3];
    unit(r, d);
    for (int i = 0; i < 3; ++i) d[i] = axis[i] + spread * d[i];
    const double l = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    for (int i = 0; i < 3; ++i) d[i] /= l > 1e-9 ? l : 1;
    away_from(w.normal, d);
    // Born just off the face, in the hole's mouth.
    const double p[3] = {w.at[0] + w.normal[0] * 0.01, w.at[1] + w.normal[1] * 0.01,
                         w.at[2] + w.normal[2] * 0.01};
    Particle q = at(p);
    set_v(q, d, speed);
    q.fall = 1;
    q.opacity = 1;
    return q;
  };
  // CHUNKS: a few big pieces of the face, two to three times a chip's size, that leave slowly,
  // fall, hop on the floor and lie there a while.
  const bool loose = k.chips == 0;  // sand and the like: grains, no pieces
  const int chunks = loose ? 0 : (w.nail ? 3 : 2);
  const double chip_m = std::max(k.chip_size_m, 0.016);
  for (int i = 0; i < chunks; ++i) {
    Particle q = out_of_hole(0.7, k.chip_speed * rnd(r, 0.2, 0.5));
    q.life = float(rnd(r, 2.6, 3.6));
    q.size = float(chip_m * bite * rnd(r, 2.4, 3.6));
    q.drag = 0.15f;
    q.streak = 0.004f;
    q.albedo = float(k.chip_albedo);
    q.bounce = 0.3f;
    paint(q);
    fresh(q, 1.4f);
    births->push_back(q);
  }
  // CHIPS: smaller pieces, faster and wider.
  const int chips = loose ? 0 : static_cast<int>(std::lround(std::max(k.chips, 6u) * bite));
  for (int i = 0; i < chips; ++i) {
    Particle q = out_of_hole(k.chip_spread, k.chip_speed * rnd(r, 0.4, 1.0));
    q.life = float(rnd(r, 1.6, 2.6));
    q.size = float(chip_m * bite * rnd(r, 0.6, 1.3));
    q.drag = 0.3f;
    q.streak = 0.006f;
    q.albedo = float(k.chip_albedo);
    q.bounce = 0.3f;
    paint(q);
    // Half the chips turn their shadowed side or their sooty inside to the eye: dark against the
    // wall they came out of, so the burst reads from across a room.
    fresh(q, (i & 1) != 0 ? kShadowed : 1.4f);
    births->push_back(q);
  }
  // DIRT: a spray of fine grains, the fastest of it, that rains straight down and lies still.
  const int dirt =
      static_cast<int>(std::lround(std::max(3 * std::max(k.grit, k.chips), 20u) * bite));
  const double dirt_speed = std::max(k.chip_speed, k.grit_speed);
  for (int i = 0; i < dirt; ++i) {
    Particle q = out_of_hole(0.9 * k.chip_spread + 0.2, dirt_speed * rnd(r, 0.35, 1.2));
    q.life = float(rnd(r, 0.6, 1.2));
    q.size = float(rnd(r, 0.005, 0.01));
    q.drag = 1.2f;
    q.streak = 0.012f;
    q.albedo = float(k.grit_albedo);
    paint(q);
    // Grains of what is under the face, burnt and in shadow: darker than the face, half of them
    // near black, so the spray shows against the wall's own colour.
    fresh(q, (i % 2) != 0 ? 0.25f : 0.6f);
    births->push_back(q);
  }
  // THE STRIKE: a hot flick where the round bites, gone in a few hundredths of a second, so each
  // pellet's hit marks its place even far off (no smoke: the hit is its debris).
  const double mouth[3] = {w.at[0] + w.normal[0] * 0.02, w.at[1] + w.normal[1] * 0.02,
                           w.at[2] + w.normal[2] * 0.02};
  {
    Particle f = at(mouth);
    constexpr float kStrike[3] = {1.0f, 0.78f, 0.5f};
    for (int i = 0; i < 3; ++i) f.tint[i] = kStrike[i];
    f.kelvin = -float(w.nail ? 3.0 : 2.4);
    f.albedo = 0.2f;
    f.cool_s = 0.02f;
    f.life = float(rnd(r, 0.07, 0.1));
    f.size = float(w.nail ? 0.1 : 0.08) * float(rnd(r, 0.85, 1.15));
    f.fall = 0;
    f.opacity = 1;
    f.glow = 1;
    births->push_back(f);
  }
  if (!floor) return;
  // THE FLOOR'S CROWN: the round's blow throws a ring of grit out low round the hole, skipping
  // along the floor, and lifts a little of the floor's dust, which hangs a moment and settles.
  const double p0[3] = {w.at[0] + w.normal[0] * 0.02, w.at[1] + w.normal[1] * 0.02,
                        w.at[2] + w.normal[2] * 0.02};
  const int ring = static_cast<int>(std::lround(kFloorRing * bite));
  for (int i = 0; i < ring; ++i) {
    const double a = rnd(r, 0, 2 * 3.14159265358979);
    double d[3] = {std::cos(a), rnd(r, 0.15, 0.45), std::sin(a)};
    const double l = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    for (double& c : d) c /= l;
    Particle q = at(p0);
    set_v(q, d, dirt_speed * rnd(r, 0.2, 0.5));
    q.fall = 1;
    q.opacity = 1;
    q.life = float(rnd(r, 0.8, 1.5));
    q.size = float(rnd(r, 0.006, 0.012));
    q.drag = 0.8f;
    q.streak = 0.008f;
    q.bounce = 0.2f;
    q.albedo = float(k.grit_albedo);
    paint(q);
    fresh(q, 0.6f);  // as the dirt's: darker than the floor, so the ring shows on it
    births->push_back(q);
  }
  const float plain[3] = {1, 1, 1};
  for (int i = 0; i < kFloorPuffs; ++i) {
    // Thin and dull: lit by the room as smoke is, never shining in the face's light as a chip does
    // (a lit puff reads as a white block).
    Particle q = puff(p0, rnd(r, 0.03, 0.05), rnd(r, 0.2, 0.35), k.grit_albedo * 0.7,
                      rnd(r, 0.12, 0.22), rnd(r, 0.8, 1.3), plain, r);
    for (int c = 0; c < 3; ++c) q.v[c] += float(axis[c] * rnd(r, 0.2, 0.5));
    q.fall = 0.04f;  // dust, not smoke: it hangs and settles
    q.floor_y = static_cast<float>(w.floor_y);
    births->push_back(q);
  }
}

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
      const double d[3] = {-dir[0] * rnd(r, 0.05, 0.25) + rnd(r, -0.08, 0.08), -rnd(r, 0.1, 0.5),
                           -dir[2] * rnd(r, 0.05, 0.25) + rnd(r, -0.08, 0.08)};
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
    Particle s = ember(p, d, rnd(r, 3, 9), 9000, 0.5, rnd(r, 0.08, 0.2), r);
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
  return true;
}

int bolt_lights(const gr::BeamShot& shot, double t_s, Light* out) {
  gr::LocalLight ll[gr::kBeamLights];
  const int n = gr::beam_lights(bolt_look(), shot, t_s, ll);
  for (int i = 0; i < n; ++i) {
    Light& d = out[i];
    for (int k = 0; k < 3; ++k) d.pos[k] = ll[i].position[k];
    d.radius = kBoltReachM;
    const double level = std::min(static_cast<double>(ll[i].candela) / kBoltFullCd, 1.5);
    for (int k = 0; k < 3; ++k) d.colour[k] = level * ll[i].colour[k];
    d.boost = kBoltBoost;
    // The light where it lands casts the walls' shadows (at the high shadow stop): the room's
    // pillars and ledges thrown across it, swinging as the beam sweeps.
    d.casts = i == n - 1;
  }
  return n;
}

Light shot_glow(const double p[3], const float rgb[3], double radius_m, double level, int entity) {
  Light l;
  for (int k = 0; k < 3; ++k) l.pos[k] = p[k];
  l.radius = radius_m;
  for (int k = 0; k < 3; ++k) l.colour[k] = level * rgb[k];
  l.entity = entity;
  return l;
}

void glow_trail(const double from[3], const double to[3], const float rgb[3], double size,
                double step, uint32_t seed, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  const double d[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
  const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
  const int n = std::min(64, std::max(1, int(len / step)));
  for (int i = 0; i < n; ++i) {
    const double t = (i + rnd(r, 0, 1)) / n;
    const double p[3] = {from[0] + d[0] * t, from[1] + d[1] * t, from[2] + d[2] * t};
    out->push_back(shine(p, rgb, 3.0, size, 0.25, r));
  }
}

}  // namespace shooters_edge::effects
