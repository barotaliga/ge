// The mannequin's skin is where a smooth union of rods and discs of flesh round its bones is zero,
// found on a grid: one vertex in every cell the surface passes through, at the mean of where it
// crosses the cell's edges, and a square of skin over every edge it crosses.
//
// ge:summary The mannequin: a field of flesh round marked bones, meshed on a grid, made to walk
// ge:keywords ragdoll mannequin surface-nets smooth-union capsule field walk skinning
// ge:skill assets
// ge:test tests/ragdoll_hide_test.cpp
#include "ragdoll/mannequin.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/quat.hpp"
#include "ragdoll/marks.hpp"
#include "ragdoll/turn.hpp"

namespace ge::ragdoll {

namespace {

using detail::add;
using detail::dot;
using detail::length;
using detail::mad;
using detail::mul;
using detail::sub;

constexpr double kTwoPi = 6.283185307179586;

struct Rod {
  const char* part;
  Vec3 a, b;
  double r;
};

// The flesh, the left side only for what comes in twos.
constexpr Rod kFlesh[] = {
    {"pelvis", {0, 28.5, -2.4}, {0, 28.5, 2.4}, 3.9},
    {"belly", {0, 33, -1.6}, {0, 36, 1.6}, 3.7},
    {"belly", {0, 33, 1.6}, {0, 36, -1.6}, 3.7},
    {"chest", {0, 39, -2.2}, {-0.3, 42.6, -3.4}, 4.0},
    {"chest", {0, 39, 2.2}, {-0.3, 42.6, 3.4}, 4.0},
    {"neck", {-0.2, 46, 0}, {0.2, 49.5, 0}, 1.9},
    {"head", {0.5, 51, 0}, {0.3, 53, 0}, 3.0},
    {"arm.l", {-0.2, 44.3, -6.4}, {-0.4, 36.5, -11.0}, 1.9},
    {"fore.l", {-0.4, 36.5, -11.0}, {1.5, 28.8, -14.8}, 1.45},
    {"hand.l", {1.7, 28, -15.2}, {2.6, 25.2, -16.6}, 1.35},
    {"thigh.l", {0, 26.5, -3.2}, {0.6, 15.5, -4.1}, 2.8},
    {"shin.l", {0.5, 14.5, -4.1}, {-0.2, 4, -4.7}, 1.9},
    {"foot.l", {-0.4, 1.7, -4.7}, {5.2, 1.3, -5.2}, 1.3},
};

constexpr const char* kMarks =
    R"(ragdoll-marks 1
name mannequin
pose -
height 56
forward 1 0 0
stands yes
part pelvis  -       pelvis    - flesh 0 27 0          0 32 0
part belly   pelvis  belly     - flesh 0 32 0          0 38 0
part chest   belly   chest     - flesh 0 38 0          -0.2 46.5 0
part neck    chest   neck      - flesh -0.2 46.5 0     0.1 49.5 0
part head    neck    head      - flesh 0.1 49.5 0      0.4 56 0
part arm.l   chest   upper_arm l flesh -0.2 44.3 -6.4  -0.4 36.5 -11
part fore.l  arm.l   forearm   l flesh -0.4 36.5 -11   1.5 28.8 -14.8
part hand.l  fore.l  hand      l flesh 1.5 28.8 -14.8  2.6 25.2 -16.6
part arm.r   chest   upper_arm r flesh -0.2 44.3 6.4   -0.4 36.5 11
part fore.r  arm.r   forearm   r flesh -0.4 36.5 11    1.5 28.8 14.8
part hand.r  fore.r  hand      r flesh 1.5 28.8 14.8   2.6 25.2 16.6
part rifle   hand.r  gear      - gear  -2 25.5 16.4    18 27 16.4
part thigh.l pelvis  thigh     l flesh 0 26.5 -3.2     0.6 15 -4.1
part shin.l  thigh.l shin      l flesh 0.6 15 -4.1     -0.2 3 -4.7
part foot.l  shin.l  foot      l flesh -0.2 3 -4.7     6 1.3 -5.2
part thigh.r pelvis  thigh     r flesh 0 26.5 3.2      0.6 15 4.1
part shin.r  thigh.r shin      r flesh 0.6 15 4.1      -0.2 3 4.7
part foot.r  shin.r  foot      r flesh -0.2 3 4.7      6 1.3 5.2
)";

struct Flesh {
  Vec3 a, b;
  double r = 0;
  int32_t part = 0;
};

double off_rod(const Flesh& f, const Vec3& p) {
  const Vec3 way = sub(f.b, f.a);
  const double t = std::clamp(dot(sub(p, f.a), way) / dot(way, way), 0.0, 1.0);
  return length(sub(p, mad(f.a, way, t))) - f.r;
}

// How far `p` is outside the skin (under 0: inside), the rods run together over 1.6 units.
double off_skin(const std::vector<Flesh>& flesh, const Vec3& p) {
  double d = 1e9;
  for (const Flesh& f : flesh) {
    const double e = off_rod(f, p);
    const double h = std::max(1.6 - std::fabs(d - e), 0.0) / 1.6;
    d = std::min(d, e) - h * h * 1.6 / 4;
  }
  return d;
}

void grow_skin(const std::vector<Flesh>& flesh, double cell, Mannequin& m,
               std::vector<Vec3>& rest) {
  const Vec3 lo{-6.3, -2.6, -20.2};
  const std::array<int32_t, 3> n{static_cast<int32_t>(std::ceil(14.2 / cell)) + 1,
                                 static_cast<int32_t>(std::ceil(60.7 / cell)) + 1,
                                 static_cast<int32_t>(std::ceil(40.4 / cell)) + 1};
  const auto at = [&](int32_t x, int32_t y, int32_t z) {
    return (static_cast<size_t>(x) * static_cast<size_t>(n[1]) + static_cast<size_t>(y)) *
               static_cast<size_t>(n[2]) +
           static_cast<size_t>(z);
  };
  const auto corner = [&](int32_t x, int32_t y, int32_t z) {
    return Vec3{lo.x + cell * x, lo.y + cell * y, lo.z + cell * z};
  };
  const size_t all = at(n[0] - 1, n[1] - 1, n[2] - 1) + 1;
  std::vector<double> d(all);
  std::vector<int32_t> vert(all, -1);
  for (int32_t x = 0; x < n[0]; ++x)
    for (int32_t y = 0; y < n[1]; ++y)
      for (int32_t z = 0; z < n[2]; ++z) d[at(x, y, z)] = off_skin(flesh, corner(x, y, z));
  for (int32_t x = 0; x + 1 < n[0]; ++x)
    for (int32_t y = 0; y + 1 < n[1]; ++y)
      for (int32_t z = 0; z + 1 < n[2]; ++z) {
        Vec3 sum{0, 0, 0};
        int32_t crossed = 0;
        for (int32_t c = 0; c < 8; ++c)
          for (int32_t axis = 0; axis < 3; ++axis) {
            if (c >> axis & 1) continue;
            const int32_t e = c | 1 << axis;
            const double da = d[at(x + (c & 1), y + (c >> 1 & 1), z + (c >> 2))];
            const double db = d[at(x + (e & 1), y + (e >> 1 & 1), z + (e >> 2))];
            if ((da < 0) == (db < 0)) continue;
            const Vec3 a = corner(x + (c & 1), y + (c >> 1 & 1), z + (c >> 2));
            const Vec3 b = corner(x + (e & 1), y + (e >> 1 & 1), z + (e >> 2));
            sum = add(sum, mad(a, sub(b, a), da / (da - db)));
            ++crossed;
          }
        if (crossed == 0) continue;
        vert[at(x, y, z)] = static_cast<int32_t>(rest.size());
        rest.push_back(mul(sum, 1.0 / crossed));
      }
  // A square of skin round each edge of the grid the surface crosses, facing outward.
  for (int32_t x = 1; x + 1 < n[0]; ++x)
    for (int32_t y = 1; y + 1 < n[1]; ++y)
      for (int32_t z = 1; z + 1 < n[2]; ++z)
        for (int32_t axis = 0; axis < 3; ++axis) {
          const std::array<int32_t, 3> up{axis == 0, axis == 1, axis == 2};
          const bool in = d[at(x, y, z)] < 0;
          if (in == (d[at(x + up[0], y + up[1], z + up[2])] < 0)) continue;
          const std::array<int32_t, 3> u{axis == 2, axis == 0, axis == 1};
          const std::array<int32_t, 3> v{axis == 1, axis == 2, axis == 0};
          const auto cell_of = [&](int32_t s, int32_t t) {
            return static_cast<uint32_t>(vert[at(x - s * u[0] - t * v[0], y - s * u[1] - t * v[1],
                                                 z - s * u[2] - t * v[2])]);
          };
          const std::array<uint32_t, 4> q{cell_of(0, 0), cell_of(1, 0), cell_of(1, 1),
                                          cell_of(0, 1)};
          if (in)
            m.tris.insert(m.tris.end(), {q[0], q[1], q[2], q[0], q[2], q[3]});
          else
            m.tris.insert(m.tris.end(), {q[0], q[2], q[1], q[0], q[3], q[2]});
        }
}

// The rifle: a barrel, a body and a butt, boxes with corners of their own.
void add_rifle(int32_t part, Mannequin& m, std::vector<Vec3>& rest) {
  constexpr Vec3 kBoxes[][2] = {{{-7, 24.2, 15.9}, {-1, 27.4, 16.9}},
                                {{-1, 25.6, 15.6}, {9, 28, 17.2}},
                                {{9, 26.6, 16}, {19, 27.6, 16.8}}};
  for (const auto& box : kBoxes) {
    const auto first = static_cast<uint32_t>(rest.size());
    for (uint32_t c = 0; c < 8; ++c)
      rest.push_back(
          {c & 1 ? box[1].x : box[0].x, c & 2 ? box[1].y : box[0].y, c & 4 ? box[1].z : box[0].z});
    m.limb.insert(m.limb.end(), 8, static_cast<uint8_t>(part));
    constexpr uint8_t kSides[6][4] = {{0, 4, 6, 2}, {1, 3, 7, 5}, {0, 1, 5, 4},
                                      {2, 6, 7, 3}, {0, 2, 3, 1}, {4, 5, 7, 6}};
    for (const auto& s : kSides)
      m.tris.insert(m.tris.end(), {first + s[0], first + s[1], first + s[2], first + s[0],
                                   first + s[2], first + s[3]});
  }
}

// How part `p` is turned on its parent at `t` of the walk: `swing` forward (round z), `look` round
// y and `out` to the side (round x), radians. No joint only ever bends one way, or its frames
// would not say where on its axis it is.
struct Bend {
  double swing = 0, look = 0, out = 0;
};

Bend walk(const Part& p, double t) {
  const double side = p.side >= 0 ? 0 : kTwoPi / 2;
  const double wave = core::libm::sin(t * kTwoPi + side);
  const double late = core::libm::sin(t * kTwoPi + side + 1.2);
  const double twice = core::libm::sin(2 * t * kTwoPi + side + 0.4);
  switch (p.kind) {
    case PartKind::thigh:
      return {0.5 * wave, 0.12 * late, 0.18 * twice};
    case PartKind::shin:
      return {-0.5 * (1 + late) / 2 - 0.1, 0.15 * wave, 0.06 * twice};
    case PartKind::foot:
      return {0.25 * late, 0.1 * twice, 0.12 * wave};
    case PartKind::upper_arm:
      return {-0.5 * wave, 0.2 * late, 0.25 * twice};
    case PartKind::forearm:
      return {0.45 * (1 + late) / 2 + 0.1, 0.35 * wave, 0.15 * twice};
    case PartKind::hand:
      return {0.25 * wave, 0.2 * twice, 0.2 * late};
    case PartKind::belly:
      return {0.05 * late, 0.12 * wave, 0.05 * twice};
    case PartKind::chest:
      return {0.08 * wave, 0.15 * wave, 0.06 * twice};
    case PartKind::neck:
      return {0.12 * late, 0.1 * wave, 0.06 * twice};
    case PartKind::head:
      return {0.25 * wave, 0.4 * late, 0.12 * twice};
    default:
      return {};
  }
}

}  // namespace

const char* mannequin_marks() { return kMarks; }

Mannequin make_mannequin(int32_t frames, double cell, bool armed) {
  Mannequin m;
  m.skeleton = read_marks(kMarks).skeleton;
  std::vector<Flesh> flesh;
  for (const Rod& r : kFlesh) {
    const int32_t part = m.skeleton.find(r.part);
    flesh.push_back({r.a, r.b, r.r, part});
    std::string twin = r.part;
    if (!twin.ends_with(".l")) continue;
    twin.back() = 'r';
    flesh.push_back({{r.a.x, r.a.y, -r.a.z}, {r.b.x, r.b.y, -r.b.z}, r.r, m.skeleton.find(twin)});
  }
  std::vector<Vec3> rest;
  grow_skin(flesh, cell, m, rest);
  const size_t skin = rest.size();
  // Each vertex leans on the flesh near it, the nearer the more.
  std::vector<std::array<float, kMostParts>> lean(skin);
  for (size_t v = 0; v < skin; ++v) {
    double most = 0, sum = 0;
    uint8_t best = 0;
    lean[v].fill(0);
    for (const Flesh& f : flesh) {
      const double w = core::libm::exp(-std::max(off_rod(f, rest[v]), -2.0) / 0.45);
      lean[v][static_cast<size_t>(f.part)] += static_cast<float>(w);
      sum += w;
      if (w > most) most = w, best = static_cast<uint8_t>(f.part);
    }
    for (float& w : lean[v]) w = static_cast<float>(w / sum);
    m.limb.push_back(best);
  }
  const int32_t rifle = m.skeleton.find("rifle");
  if (armed) {
    add_rifle(rifle, m, rest);
  } else {
    // Without it, every part after it is one place earlier.
    --m.skeleton.parts;
    for (int32_t i = rifle; i < m.skeleton.parts; ++i) {
      Part& p = m.skeleton.part[static_cast<size_t>(i)];
      p = m.skeleton.part[static_cast<size_t>(i) + 1];
      if (p.parent > rifle) --p.parent;
    }
    for (uint8_t& limb : m.limb)
      if (limb > rifle) --limb;
  }
  m.verts = static_cast<int32_t>(rest.size());
  m.frames = frames;
  m.at.reserve(static_cast<size_t>(frames) * rest.size());
  const Skeleton marks = read_marks(kMarks).skeleton;
  for (int32_t f = 0; f < frames; ++f) {
    std::array<Quat, kMostParts> turn;
    std::array<Vec3, kMostParts> shift;
    for (size_t i = 0; i < static_cast<size_t>(marks.parts); ++i) {
      const Part& p = marks.part[i];
      const Bend b = f > 0 ? walk(p, static_cast<double>(f) / frames) : Bend{};
      const Quat own = core::multiply(core::from_axis_angle(0, 1, 0, b.look),
                                      core::multiply(core::from_axis_angle(1, 0, 0, b.out),
                                                     core::from_axis_angle(0, 0, 1, b.swing)));
      const Vec3 kept = sub(p.from, turn_vec(own, p.from));
      turn[i] = own;
      shift[i] = kept;
      if (p.parent < 0) continue;
      const auto up = static_cast<size_t>(p.parent);
      turn[i] = core::multiply(turn[up], own);
      shift[i] = add(turn_vec(turn[up], kept), shift[up]);
    }
    for (size_t v = 0; v < rest.size(); ++v) {
      Vec3 to{0, 0, 0};
      if (v >= skin) {
        const auto r = static_cast<size_t>(rifle);
        to = add(turn_vec(turn[r], rest[v]), shift[r]);
      } else {
        for (size_t i = 0; i < static_cast<size_t>(marks.parts); ++i)
          if (lean[v][i] > 1e-4f)
            to = mad(to, add(turn_vec(turn[i], rest[v]), shift[i]), lean[v][i]);
      }
      m.at.push_back(to);
    }
  }
  return m;
}

}  // namespace ge::ragdoll
