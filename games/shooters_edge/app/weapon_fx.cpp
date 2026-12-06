// Shooter's Edge's enhanced weapon effects (weapon_fx.hpp).
//
// ge:summary Shooter's Edge's enhanced weapon effects: layered blasts, exhaust, the bolt, the hits
// ge:keywords weapon-fx blast billows embers exhaust rocket-trail grenade-trail bolt hit
// ge:skill render shooter
// ge:test tests/shooters_edge_weapon_fx_test.cpp
#include "shooters_edge/app/weapon_fx.hpp"

#include <algorithm>
#include <cmath>

#include "core/prng.hpp"
#include "render/impact.hpp"

namespace shooters_edge::effects {

namespace {

using ge::core::Rng;
using gr::Particle;

double rnd(Rng& r, double lo, double hi) { return ge::core::range(r, lo, hi); }

// A direction uniform over the sphere (rejection: no trigonometry, the same bits everywhere).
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

// `d` turned into the half space `n` faces (mirrored off the surface when it points into it).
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

// A glowing ember: `kelvin` at birth, cooling by e every `cool` s.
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

// A puff of smoke that rises a little and spreads as it thins.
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
  l.hit_cd = 3000;
  l.root_cd = 2000;
  return l;
}

constexpr double kBoltFullCd = 2500;  // a bolt light's candela at a level of 1

constexpr float kWarmGrey[3] = {1.0f, 0.95f, 0.88f};
constexpr float kPaleGrey[3] = {0.96f, 0.96f, 0.98f};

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
const gr::MuzzleLook& exhaust_look() {
  static const gr::MuzzleLook l = make_exhaust();
  return l;
}
const gr::BeamLook& bolt_look() {
  static const gr::BeamLook l = make_bolt();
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
           std::vector<gr::Blast>* blasts, Particles* births, BlastOf of) {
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
  const double size = of == BlastOf::big    ? kBigBlast
                      : of == BlastOf::huge ? kHugeBlast
                      : varied              ? jitter
                                            : 1;
  const gr::BlastLook& look = of == BlastOf::huge   ? huge_look()
                              : of == BlastOf::dark ? dark_look()
                              : varied              ? pick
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
    if (blasts) blasts->push_back(b);
  }
  if (!births || of == BlastOf::bare) return;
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
    Particle e = ember(q, d, rnd(r, 4, 10) * size, 2500, rnd(r, 0.4, 0.6), rnd(r, 0.6, 1.2), r);
    e.size = float(rnd(r, 0.035, 0.055));
    births->push_back(e);
  }
  for (int i = 0; i < int(85 * many); ++i) {
    double d[3];
    unit(r, d);
    if (normal != nullptr) away_from(normal, d);
    const double q[3] = {p[0] + d[0] * 0.4 * size, p[1] + d[1] * 0.4 * size,
                         p[2] + d[2] * 0.4 * size};
    Particle e = ember(q, d, rnd(r, 1.5, 4.5) * size, 2300, rnd(r, 0.6, 0.9), rnd(r, 0.9, 1.6), r);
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
    Particle s = ember(p, d, rnd(r, 12, 26) * size, 2900, 0.18, rnd(r, 0.25, 0.55), r);
    s.size = 0.02f;
    s.drag = 0.8f;
    s.fall = 1;
    s.streak = 0.045f;
    births->push_back(s);
  }
}

bool blast_light(const gr::Blast& b, double now_s, Light* out) {
  const gr::Fireball f = gr::fireball_at(b, now_s);
  if (!f.alive) return false;
  const gr::Flash flash = gr::flash_at(b, now_s);
  // The flash's share of its first moment, and a glow that falls away after it (the embers and
  // the hot smoke), gone by kExplosionLight.
  const double age = now_s - b.born_s;
  const double tail = age < kExplosionLight ? 1 - age / kExplosionLight : 0;
  const double k = std::max(f.fire, 0.35 * tail);
  if (k <= 0.01) return false;
  for (int i = 0; i < 3; ++i) out->pos[i] = f.centre[i];
  out->radius = gr::look_of(b).light_range_m * b.scale * (0.6 + 0.4 * k);
  const double level = 2.6 * k;
  for (int i = 0; i < 3; ++i) out->colour[i] = level * flash.colour[i];
  out->group = kLightExplosion;
  out->casts = true;  // a blast round a corner lights only what it sees (the high shadow stop)
  return true;
}

namespace {

// A swell to 1 at `tau` s that dies away after it: (t / tau) e^(1 - t / tau).
double swell(double t, double tau) { return t <= 0 ? 0 : t / tau * std::exp(1 - t / tau); }

}  // namespace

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
    f.pose.at[k] = p[k];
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

namespace {

void trail(const double from[3], const double to[3], uint32_t seed, bool rocket, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  const double d[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
  const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
  const double step = rocket ? kRocketStep : kGrenadeStep;
  const int n = std::max(1, int(len / step));
  for (int i = 0; i < n; ++i) {
    const double t = (i + rnd(r, 0, 1)) / n;
    const double p[3] = {from[0] + d[0] * t, from[1] + d[1] * t, from[2] + d[2] * t};
    if (rocket) {
      // Fire shed behind the motor: hot, slow, cooling to nothing within a few tenths.
      double dir[3];
      unit(r, dir);
      Particle e = ember(p, dir, rnd(r, 0.2, 0.9), 2100, 0.09, rnd(r, 0.2, 0.4), r);
      e.fall = -0.1f;
      e.size = float(rnd(r, 0.05, 0.09));
      e.streak = 0;
      e.glow = 1.0f;  // a lick of flame: soft from its middle out, never a bead
      out->push_back(e);
      // Puffs of every size, some thick, some thin, spreading at their own rates: a trail of
      // smoke, not a tube.
      Particle s = puff(p, rnd(r, 0.05, 0.15), rnd(r, 0.25, 0.9), 0.32, rnd(r, 0.15, 0.5),
                        rnd(r, 0.9, 2.2), kWarmGrey, r);
      for (float& v : s.v) v *= 2.5f;
      out->push_back(s);
    } else {
      out->push_back(puff(p, rnd(r, 0.04, 0.1), rnd(r, 0.2, 0.5), 0.45, rnd(r, 0.15, 0.35),
                          rnd(r, 0.7, 1.3), kPaleGrey, r));
    }
  }
}

}  // namespace

void fire_trail(const double from[3], const double to[3], uint32_t seed, Particles* out) {
  trail(from, to, seed, true, out);
}

void smoke_trail(const double from[3], const double to[3], uint32_t seed, Particles* out) {
  trail(from, to, seed, false, out);
}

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

namespace {

// A shining speck of `rgb` (linear) at `level` times a white surface's light, fading over `life`.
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

}  // namespace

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

gr::BeamLook laser_look(float width_m, const float rgb[3]) {
  gr::BeamLook a;
  a.step_m = 1.0f;
  a.wander = 0;  // straight
  a.pull = 1;
  a.filaments = 1;
  a.strike_hz = 0;
  a.core_m = width_m;
  a.glow_m = width_m * 1.5f;
  a.core_keys = 0.3f;  // seen through, as bright as a lit wall at the classic's 0.3
  a.glow_keys = 0.05f;
  for (int k = 0; k < 3; ++k) a.core_rgb[k] = a.glow_rgb[k] = a.light_rgb[k] = rgb[k];
  a.flash = 0;
  a.flicker = 0;
  a.shimmer = 0;
  a.attack_s = 0.01f;
  a.release_s = 0.01f;
  a.light_cd = 0;
  a.hit_cd = 0;
  a.root_cd = 0;
  a.ember_s = 0;
  return a;
}

gr::BeamLook q2_rail_trail_look(float width_m, float radius_m, const float rgb[3], float fade_s) {
  gr::BeamLook a = laser_look(width_m, rgb);
  a.core_keys = 1;  // as bright as a lit wall, seen through at its edge
  a.glow_keys = 0.1f;
  a.release_s = fade_s > 0.01f ? fade_s : 0.01f;
  if (radius_m > 0) {  // the spiral: one thin line circling the core
    a.step_m = 0.06f;
    a.braid_m = radius_m;
    a.twist = 1.4f;  // a turn every 0.7 m
    a.core_m = 0.01f;
    a.glow_m = 0.03f;
  }
  return a;
}

void round_beam(gr::BeamLook& look) {
  look.glow_m = 0.01f;  // the least a sheath may be, unseen at no light
  look.glow_keys = 0;
  look.glow_cd = 0;
}

const gr::BeamLook& rail_look() {
  static const gr::BeamLook l = [] {
    gr::BeamLook a;
    a.step_m = 0.25f;
    a.wander = 0;  // a straight line: the slug's path
    a.pull = 1;
    a.filaments = 1;
    a.braid_m = 0;
    a.twist = 0;
    a.spin_hz = 0;
    a.fork_chance = 0;
    a.strike_hz = 0;
    a.core_m = 0.03f;
    a.glow_m = 0.45f;
    a.core_rgb[0] = 0.72f, a.core_rgb[1] = 0.86f, a.core_rgb[2] = 1.0f;
    a.glow_rgb[0] = 0.2f, a.glow_rgb[1] = 0.42f, a.glow_rgb[2] = 1.0f;
    a.flash = 0.8f;
    a.flash_s = 0.05f;
    a.flicker = 0;
    a.shimmer = 0.15f;
    a.attack_s = 0.01f;
    a.release_s = float(kRailFadeS);
    a.light_cd = 1500;
    a.hit_cd = 900;
    a.root_cd = 300;
    a.light_rgb[0] = 0.4f, a.light_rgb[1] = 0.55f, a.light_rgb[2] = 1.0f;
    a.ember_s = 0.4f;
    return a;
  }();
  return l;
}

void rail_spiral(const double from[3], const double to[3], uint32_t seed, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  const double d[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
  const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
  if (len < 1e-4) return;
  const double f[3] = {d[0] / len, d[1] / len, d[2] / len};
  // Two axes across the line for the spiral.
  double a[3] = {0, 1, 0};
  if (std::abs(f[1]) > 0.9) a[0] = 1, a[1] = 0;
  double u[3] = {f[1] * a[2] - f[2] * a[1], f[2] * a[0] - f[0] * a[2], f[0] * a[1] - f[1] * a[0]};
  const double ul = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
  for (double& x : u) x /= ul;
  const double v[3] = {f[1] * u[2] - f[2] * u[1], f[2] * u[0] - f[0] * u[2],
                       f[0] * u[1] - f[1] * u[0]};
  static constexpr float kCore[3] = {0.9f, 0.95f, 1.0f};
  static constexpr float kCoil[3] = {0.25f, 0.45f, 1.0f};
  const int n = std::min(1500, int(len / 0.025));
  for (int i = 0; i < n; ++i) {
    const double s = len * i / n;
    const double ang = s * 2 * 3.14159265358979 / 0.6;  // a turn every 0.6 m
    const double c = std::cos(ang) * 0.07, sn = std::sin(ang) * 0.07;
    const double p[3] = {from[0] + f[0] * s + u[0] * c + v[0] * sn,
                         from[1] + f[1] * s + u[1] * c + v[1] * sn,
                         from[2] + f[2] * s + u[2] * c + v[2] * sn};
    Particle q = shine(p, kCoil, 2.0, 0.03, 0.9, r);
    for (int k = 0; k < 3; ++k) q.v[k] = float((u[k] * c + v[k] * sn) * 0.6);
    out->push_back(q);
    if (i % 3 == 0) {
      const double core[3] = {from[0] + f[0] * s, from[1] + f[1] * s, from[2] + f[2] * s};
      out->push_back(shine(core, kCore, 2.5, 0.02, 0.5, r));
    }
  }
}

const gr::BeamLook& plasma_look() {
  static const gr::BeamLook l = [] {
    gr::BeamLook a;
    a.step_m = 0.04f;
    a.wander = 0;  // one straight hot streak, as the bolt is
    a.pull = 1;
    a.filaments = 1;
    a.braid_m = 0;
    a.twist = 0;
    a.spin_hz = 0;
    a.fork_chance = 0;
    a.strike_hz = 0;
    // A yellow core in an orange sheath, held to a few times the eye's white so the picture's
    // tone keeps them yellow and orange: seen end on as it flies away it is a yellow spark in an
    // orange glow, never a white ball.
    a.core_m = 0.03f;
    a.glow_m = 0.11f;
    a.core_keys = 1.1f;
    a.glow_keys = 0.45f;
    a.core_rgb[0] = 1.0f, a.core_rgb[1] = 0.68f, a.core_rgb[2] = 0.16f;
    a.glow_rgb[0] = 1.0f, a.glow_rgb[1] = 0.42f, a.glow_rgb[2] = 0.04f;
    a.flash = 0;
    a.flash_s = 0;
    a.flicker = 0.1f;
    a.shimmer = 0.15f;
    a.attack_s = 0.004f;
    a.release_s = float(kPlasmaFadeS);
    a.light_cd = 0;  // the shot's own light rides it (shot_glow)
    a.hit_cd = 0;
    a.root_cd = 0;
    a.ember_s = 0;
    return a;
  }();
  return l;
}

const gr::BeamLook& rail_coil_look() {
  static const gr::BeamLook l = [] {
    gr::BeamLook a;
    a.step_m = 0.06f;  // a dozen steps a turn: a smooth line, never a polygon
    a.wander = 0;
    a.pull = 1;
    a.filaments = 1;
    a.braid_m = 0.075f;  // one line circling the beam
    a.twist = 1.4f;      // a turn every 0.7 m
    a.spin_hz = 0.35f;   // turning slowly as it fades
    a.fork_chance = 0;
    a.strike_hz = 0;
    a.core_m = 0.008f;
    a.glow_m = 0.08f;  // its faint glow
    a.core_cd = 4e3f;
    a.glow_cd = 40;
    a.core_rgb[0] = 0.62f, a.core_rgb[1] = 0.8f, a.core_rgb[2] = 1.0f;
    a.glow_rgb[0] = 0.18f, a.glow_rgb[1] = 0.38f, a.glow_rgb[2] = 1.0f;
    a.flash = 0.5f;
    a.flash_s = 0.05f;
    a.flicker = 0;
    a.shimmer = 0.1f;
    a.attack_s = 0.01f;
    a.release_s = float(kRailFadeS);
    a.light_cd = 0;  // the rail's lights are rail_lights'
    a.hit_cd = 0;
    a.root_cd = 0;
    a.ember_s = 0;
    return a;
  }();
  return l;
}

int rail_lights(const gr::BeamShot& shot, double t_s, Light* out) {
  const double d[3] = {shot.to[0] - shot.from[0], shot.to[1] - shot.from[1],
                       shot.to[2] - shot.from[2]};
  const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
  const double age = t_s - shot.born_s;
  if (len < 1e-4 || age < 0 || age > kRailFadeS) return 0;
  const double fade = (1 - age / kRailFadeS) * (1 - age / kRailFadeS);
  static constexpr float kRgb[3] = {0.4f, 0.55f, 1.0f};
  const int n = std::clamp(int(len / kRailLightEveryM), 1, kRailLights);
  for (int i = 0; i < n; ++i) {
    const double t = (i + 0.5) / n;
    const double at[3] = {shot.from[0] + d[0] * t, shot.from[1] + d[1] * t,
                          shot.from[2] + d[2] * t};
    out[i] = shot_glow(at, kRgb, kRailLightM, kRailLightLevel * fade, 0);
  }
  return n;
}

void ion_trail(const double from[3], const double to[3], uint32_t seed, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  const double d[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
  const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
  if (len < 1e-4) return;
  const double f[3] = {d[0] / len, d[1] / len, d[2] / len};
  static constexpr float kVapour[3] = {0.8f, 0.88f, 1.0f};
  // The air the slug burnt through: a thin pale vapour along the line that rises and spreads.
  const int m = std::min(400, int(len / 0.12));
  for (int i = 0; i < m; ++i) {
    const double s = len * (i + rnd(r, 0, 1)) / m;
    const double p[3] = {from[0] + f[0] * s, from[1] + f[1] * s, from[2] + f[2] * s};
    Particle q = puff(p, rnd(r, 0.04, 0.08), rnd(r, 0.12, 0.3), 0.75, rnd(r, 0.08, 0.16),
                      rnd(r, 1.2, 2.2), kVapour, r);
    out->push_back(q);
  }
}

void plasma_sheds(const double from[3], const double to[3], uint32_t seed, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  static constexpr float kHot[3] = {1.0f, 0.78f, 0.22f};    // fresh off the bolt
  static constexpr float kEmber[3] = {1.0f, 0.36f, 0.05f};  // the most of them, cooler
  const double d[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
  const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
  if (len < 1e-4) return;
  // The classic's line of specks, one each kBoltSpeckM, as soft glowing beads that hang where
  // the bolt passed, drift a little and dim from yellow to a dull orange.
  const int n = std::min(64, std::max(1, int(len / kBoltSpeckM)));
  for (int i = 0; i < n; ++i) {
    const double t = (i + rnd(r, 0, 1)) / n;
    const double p[3] = {from[0] + d[0] * t, from[1] + d[1] * t, from[2] + d[2] * t};
    const bool hot = rnd(r, 0, 1) < 0.25;
    Particle q =
        shine(p, hot ? kHot : kEmber, hot ? 1.5 : 1.0, hot ? 0.045 : 0.055, rnd(r, 0.3, 0.5), r);
    double v[3];
    unit(r, v);
    set_v(q, v, rnd(r, 0.15, 0.45));
    q.drag = 1.5f;
    q.fall = 0.08f;  // a slight sag as it fades
    q.glow = 1.0f;
    out->push_back(q);
  }
  // A small yellow glow round the bolt where it is now, gone by the next frame's: seen end on as
  // it flies away, a hot spark, never a ball.
  Particle head = shine(to, kHot, 1.4, 0.09, 0.03, r);
  for (float& v : head.v) v = 0;
  head.glow = 1.0f;
  out->push_back(head);
  // A faint orange haze along the line, the air it heated.
  if (rnd(r, 0, 1) < std::min(1.0, len / 0.3)) {
    const double t = rnd(r, 0, 1);
    const double p[3] = {from[0] + d[0] * t, from[1] + d[1] * t, from[2] + d[2] * t};
    Particle h = shine(p, kEmber, 0.18, 0.1, rnd(r, 0.25, 0.4), r);
    h.grow = 0.25f;
    h.opacity = 0.5f;
    h.glow = 1.0f;
    out->push_back(h);
  }
}

void blaster_hit(const double p[3], uint32_t seed, Particles* out, bool green) {
  Rng r = ge::core::make_rng(seed);
  for (int i = 0; i < 24; ++i) {
    double d[3];
    unit(r, d);
    Particle q = green ? shine(p, kBfgRgb, 2.0, 0.03, rnd(r, 0.15, 0.4), r)
                       : ember(p, d, rnd(r, 1.5, 4.0), 2600, 0.12, rnd(r, 0.15, 0.4), r);
    if (green) set_v(q, d, rnd(r, 1.5, 4.0));
    q.size = float(rnd(r, 0.02, 0.035));
    out->push_back(q);
  }
  for (int i = 0; i < 6; ++i)
    out->push_back(shine(p, green ? kBfgRgb : kBoltRgb, 3.0, 0.08, 0.15, r));
}

void tinted_hit(const double p[3], const double normal[3], const TintedHit& h, uint32_t seed,
                Particles* out) {
  Rng r = ge::core::make_rng(seed);
  const bool faced = normal[0] != 0 || normal[1] != 0 || normal[2] != 0;
  for (int i = 0; i < h.count; ++i) {
    double d[3];
    unit(r, d);
    if (faced) away_from(normal, d);
    Particle q = shine(p, h.rgb, 3.0, h.size_m, h.life_s, r);
    set_v(q, d, rnd(r, 0.3, 1.0) * h.speed);
    q.drag = 1.2f;
    q.fall = float(h.fall);
    q.streak = 0.02f;
    out->push_back(q);
  }
}

void bfg_burst(const double p[3], uint32_t seed, Particles* out) {
  Rng r = ge::core::make_rng(seed);
  for (int i = 0; i < 160; ++i) {
    double d[3];
    unit(r, d);
    Particle q = shine(p, kBfgRgb, 3.0, rnd(r, 0.06, 0.14), rnd(r, 0.6, 1.2), r);
    set_v(q, d, rnd(r, 2.0, 7.0));
    q.drag = 1.5f;
    out->push_back(q);
  }
}

}  // namespace shooters_edge::effects
