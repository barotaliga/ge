// The standing water's surface as a drawer reads it (standing.hpp, standing_field): the waves, the
// arms round each body it holds and the crowns of its splashes, summed cell by cell.
//
// A shape is a length that depends on how far a cell is from its middle, times a length that
// depends on which way it lies from there. Both are worked out once a frame as tables of straight
// pieces, so a cell costs a root, a division and a few lookups and never a sine: a player walking
// through sets off three crowns as wide as the sheet, and with sines that frame took 9 ms.
//
// ge:summary The standing water's surface summed for a drawer: waves, arms round bodies, crowns
// ge:keywords water standing field surface arms crown lookup-table polar slopes teleporter
// ge:skill water
// ge:test tests/water_standing_test.cpp
#include <algorithm>
#include <array>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "water/standing.hpp"

namespace ge::water {

namespace {

namespace libm = core::libm;
using core::clamp;
using core::smoothstep;

constexpr double kRimHeld = 0.09;  // m from the frame over which the arms die out
constexpr size_t kCells = static_cast<size_t>(kStandingCells);
using RowOf = std::array<float, kCells>;

// `N` straight pieces; one entry more than it has ends, so the last place reads inside it.
template <int N>
using Table = std::array<float, N + 2>;

template <int N>
float look_up(const Table<N>& t, float place) {
  const auto i = static_cast<int32_t>(place);
  const float a = t[static_cast<size_t>(i)];
  return a + (t[static_cast<size_t>(i) + 1] - a) * (place - static_cast<float>(i));
}

// exp(-x^2) over 0..4, and nothing past it.
constexpr int kBell = 512;
double bell(double x) {
  static const Table<kBell> table = [] {
    Table<kBell> t{};
    for (int i = 0; i < kBell; ++i) {
      const double at = i * 4.0 / kBell;
      t[static_cast<size_t>(i)] = static_cast<float>(libm::exp(-at * at));
    }
    return t;
  }();
  return static_cast<double>(look_up<kBell>(
      table, static_cast<float>(std::min(std::fabs(x) * (kBell / 4.0), kBell * 1.0))));
}

// WHICH WAY a cell lies, as a number that runs 0..4 once round: a place on the square whose corners
// lie on the axes. No arctangent is needed for it.
float way_of(float x, float y) {
  const float n = y / (std::fabs(x) + std::fabs(y) + 1e-9f);
  return x < 0 ? 2 - n : (y < 0 ? 4 + n : n);
}

// The angles, rad, of that number's table places.
const std::array<double, kStandingTurns + 2>& turns() {
  static const auto table = [] {
    std::array<double, kStandingTurns + 2> t{};
    for (int i = 0; i < kStandingTurns + 2; ++i) {
      const double way = i * 4.0 / kStandingTurns;
      const int side = static_cast<int>(way) & 3;
      const double part = way - std::floor(way);
      constexpr double kCorner[5][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}, {1, 0}};
      t[static_cast<size_t>(i)] =
          libm::atan2(core::lerp(kCorner[side][1], kCorner[side + 1][1], part),
                      core::lerp(kCorner[side][0], kCorner[side + 1][0], part));
    }
    return t;
  }();
  return table;
}

// A shape on the sheet: along `side`, `plain` + `high` * `wall` * `round` m.
constexpr int kOut = 128;
struct Shape {
  double at[2], wide[2];  // its middle; how many m one unit of its radius is, along x and y
  double to = 1;          // the radius it ends at
  float side = 1, high = 1;
  bool leans = false;  // `wall` * `round` is also how far its water leans in
  bool walled = true;
  Table<kOut> plain{}, wall{};  // by the radius, 0..to
  const StandingTurns* round = nullptr;
};

// The arms round a held body.
void arms(const StandingWater& w, const StandingWater::Held& b, StandingTurns& round, Shape& s) {
  s.at[0] = b.at[0];
  s.at[1] = b.at[1];
  s.wide[0] = b.half[0] * 1.02;
  s.wide[1] = b.half[1];
  s.to = 2.6;
  s.side = static_cast<float>(b.side);
  s.high = static_cast<float>(w.settings.reach);
  s.leans = true;
  const double grip = clamp(b.hold, 0.0, 1.3);
  const double swell = 0.13 * grip * (1 - 0.65 * smoothstep(0.35, 0.95, grip));
  const double near = smoothstep(0.22, 1.0, grip);
  for (int i = 0; i < kOut; ++i) {
    const double r = i * s.to / kOut;
    s.plain[static_cast<size_t>(i)] =
        static_cast<float>(swell * bell(r / 0.95) - 0.05 * near * bell(r / 0.55));
    s.wall[static_cast<size_t>(i)] = static_cast<float>(near * bell((r - 1.06) / 0.27));
  }
  s.walled = near > 0;
  if (!s.walled) return;
  // Arms at uneven places round the outline, each its own length, all swaying.
  const double own = b.id * 1.7;
  const double sway = 0.35 * libm::sin(2.3 * w.time + own);
  for (size_t i = 0; i < round.size(); ++i) {
    const double turn = turns()[i];
    const double five = 0.5 + 0.5 * libm::cos(5 * turn + sway + 0.6 * libm::sin(turn + own));
    const double long_ones = 0.72 + 0.28 * libm::sin(3 * turn + 1.9 * w.time + 2 * own);
    round[i] = static_cast<float>((0.34 + 0.66 * five * five) * long_ones);
  }
  s.round = &round;
}

// A splash's crown; false once it has sunk.
bool crown(const StandingWater& w, const StandingCrown& c, Shape& s) {
  const double t = w.time + w.left - c.born;
  if (t <= 0 || t >= kStandingCrownLife) return false;
  // The wall opens fast and then slower, and is up in a few hundredths of a second.
  const double out = c.wide * (1 + 1.5 * (1 - libm::exp(-6 * t)));
  const double up = smoothstep(0, 0.07, t) * (1 - smoothstep(0.12, 0.50, t));
  const double thick = 0.022 + 0.20 * c.wide;
  // The hole closes and its middle leaps up after the wall has begun to sink.
  const double leap = 0.85 * smoothstep(0.13, 0.24, t) * (1 - smoothstep(0.30, 0.60, t));
  const double hole = 0.35 * (1 - smoothstep(0.0, 0.16, t));
  s.at[0] = c.at[0];
  s.at[1] = c.at[1];
  s.wide[0] = s.wide[1] = 1;
  s.to = out + 3 * thick;
  s.side = static_cast<float>(c.side);
  s.high = static_cast<float>(c.high);
  s.round = &c.points;
  for (int i = 0; i < kOut; ++i) {
    const double r = i * s.to / kOut;
    s.wall[static_cast<size_t>(i)] = static_cast<float>(up * bell((r - out) / thick));
    s.plain[static_cast<size_t>(i)] = static_cast<float>(
        c.high * (leap * bell(r / (0.022 + 0.24 * c.wide)) - hole * bell(r / std::max(out, 0.03))));
  }
  return true;
}

// What of a row the shape stands on, added to `rise` and `close`.
void add_row(const StandingWater& w, const Shape& s, int j, RowOf& rise, RowOf& close) {
  const auto dy = static_cast<float>(((j + 0.5) * w.cell[1] - w.half[1] - s.at[1]) / s.wide[1]);
  const auto to = static_cast<float>(s.to);
  if (std::fabs(dy) >= to) return;
  const double middle = (s.at[0] + w.half[0]) / w.cell[0] - 0.5;  // in cells
  const double wide = s.to * s.wide[0] / w.cell[0];
  int from = static_cast<int>(std::ceil(middle - wide));
  int past = static_cast<int>(std::floor(middle + wide)) + 1;
  if (w.round) {  // the short way round a column
    from = std::max(from, static_cast<int>(std::ceil(middle - 0.5 * w.nx)));
    past = std::min(past, from + w.nx);
  } else {
    from = std::max(from, 0);
    past = std::min(past, w.nx);
  }
  if (past <= from) return;
  const auto n = static_cast<size_t>(past - from);
  const auto dx = static_cast<float>(w.cell[0] / s.wide[0]);
  const auto first = static_cast<float>((from - middle) * w.cell[0] / s.wide[0]);
  RowOf out, way;
  for (size_t k = 0; k < n; ++k) {
    const float x = first + dx * static_cast<float>(static_cast<int32_t>(k));
    out[k] = std::min(std::sqrt(x * x + dy * dy) * (kOut / to), static_cast<float>(kOut));
    way[k] = way_of(x, dy) * (kStandingTurns / 4.0f);
  }
  auto i = static_cast<size_t>(((from % w.nx) + w.nx) % w.nx);
  for (size_t k = 0; k < n; ++k) {
    float z = look_up<kOut>(s.plain, out[k]);
    if (s.walled) {
      const float wall = look_up<kOut>(s.wall, out[k]);
      if (wall > 1e-6f) {
        const float stands = wall * look_up<kStandingTurns>(*s.round, way[k]);
        z += s.high * stands;
        if (s.leans) close[i] = std::max(close[i], stands);
      }
    }
    rise[i] += s.side * z;
    if (++i == static_cast<size_t>(w.nx)) i = 0;
  }
}

}  // namespace

void crown_points(double turned, StandingTurns& out) {
  for (size_t i = 0; i < out.size(); ++i) {
    const double turn = turns()[i] + turned;
    const double points = 0.5 + 0.5 * libm::cos(9 * turn + 1.3 * libm::sin(2 * turn));
    out[i] = static_cast<float>(0.42 + 0.40 * points * points +
                                0.18 * libm::sin(4 * turn + 2.1 * turned));
  }
}

void standing_field(const StandingWater& w, std::vector<float>& out) {
  const auto nx = static_cast<size_t>(w.nx), ny = static_cast<size_t>(w.ny);
  out.resize(nx * ny * 4);
  std::array<StandingTurns, 2 * kMaxStandingBodies> rounds;
  std::array<Shape, 2 * kMaxStandingBodies + kMaxStandingCrowns> shapes;
  size_t count = 0;
  for (size_t b = 0; b < w.held.size() && b < rounds.size(); ++b)
    if (w.held[b].hold > 1e-3) arms(w, w.held[b], rounds[b], shapes[count++]);
  for (const StandingCrown& c : w.crowns)
    if (count < shapes.size() && crown(w, c, shapes[count])) ++count;

  RowOf rim{};
  if (count > 0)
    for (size_t i = 0; i < nx; ++i) {
      const double x = (static_cast<double>(i) + 0.5) * w.cell[0] - w.half[0];
      rim[i] =
          w.round ? 1.0f : static_cast<float>(smoothstep(0, kRimHeld, w.half[0] - std::fabs(x)));
    }
  // Three rows of heights at a time: a row's slopes need the one after it.
  const auto part = static_cast<float>(w.left / kStandingStep);  // between the last two steps
  const auto per_x = static_cast<float>(0.5 / w.cell[0]);
  const auto per_y = static_cast<float>(0.5 / w.cell[1]);
  RowOf rows[3], leans[3];
  const auto fill = [&](size_t j) {
    RowOf& z = rows[j % 3];
    RowOf& lean = leans[j % 3];
    const float *was = &w.was[j * nx], *h = &w.h[j * nx];
    lean = {};
    if (count == 0) {
      for (size_t i = 0; i < nx; ++i) z[i] = was[i] + (h[i] - was[i]) * part;
      return;
    }
    const double y = (static_cast<double>(j) + 0.5) * w.cell[1] - w.half[1];
    const auto foot = static_cast<float>(smoothstep(0, kRimHeld, w.half[1] - std::fabs(y)));
    RowOf rise{};
    for (size_t s = 0; s < count; ++s) add_row(w, shapes[s], static_cast<int>(j), rise, lean);
    for (size_t i = 0; i < nx; ++i) {
      const float held = foot * rim[i];
      z[i] = was[i] + (h[i] - was[i]) * part + rise[i] * held;
      lean[i] *= held;
    }
  };
  fill(0);
  for (size_t j = 0; j < ny; ++j) {
    if (j + 1 < ny) fill(j + 1);
    const RowOf& z = rows[j % 3];
    const RowOf& below = rows[(j > 0 ? j - 1 : j) % 3];
    const RowOf& above = rows[(j + 1 < ny ? j + 1 : j) % 3];
    const RowOf& lean = leans[j % 3];
    const float up = j > 0 && j + 1 < ny ? per_y : 2 * per_y;
    // The row with a cell beyond each of its ends.
    std::array<float, kCells + 2> wide;
    std::copy_n(z.begin(), nx, wide.begin() + 1);
    wide[0] = z[w.round ? nx - 1 : 0];
    wide[nx + 1] = z[w.round ? 0 : nx - 1];
    float* to = &out[j * nx * 4];
    for (size_t i = 0; i < nx; ++i) {
      to[i * 4] = z[i];
      to[i * 4 + 1] = (wide[i + 2] - wide[i]) * per_x;
      to[i * 4 + 2] = (above[i] - below[i]) * up;
      to[i * 4 + 3] = lean[i];
    }
    if (!w.round) {
      to[1] *= 2;
      to[(nx - 1) * 4 + 1] *= 2;
    }
  }
}

}  // namespace ge::water
