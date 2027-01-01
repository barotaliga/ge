// See talking_face.hpp.
//
// ge:summary Cuts a figure's painted mouth open, fills it, and poses its jaw and its head
// ge:keywords talking-face face-mesh mouth jaw teeth make_face pose_face head-turn lips
// ge:skill shooter assets movie
// ge:test tests/shooters_edge_talking_face_test.cpp
#include "shooters_edge/client/figures/talking_face.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>

#include "bsp/map.hpp"
#include "detail/vec.hpp"
#include "render/morph.hpp"

namespace shooters_edge::client {

namespace gr = ge::render;
using ge::core::Quat;
using ge::core::Vec3;
using ge::detail::add;
using ge::detail::cross;
using ge::detail::dot;
using ge::detail::mad;
using ge::detail::mul;
using ge::detail::normalized;
using ge::detail::ramp;
using ge::detail::sub;

namespace {

constexpr int kFine = 8;             // the pieces a side of a bending triangle is cut in
constexpr double kUpperLip = -0.14;  // how much of the jaw's way the upper lip goes, up
constexpr double kTeethBack = 0.18;  // the teeth stand this share of the mouth's depth inside
constexpr double kRadians = 3.14159265358979323846 / 180;
constexpr double kMostTurn = 75, kMostNod = 50;  // what a neck does, degrees
constexpr double kHeldFrom = 12;  // degrees off its body's way: no more of its animation's own look

Vec3 point(std::span<const float> at, size_t v) {
  return {double{at[v * 3]}, double{at[v * 3 + 1]}, double{at[v * 3 + 2]}};
}

// The turn that carries the axes to `x` and, as near as it can, `y`.
Quat square_of(const Vec3& x, const Vec3& y) {
  const Vec3 a = normalized(x), c = normalized(cross(a, y)), b = cross(c, a);
  // The columns a, b, c as a quaternion, by its largest part.
  const double m00 = a.x, m11 = b.y, m22 = c.z, tr = m00 + m11 + m22;
  Quat q{0, 0, 0, 1};
  if (tr > 0) {
    const double s = std::sqrt(tr + 1) * 2;
    q = {(b.z - c.y) / s, (c.x - a.z) / s, (a.y - b.x) / s, s / 4};
  } else if (m00 > m11 && m00 > m22) {
    const double s = std::sqrt(1 + m00 - m11 - m22) * 2;
    q = {s / 4, (b.x + a.y) / s, (c.x + a.z) / s, (b.z - c.y) / s};
  } else if (m11 > m22) {
    const double s = std::sqrt(1 + m11 - m00 - m22) * 2;
    q = {(b.x + a.y) / s, s / 4, (c.y + b.z) / s, (c.x - a.z) / s};
  } else {
    const double s = std::sqrt(1 + m22 - m00 - m11) * 2;
    q = {(c.x + a.z) / s, (c.y + b.z) / s, s / 4, (a.y - b.x) / s};
  }
  return ge::core::normalize(q);
}

Quat inverse(const Quat& q) { return {-q.x, -q.y, -q.z, q.w}; }

// The way the skull's points lie in a pose: each one's share of the marked frame's two longest
// ways. The same set of shares gives the same turn in every pose of a head that stays stiff.
Quat skull_square(const FaceMesh& f, std::span<const float> at, const Vec3& middle) {
  Vec3 x{0, 0, 0}, y{0, 0, 0};
  for (const uint32_t v : f.skull) {
    const Vec3 rest = sub(f.points[v].rest, f.middle), now = sub(point(at, v), middle);
    x = mad(x, now, rest.x);
    y = mad(y, now, rest.y);
  }
  return square_of(x, y);
}

Vec3 middle_of(const FaceMesh& f, std::span<const float> at) {
  Vec3 sum{0, 0, 0};
  for (const uint32_t v : f.skull) sum = add(sum, point(at, v));
  return mul(sum, 1.0 / double(f.skull.size()));
}

// Which of the model's pieces each point is in: points at one place are one point.
std::vector<uint32_t> pieces_of(std::span<const float> at, std::span<const uint32_t> tris) {
  const auto n = uint32_t(at.size() / 3);
  std::vector<uint32_t> up(n);
  for (uint32_t i = 0; i < n; i++) up[i] = i;
  const auto root = [&](uint32_t a) {
    while (up[a] != a) a = up[a] = up[up[a]];
    return a;
  };
  std::map<std::array<float, 3>, uint32_t> places;
  for (uint32_t i = 0; i < n; i++) {
    const auto [it, fresh] =
        places.try_emplace({at[size_t(i) * 3], at[size_t(i) * 3 + 1], at[size_t(i) * 3 + 2]}, i);
    if (!fresh) up[root(i)] = root(it->second);
  }
  for (size_t t = 0; t + 2 < tris.size(); t += 3) {
    up[root(tris[t + 1])] = root(tris[t]);
    up[root(tris[t + 2])] = root(tris[t]);
  }
  for (uint32_t i = 0; i < n; i++) up[i] = root(i);
  return up;
}

// A corner of a triangle being cut: its shares of the model's three.
using Shares = std::array<double, 3>;

struct Maker {
  const gr::MorphModel& mesh;
  std::span<const float> at;  // the marked frame
  FaceMarks k;                // in metres
  FaceMesh& out;
  std::vector<float> head;  // each model point's share

  double lip(double side) const {
    const double c = (side - double{k.side}) / double{k.half};
    return c * c < 1 ? std::sqrt(1 - c * c) : 0;
  }

  // The jaw's share at `p`, a point of the skin; `under`: on the line, it is the lower lip.
  double jaw(const Vec3& p, double head_share, bool under) const {
    const double ahead = ramp(double{k.hinge_x}, double{k.front}, p.x) * ramp(0, 0.5, head_share);
    const double d = double{k.mouth_up} - p.y, curve = lip(p.z);
    if (!under) return kUpperLip * curve * ahead * ramp(-double{k.half}, 0, d);
    const double whole = curve + (1 - curve) * ramp(0, double{k.mouth_up - k.chin}, d);
    const double neck = k.throat < k.chin ? ramp(double{k.throat}, double{k.chin}, p.y) : 1;
    return whole * ahead * neck;
  }

  uint32_t put(const uint32_t of[3], const Shares& w, bool under, const Vec3& off = {0, 0, 0}) {
    FacePoint p;
    Vec3 rest{0, 0, 0};
    float uv[2] = {0, 0};
    for (size_t c = 0; c < 3; c++) {
      p.of[c] = of[c], p.weight[c] = float(w[c]);
      rest = mad(rest, point(at, of[c]), w[c]);
      p.head += head[of[c]] * float(w[c]);
      for (size_t a = 0; a < 2; a++) uv[a] += mesh.uv[size_t(of[c]) * 2 + a] * float(w[c]);
    }
    p.jaw = float(jaw(rest, double{p.head}, under));
    p.off = off;
    p.rest = add(rest, off);
    out.points.push_back(p);
    out.uv.insert(out.uv.end(), {uv[0], uv[1]});
    return uint32_t(out.points.size() - 1);
  }

  // Whether the triangle bends: some of it goes with the jaw, or only a part of it with the head.
  bool bends(const uint32_t of[3]) const {
    const float h[3] = {head[of[0]], head[of[1]], head[of[2]]};
    if (std::min({h[0], h[1], h[2]}) < 1 && std::max({h[0], h[1], h[2]}) > 0) return true;
    if (h[0] <= 0) return false;
    for (int i = 0; i <= kFine; i++)
      for (int j = 0; i + j <= kFine; j++) {
        const double a = double(i) / kFine, b = double(j) / kFine;
        const Vec3 p = add(mad(mul(point(at, of[0]), 1 - a - b), point(at, of[1]), a),
                           mul(point(at, of[2]), b));
        if (std::fabs(jaw(p, 1, p.y < double{k.mouth_up})) > 1e-6) return true;
      }
    return false;
  }

  // The triangle `c` of the model's `of` in small ones.
  void fine(const uint32_t of[3], const std::array<Shares, 3>& c, bool under) {
    uint32_t row[kFine + 1][kFine + 1];
    for (int i = 0; i <= kFine; i++)
      for (int j = 0; i + j <= kFine; j++) {
        const double a = double(i) / kFine, b = double(j) / kFine;
        Shares w{};
        for (size_t s = 0; s < 3; s++) w[s] = c[0][s] * (1 - a - b) + c[1][s] * a + c[2][s] * b;
        row[i][j] = put(of, w, under);
      }
    for (int i = 0; i < kFine; i++)
      for (int j = 0; i + j < kFine; j++) {
        out.tris.insert(out.tris.end(), {row[i][j], row[i + 1][j], row[i][j + 1]});
        if (i + j + 1 < kFine)
          out.tris.insert(out.tris.end(), {row[i + 1][j], row[i + 1][j + 1], row[i][j + 1]});
      }
  }

  // The inside of the mouth behind the line from `a` to `b`, both on the skin of `of`.
  void inside(const uint32_t of[3], const Shares& a, const Shares& b) {
    const auto flat = [&](const Shares& w) {
      Vec3 p{0, 0, 0};
      for (size_t c = 0; c < 3; c++) p = mad(p, point(at, of[c]), w[c]);
      return p;
    };
    const auto dye = [&](uint32_t v, const float uv[2]) {
      out.uv[size_t(v) * 2] = uv[0], out.uv[size_t(v) * 2 + 1] = uv[1];
      return v;
    };
    // Seen from before it whichever way its corners run.
    const auto sheet = [&](uint32_t a0, uint32_t b0, uint32_t a1, uint32_t b1) {
      out.tris.insert(out.tris.end(), {a0, b0, a1, b0, b1, a1, b0, a0, a1, b1, b0, a1});
    };
    for (int i = 0; i < kFine; i++) {
      Shares w[2];
      bool open = false;
      for (size_t e = 0; e < 2; e++) {
        const double s = double(i + int(e)) / kFine;
        for (size_t c = 0; c < 3; c++) w[e][c] = a[c] * (1 - s) + b[c] * s;
        open = open || lip(flat(w[e]).z) > 0;
      }
      if (!open) continue;
      uint32_t edge[4][2], tooth[4][2];
      for (size_t e = 0; e < 2; e++) {
        const double curve = lip(flat(w[e]).z);
        const Vec3 back{-double{k.deep} * curve, 0, 0};
        edge[0][e] = dye(put(of, w[e], false), k.dark);
        edge[1][e] = dye(put(of, w[e], false, back), k.dark);
        edge[2][e] = dye(put(of, w[e], true, back), k.dark);
        edge[3][e] = dye(put(of, w[e], true), k.dark);
        const double in = -kTeethBack * double{k.deep} * std::sqrt(curve);
        const double tall = double{k.teeth} * std::sqrt(curve);
        tooth[0][e] = dye(put(of, w[e], false, {in, tall * 0.3, 0}), k.white);
        tooth[1][e] = dye(put(of, w[e], false, {in, -tall, 0}), k.white);
        tooth[2][e] = dye(put(of, w[e], true, {in * 1.3, tall * 0.7, 0}), k.white);
        tooth[3][e] = dye(put(of, w[e], true, {in * 1.3, -tall * 0.3, 0}), k.white);
      }
      for (size_t s = 0; s < 3; s++) sheet(edge[s][0], edge[s][1], edge[s + 1][0], edge[s + 1][1]);
      if (k.teeth > 0)
        for (const size_t s : {size_t{0}, size_t{2}})
          sheet(tooth[s][0], tooth[s][1], tooth[s + 1][0], tooth[s + 1][1]);
    }
  }

  // One of the model's triangles, cut along the mouth's line where it crosses it.
  void triangle(const uint32_t of[3]) {
    if (!bends(of)) {
      out.tris.insert(out.tris.end(), of, of + 3);
      return;
    }
    const double line = double{k.mouth_up};
    double over[3];
    for (size_t c = 0; c < 3; c++) over[c] = point(at, of[c]).y - line;
    const Shares own[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    for (const bool under : {false, true}) {
      std::vector<Shares> part;
      std::vector<bool> on;
      for (size_t c = 0; c < 3; c++) {
        const size_t n = (c + 1) % 3;
        const bool here = under ? over[c] <= 0 : over[c] >= 0;
        if (here) part.push_back(own[c]), on.push_back(over[c] == 0);
        if (over[c] * over[n] < 0) {
          const double s = over[c] / (over[c] - over[n]);
          Shares w{};
          w[c] = 1 - s, w[n] = s;
          part.push_back(w), on.push_back(true);
        }
      }
      if (part.size() < 3) continue;
      for (size_t i = 1; i + 1 < part.size(); i++) fine(of, {part[0], part[i], part[i + 1]}, under);
      if (!under) continue;
      for (size_t i = 0; i < part.size(); i++) {
        const size_t n = (i + 1) % part.size();
        if (!on[i] || !on[n]) continue;
        // The line on the front of the face alone.
        Vec3 mid{0, 0, 0};
        for (size_t c = 0; c < 3; c++)
          mid = mad(mid, point(at, of[c]), (part[i][c] + part[n][c]) / 2);
        if (mid.x > double{k.hinge_x}) inside(of, part[i], part[n]);
      }
    }
  }
};

}  // namespace

std::shared_ptr<const FaceMesh> make_face(const gr::MorphModel& mesh,
                                          std::span<const std::string> names,
                                          const FaceMarks& marks) {
  const auto named = std::ranges::find(names, marks.pose);
  const auto frame = size_t(named - names.begin());
  const uint32_t n = mesh.vertex_count();
  if (named == names.end() || frame >= mesh.positions.size() || n == 0 ||
      mesh.uv.size() < size_t(n) * 2)
    return nullptr;
  auto face = std::make_shared<FaceMesh>();
  face->own = n;
  face->normals = mesh.normals;
  const std::vector<float>& at = mesh.positions[frame];
  const auto m = float(ge::bsp::kUnitM);
  FaceMarks k = marks;
  for (float* f :
       {&k.neck_from, &k.neck_to, &k.back, &k.wide, &k.neck_x, &k.neck_up, &k.side, &k.mouth_up,
        &k.half, &k.hinge_x, &k.hinge_up, &k.front, &k.chin, &k.throat, &k.deep, &k.teeth})
    *f *= m;
  for (size_t a = 0; a < 2; a++) k.dark[a] /= k.skin[a], k.white[a] /= k.skin[a];
  Maker make{mesh, at, k, *face, {}};

  // Who goes with the head.
  const std::vector<uint32_t> piece = pieces_of(at, mesh.indices);
  std::vector<float> lowest(n, 1e9f);
  std::vector<Vec3> sum(n, Vec3{0, 0, 0});
  std::vector<int> count(n, 0);
  for (uint32_t v = 0; v < n; v++) {
    lowest[piece[v]] = std::min(lowest[piece[v]], at[v * 3 + 1]);
    sum[piece[v]] = add(sum[piece[v]], point(at, v));
    count[piece[v]]++;
  }
  make.head.assign(n, 0);
  const auto within = [&](const Vec3& p) {
    return p.x > double{k.back} && std::fabs(p.z - double{k.side}) < double{k.wide};
  };
  for (uint32_t v = 0; v < n; v++) {
    const uint32_t of = piece[v];
    if (lowest[of] >= k.neck_from)
      make.head[v] = within(mul(sum[of], 1.0 / count[of])) ? 1.0f : 0.0f;
    else if (!k.apart && within(point(at, v)))
      make.head[v] = float(ramp(double{k.neck_from}, double{k.neck_to}, double{at[v * 3 + 1]}));
    FacePoint p;
    p.of[0] = p.of[1] = p.of[2] = v;
    p.rest = point(at, v);
    p.head = make.head[v];
    face->points.push_back(p);
    if (p.head >= 1) face->skull.push_back(v);
  }
  if (face->skull.size() < 4) return nullptr;
  face->uv.assign(mesh.uv.begin(), mesh.uv.begin() + ptrdiff_t(n) * 2);
  face->middle = middle_of(*face, at);
  face->square = skull_square(*face, at, face->middle);
  face->hinge = {double{k.hinge_x}, double{k.hinge_up}, double{k.side}};
  face->neck = {double{k.neck_x}, double{k.neck_up}, double{k.side}};
  face->ahead = {std::cos(double{k.faces} * kRadians), 0, std::sin(double{k.faces} * kRadians)};
  face->opens = double{k.opens} * kRadians;
  for (size_t t = 0; t + 2 < mesh.indices.size(); t += 3) make.triangle(&mesh.indices[t]);
  return face;
}

void pose_face(const FaceMesh& f, std::span<const float> at, std::span<const float> normal,
               const ToldFace& told, std::vector<float>& out, std::vector<float>& out_normal) {
  out.resize(f.points.size() * 3);
  out_normal.resize(f.points.size() * 3);
  const Vec3 middle = middle_of(f, at);
  const Quat turned = ge::core::multiply(skull_square(f, at, middle), inverse(f.square));
  const auto stands = [&](const Vec3& rest) {
    return add(middle, ge::core::rotate(turned, sub(rest, f.middle)));
  };
  const Vec3 neck = stands(f.neck);
  // From where its animation holds the head to where it is to look: a turn and a tilt.
  double yaw = 0, tilt = -double{told.nod} * kRadians;
  const Vec3 ahead = ge::core::rotate(turned, f.ahead);
  double way = std::atan2(ahead.z, ahead.x);
  if (told.looks) {
    // Eased in with how far it looks, so that a head does not jump as its animation lets go of it.
    const double to = std::clamp(double{told.yaw}, -kMostTurn, kMostTurn);
    const double up = std::clamp(double{told.pitch}, -kMostNod, kMostNod);
    const double held = ramp(0, kHeldFrom, std::hypot(to, up));
    yaw = std::remainder(to * kRadians - way, 2 * 180 * kRadians) * held;
    tilt += (up * kRadians - std::atan2(ahead.y, std::hypot(ahead.x, ahead.z))) * held;
    way += yaw;
  }
  // Up is a turn about what is to its left, as it then faces.
  const Vec3 across{-std::sin(way), 0, std::cos(way)};
  const double open = std::clamp(double{told.mouth}, 0.0, 1.0) * f.opens;
  for (size_t i = 0; i < f.points.size(); i++) {
    const FacePoint& p = f.points[i];
    Vec3 v{0, 0, 0}, nv{0, 0, 0};
    for (size_t c = 0; c < 3; c++) {
      if (p.weight[c] == 0) continue;
      v = mad(v, point(at, p.of[c]), double{p.weight[c]});
      nv = mad(nv, point(normal, p.of[c]), double{p.weight[c]});
    }
    const double drop = -open * double{p.jaw};  // the chin turns down about the hinge
    Vec3 moved = p.off;
    if (drop != 0) {
      const Quat q = ge::core::from_axis_angle(0, 0, 1, drop);
      moved = add(moved, sub(add(f.hinge, ge::core::rotate(q, sub(p.rest, f.hinge))), p.rest));
    }
    v = add(v, ge::core::rotate(turned, moved));
    if (p.head > 0 && (yaw != 0 || tilt != 0)) {
      const double h = double{p.head};
      const Quat q =
          ge::core::multiply(ge::core::from_axis_angle(across.x, across.y, across.z, tilt * h),
                             ge::core::from_axis_angle(0, 1, 0, -yaw * h));
      v = add(neck, ge::core::rotate(q, sub(v, neck)));
      nv = ge::core::rotate(q, nv);
    }
    nv = normalized(nv);
    for (size_t c = 0; c < 3; c++) {
      out[i * 3 + c] = float(c == 0 ? v.x : c == 1 ? v.y : v.z);
      out_normal[i * 3 + c] = float(c == 0 ? nv.x : c == 1 ? nv.y : nv.z);
    }
  }
}

}  // namespace shooters_edge::client
