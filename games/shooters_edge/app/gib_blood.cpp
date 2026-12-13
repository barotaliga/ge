// The blood of a body burst apart (gib_blood.hpp).
//
// ge:summary The blood a body bursting apart throws: blobs, their flight, stains, pools, drips
// ge:keywords blood gibs r_blood_gibs gib-blood burst splatter ballistic stain pool drip
// ge:skill render shooter detail
// ge:test tests/shooters_edge_gib_blood_test.cpp
#include "shooters_edge/app/gib_blood.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "core/prng.hpp"
#include "shooters_edge/app/weapon_fx.hpp"

namespace shooters_edge::effects {

namespace {

namespace lm = ge::core::libm;
using ge::core::Rng;

constexpr double kBloodDensity = 1060;  // kg/m^3
constexpr double kBloodThick = 0.004;   // Pa s
constexpr double kBloodSpread = 0.5;    // a stain's diameter over the drop's, per Re^(1/4)
constexpr double kBodyMidUp = 0.25;     // the flung blobs leave this far round the middle, m
constexpr double kGushLo = 0.5, kGushHi = 2.0;     // m/s
constexpr double kFlingLo = 3.0, kFlingHi = 11.0;  // m/s
constexpr double kCarryShare = 0.8;                // the share of the pieces' way the blood keeps
constexpr double kGushCarry = 0.25;  // a gushing blob's share of it: it falls where the body burst
constexpr double kRunMl = 1.5;       // a wall's stain of this much blood runs

double rnd(Rng& r, double lo, double hi) { return ge::core::range(r, lo, hi); }

// A direction uniform over the sphere (rejection: no trigonometry).
void unit(Rng& r, double out[3]) {
  for (;;) {
    for (int k = 0; k < 3; ++k) out[k] = rnd(r, -1, 1);
    const double l2 = out[0] * out[0] + out[1] * out[1] + out[2] * out[2];
    if (l2 < 1e-4 || l2 > 1) continue;
    const double l = std::sqrt(l2);
    for (int k = 0; k < 3; ++k) out[k] /= l;
    return;
  }
}

// A standard normal by Box and Muller.
double normal(Rng& r) {
  const double u = std::max(ge::core::next(r), 1e-12), v = ge::core::next(r);
  return std::sqrt(-2 * lm::log(u)) * lm::cos(ge::core::kTau * v);
}

double dot(const double a[3], const double b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

// The flight's law from `x0`, `v0` after `s` s: position and speed.
void fly(const double x0[3], const double v0[3], double s, double x[3], double v[3]) {
  const double e = lm::exp(-kBlobDrag * s);
  const double vt[3] = {0, -kGibGravity / kBlobDrag, 0};  // the speed it settles to
  for (int k = 0; k < 3; ++k) {
    const double rel = v0[k] - vt[k];
    if (x) x[k] = x0[k] + vt[k] * s + rel * (1 - e) / kBlobDrag;
    if (v) v[k] = vt[k] + rel * e;
  }
}

}  // namespace

double gib_litres(double amount) {
  const double a = std::clamp(amount, 0.0, 2.0);
  return 2.5 * a * a;
}

void gib_drop_at(const GibDrop& d, double s, double out[3]) { fly(d.from, d.v, s, out, nullptr); }

void gib_drops(const GibBurst& b, uint32_t seed, const GibWorld& world, std::vector<GibDrop>& out) {
  out.clear();
  const double litres = gib_litres(b.amount);
  if (litres <= 0) return;
  Rng r = ge::core::make_rng(seed * 2654435761u + 0x91b0u);
  // As many blobs as the litre-amount asks (at least a few), their volumes log-normal, then scaled
  // to the litres.
  const int n = std::clamp(static_cast<int>(std::lround(kGibBlobs * b.amount * b.amount)), 4, 160);
  out.resize(static_cast<size_t>(n));
  double sum = 0;
  for (GibDrop& d : out) {
    d.volume_ml = kBlobMedianMl * lm::exp(1.1 * normal(r));
    sum += d.volume_ml;
  }
  const double scale = litres * 1000 / sum;
  const int gush = static_cast<int>(std::lround(kGushShare * n));
  int i = 0;
  for (GibDrop& d : out) {
    // Smaller than the burst's median, faster: read before the volumes are scaled to the litres.
    const double small =
        std::clamp(1 - lm::log(d.volume_ml / kBlobMedianMl + 1) / lm::log(10.0), 0.0, 1.0);
    d.volume_ml *= scale;
    d.diameter_m = lm::cbrt(6 * d.volume_ml * 1e-6 / ge::core::kPi);
    double way[3];
    unit(r, way);
    double speed, carry = kCarryShare;
    if (i++ < gush) {  // gushing: slow, mostly down
      way[1] = -std::fabs(way[1]) * 1.5 - 0.5;
      speed = rnd(r, kGushLo, kGushHi);
      carry = kGushCarry;
    } else {  // flung: the smaller the faster, a third more up than down
      if (way[1] < 0) way[1] *= 0.66;
      speed = rnd(r, kFlingLo, kFlingLo + (kFlingHi - kFlingLo) * (0.4 + 0.6 * small));
    }
    const double wl = std::sqrt(dot(way, way));
    for (int k = 0; k < 3; ++k) {
      way[k] /= wl;
      d.from[k] = b.at[k] + way[k] * kBodyMidUp * rnd(r, 0.2, 1.0);
      d.v[k] = way[k] * speed + carry * b.carry[k];
    }
    // Its flight, step by step, the line of each step traced.
    double was[3] = {d.from[0], d.from[1], d.from[2]};
    for (int step = 0; step * kStepS < kFlyS; ++step) {
      const double s = step * kStepS;
      double next[3];
      fly(d.from, d.v, s + kStepS, next, nullptr);
      GibStrike hit;
      if (world.trace && world.trace(world.ctx, was, next, &hit)) {
        d.lands = true;
        d.land_s = s + kStepS * std::clamp(hit.frac, 0.0, 1.0);
        for (int k = 0; k < 3; ++k) {
          d.at[k] = hit.at[k];
          d.normal[k] = hit.normal[k];
        }
        fly(d.from, d.v, d.land_s, nullptr, d.land_v);
        d.face = d.normal[1] > kFloorUp    ? GibFace::floor
                 : d.normal[1] < -kFloorUp ? GibFace::ceiling
                                           : GibFace::wall;
        break;
      }
      for (int k = 0; k < 3; ++k) was[k] = next[k];
    }
  }
}

GibSplat gib_splat(const GibDrop& d) {
  GibSplat s;
  if (!d.lands) return s;
  const double speed = std::sqrt(dot(d.land_v, d.land_v));
  const double into = std::max(-dot(d.land_v, d.normal), 0.0);
  // Its spread off the speed into the face (the Reynolds number of the drop's landing).
  const double re = kBloodDensity * std::max(into, 0.3) * d.diameter_m / kBloodThick;
  s.width_m = std::clamp(d.diameter_m * kBloodSpread * std::sqrt(std::sqrt(re)) * 2, kSplatMinM,
                         kSplatMaxM);
  const double slant = speed > 1e-6 ? std::max(into / speed, kSlantMin) : 1;
  s.length_m = std::min(s.width_m / slant, 2.5 * kSplatMaxM);
  // The way it slid: its speed laid on the face.
  double along[3];
  for (int k = 0; k < 3; ++k) along[k] = d.land_v[k] + into * d.normal[k];
  const double al = std::sqrt(dot(along, along));
  if (al > 1e-6 && s.length_m > s.width_m * 1.05)
    for (int k = 0; k < 3; ++k) s.along[k] = along[k] / al;
  else
    s.length_m = s.width_m;
  switch (d.face) {
    case GibFace::floor:
      if (d.volume_ml >= kPoolMl) {
        s.pools = true;
        s.pool_m = std::sqrt(4 * d.volume_ml * 1e-6 / (ge::core::kPi * kPoolFilmM));
      }
      break;
    case GibFace::wall:
      s.runs = d.volume_ml >= kRunMl;
      break;
    case GibFace::ceiling:
      s.drips = std::clamp(static_cast<int>(d.volume_ml / kDripMl), 0, kMostDrips);
      break;
  }
  return s;
}

double gib_drip_s(int k, uint32_t seed) {
  Rng r = ge::core::make_rng(seed * 2246822519u + 0xd819u);
  double s = rnd(r, 0.3, 0.9);
  for (int i = 0; i < k; ++i) s += rnd(r, 0.4, 1.0) * (1 + 0.6 * i);  // slower as it drains
  return s;
}

void gib_spray(const GibBurst& b, const std::vector<GibDrop>& drops, uint32_t seed,
               Particles* births) {
  if (births == nullptr || b.amount <= 0) return;
  Rng r = ge::core::make_rng(seed * 2246822519u + 0x5b7au);
  const bool lit = b.light[0] >= 0;
  constexpr float kSeen = 3.0f;  // as a hit's spray: a surface as the world pass shows it
  const float lum = 0.2126f * kBloodRgb[0] + 0.7152f * kBloodRgb[1] + 0.0722f * kBloodRgb[2];
  const auto colour = [&](ge::render::Particle& q, float dark) {
    q.albedo = lum * dark;
    for (int i = 0; i < 3; ++i) q.tint[i] = kBloodRgb[i] / lum;
    if (!lit) return;
    for (int i = 0; i < 3; ++i) q.tint[i] = kBloodRgb[i] * dark * b.light[i] * kSeen;
    q.kelvin = -1;
    q.cool_s = 0;
  };
  const auto speck = [&](const double p[3], const double v[3]) {
    ge::render::Particle q{};
    for (int k = 0; k < 3; ++k) {
      q.p[k] = static_cast<float>(p[k]);
      q.v[k] = static_cast<float>(v[k]);
    }
    q.fall = 1;
    q.opacity = 1;
    return q;
  };
  // Each blob: a few specks riding it, gone as it lands.
  for (const GibDrop& d : drops) {
    const int specks = std::clamp(2 + static_cast<int>(d.diameter_m * 300), 2, 7);
    const double life = d.lands ? d.land_s : kFlyS;
    for (int i = 0; i < specks; ++i) {
      double v[3];
      for (int k = 0; k < 3; ++k) v[k] = d.v[k] * rnd(r, 0.97, 1.03);
      ge::render::Particle q = speck(d.from, v);
      q.life = static_cast<float>(life * rnd(r, 0.92, 1.0));
      q.size = static_cast<float>(std::clamp(d.diameter_m * rnd(r, 0.5, 1.2), 0.006, 0.05));
      q.drag = static_cast<float>(kBlobDrag);
      q.streak = 0.02f;
      colour(q, static_cast<float>(rnd(r, 0.7, 1.0)));
      births->push_back(q);
    }
  }
  // The mist where it burst, and the small drops that rain onto the floor under it.
  const int mist = static_cast<int>(std::lround(60 * b.amount));
  for (int i = 0; i < mist; ++i) {
    double w[3];
    unit(r, w);
    double v[3];
    for (int k = 0; k < 3; ++k) v[k] = w[k] * rnd(r, 0.5, 3.0) + 0.5 * b.carry[k];
    ge::render::Particle q = speck(b.at, v);
    q.life = static_cast<float>(rnd(r, 0.3, 0.8));
    q.size = static_cast<float>(rnd(r, 0.02, 0.06));
    q.fall = 0.3f;
    q.drag = 3.0f;
    q.grow = 0.08f;
    q.opacity = 0.5f;
    colour(q, 0.8f);
    births->push_back(q);
  }
  const int rain = static_cast<int>(std::lround(120 * b.amount));
  for (int i = 0; i < rain; ++i) {
    double w[3];
    unit(r, w);
    w[1] = std::fabs(w[1]) * 0.7;
    double v[3];
    for (int k = 0; k < 3; ++k) v[k] = w[k] * rnd(r, 1.5, 7.0) + kCarryShare * b.carry[k];
    ge::render::Particle q = speck(b.at, v);
    q.life = static_cast<float>(rnd(r, 1.2, 2.2));
    q.size = static_cast<float>(rnd(r, 0.004, 0.012));
    q.drag = 0.4f;
    q.streak = 0.015f;
    q.floor_y = static_cast<float>(b.floor_y);
    colour(q, static_cast<float>(rnd(r, 0.6, 1.0)));
    births->push_back(q);
  }
}

void gib_down_face(const double n[3], double out[3]) {
  // Gravity (0, -1, 0) less its part into the face.
  const double into = -n[1];
  double d[3] = {-into * n[0], -1 - into * n[1], -into * n[2]};
  const double l = std::sqrt(dot(d, d));
  for (int k = 0; k < 3; ++k) out[k] = l > 1e-6 ? d[k] / l : 0;
}

GibStick gib_stick(double size_m, const double v[3], const double n[3], uint32_t seed) {
  GibStick k;
  if (size_m > kStickMaxM || n[1] > kFloorUp) return k;  // too big, or the floor
  if (-dot(v, n) < kStickSpeed) return k;
  Rng r = ge::core::make_rng(seed * 2654435761u + 0x51c4u);
  if (rnd(r, 0, 1) >= kStickChance) return k;
  k.sticks = true;
  k.ceiling = n[1] < -kFloorUp;
  if (k.ceiling) {
    k.hold_s = rnd(r, 0.3, 2.0);
    return k;
  }
  // The slope's share of gravity drives the slide: a wall's whole, an overhang's less.
  const double slope = std::sqrt(std::max(1 - n[1] * n[1], 0.0));
  k.hold_s = rnd(r, 0.15, 1.0);
  k.crawl = rnd(r, 0.04, 0.2) * slope;
  k.slide_m = rnd(r, 0.12, 0.7);
  return k;
}

GibStuck gib_stuck_at(const GibStick& k, double s) {
  GibStuck at;
  if (!k.sticks || s <= k.hold_s) return at;
  if (k.ceiling || k.crawl <= 0) {
    at.gone = true;
    return at;
  }
  const double u = s - k.hold_s;
  at.down_m = k.crawl * (u - kSlideTauS * (1 - lm::exp(-u / kSlideTauS)));
  if (at.down_m >= k.slide_m) {
    at.down_m = k.slide_m;
    at.gone = true;
  }
  return at;
}

}  // namespace shooters_edge::effects
