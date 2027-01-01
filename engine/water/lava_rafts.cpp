// The lava's rafts: the melt's turning, contact, birth, growth, sinking, bubbles and drops.
//
// ge:summary The lava lake's step: the melt's cells, the rafts' contact and lives, the gas
// ge:keywords lava crust raft step contact relax birth sink bubble burst drop melt-velocity
// ge:skill water
// ge:test tests/water_lava_rafts_test.cpp
#include "water/lava_rafts.hpp"

#include <algorithm>
#include <cmath>
#include <span>
#include <utility>

#include "core/libm/libm.hpp"

namespace ge::water {

namespace {

namespace lm = core::libm;

constexpr double kPi = 3.14159265358979323846;
constexpr double kArea = kRaftTile * kRaftTile;
constexpr size_t kSwellWaves = 9, kTurnWaves = 6;
constexpr int kMeltEvery = 6;      // steps between two readings of the melt's motion
constexpr double kNewborn = 0.12;  // m: a raft's radius as its skin first holds
constexpr double kGrowth = 0.16;   // m/s: how fast a free raft's edge freezes outward
constexpr double kLeast = 0.3;     // the smallest and the largest grown raft's radius, in plates
constexpr double kMost = 0.8;
constexpr double kSinkS = 5;         // s: how long a raft takes to go under
constexpr double kTau = 0.33;        // s: how fast a raft takes up the melt's motion
constexpr double kClearance = 0.16;  // plates: the open melt a new raft needs round it

double cell_m(const LavaLake& lake) { return kRaftTile / lake.cells; }

int cell_of(const LavaLake& lake, double a) {
  return std::min(static_cast<int>(a / cell_m(lake)), lake.cells - 1);
}

void fill_cells(LavaLake& lake) {
  const size_t cells = static_cast<size_t>(lake.cells) * lake.cells, n = lake.rafts.size();
  const double wide = cell_m(lake);
  const auto cell = [&](double a) { return std::min(static_cast<int>(a / wide), lake.cells - 1); };
  std::array<uint16_t, kRaftsMost> in;  // each raft's cell (at most 64 x 64)
  std::array<int, size_t{64} * 64> next;
  lake.start.assign(cells + 1, 0);
  lake.order.resize(n);
  for (size_t i = 0; i < n; ++i) {
    const Raft& r = lake.rafts[i];
    in[i] = static_cast<uint16_t>(cell(r.z) * lake.cells + cell(r.x));
    ++lake.start[in[i] + size_t{1}];
  }
  for (size_t c = 0; c < cells; ++c) {
    next[c] = lake.start[c];
    lake.start[c + 1] += lake.start[c];
  }
  for (size_t i = 0; i < n; ++i)
    lake.order[static_cast<size_t>(next[in[i]]++)] = static_cast<int>(i);
  lake.touched = false;
}

// `visit(index)` for every raft in the cells round (x, z) (a cell is as wide as two of the largest
// rafts side by side).
template <class Visit>
void near_rafts(const LavaLake& lake, double x, double z, Visit&& visit) {
  const int cx = cell_of(lake, x), cz = cell_of(lake, z), n = lake.cells;
  for (int dz = -1; dz <= 1; ++dz) {
    for (int dx = -1; dx <= 1; ++dx) {
      const size_t c = static_cast<size_t>((cz + dz + n) % n) * n + (cx + dx + n) % n;
      for (int k = lake.start[c]; k < lake.start[c + 1]; ++k)
        visit(static_cast<size_t>(lake.order[static_cast<size_t>(k)]));
    }
  }
}

// THE MELT'S MOTION: waves that repeat on the tile, each drifting slowly in phase. The first
// kSwellWaves are a potential's (the melt wells up at its hollows and spreads to its crests), the
// rest a stream function's (it turns).
struct MeltWave {
  int nx = 0, nz = 0;
  double amp = 0, phase = 0, rate = 0;
};

std::array<MeltWave, kSwellWaves + kTurnWaves> melt_waves(const RaftSpec& spec) {
  core::Rng rng = core::make_rng(spec.seed * 7919u + 13u);
  std::array<MeltWave, kSwellWaves + kTurnWaves> out;
  const double each = spec.speed * std::sqrt(2.0 / static_cast<double>(out.size()));
  for (MeltWave& w : out) {
    // 3 to 7 waves across the tile: cells 7 to 17 m wide.
    double k2 = 0;
    do {
      w.nx = core::int_in(rng, -7, 7);
      w.nz = core::int_in(rng, -7, 7);
      k2 = w.nx * w.nx + w.nz * w.nz;
    } while (k2 < 9 || k2 > 49);
    w.amp = each / (2 * kPi * std::sqrt(k2) / kRaftTile);
    w.phase = core::range(rng, 0, 2 * kPi);
    // Two draws: a line each, or the compiler picks which comes first.
    const double rate = core::range(rng, 0.03, 0.08);
    w.rate = core::chance(rng, 0.5) ? rate : -rate;
  }
  return out;
}

void read_melt(LavaLake& lake) {
  using Row = std::array<double, kMeltSide>;
  // One row's sums at a time, each its own run of numbers, so the compiler takes four at once.
  struct Read {
    Row sx, cx, sz, cz;
    double phi_x = 0, phi_z = 0, phi_up = 0;  // what a wave's cosine and sine weigh in the three
  };
  const auto waves = melt_waves(lake.spec);
  std::array<Read, kSwellWaves + kTurnWaves> reads;
  for (size_t w = 0; w < waves.size(); ++w) {
    const MeltWave& wave = waves[w];
    Read& r = reads[w];
    const double kx = 2 * kPi * wave.nx / kRaftTile, kz = 2 * kPi * wave.nz / kRaftTile;
    const double phase = wave.phase + wave.rate * lake.t;
    const bool swell = w < kSwellWaves;
    r.phi_x = wave.amp * (swell ? kx : kz);
    r.phi_z = swell ? wave.amp * kz : -(wave.amp * kx);
    r.phi_up = swell ? wave.amp * (kx * kx + kz * kz) : 0;
    for (size_t i = 0; i < kMeltSide; ++i) {
      const double at = static_cast<double>(i) * (2 * kPi / kMeltSide);
      r.sx[i] = lm::sin(wave.nx * at + phase);
      r.cx[i] = lm::cos(wave.nx * at + phase);
      r.sz[i] = lm::sin(wave.nz * at);
      r.cz[i] = lm::cos(wave.nz * at);
    }
  }
  for (size_t j = 0; j < kMeltSide; ++j) {
    std::array<float, kMeltSide> x{}, z{}, up{};
    for (size_t w = 0; w < reads.size(); ++w) {
      const Read& r = reads[w];
      const double sz = r.sz[j], cz = r.cz[j];
      for (size_t i = 0; i < kMeltSide; ++i) {
        const double c = r.cx[i] * cz - r.sx[i] * sz;
        x[i] += static_cast<float>(r.phi_x * c);
        z[i] += static_cast<float>(r.phi_z * c);
      }
      if (w >= kSwellWaves) continue;
      for (size_t i = 0; i < kMeltSide; ++i)
        up[i] -= static_cast<float>(r.phi_up * (r.sx[i] * cz + r.cx[i] * sz));
    }
    for (size_t i = 0; i < kMeltSide; ++i) lake.melt[j * kMeltSide + i] = {x[i], z[i], up[i]};
  }
  double sum = 0;
  for (const auto& m : lake.melt) sum += double{m[2]} * m[2];
  lake.swell_rms = std::max(std::sqrt(sum / static_cast<double>(lake.melt.size())), 1e-6);
}

// The melt between the grid's points round (x, z): `read(k)` is its k-th number there (`melt_at`).
struct MeltPlace {
  const std::array<float, 3>*a, *b, *c, *d;
  double fu, fv;
  double read(size_t k) const {
    return ((*a)[k] * (1 - fu) + (*b)[k] * fu) * (1 - fv) +
           ((*c)[k] * (1 - fu) + (*d)[k] * fu) * fv;
  }
};
MeltPlace melt_place(const LavaLake& lake, double x, double z) {
  static_assert((kMeltSide & (kMeltSide - 1)) == 0);
  constexpr size_t last = kMeltSide - 1;
  const double u = x / kRaftTile * kMeltSide, v = z / kRaftTile * kMeltSide;
  const auto i = static_cast<size_t>(u), j = static_cast<size_t>(v);
  const auto at = [&](size_t p, size_t q) {
    return &lake.melt[(q & last) * kMeltSide + (p & last)];
  };
  return {.a = at(i, j),
          .b = at(i + 1, j),
          .c = at(i, j + 1),
          .d = at(i + 1, j + 1),
          .fu = u - static_cast<double>(i),
          .fv = v - static_cast<double>(j)};
}

// The open melt round (x, z): the distance to the nearest raft's edge, m (at most 9).
double clearance(const LavaLake& lake, double x, double z) {
  double least = 9;
  near_rafts(lake, x, z, [&](size_t i) {
    const Raft& r = lake.rafts[i];
    const double dx = tile_gap(r.x, x), dz = tile_gap(r.z, z);
    least = std::min(least, std::sqrt(dx * dx + dz * dz) - r.r);
  });
  return least;
}

double grown_radius(LavaLake& lake) {
  const double u = core::next(lake.rng);
  return lake.spec.plate * (kLeast + (kMost - kLeast) * u * u);
}

// What a raft's neighbours do to it in a step: the shove along x and z (m), the turn, the squeeze.
struct Push {
  double x = 0, z = 0, turn = 0, squeeze = 0;
};

// Every pair of rafts that touch, once, each push added in the rafts' own order (so the sums are
// the same to the bit however the cells lie).
void push_apart(const LavaLake& lake, std::span<Push> push) {
  const size_t count = lake.rafts.size();
  const int n = lake.cells;
  // The rafts in the cells' order, only what tells two apart: most pairs looked at do not touch.
  struct Spot {
    double x, z, r;
    size_t index;
  };
  std::array<Spot, kRaftsMost> spots;
  for (size_t k = 0; k < count; ++k) {
    const auto index = static_cast<size_t>(lake.order[k]);
    const Raft& r = lake.rafts[index];
    spots[k] = {.x = r.x, .z = r.z, .r = r.r, .index = index};
  }
  const auto touch = [&](size_t i, const Raft& a, const Spot& s, double dx, double dz) {
    // Their corners reach past their radius and crumple: they touch a little inside it.
    const double reach = 0.94 * (a.r + s.r);
    const double d2 = dx * dx + dz * dz;
    if (d2 >= reach * reach || s.index <= i) return;
    const Raft& b = lake.rafts[s.index];
    Push &pa = push[i], &pb = push[s.index];
    const double d = std::sqrt(std::max(d2, 1e-8));
    const double over = reach - d, nx = dx / d, nz = dz / d;
    const double wa = b.r * b.r / (a.r * a.r + b.r * b.r), wb = 1 - wa;
    const double p = 0.3 * over;
    pa.x -= p * wa * nx;
    pa.z -= p * wa * nz;
    pb.x += p * wb * nx;
    pb.z += p * wb * nz;
    // Sliding past each other, they turn.
    const double slide = (b.vx - a.vx) * -nz + (b.vz - a.vz) * nx;
    pa.turn += 0.5 * slide / a.r;
    pb.turn += 0.5 * slide / b.r;
    pa.squeeze += over / a.r;
    pb.squeeze += over / b.r;
  };
  const double wide = cell_m(lake);
  const auto cell = [&](double v) { return std::min(static_cast<int>(v / wide), n - 1); };
  const auto start = [&](int c) { return static_cast<size_t>(lake.start[static_cast<size_t>(c)]); };
  for (size_t i = 0; i < count; ++i) {
    const Raft& a = lake.rafts[i];
    const int cx = cell(a.x), cz = cell(a.z);
    if (cx > 0 && cz > 0 && cx < n - 1 && cz < n - 1 && n > 4) {
      // Off the tile's edge: a row's three cells lie side by side, and nothing wraps.
      for (int row = (cz - 1) * n + cx; row <= (cz + 1) * n + cx; row += n) {
        const size_t end = start(row + 2);
        for (size_t k = start(row - 1); k < end; ++k)
          touch(i, a, spots[k], spots[k].x - a.x, spots[k].z - a.z);
      }
      continue;
    }
    for (int dz = -1; dz <= 1; ++dz) {
      for (int dx = -1; dx <= 1; ++dx) {
        const int c = ((cz + dz + n) % n) * n + (cx + dx + n) % n;
        for (size_t k = start(c); k < start(c + 1); ++k)
          touch(i, a, spots[k], tile_gap(spots[k].x, a.x), tile_gap(spots[k].z, a.z));
      }
    }
  }
}

void move_rafts(LavaLake& lake) {
  constexpr double dt = kRaftStep;
  std::array<Push, kRaftsMost> push;
  push_apart(lake, push);
  const double take = dt / kTau;
  for (size_t i = 0; i < lake.rafts.size(); ++i) {
    Raft& r = lake.rafts[i];
    const MeltPlace m = melt_place(lake, r.x, r.z);
    const Push& by = push[i];
    r.vx += (m.read(0) - r.vx) * take;
    r.vz += (m.read(1) - r.vz) * take;
    r.spin += (by.turn * 0.4 - r.spin) * take;
    r.spin = std::clamp(r.spin, -1.2, 1.2);
    const double most = 1.2 * dt;  // never faster than this off a neighbour
    const double p = std::sqrt(by.x * by.x + by.z * by.z);
    const double k = p > most ? most / p : 1;
    r.x = tile_wrap(r.x + r.vx * dt + by.x * k);
    r.z = tile_wrap(r.z + r.vz * dt + by.z * k);
    r.angle += r.spin * dt;
    r.squeeze += (by.squeeze - r.squeeze) * take;
  }
}

void live_rafts(LavaLake& lake) {
  constexpr double dt = kRaftStep;
  const RaftSpec& s = lake.spec;
  double covered = 0;
  for (Raft& r : lake.rafts) {
    r.age += dt;
    r.heat = std::max(0.0, r.heat - dt / 9);
    if (r.r < r.grown && r.squeeze < 0.12) {
      r.r = std::min(r.grown, r.r + kGrowth * dt);
    } else if (r.squeeze > 0.35) {
      r.r = std::max(0.6 * kLeast * s.plate, r.r - 0.1 * r.squeeze * dt);
    }
    if (r.sink > 0) {
      r.sink += dt / kSinkS;
    } else if (r.age > 5) {
      // Old rafts go first, and where the melt goes down; none while the lake lies too open.
      const double down = std::max(0.0, -melt_place(lake, r.x, r.z).read(2) / lake.swell_rms);
      const double full = std::clamp(1 + 6 * (lake.covered - s.cover), 0.1, 3.0);
      const double rate = (r.age / s.life) * (0.35 + 1.6 * down + 2 * r.squeeze) * full / s.life;
      if (core::chance(lake.rng, rate * dt * 2)) {
        r.sink = 1e-3;
        r.sink_dir = core::range(lake.rng, 0, 2 * kPi);
      }
    }
    covered += kPi * r.r * r.r * (1 - 0.7 * std::min(r.sink, 1.0));
  }
  std::erase_if(lake.rafts, [](const Raft& r) { return r.sink >= 1; });
  lake.covered = covered / kArea;
}

void bear_raft(LavaLake& lake, double x, double z, double r, double age) {
  if (lake.rafts.size() >= kRaftsMost) return;
  Raft raft;
  raft.x = x;
  raft.z = z;
  raft.grown = grown_radius(lake);
  raft.r = std::min(r, raft.grown);
  raft.age = age;
  raft.angle = core::range(lake.rng, 0, 2 * kPi);
  const std::array<double, 3> m = melt_at(lake, x, z);
  raft.vx = m[0];
  raft.vz = m[1];
  raft.id = lake.next_id++;
  lake.rafts.push_back(raft);
}

void bear_rafts(LavaLake& lake) {
  const double want = lake.spec.cover - lake.covered;
  if (want <= 0) return;
  const int tries = std::min(40, 4 + static_cast<int>(400 * want));
  for (int k = 0; k < tries; ++k) {
    const double x = core::range(lake.rng, 0, kRaftTile), z = core::range(lake.rng, 0, kRaftTile);
    // Skin forms where the melt lies still or comes together, last on a rift's fresh melt.
    const double up = melt_place(lake, x, z).read(2) / lake.swell_rms;
    if (core::chance(lake.rng, std::clamp(0.35 + 0.4 * up, 0.0, 0.95))) continue;
    if (clearance(lake, x, z) < kNewborn + kClearance * lake.spec.plate) continue;
    bear_raft(lake, x, z, kNewborn, 0);
  }
}

// Drops thrown out of a ring `radius` round (x, z): up to `up` m/s up and `out` m/s out, `size` m
// in radius. Each flattens as it lands, the largest `splat` m wide, and goes with a fine one that
// leaves no mark: the melt and its rafts never feel how many of those there are.
struct Thrown {
  int drops = 0;
  double radius = 0.3, out = 1, up = 2, size = 0.02, splat = 0.13;
};
constexpr double kFine = 0.6;  // a fine drop's size over the other's
LavaDrop thrown_drop(core::Rng& rng, double t, double x, double z, const Thrown& how) {
  LavaDrop d;
  const double a = core::range(rng, 0, 2 * kPi);
  const double out = core::range(rng, 0.25, 1) * how.out;
  const double off = core::range(rng, 0.2, 0.9) * how.radius;
  d.x = tile_wrap(x + off * lm::cos(a));
  d.z = tile_wrap(z + off * lm::sin(a));
  d.vx = out * lm::cos(a);
  d.vz = out * lm::sin(a);
  // A few go high, most hardly clear the surface; most are small.
  const double u = core::next(rng);
  d.vy = how.up * (0.35 + 0.65 * u * u);
  d.t0 = t;
  d.down = t + 2 * d.vy / kLavaGravity;
  const double v = core::next(rng);
  d.size = how.size * (0.25 + 0.75 * v * v * v);
  d.splat = how.splat * (0.25 + 0.75 * v * v);
  d.seed = rng.a;
  return d;
}
void throw_drops(LavaLake& lake, double x, double z, const Thrown& t) {
  for (int k = 0; k < t.drops && lake.drops.size() < kLavaDropsMost; ++k) {
    const LavaDrop d = thrown_drop(lake.rng, lake.t, x, z, t);
    lake.drops.push_back(d);
    if (lake.drops.size() >= kLavaDropsMost) return;
    core::Rng own = core::make_rng(d.seed);
    LavaDrop fine = thrown_drop(own, lake.t, x, z, t);
    fine.size *= kFine;
    fine.splat = 0;
    lake.drops.push_back(fine);
  }
}

void note(LavaLake& lake, LavaEvent::Kind kind, double x, double z, double size) {
  lake.events[static_cast<size_t>(lake.happened++ % kLavaEventsKept)] = {
      .kind = kind, .x = x, .z = z, .size = size, .seed = lake.rng.a};
}

// THE GAS. A burst: a stamp on the melt, its drops thrown out, the rafts over it broken.
void burst(LavaLake& lake, const LavaBubble& b) {
  const bool blast = b.size > 0.33;
  note(lake, LavaEvent::Kind::burst, b.x, b.z, b.size);
  lake.stamps.push_back({.x = b.x, .z = b.z, .radius = 1.5 * b.size, .heat = 1, .push = -2.2});
  throw_drops(lake, b.x, b.z,
              {.drops = blast ? core::int_in(lake.rng, 16, 30) : core::int_in(lake.rng, 3, 8),
               .radius = b.size,
               .out = blast ? 1.7 : 0.9,
               .up = blast ? 6.2 : 3.0,
               .size = blast ? 0.045 : 0.022,
               .splat = blast ? 0.338 : 0.1508});
  const auto cx = static_cast<size_t>(b.x / kRaftTile * kGlowSide) % kGlowSide;
  const auto cz = static_cast<size_t>(b.z / kRaftTile * kGlowSide) % kGlowSide;
  lake.glow[cz * kGlowSide + cx] += blast ? 1.4 : 0.25;
  if (blast) {
    touch_lava(lake, {.x = b.x, .z = b.z, .radius = 1.8 * b.size, .strength = 0.8, .hit = true});
  }
}

void raise_gas(LavaLake& lake) {
  constexpr double dt = kRaftStep;
  const double temper = lake.spec.temper;
  // On the tile's 2600 m^2: small bubbles all over the open melt, and now and then a blast.
  lake.bubbles_due += 44 * temper * dt;
  lake.blasts_due += 1.3 * temper * dt;
  while (lake.bubbles_due >= 1) {
    lake.bubbles_due -= 1;
    const double x = core::range(lake.rng, 0, kRaftTile), z = core::range(lake.rng, 0, kRaftTile);
    const double size = core::range(lake.rng, 0.07, 0.2);
    if (lake.bubbles.size() >= kLavaBubblesMost || clearance(lake, x, z) < 0.6 * size) continue;
    lake.bubbles.push_back({.x = x,
                            .z = z,
                            .born = lake.t,
                            .swell = core::range(lake.rng, 0.7, 1.6),
                            .size = size,
                            .seed = lake.rng.a});
  }
  while (lake.blasts_due >= 1) {
    lake.blasts_due -= 1;
    if (lake.bubbles.size() >= kLavaBubblesMost) continue;
    LavaBubble b;
    b.x = core::range(lake.rng, 0, kRaftTile);
    b.z = core::range(lake.rng, 0, kRaftTile);
    b.born = lake.t;
    b.swell = core::range(lake.rng, 1.4, 2.4);
    b.size = core::range(lake.rng, 0.36, 0.7);
    b.seed = lake.rng.a;
    lake.bubbles.push_back(b);
  }
  for (size_t i = 0; i < lake.bubbles.size();) {
    LavaBubble& b = lake.bubbles[i];
    const std::array<double, 3> m = melt_at(lake, b.x, b.z);
    b.x = tile_wrap(b.x + m[0] * dt);
    b.z = tile_wrap(b.z + m[1] * dt);
    if (lake.t < b.born + b.swell) {
      ++i;
      continue;
    }
    const LavaBubble done = b;
    lake.bubbles.erase(lake.bubbles.begin() + static_cast<std::ptrdiff_t>(i));
    burst(lake, done);
  }
  std::erase_if(lake.drops, [&](const LavaDrop& d) {
    if (lake.t < d.down) return false;
    if (d.splat <= 0) return true;
    const double air = d.down - d.t0;
    lake.stamps.push_back({.x = tile_wrap(d.x + d.vx * air),
                           .z = tile_wrap(d.z + d.vz * air),
                           .radius = d.splat,
                           .heat = 0.92,
                           .push = -0.25 * d.vy});
    return true;
  });
}

void read_glow(LavaLake& lake) {
  constexpr double cell = kRaftTile / kGlowSide;
  std::array<double, static_cast<size_t>(kGlowSide) * kGlowSide> covered{};
  for (const Raft& r : lake.rafts) {
    const double u = r.x / cell - 0.5 + kGlowSide, v = r.z / cell - 0.5 + kGlowSide;
    const auto i = static_cast<size_t>(u), j = static_cast<size_t>(v);
    const double fu = u - static_cast<double>(i), fv = v - static_cast<double>(j);
    const double a = kPi * r.r * r.r * (1 - 0.7 * r.sink) / (cell * cell);
    const auto at = [&](size_t x, size_t z) -> double& {
      return covered[(z % kGlowSide) * kGlowSide + x % kGlowSide];
    };
    at(i, j) += a * (1 - fu) * (1 - fv);
    at(i + 1, j) += a * fu * (1 - fv);
    at(i, j + 1) += a * (1 - fu) * fv;
    at(i + 1, j + 1) += a * fu * fv;
  }
  double mean = 0;
  for (const double c : covered) mean += std::max(1 - c, 0.0) / static_cast<double>(covered.size());
  mean = std::max(mean, 0.05);
  for (size_t c = 0; c < covered.size(); ++c) {
    const double open = std::max(1 - covered[c], 0.0) / mean;
    lake.glow[c] += (open - lake.glow[c]) * (kRaftStep / 0.4);
  }
}

// Raft `index` broken, its pieces thrown out from (x, z) at up to `speed` m/s.
void break_raft(LavaLake& lake, size_t index, double x, double z, double speed) {
  const Raft whole = lake.rafts[index];
  note(lake, LavaEvent::Kind::crack, whole.x, whole.z, whole.r);
  const int pieces = whole.r > 0.75 ? 5 : 3;
  for (int k = 0; k < pieces; ++k) {
    const double a = whole.angle + k * (2 * kPi / pieces);
    Raft part = whole;
    part.id = lake.next_id++;
    part.r = part.grown = (pieces == 5 ? 0.4 : 0.52) * whole.r * core::range(lake.rng, 0.75, 1.1);
    part.x = tile_wrap(whole.x + 0.56 * whole.r * lm::cos(a));
    part.z = tile_wrap(whole.z + 0.56 * whole.r * lm::sin(a));
    const double dx = tile_gap(part.x, x), dz = tile_gap(part.z, z);
    const double d = std::max(std::sqrt(dx * dx + dz * dz), 0.05);
    const double thrown = speed / (0.6 + d);
    part.vx = whole.vx + thrown * dx / d;
    part.vz = whole.vz + thrown * dz / d;
    part.spin = core::range(lake.rng, -1.2, 1.2) * std::min(speed, 1.5);
    part.heat = 1;
    if (k == 0) {
      lake.rafts[index] = part;
    } else if (lake.rafts.size() < kRaftsMost) {
      lake.rafts.push_back(part);
    }
  }
}

}  // namespace

double tile_gap(double a, double b) {
  double d = a - b;
  if (d > 0.5 * kRaftTile) d -= kRaftTile;
  if (d < -0.5 * kRaftTile) d += kRaftTile;
  return d;
}

double tile_wrap(double a) {
  a -= std::floor(a / kRaftTile) * kRaftTile;
  return a >= kRaftTile || a < 0 ? 0 : a;
}

std::array<double, 3> melt_at(const LavaLake& lake, double x, double z) {
  const MeltPlace p = melt_place(lake, x, z);
  return {p.read(0), p.read(1), p.read(2)};
}

LavaLake make_lava(const RaftSpec& spec) {
  LavaLake lake;
  lake.spec = spec;
  lake.spec.plate = std::clamp(spec.plate, 0.6, 6.0);
  lake.spec.cover = std::clamp(spec.cover, 0.0, 0.97);
  lake.spec.life = std::max(spec.life, 8.0);
  lake.rng = core::make_rng(spec.seed);
  lake.glow.fill(1);
  // A cell holds two of the largest rafts side by side.
  lake.cells = std::clamp(static_cast<int>(kRaftTile / (2 * kMost * lake.spec.plate + 0.1)), 3, 64);
  read_melt(lake);
  fill_cells(lake);
  double covered = 0;
  for (int k = 0; k < 9000 && covered < lake.spec.cover * kArea; ++k) {
    const double x = core::range(lake.rng, 0, kRaftTile), z = core::range(lake.rng, 0, kRaftTile);
    const double room = clearance(lake, x, z);
    if (room < kLeast * lake.spec.plate) continue;
    bear_raft(lake, x, z, room, core::next(lake.rng) * lake.spec.life);
    covered += kPi * lake.rafts.back().r * lake.rafts.back().r;
    fill_cells(lake);
  }
  for (int k = 0; k < 90; ++k) step_lava(lake);
  lake.stamps.clear();
  return lake;
}

void step_lava(LavaLake& lake) {
  lake.t += kRaftStep;
  if (lake.steps++ % kMeltEvery == 0) read_melt(lake);
  if (lake.touched) fill_cells(lake);
  move_rafts(lake);
  live_rafts(lake);
  fill_cells(lake);
  const size_t before = lake.rafts.size();
  bear_rafts(lake);
  if (lake.rafts.size() != before) fill_cells(lake);
  raise_gas(lake);
  read_glow(lake);
  if (lake.touched) fill_cells(lake);
}

void touch_lava(LavaLake& lake, const LavaTouch& touch) {
  const double x = tile_wrap(touch.x), z = tile_wrap(touch.z);
  const double strength = std::clamp(touch.strength, 0.0, 3.0);
  if (strength <= 0) return;
  const double moving = std::sqrt(touch.vx * touch.vx + touch.vz * touch.vz);
  // A blow reaches past what it lands on.
  const double wide = touch.hit ? touch.radius * (1.2 + 0.5 * strength) : touch.radius;
  lake.touched = true;
  std::vector<size_t> broken;
  near_rafts(lake, x, z, [&](size_t i) {
    Raft& r = lake.rafts[i];
    const double dx = tile_gap(r.x, x), dz = tile_gap(r.z, z);
    const double d = std::sqrt(dx * dx + dz * dz), reach = wide + r.r;
    if (d >= reach) return;
    const double near = 1 - d / reach, nx = d > 1e-6 ? dx / d : 1, nz = d > 1e-6 ? dz / d : 0;
    // A blow, or a leg walked through the middle of it, breaks a raft; a small one is only pushed.
    if (r.r > 0.34 && r.sink == 0 && d < (touch.hit ? r.r + 0.3 * wide : 0.8 * r.r) &&
        (touch.hit || moving > 0.4)) {
      broken.push_back(i);
      return;
    }
    if (touch.hit) {
      r.vx += 2.6 * strength * near * nx;
      r.vz += 2.6 * strength * near * nz;
      r.heat = std::max(r.heat, std::min(1.0, 1.4 * near * strength));
      return;
    }
    // Shoved off the leg, and dragged with it.
    const double free = std::min(1.0, strength) * kRaftStep;
    r.x = tile_wrap(r.x + nx * (reach - d) * free * 7);
    r.z = tile_wrap(r.z + nz * (reach - d) * free * 7);
    r.vx += (0.6 * touch.vx - r.vx) * near * std::min(1.0, 5 * free);
    r.vz += (0.6 * touch.vz - r.vz) * near * std::min(1.0, 5 * free);
    r.heat = std::max(r.heat, 0.8 * near);
  });
  for (const size_t i : broken) {
    break_raft(lake, i, x, z, touch.hit ? 2.4 * strength : 0.35 + 0.3 * std::min(moving, 4.0));
  }
  if (touch.hit) {
    note(lake, LavaEvent::Kind::plunge, x, z, touch.radius);
    lake.stamps.push_back({.x = x, .z = z, .radius = wide, .heat = 1, .push = -2.5 * strength});
    throw_drops(lake, x, z,
                {.drops = static_cast<int>(9 * strength),
                 .radius = touch.radius,
                 .out = 0.7 + 0.7 * strength,
                 .up = 2.4 + 1.3 * strength,
                 .size = 0.022 + 0.008 * strength,
                 .splat = 0.13 + 0.052 * strength});
  } else {
    lake.stamps.push_back({.x = x,
                           .z = z,
                           .radius = 1.3 * touch.radius,
                           .heat = 1,
                           .push = -0.2 * strength * std::min(moving, 4.0)});
  }
}

double lava_level(const LavaLake& lake, double x, double z, double radius) {
  constexpr double cell = kRaftTile / kGlowSide;
  const int reach = std::min(static_cast<int>(radius / cell) + 1, kGlowSide / 2 - 1);
  const int cx = static_cast<int>(tile_wrap(x) / cell), cz = static_cast<int>(tile_wrap(z) / cell);
  double sum = 0, weight = 0;
  for (int j = cz - reach; j <= cz + reach; ++j) {
    for (int i = cx - reach; i <= cx + reach; ++i) {
      const double dx = tile_gap((i + 0.5) * cell, tile_wrap(x));
      const double dz = tile_gap((j + 0.5) * cell, tile_wrap(z));
      const double w = std::max(0.0, 1 - (dx * dx + dz * dz) / ((radius + cell) * (radius + cell)));
      const auto at = static_cast<size_t>((j + kGlowSide) % kGlowSide) * kGlowSide +
                      static_cast<size_t>((i + kGlowSide) % kGlowSide);
      sum += w * lake.glow[at];
      weight += w;
    }
  }
  return weight > 0 ? std::clamp(sum / weight, 0.4, 2.2) : 1;
}

}  // namespace ge::water
