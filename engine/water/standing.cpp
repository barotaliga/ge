// The standing water's waves, reach and drops (standing.hpp); its surface for a drawer is
// standing_field.cpp's.
//
// ge:summary Defines standing water: the wave steps, the hold on a body, the drops' ways
// ge:keywords water standing teleporter portal wave-step neumann arms hold spring drops hermite
// ge:skill water
// ge:test tests/water_standing_test.cpp
#include "water/standing.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/math.hpp"

namespace ge::water {

namespace {

namespace libm = core::libm;
using core::clamp;
using core::smoothstep;

constexpr double kTau = 6.283185307179586;
constexpr double kStiff = 0.62;    // of the longest step the grid takes (Courant)
constexpr double kSpring = 13.0;   // rad/s: how fast the arms follow a body
constexpr double kSettles = 0.55;  // of critical damping: they overshoot a little
constexpr double kNearest = 0.55;  // m from the sheet a body's middle is when it is in its grip
constexpr double kDropFall = 3.0;  // m/s^2: how a drop sags on its way

void wave_step(StandingWater& w) {
  const double dt = kStandingStep;
  const auto ax = static_cast<float>(w.speed * w.speed * dt * dt / (w.cell[0] * w.cell[0]));
  const auto ay = static_cast<float>(w.speed * w.speed * dt * dt / (w.cell[1] * w.cell[1]));
  const auto keep = static_cast<float>(1 - w.settings.drag * dt);
  const auto back = static_cast<float>(w.settings.pull * dt * dt);
  const auto nx = static_cast<size_t>(w.nx), ny = static_cast<size_t>(w.ny);
  // `was` becomes the next state in place: each cell needs only its own older height.
  for (size_t j = 0; j < ny; ++j) {
    const float* row = &w.h[j * nx];
    const float* down = j > 0 ? row - nx : row;
    const float* up = j + 1 < ny ? row + nx : row;
    float* next = &w.was[j * nx];
    const auto cell = [&](size_t i, float l, float r) {
      const float c = row[i];
      next[i] = c + keep * (c - next[i]) + ax * (l + r - 2 * c) + ay * (down[i] + up[i] - 2 * c) -
                back * c;
    };
    cell(0, row[w.round ? nx - 1 : 0], row[1]);
    for (size_t i = 1; i + 1 < nx; ++i) cell(i, row[i - 1], row[i + 1]);
    cell(nx - 1, row[nx - 2], row[w.round ? 0 : nx - 1]);
  }
  w.h.swap(w.was);
}

void breathe(StandingWater& w) {
  if (w.settings.breath <= 0) return;
  while (w.time >= w.next_breath) {
    const double x = core::range(w.rng, -0.8, 0.8) * w.half[0];
    const double y = core::range(w.rng, -0.85, 0.85) * w.half[1];
    const double sign = core::chance(w.rng, 0.5) ? 1 : -1;
    const double wide = core::range(w.rng, 0.10, 0.22);
    stir_standing(w, x, y, sign * w.settings.breath * core::range(w.rng, 0.6, 1.4), wide);
    w.next_breath += core::range(w.rng, 0.16, 0.5);
  }
}

void hold_step(StandingWater& w) {
  for (StandingWater::Held& b : w.held) {
    double want = 0;
    if (b.here) {
      // Beside the frame there is nothing to grab: only a body before the sheet itself.
      const double past = (w.round ? 0 : std::max(std::fabs(b.at[0]) - w.half[0], 0.0)) +
                          std::max(std::fabs(b.at[1]) - w.half[1] - b.half[1] * 0.5, 0.0);
      const double off = std::fabs(b.at[2]);
      want = clamp((w.settings.sees - off) / (w.settings.sees - kNearest), 0.0, 1.0);
      // A swell from afar; the arms come over the last metre, so a look from two shows a still
      // mirror.
      want = want * want * want * (1 - smoothstep(0.05, 0.45, past));
    }
    const double old = b.hold;
    b.rate +=
        (kSpring * kSpring * (want - b.hold) - 2 * kSettles * kSpring * b.rate) * kStandingStep;
    b.hold = std::max(b.hold + b.rate * kStandingStep, 0.0);
    if (b.hold == 0) b.rate = std::max(b.rate, 0.0);
    // The water that leaves for the arms, and comes back from them, runs through the whole sheet.
    const double moved = b.hold - old;
    if (std::fabs(moved) > 1e-4)
      stir_standing(w, b.at[0], b.at[1], -b.side * moved * 2.2,
                    0.8 * std::min(b.half[0], b.half[1]));
  }
  std::erase_if(w.held, [](const StandingWater::Held& b) {
    return !b.here && b.hold < 1e-3 && std::fabs(b.rate) < 1e-2;
  });
}

void meet(StandingWater& w, std::span<const StandingBody> bodies) {
  for (StandingWater::Held& b : w.held) b.here = false;
  for (const StandingBody& b : bodies) {
    const bool about = std::fabs(b.at[2]) < w.settings.sees + 0.4 &&
                       std::fabs(b.at[0]) < w.half[0] + 1 && std::fabs(b.at[1]) < w.half[1] + 1.5;
    if (!about) continue;
    auto it = std::find_if(w.held.begin(), w.held.end(),
                           [&](const StandingWater::Held& o) { return o.id == b.id; });
    const double side = b.at[2] < 0 ? -1 : 1;
    if (it != w.held.end() && it->side != side && it->hold > 0.05) {
      it->id = ~b.id;  // it went through: the arms it left let go on their own side
      it = w.held.end();
    }
    if (it == w.held.end()) {
      if (w.held.size() >= 2 * kMaxStandingBodies) continue;
      it = w.held.insert(w.held.end(), StandingWater::Held{});
      it->id = b.id;
    }
    it->here = true;
    it->side = side;
    for (int k = 0; k < 3; ++k) it->at[k] = b.at[k];
    for (int k = 0; k < 2; ++k) it->half[k] = std::max(b.half[k], 0.1);
  }
}

void land_drops(StandingWater& w) {
  for (StandingDrop& d : w.drops) {
    if (d.landed || w.time < d.born + static_cast<double>(d.life)) continue;
    d.landed = true;
    const double size = static_cast<double>(d.size);
    stir_standing(w, static_cast<double>(d.to[0]), static_cast<double>(d.to[1]),
                  static_cast<double>(d.lands[2]) * 14 * size, 0.02 + 1.5 * size);
  }
  std::erase_if(w.drops, [](const StandingDrop& d) { return d.landed; });
}

}  // namespace

StandingWater make_standing(double half_across, double half_up, const StandingSettings& settings,
                            uint32_t seed) {
  StandingWater w;
  w.settings = settings;
  w.half[0] = std::max(half_across, 0.05);
  w.half[1] = std::max(half_up, 0.05);
  const double most = 2 * std::max(w.half[0], w.half[1]) / kStandingCells;
  const double cell = std::max(settings.cell, most);
  w.nx = std::clamp(static_cast<int>(std::ceil(2 * w.half[0] / cell)), 4, kStandingCells);
  w.ny = std::clamp(static_cast<int>(std::ceil(2 * w.half[1] / cell)), 4, kStandingCells);
  w.cell[0] = 2 * w.half[0] / w.nx;
  w.cell[1] = 2 * w.half[1] / w.ny;
  // The longest step that stays bounded: c dt sqrt(1/dx^2 + 1/dy^2) < 1.
  const double inverse = std::sqrt(1 / (w.cell[0] * w.cell[0]) + 1 / (w.cell[1] * w.cell[1]));
  w.speed = std::min(settings.speed, kStiff / (kStandingStep * inverse));
  w.h.assign(static_cast<size_t>(w.nx) * static_cast<size_t>(w.ny), 0.0f);
  w.was = w.h;
  w.rng = core::make_rng(seed);
  return w;
}

void stir_standing(StandingWater& w, double x, double y, double push, double wide) {
  // A push is a speed, so it goes into the older height alone; its mean is taken out over a wider
  // ring, as water pushed in at one place comes out round it.
  wide = std::max(wide, 1.2 * std::max(w.cell[0], w.cell[1]));
  const double out = 2.6 * wide;
  int i0 = static_cast<int>(std::floor((x + w.half[0] - out) / w.cell[0]));
  int i1 = static_cast<int>(std::ceil((x + w.half[0] + out) / w.cell[0]));
  if (w.round) {
    i1 = std::min(i1, i0 + w.nx - 1);
  } else {
    i0 = std::max(i0, 0);
    i1 = std::min(i1, w.nx - 1);
  }
  const int j0 = std::max(static_cast<int>(std::floor((y + w.half[1] - out) / w.cell[1])), 0);
  const int j1 = std::min(static_cast<int>(std::ceil((y + w.half[1] + out) / w.cell[1])), w.ny - 1);
  if (i1 < i0) return;
  // exp(-(x^2 + y^2)) is one along x times one along y.
  std::array<float, kStandingCells> fall, off;
  const auto n = static_cast<size_t>(i1 - i0 + 1);
  for (size_t k = 0; k < n; ++k) {
    const double dx = ((i0 + static_cast<int>(k) + 0.5) * w.cell[0] - w.half[0] - x) / wide;
    off[k] = static_cast<float>(dx * dx);
    fall[k] = static_cast<float>(libm::exp(-dx * dx));
  }
  const auto from = static_cast<size_t>(((i0 % w.nx) + w.nx) % w.nx);
  const size_t before_seam = std::min(n, static_cast<size_t>(w.nx) - from);
  for (int j = j0; j <= j1; ++j) {
    const double dy = ((j + 0.5) * w.cell[1] - w.half[1] - y) / wide;
    const auto high = static_cast<float>(push * libm::exp(-dy * dy) * kStandingStep);
    const auto y2 = static_cast<float>(dy * dy);
    const auto shove = [&](float* row, size_t a, size_t b) {
      for (size_t k = a; k < b; ++k) row[k - a] -= high * fall[k] * (1 - 0.55f * (off[k] + y2));
    };
    float* row = &w.was[static_cast<size_t>(j) * static_cast<size_t>(w.nx)];
    shove(row + from, 0, before_seam);
    shove(row, before_seam, n);
  }
}

void splash_standing(StandingWater& w, const StandingSplash& s) {
  if (s.push != 0) stir_standing(w, s.at[0], s.at[1], s.push, s.wide * 1.3);
  const double side = s.way[2] < 0 ? -1 : 1;
  if (w.crowns.size() == kMaxStandingCrowns) w.crowns.erase(w.crowns.begin());
  StandingCrown crown;
  crown.at[0] = s.at[0];
  crown.at[1] = s.at[1];
  crown.wide = s.wide;
  crown.high = 0.034 * s.speed + 0.42 * s.wide;
  crown.side = side;
  crown.born = w.time + w.left;
  crown_points(kTau * core::next(w.rng), crown.points);
  w.crowns.push_back(crown);
  const double long_way = std::max(core::hypot3(s.way[0], s.way[1], s.way[2]), 1e-9);
  const double way[3] = {s.way[0] / long_way, s.way[1] / long_way, s.way[2] / long_way};
  const int count = std::min(s.drops, static_cast<int>(kMaxStandingDrops));
  for (int i = 0; i < count; ++i) {
    StandingDrop d;
    const double turn = kTau * core::next(w.rng);
    const double c = libm::cos(turn), sn = libm::sin(turn);
    // The crown stands on the rim of the hole; every third drop is the jet from its middle.
    const bool jet = i % 3 == 0;
    const double rim = s.wide * (jet ? 0.35 * core::next(w.rng) : core::range(w.rng, 0.75, 1.15));
    const double fast = s.speed * core::range(w.rng, jet ? 0.55 : 0.3, jet ? 1.0 : 0.75);
    const double open = fast * (jet ? 0.12 : 0.55) * core::range(w.rng, 0.6, 1.2);
    const double wide = w.round ? 1e9 : w.half[0];
    const double x = clamp(s.at[0] + c * rim, -wide, wide);
    const double y = clamp(s.at[1] + sn * rim, -w.half[1], w.half[1]);
    const double v[3] = {way[0] * fast + c * open, way[1] * fast + sn * open,
                         side * std::max(std::fabs(way[2]) * fast, 0.35 * fast)};
    const double life = core::range(w.rng, 0.42, 0.62) + 0.16 * fast / (1 + 0.2 * fast);
    // It would have flown on; the water draws it back in, a little nearer to where it left.
    const double sag = 0.25 * kDropFall * life * life, pulled = 0.4 * kDropFall * life;
    const double tx = clamp(x + 0.42 * v[0] * life + sag * w.down[0], -0.96 * wide, 0.96 * wide);
    const double ty =
        clamp(y + 0.42 * v[1] * life + sag * w.down[1], -0.97 * w.half[1], 0.97 * w.half[1]);
    const double from[3] = {x, y, 0}, to[3] = {tx, ty, 0};
    const double lands[3] = {0.25 * v[0] + pulled * w.down[0], 0.25 * v[1] + pulled * w.down[1],
                             -0.9 * v[2]};
    for (int k = 0; k < 3; ++k) {
      d.from[k] = static_cast<float>(from[k]);
      d.leaves[k] = static_cast<float>(v[k]);
      d.to[k] = static_cast<float>(to[k]);
      d.lands[k] = static_cast<float>(lands[k]);
    }
    const double pick = core::next(w.rng);
    d.size = static_cast<float>(
        s.size * (0.35 + 0.55 * core::next(w.rng) + 1.9 * pick * pick * pick * pick * pick));
    d.life = static_cast<float>(life);
    d.born = w.time + (jet ? core::range(w.rng, 0.02, 0.10) : core::range(w.rng, 0.0, 0.035));
    w.drops.push_back(d);
  }
  if (w.drops.size() > kMaxStandingDrops)
    w.drops.erase(w.drops.begin(), w.drops.begin() + static_cast<std::ptrdiff_t>(
                                                         w.drops.size() - kMaxStandingDrops));
  ++w.drops_made;
}

void step_standing(StandingWater& w, double dt, std::span<const StandingBody> bodies) {
  meet(w, bodies);
  // A long gap is not caught up with: the water goes on from where it was.
  w.left = std::min(w.left + std::max(dt, 0.0), 0.1);
  while (w.left >= kStandingStep) {
    w.left -= kStandingStep;
    w.time += kStandingStep;
    breathe(w);
    hold_step(w);
    land_drops(w);
    std::erase_if(w.crowns,
                  [&](const StandingCrown& c) { return w.time > c.born + kStandingCrownLife; });
    wave_step(w);
  }
}

bool standing_holds(const StandingWater& w, double at[2]) {
  const StandingWater::Held* most = nullptr;
  for (const StandingWater::Held& b : w.held)
    if (b.hold > 1e-3 && (!most || b.hold > most->hold)) most = &b;
  at[0] = most ? most->at[0] : 0;
  at[1] = most ? most->at[1] : 0;
  return most != nullptr;
}

bool drop_at(const StandingDrop& d, double t, double at[3], double speed[3]) {
  const double life = static_cast<double>(d.life);
  const double s = (t - d.born) / life;
  if (s < 0 || s >= 1) return false;
  const double s2 = s * s, s3 = s2 * s;
  for (int k = 0; k < 3; ++k) {
    const double a = static_cast<double>(d.from[k]), b = static_cast<double>(d.to[k]);
    const double va = static_cast<double>(d.leaves[k]) * life,
                 vb = static_cast<double>(d.lands[k]) * life;
    at[k] =
        (2 * s3 - 3 * s2 + 1) * a + (s3 - 2 * s2 + s) * va + (3 * s2 - 2 * s3) * b + (s3 - s2) * vb;
    speed[k] =
        ((6 * s2 - 6 * s) * (a - b) + (3 * s2 - 4 * s + 1) * va + (3 * s2 - 2 * s) * vb) / life;
  }
  return true;
}

}  // namespace ge::water
