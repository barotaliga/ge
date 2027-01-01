// Shooter's Edge's enhanced weapon effects (weapon_fx.hpp): the blasts' layered looks and the
// blast thrown, its light, a rocket's launch, motor, exhaust and grenade glow, the fire and smoke
// trails.
//
// ge:summary Shooter's Edge's enhanced weapon effects: layered blasts, exhaust, rocket launch,
// ge:summary trails
// ge:keywords weapon-fx blast billows embers exhaust rocket-trail grenade-trail launch motor-light
// ge:skill render shooter
// ge:test tests/shooters_edge_weapon_fx_test.cpp
#include "shooters_edge/app/weapon_fx.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "core/prng.hpp"
#include "render/blackbody.hpp"
#include "render/impact.hpp"
#include "shooters_edge/app/weapon_fx_internal.hpp"

namespace shooters_edge::effects {

using ge::core::Rng;
using gr::Particle;

using namespace detail::weapon_fx;

namespace detail::weapon_fx {

double rnd(Rng& r, double lo, double hi) { return ge::core::range(r, lo, hi); }

void unit(Rng& r, double out[3]) {
  for (;;) {
    double l2 = 0;
    for (int k = 0; k < 3; ++k) {
      out[k] = rnd(r, -1, 1);
      l2 += out[k] * out[k];
    }
    if (l2 > 1e-4 && l2 <= 1) {
      const double l = std::sqrt(l2);
      for (int k = 0; k < 3; ++k) out[k] /= l;
      return;
    }
  }
}

void away_from(const double n[3], double d[3]) {
  const double along = d[0] * n[0] + d[1] * n[1] + d[2] * n[2];
  if (along < 0)
    for (int k = 0; k < 3; ++k) d[k] -= 2 * along * n[k];
}

Particle at(const double p[3]) {
  Particle q{};
  for (int k = 0; k < 3; ++k) q.p[k] = float(p[k]);
  return q;
}

void set_v(Particle& q, const double d[3], double speed) {
  for (int k = 0; k < 3; ++k) q.v[k] = float(d[k] * speed);
}

Particle ember(const double p[3], const double d[3], double speed, double kelvin, double cool,
               double life, Rng& r) {
  Particle q = at(p);
  set_v(q, d, speed);
  q.life = float(life);
  q.size = float(rnd(r, 0.03, 0.05));
  q.drag = 1.0f;
  q.fall = 0.6f;
  q.streak = 0.025f;
  q.albedo = 0.05f;
  q.opacity = 1;
  q.kelvin = float(kelvin * rnd(r, 0.92, 1.08));
  q.cool_s = float(cool);
  return q;
}

Particle puff(const double p[3], double size, double grow, double grey, double opacity, double life,
              const float tint[3], Rng& r) {
  Particle q = at(p);
  double d[3];
  unit(r, d);
  set_v(q, d, rnd(r, 0.05, 0.25));
  q.v[1] += float(rnd(r, 0.15, 0.4));
  q.life = float(life * rnd(r, 0.8, 1.2));
  q.size = float(size * rnd(r, 0.8, 1.25));
  q.grow = float(grow * rnd(r, 0.8, 1.2));
  q.drag = 2.5f;
  q.fall = -0.03f;  // warm: it rises
  q.albedo = float(grey);
  q.opacity = float(opacity);
  for (int k = 0; k < 3; ++k) q.tint[k] = tint[k];
  // The air's eddies carry it off the line it was laid on: a trail of smoke wanders and tears
  // as it rises, never a straight column.
  q.swirl = float(rnd(r, 0.25, 0.6));
  return q;
}

Particle shine(const double p[3], const float rgb[3], double level, double size, double life,
               Rng& r) {
  Particle q = at(p);
  double d[3];
  unit(r, d);
  set_v(q, d, rnd(r, 0.05, 0.3));
  q.life = float(life * rnd(r, 0.8, 1.2));
  q.size = float(size * rnd(r, 0.8, 1.2));
  q.drag = 3.0f;
  q.fall = 0.0f;
  q.albedo = 0.3f;
  q.opacity = 1;
  q.kelvin = float(-level);
  q.cool_s = float(life);
  for (int k = 0; k < 3; ++k) q.tint[k] = rgb[k];
  return q;
}

}  // namespace detail::weapon_fx

namespace {

gr::BlastLook make_blast() {
  gr::BlastLook l = *gr::blast_look_by_id("explosion.rocket");
  l.id = "se.blast";
  l.radius_m = 1.35;  // the classic sprite's ball, about 1.6 m across at its widest
  l.grow_s = 0.05;
  l.smoke_grow = 0.55;
  l.rise = 1.1;
  l.fire_s = 0.3;
  l.core_k = 2450;  // orange-white at its hottest, not a white bulb
  l.cool_k = 1400;
  l.cool_s = 0.3;
  l.flash = 0.55;
  l.smoke = 0.75;
  l.smoke_in_s = 0.25;
  l.smoke_s = 2.4;
  l.smoke_albedo = 0.14;
  l.smoke_tint[0] = 0.95f, l.smoke_tint[1] = 0.86f, l.smoke_tint[2] = 0.74f;
  l.billows = 0.95;
  l.fray = 0.4;
  l.billow_size = 1.1;
  l.roll = 0.7;
  l.sparks = 0;  // thrown by `blast`, the classic's way
  l.debris = 6;
  l.debris_hot = 0.6;
  l.light_range_m = 10;
  l.scorch_m = 3.0;  // the mark's box: its dark heart about half of it, read across a room
  return l;
}

gr::BlastLook make_billow() {
  gr::BlastLook l = make_blast();
  l.id = "se.blast.billow";
  l.radius_m = 0.7;
  l.grow_s = 0.03;
  l.fire_s = 0.22;
  l.core_k = 2450;
  l.cool_s = 0.25;
  l.flash = 0.3;
  l.smoke = 0.6;
  l.smoke_s = 1.9;
  l.billows = 1.1;
  l.fray = 0.5;
  l.debris = 0;
  l.light_range_m = 0;
  return l;
}

// THE ROCKET'S BLASTS, one dealt to each blast off its seed: the common ball (make_blast), a tall
// one that rises fast in tight lobes, a wide flat one with large ragged billows, and a hot one that
// flares brighter and is gone sooner with less smoke.
gr::BlastLook make_tall() {
  gr::BlastLook l = make_blast();
  l.id = "se.blast.tall";
  l.radius_m = 1.2;
  l.rise = 1.7;
  l.smoke_grow = 0.7;
  l.fire_s = 0.34;
  l.billows = 1.2;
  l.billow_size = 0.8;
  l.smoke = 0.7;
  return l;
}

gr::BlastLook make_wide() {
  gr::BlastLook l = make_blast();
  l.id = "se.blast.wide";
  l.radius_m = 1.55;
  l.grow_s = 0.04;
  l.rise = 0.75;
  l.core_k = 2350;
  l.billows = 0.75;
  l.billow_size = 1.45;
  l.fray = 0.55;
  l.smoke = 0.85;
  return l;
}

gr::BlastLook make_hot() {
  gr::BlastLook l = make_blast();
  l.id = "se.blast.hot";
  l.radius_m = 1.3;
  l.core_k = 2700;
  l.cool_s = 0.22;
  l.fire_s = 0.26;
  l.flash = 0.65;
  l.smoke = 0.6;
  l.smoke_s = 2.0;
  l.billows = 1.05;
  l.fray = 0.3;
  return l;
}

// THE GRENADE'S BLASTS burn less than a rocket's: less fire for a shorter time, cooler, a dimmer
// flash, and more smoke with dust in it (paler, browner) that builds sooner; more chunks thrown.
// Three of them: the common one, a dusty one that hangs low, and a squat one in broad lobes.
gr::BlastLook make_grenade() {
  gr::BlastLook l = make_blast();
  l.id = "se.blast.grenade";
  l.radius_m = 1.25;
  l.fire = 0.6;
  l.fire_s = 0.11;
  l.core_k = 2200;
  l.cool_k = 1200;
  l.cool_s = 0.14;
  l.flash = 0.4;
  l.smoke = 0.95;
  l.smoke_in_s = 0.15;
  l.smoke_albedo = 0.2;
  l.smoke_tint[0] = 0.92f, l.smoke_tint[1] = 0.86f, l.smoke_tint[2] = 0.78f;
  l.debris = 10;
  l.debris_hot = 0.4;
  l.scorch_m = 2.6;
  return l;
}

gr::BlastLook make_dusty() {
  gr::BlastLook l = make_grenade();
  l.id = "se.blast.grenade.dusty";
  l.smoke = 1.15;
  l.smoke_albedo = 0.3;
  l.rise = 0.65;
  l.smoke_grow = 0.7;
  l.fray = 0.55;
  return l;
}

gr::BlastLook make_squat() {
  gr::BlastLook l = make_grenade();
  l.id = "se.blast.grenade.squat";
  l.radius_m = 1.1;
  l.grow_s = 0.035;
  l.rise = 0.6;
  l.billow_size = 1.35;
  l.billows = 1.1;
  return l;
}

// A grenade blast's billows: the rocket's, burning less.
gr::BlastLook make_grenade_billow() {
  gr::BlastLook l = make_billow();
  l.id = "se.blast.grenade.billow";
  l.fire = 0.55;
  l.fire_s = 0.09;
  l.core_k = 2200;
  l.cool_s = 0.12;
  l.smoke = 0.75;
  l.smoke_albedo = 0.2;
  return l;
}

gr::BlastLook make_huge() {
  gr::BlastLook l = make_blast();
  l.id = "se.blast.huge";
  l.grow_s = 0.09;
  l.fire_s = 0.6;
  l.core_k = 5200;  // white, a sun for a moment
  l.cool_k = 1800;
  l.cool_s = 0.6;
  l.flash = 1.0;
  l.smoke = 1.1;
  l.smoke_s = 4.5;
  l.smoke_albedo = 0.4;  // dust thrown up, not soot
  l.light_range_m = 22;  // times its scale's: a hall
  return l;
}

gr::BlastLook make_dark() {
  gr::BlastLook l = make_blast();
  l.id = "se.blast.dark";
  l.grow_s = 0.03;
  l.smoke_grow = 0.1;
  l.rise = 0.2;
  l.fire = 0.06;
  l.fire_s = 0.08;
  l.core_k = 1100;
  l.cool_k = 800;
  l.flash = 0;
  l.smoke = 1.8;
  l.smoke_in_s = 0.04;
  l.smoke_s = 1.1;
  l.smoke_albedo = 0.02;
  l.smoke_tint[0] = 0.55f, l.smoke_tint[1] = 0.5f, l.smoke_tint[2] = 0.7f;
  l.billows = 0.5;
  l.debris = 0;
  l.scorch_m = 1.6;
  l.light_range_m = 0;
  return l;
}

// The void ball's: a burst of violet light, its smoke near black with the same violet in it.
gr::BlastLook make_void() {
  gr::BlastLook l = make_blast();
  l.id = "se.blast.void";
  l.fire_rgb[0] = 0.32f, l.fire_rgb[1] = 0.05f, l.fire_rgb[2] = 0.85f;
  l.fire_s = 0.2;
  l.core_k = 1950;  // deep violet, never white
  l.cool_k = 1300;
  l.flash = 0.35;
  l.smoke = 0.9;
  l.smoke_albedo = 0.05;
  l.smoke_s = 1.8;
  l.smoke_tint[0] = 0.75f, l.smoke_tint[1] = 0.55f, l.smoke_tint[2] = 1.0f;
  l.debris = 0;
  return l;
}

// A ball of lava's: fire and thrown embers, its smoke thin enough to see what it splashed over.
gr::BlastLook make_lava() {
  gr::BlastLook l = make_blast();
  l.id = "se.blast.lava";
  l.fire_s = 0.6;
  l.core_k = 2000;
  l.cool_k = 1250;
  l.smoke = 0.35;
  l.smoke_in_s = 0.5;
  l.smoke_s = 1.6;
  l.sparks = 90;
  l.spark_k = 1900;
  l.debris = 4;
  return l;
}

gr::MuzzleLook make_exhaust() {
  gr::MuzzleLook l = *gr::muzzle_look_by_id("muzzle.rocket");
  l.id = "se.exhaust";
  l.length_m = 0.5;
  l.width_m = 0.13;
  l.life_s = 0.05;
  l.core_k = 2400;
  l.cool_k = 1700;
  l.glow = 0.12;
  l.flash = 0;
  l.billows = 0.8;
  l.fray = 0.5;
  l.smoke.smoke = 0;  // the trail's puffs are its smoke
  l.sparks = 0;
  return l;
}

// The bolt: the size of the classic's (its model a zigzag some 30 cm across round a hair-thin
// line), drawn as a modern arc. A core 1.5 cm across in a sheath of 9 cm, kinked every 12 cm and
// wandering about 7 cm off its line (pulled back fast, so it never strays wider than the classic's
// zigzag), struck afresh 30 times a second with short forks that crackle off it. Its brightness
// keyed to the eye: the core several times the white the eye is set for (white-hot, a little
// bloom round it), the sheath under it, so by day and at night it reads the same.
gr::BeamLook make_bolt() {
  gr::BeamLook l;
  gr::beam_look("bolt", l);
  l.step_m = 0.12f;
  l.wander = 0.55f;
  l.pull = 0.4f;
  l.fork_chance = 0.035f;
  l.fork_m = 0.22f;
  l.strike_hz = 30;
  l.core_m = 0.015f;
  l.glow_m = 0.09f;
  l.core_keys = 6;
  l.glow_keys = 0.35f;
  l.core_rgb[0] = 0.86f, l.core_rgb[1] = 0.9f, l.core_rgb[2] = 1.0f;
  l.glow_rgb[0] = 0.35f, l.glow_rgb[1] = 0.5f, l.glow_rgb[2] = 1.0f;
  l.flash = 0.8f;
  l.flicker = 0.4f;
  l.shimmer = 0.3f;
  l.attack_s = 0.02f;
  l.release_s = 0.06f;
  // Its light: what bolt_lights turns into the world's lights (kBoltFullCd a level of 1).
  l.light_rgb[0] = 0.62f, l.light_rgb[1] = 0.72f, l.light_rgb[2] = 1.0f;
  l.light_every_m = 3;
  l.light_cd = 2400;  // shared along it: 1200 cd a light down a 6 m beam
  l.hit_cd = 1500;
  l.root_cd = 2000;
  return l;
}

// A swell to 1 at `tau` s that dies away after it: (t / tau) e^(1 - t / tau).
double swell(double t, double tau) { return t <= 0 ? 0 : t / tau * std::exp(1 - t / tau); }

}  // namespace

const gr::BlastLook& blast_look() {
  static const gr::BlastLook l = make_blast();
  return l;
}

const gr::BlastLook& billow_look() {
  static const gr::BlastLook l = make_billow();
  return l;
}

std::span<const gr::BlastLook> rocket_looks() {
  static const std::vector<gr::BlastLook> l = {blast_look(), make_tall(), make_wide(), make_hot()};
  return l;
}

std::span<const gr::BlastLook> grenade_looks() {
  static const std::vector<gr::BlastLook> l = {make_grenade(), make_dusty(), make_squat()};
  return l;
}

const gr::BlastLook& grenade_billow_look() {
  static const gr::BlastLook l = make_grenade_billow();
  return l;
}

const gr::BlastLook& huge_look() {
  static const gr::BlastLook l = make_huge();
  return l;
}

const gr::BlastLook& dark_look() {
  static const gr::BlastLook l = make_dark();
  return l;
}

const gr::BlastLook& void_look() {
  static const gr::BlastLook l = make_void();
  return l;
}

const gr::BlastLook& lava_look() {
  static const gr::BlastLook l = make_lava();
  return l;
}

const gr::BlastLook& plasma_look() {
  static const gr::BlastLook l = *gr::blast_look_by_id("explosion.plasma");
  return l;
}

const gr::MuzzleLook& exhaust_look() {
  static const gr::MuzzleLook l = make_exhaust();
  return l;
}

const gr::BeamLook& bolt_look() {
  static const gr::BeamLook l = make_bolt();
  return l;
}

const gr::BeamLook& wet_bolt_look() {
  static const gr::BeamLook l = gr::wet_beam(bolt_look());
  return l;
}

const gr::BeamLook& bfg_laser_look() {
  static const gr::BeamLook l = [] {
    gr::BeamLook a = make_bolt();
    a.fork_chance = 0;
    a.wander = 0.25f;  // a tight, crackling line: what it reaches is never in doubt
    a.core_m = 0.02f;
    a.glow_m = 0.12f;
    for (int k = 0; k < 3; ++k) {
      a.core_rgb[k] = 0.55f + 0.45f * kBfgRgb[k];
      a.glow_rgb[k] = kBfgRgb[k] * kBfgRgb[k];
    }
    a.light_cd = a.hit_cd = a.root_cd = 0;  // the ball it leaves lights the room
    a.attack_s = 0.01f;
    a.release_s = 0.03f;
    return a;
  }();
  return l;
}

const gr::BeamLook& prong_arc_look() {
  static const gr::BeamLook l = [] {
    gr::BeamLook a = make_bolt();
    a.step_m = 0.03f;
    a.wander = 0.9f;
    a.pull = 0.3f;
    a.fork_chance = 0;
    a.core_m = 0.006f;
    a.glow_m = 0.035f;
    return a;
  }();
  return l;
}

void blast(const double p[3], const double* normal, uint32_t seed, double now_s,
           std::vector<gr::Blast>* blasts, Particles* births, BlastOf of, const FeelBall& feel) {
  Rng r = ge::core::make_rng(seed);
  // Dealt off the seed, the same draws for every kind: which of its kind's looks, its size, how
  // many billows round it and how much it throws, so no two blasts look alike.
  const bool grenade = of == BlastOf::grenade;
  const std::span<const gr::BlastLook> dealt = grenade ? grenade_looks() : rocket_looks();
  const gr::BlastLook& pick =
      dealt[std::min(size_t(rnd(r, 0, double(dealt.size()))), dealt.size() - 1)];
  const double jitter = rnd(r, 1 - kBlastJitter, 1 + kBlastJitter);
  const int billows = std::min(kBillows, kMinBillows + int(rnd(r, 0, kBillows - kMinBillows + 1)));
  const double throws = rnd(r, 0.7, 1.3) * (grenade ? kGrenadeThrows : 1);
  const bool varied = of == BlastOf::common || grenade || of == BlastOf::bare;
  const bool plasma = of == BlastOf::plasma || of == BlastOf::great_plasma;
  const double size = of == BlastOf::big || of == BlastOf::great_plasma ? kBigBlast
                      : of == BlastOf::huge                             ? kHugeBlast
                      : varied                                          ? jitter
                                                                        : 1;
  const gr::BlastLook& look = of == BlastOf::huge        ? huge_look()
                              : of == BlastOf::dark      ? dark_look()
                              : of == BlastOf::void_ball ? void_look()
                              : of == BlastOf::lava_ball ? lava_look()
                              : plasma                   ? plasma_look()
                              : varied                   ? pick
                                                         : blast_look();
  const gr::BlastLook& billow = grenade ? grenade_billow_look() : billow_look();
  gr::Blast main;
  for (int k = 0; k < 3; ++k) main.at[k] = p[k];
  if (normal != nullptr) {
    main.on_surface = true;
    for (int k = 0; k < 3; ++k) main.normal[k] = normal[k];
  }
  main.look = &look;
  main.scale = size;
  main.seed = seed;
  main.born_s = now_s;
  if (feel) feel(main, p);
  if (blasts) blasts->push_back(main);
  // The billows: smaller balls born round it a moment later, so the cloud is lobed.
  for (int i = 0; i < (varied ? billows : kKindBillows); ++i) {
    double d[3];
    unit(r, d);
    d[1] = std::abs(d[1]) * 0.6 + 0.2;  // up and out more than down
    if (normal != nullptr) away_from(normal, d);
    gr::Blast b = main;
    b.on_surface = false;  // round the dome, in the air
    const double out = rnd(r, 0.55, 0.95);
    for (int k = 0; k < 3; ++k) b.at[k] = p[k] + d[k] * out * size;
    b.look = varied || of == BlastOf::big ? &billow : &look;
    b.scale = rnd(r, 0.8, 1.2) * size * (b.look == &look ? 0.5 : 1);
    b.seed = seed * 7919u + static_cast<uint32_t>(i) + 1u;
    b.born_s = now_s + kBillowsBy * (i + 1) / billows * rnd(r, 0.4, 1.0);
    for (int k = 0; k < 3; ++k) b.v[k] = d[k] * rnd(r, 0.8, 1.8) * size;
    if (feel) feel(b, p);
    if (blasts) blasts->push_back(b);
  }
  if (!births || of == BlastOf::bare || of == BlastOf::void_ball) return;
  if (plasma) {  // its own shining motes, thrown clear of what it went off against
    bfg_burst(p, normal, seed, births, of == BlastOf::plasma ? kPlasmaMotes : kGreatPlasmaMotes);
    return;
  }
  if (of == BlastOf::dark) {  // black specks drawn in to its heart from round it
    for (int i = 0; i < 120; ++i) {
      double d[3];
      unit(r, d);
      if (normal != nullptr) away_from(normal, d);
      const double out = rnd(r, 1.2, 2.2), life = rnd(r, 0.35, 0.5);
      const double q[3] = {p[0] + d[0] * out, p[1] + d[1] * out, p[2] + d[2] * out};
      Particle e = at(q);
      const double in[3] = {-d[0], -d[1], -d[2]};
      set_v(e, in, out / life);
      e.life = float(life);
      e.size = float(rnd(r, 0.04, 0.07));
      e.drag = 0;
      e.fall = 0;
      e.streak = 0.03f;
      e.albedo = 0.02f;
      e.opacity = 1;
      e.kelvin = 0;
      births->push_back(e);
    }
    return;
  }
  // The chunks the engine's look throws (its sparks are ours, below).
  std::vector<gr::Spark> thrown(gr::blast_births_max(look, size));
  const size_t n = gr::blast_births(main, thrown);
  for (size_t i = 0; i < n; ++i) births->push_back(gr::spark_particle(thrown[i]));
  // The classic's ember ball: fast embers flung out that fall, slow ones that hang and drift
  // (toned down a little from a fuller ball: fewer and finer, so they read as sparks, not squares).
  const double many = size * (varied ? throws : 1);
  for (int i = 0; i < int(160 * many); ++i) {
    double d[3];
    unit(r, d);
    if (normal != nullptr) away_from(normal, d);
    const double q[3] = {p[0] + d[0] * 0.2 * size, p[1] + d[1] * 0.2 * size,
                         p[2] + d[2] * 0.2 * size};
    const double life = rnd(r, 0.6, 1.2), cool = rnd(r, 0.4, 0.6);
    Particle e = ember(q, d, rnd(r, 4, 10) * size, 2500, cool, life, r);
    e.size = float(rnd(r, 0.035, 0.055));
    births->push_back(e);
  }
  for (int i = 0; i < int(85 * many); ++i) {
    double d[3];
    unit(r, d);
    if (normal != nullptr) away_from(normal, d);
    const double q[3] = {p[0] + d[0] * 0.4 * size, p[1] + d[1] * 0.4 * size,
                         p[2] + d[2] * 0.4 * size};
    const double life = rnd(r, 0.9, 1.6), cool = rnd(r, 0.6, 0.9);
    Particle e = ember(q, d, rnd(r, 1.5, 4.5) * size, 2300, cool, life, r);
    e.drag = 2.6f;
    e.fall = 0.2f;
    e.size = float(rnd(r, 0.045, 0.07));
    births->push_back(e);
  }
  // White-hot sparks, fast and streaked.
  for (int i = 0; i < int(40 * many); ++i) {
    double d[3];
    unit(r, d);
    if (normal != nullptr) away_from(normal, d);
    const double life = rnd(r, 0.25, 0.55);
    Particle s = ember(p, d, rnd(r, 12, 26) * size, 2900, 0.18, life, r);
    s.size = 0.02f;
    s.drag = 0.8f;
    s.fall = 1;
    s.streak = 0.045f;
    births->push_back(s);
  }
}

// A blast's light at its middle in its first moment, its strongest channel's.
constexpr double kBlastLevel = 5.6;
// How far round a dark blast the room darkens, map units.
constexpr double kDarkBurstU = 150;

bool blast_light(const gr::Blast& b, double now_s, Light* out) {
  const gr::Fireball f = gr::fireball_at(b, now_s);
  if (!f.alive) return false;
  // The fire's colour as it is seen: the heart's heat, or the blast's own colour where it has one.
  // The ball stays yellow to its end, so its light does too: told by the whole ball's mean heat it
  // was a deep red from the first frame, which no wall that is not red shows.
  const gr::BlastLook& look = gr::look_of(b);
  const double age = now_s - b.born_s;
  const double tail = age < kExplosionLight ? 1 - age / kExplosionLight : 0;
  if (&look == &dark_look()) {
    if (tail <= 0) return false;
    *out = q2_point_light(f.centre, kDarkBurstU * b.scale, -tail, -tail, -tail);
    return true;
  }
  std::array<double, 3> hue{};
  for (size_t i = 0; i < 3; ++i) hue[i] = static_cast<double>(look.fire_rgb[i]);
  double top = std::max({hue[0], hue[1], hue[2]});
  if (top <= 0) {
    const gr::HeatLight heat = gr::heat_light(f.core_k);
    for (size_t i = 0; i < 3; ++i) hue[i] = static_cast<double>(heat.rgb[i]);
    top = std::max({hue[0], hue[1], hue[2]});
  }
  // Brightest at once, down with its fire and faster than it (the fire cools as it burns out); then
  // a glow that falls away after it (the embers and the hot smoke), gone by kExplosionLight.
  const double left = look.fire > 0 ? f.fire / look.fire : 0;
  const double k = std::max(f.fire * left, 0.35 * tail);
  if (k <= 0.01) return false;
  for (int i = 0; i < 3; ++i) out->pos[i] = f.centre[i];
  out->radius = look.light_range_m * b.scale * (0.6 + 0.4 * k);
  // A moment's light is told as the display shows it, a weak channel nearer the strong one than it
  // is as light (figures_living.cpp's `as_light` takes it back).
  for (size_t i = 0; i < 3; ++i)
    out->colour[i] = kBlastLevel * k * std::sqrt(std::max(hue[i], 0.0) / top);
  out->group = kLightExplosion;
  out->casts = true;  // a blast round a corner lights only what it sees (the high shadow stop)
  return true;
}

void launch_offset(double age, const double dir[3], const RocketLaunch& l, double out[3]) {
  out[0] = out[1] = out[2] = 0;
  if (age <= 0 || age >= kLaunchS) return;
  // Gone by kLaunchS whatever the curves say.
  const double u = std::clamp((age - 0.3) / (kLaunchS - 0.3), 0.0, 1.0);
  const double settle = 1 - u * u * (3 - 2 * u);
  // Behind its true place along the line (the slow pop, then the motor catching it up), a little
  // under it (the drop before the motor bites), and the shooter's sway.
  const double lag = 0.45 * swell(age, 0.09), drop = 0.22 * swell(age, 0.13);
  const double kick = swell(age, 0.12);
  // A waver across the line off its own seed, dying as it gathers speed.
  ge::core::Rng rng = ge::core::make_rng(l.seed * 2654435761u + 17u);
  const double phase = ge::core::next(rng) * 6.283185307179586;
  const double turn = ge::core::next(rng) * 6.283185307179586;
  double a[3], b[3];
  // Two axes square to the flight.
  const double up[3] = {0, 1, 0};
  a[0] = dir[1] * up[2] - dir[2] * up[1];
  a[1] = dir[2] * up[0] - dir[0] * up[2];
  a[2] = dir[0] * up[1] - dir[1] * up[0];
  double al = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
  if (al < 1e-6) {
    a[0] = 1, a[1] = a[2] = 0;
    al = 1;
  }
  for (double& c : a) c /= al;
  b[0] = dir[1] * a[2] - dir[2] * a[1];
  b[1] = dir[2] * a[0] - dir[0] * a[2];
  b[2] = dir[0] * a[1] - dir[1] * a[0];
  const double waver = 0.035 * std::sin(age * 2 * 3.14159265358979 * 7.5 + phase) *
                       std::exp(-age / 0.18) * std::min(age / 0.03, 1.0);
  const double wa = std::cos(turn) * waver, wb = std::sin(turn) * waver;
  for (int k = 0; k < 3; ++k)
    out[k] = settle * (-dir[k] * lag + l.kick[k] * kick + a[k] * wa + b[k] * wb) -
             (k == 1 ? settle * drop : 0);
}

void launch_kick(const double dir[3], const double v[3], double yaw_rate, double pitch_rate,
                 double out[3]) {
  // His movement across the line, carried a moment; along it the rocket is his speed ahead anyway.
  const double along = v[0] * dir[0] + v[1] * dir[1] + v[2] * dir[2];
  for (int k = 0; k < 3; ++k) out[k] = (v[k] - along * dir[k]) * 0.08;
  // His aim's swing: the rocket left the tube pointing where the aim was, so it lags behind the
  // turn (right of the line for a turn to the left).
  const double h = std::atan2(dir[0], dir[2]);
  const double right[3] = {std::cos(h), 0, -std::sin(h)};
  for (int k = 0; k < 3; ++k) out[k] -= right[k] * yaw_rate * 0.12;
  out[1] -= pitch_rate * 0.12;
  const double n = std::sqrt(out[0] * out[0] + out[1] * out[1] + out[2] * out[2]);
  if (n > kKickM)
    for (int k = 0; k < 3; ++k) out[k] *= kKickM / n;
}

Light motor_light(const double at[3], const double dir[3], uint32_t seed, double now_s) {
  Light l;
  for (int k = 0; k < 3; ++k) l.pos[k] = at[k] - dir[k] * kNozzleM;
  l.radius = kMotorLightM;
  // Two incommensurate wavers, phased off the seed: a flame's flicker, never a strobe.
  const double phase = static_cast<double>(seed % 997u) * 0.37;
  const double waver = 0.5 + 0.3 * std::sin(now_s * 2 * 3.14159265358979 * 8.3 + phase) +
                       0.2 * std::sin(now_s * 2 * 3.14159265358979 * 11.9 + phase * 1.7);
  const double level = kMotorLevel * (0.8 + 0.2 * waver);
  constexpr double kFlame[3] = {1.0, 0.66, 0.34};  // a motor's flame, about 1900 K
  for (int k = 0; k < 3; ++k) l.colour[k] = level * kFlame[k];
  l.group = kLightRocket;
  l.casts = true;
  return l;
}

Light grenade_glow(const double at[3], const float rgb[3], int entity) {
  Light l;
  for (int k = 0; k < 3; ++k) l.pos[k] = at[k];
  l.radius = kGrenadeGlowM;
  for (int k = 0; k < 3; ++k) l.colour[k] = kGrenadeGlowLevel * rgb[k];
  l.entity = entity;
  return l;
}

gr::MuzzleFire exhaust(const double p[3], const double dir[3], uint32_t seed, double now_s) {
  gr::MuzzleFire f;
  f.shot.look = &exhaust_look();
  f.shot.seed = seed;
  f.shot.born_s = now_s - 0.012;  // a flame always young: re-lit every frame
  for (int k = 0; k < 3; ++k) {
    f.pose.at[k] = p[k] - dir[k] * kTailM;
    f.pose.dir[k] = -dir[k];
  }
  // Any up square to the way it points.
  const double up[3] = {std::abs(dir[1]) < 0.9 ? 0.0 : 1.0, std::abs(dir[1]) < 0.9 ? 1.0 : 0.0, 0};
  const double along = up[0] * dir[0] + up[1] * dir[1];
  double u[3] = {up[0] - along * dir[0], up[1] - along * dir[1], -along * dir[2]};
  const double l = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
  for (int k = 0; k < 3; ++k) f.pose.up[k] = u[k] / l;
  return f;
}

}  // namespace shooters_edge::effects
