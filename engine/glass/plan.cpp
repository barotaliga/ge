// The plan of a level's windows (plan.hpp): faces joined into sheets, sheets into windows.
//
// ge:summary Defines plan_glass: faces joined into sheets and windows, thickness, rims, stands
// ge:keywords glass plan_glass sheet-join edge-overlap union-find outline thickness stand-row
// ge:skill render
// ge:test tests/glass_plan_test.cpp
#include "glass/plan.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

#include "detail/vec.hpp"

namespace ge::glass {

namespace {

using core::Vec3;
using detail::cross;
using detail::dot;
using detail::length;
using detail::mad;
using detail::mul;
using detail::normalized;
using detail::sub;

constexpr double kTouch = 0.004;       // m: closer than this is touching
constexpr double kSamePlane = 0.004;   // m
constexpr double kSameWay = 0.9995;    // the cosine two faces of one sheet share
constexpr double kRimWidth = 0.35;     // m: a slab's side is no wider than this
constexpr double kJustOutside = 0.03;  // m past a rim where a wall is looked for

struct Joined {
  std::vector<uint32_t> up;
  explicit Joined(size_t n) : up(n) { std::iota(up.begin(), up.end(), 0u); }
  uint32_t of(uint32_t i) {
    while (up[i] != i) i = up[i] = up[up[i]];
    return i;
  }
  // The lower number stands for both, so the order of the faces decides the order of the sheets.
  void join(uint32_t a, uint32_t b) {
    a = of(a);
    b = of(b);
    up[std::max(a, b)] = std::min(a, b);
  }
};

struct Box {
  double lo[3] = {1e30, 1e30, 1e30}, hi[3] = {-1e30, -1e30, -1e30};
  void take(const Vec3& p) {
    const double q[3] = {p.x, p.y, p.z};
    for (int k = 0; k < 3; k++) {
      lo[k] = std::min(lo[k], q[k]);
      hi[k] = std::max(hi[k], q[k]);
    }
  }
  bool near(const Box& o, double by) const {
    for (int k = 0; k < 3; k++)
      if (lo[k] > o.hi[k] + by || o.lo[k] > hi[k] + by) return false;
    return true;
  }
};

// The share of the edge a..b (0..1 along it) that the edge c..d lies along; false: they do not
// touch along any length.
bool shared(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, double& from, double& to) {
  const Vec3 along = sub(b, a);
  const double len = length(along);
  if (len < kTouch) return false;
  const Vec3 way = mul(along, 1 / len);
  const double tc = dot(sub(c, a), way), td = dot(sub(d, a), way);
  if (length(sub(c, mad(a, way, tc))) > kTouch || length(sub(d, mad(a, way, td))) > kTouch)
    return false;
  from = std::max(0.0, std::min(tc, td)) / len;
  to = std::min(len, std::max(tc, td)) / len;
  return (to - from) * len > kTouch;
}

bool touching(const Face& a, const Face& b) {
  for (size_t i = 0; i < a.points.size(); i++) {
    for (size_t j = 0; j < b.points.size(); j++) {
      double from = 0, to = 0;
      if (shared(a.points[i], a.points[(i + 1) % a.points.size()], b.points[j],
                 b.points[(j + 1) % b.points.size()], from, to))
        return true;
    }
  }
  return false;
}

// The frame of a sheet: `up` as near the world's up as the plane allows, a floor's or a ceiling's
// along z.
void frame_of(const Vec3& n, Vec3& across, Vec3& up) {
  const Vec3 world = std::fabs(n.y) > 0.9 ? Vec3{0, 0, 1} : Vec3{0, 1, 0};
  up = normalized(mad(world, n, -dot(world, n)));
  across = cross(up, n);
}

struct Builder {
  std::span<const Face> faces;
  const Solid& solid;
  std::vector<Box> boxes;
  Plan plan;
  std::vector<std::vector<uint32_t>> members;  // each sheet's faces
  std::vector<Box> sheet_boxes;

  void sheets() {
    Joined one(faces.size());
    for (uint32_t i = 0; i < faces.size(); i++) {
      for (uint32_t j = i + 1; j < faces.size(); j++) {
        const Face &a = faces[i], &b = faces[j];
        if (a.painted != b.painted || a.portal != b.portal || a.picture != b.picture) continue;
        if (dot(a.normal, b.normal) < kSameWay || one.of(i) == one.of(j)) continue;
        if (std::fabs(dot(sub(b.points[0], a.points[0]), a.normal)) > kSamePlane) continue;
        if (boxes[i].near(boxes[j], kTouch) && touching(a, b)) one.join(i, j);
      }
    }
    std::vector<uint32_t> sheet_of(faces.size(), ~0u);
    for (uint32_t i = 0; i < faces.size(); i++) {
      if (faces[i].points.size() < 3) continue;
      const uint32_t root = one.of(i);
      if (sheet_of[root] == ~0u) {
        sheet_of[root] = static_cast<uint32_t>(members.size());
        members.emplace_back();
        sheet_boxes.emplace_back();
      }
      members[sheet_of[root]].push_back(i);
      for (const Vec3& p : faces[i].points) sheet_boxes[sheet_of[root]].take(p);
    }
    for (const auto& m : members) plan.sheets.push_back(sheet(m));
  }

  Sheet sheet(const std::vector<uint32_t>& of) {
    Sheet s;
    const Face& f = faces[of[0]];
    s.kind = f.portal ? Kind::portal : f.painted ? Kind::painted : Kind::pane;
    s.picture = f.picture;
    s.normal = f.normal;
    frame_of(s.normal, s.across, s.up);
    double lo[2] = {1e30, 1e30}, hi[2] = {-1e30, -1e30};
    for (const uint32_t i : of) {
      for (const Vec3& p : faces[i].points) {
        const double q[2] = {dot(p, s.across), dot(p, s.up)};
        for (int k = 0; k < 2; k++) {
          lo[k] = std::min(lo[k], q[k]);
          hi[k] = std::max(hi[k], q[k]);
        }
      }
    }
    for (int k = 0; k < 2; k++) s.half[k] = (hi[k] - lo[k]) / 2;
    s.middle = mad(mad(mul(s.normal, dot(f.points[0], s.normal)), s.across, (lo[0] + hi[0]) / 2),
                   s.up, (lo[1] + hi[1]) / 2);
    s.first_corner = static_cast<uint32_t>(plan.corners.size());
    for (const uint32_t i : of) {
      const Face& g = faces[i];
      for (size_t k = 1; k + 1 < g.points.size(); k++) {
        for (const size_t c : {size_t{0}, k, k + 1}) {
          Corner q;
          q.at = g.points[c];
          q.uv[0] = g.uv.empty() ? 0 : g.uv[c * 2];
          q.uv[1] = g.uv.empty() ? 0 : g.uv[c * 2 + 1];
          q.place[0] = dot(sub(q.at, s.middle), s.across);
          q.place[1] = dot(sub(q.at, s.middle), s.up);
          plan.corners.push_back(q);
        }
      }
    }
    s.corners = static_cast<uint32_t>(plan.corners.size()) - s.first_corner;
    return s;
  }

  // Sheets that touch, and the two sides of a slab, are one window; how thick each is.
  void windows() {
    Joined one(plan.sheets.size());
    for (uint32_t i = 0; i < plan.sheets.size(); i++) {
      Sheet& a = plan.sheets[i];
      if (a.kind == Kind::painted) continue;
      double nearest = kThickest + kTouch;
      for (uint32_t j = 0; j < plan.sheets.size(); j++) {
        const Sheet& b = plan.sheets[j];
        if (i == j || b.kind != a.kind) continue;
        if (dot(a.normal, b.normal) < -kSameWay) {
          const double behind = dot(sub(a.middle, b.middle), a.normal);
          if (behind > kTouch && behind < nearest &&
              sheet_boxes[i].near(sheet_boxes[j], behind + kTouch) && over(a, b)) {
            nearest = behind;
            one.join(i, j);
          }
        } else if (j > i && sheet_boxes[i].near(sheet_boxes[j], kTouch) && sheets_touch(i, j)) {
          one.join(i, j);
        }
      }
      if (nearest <= kThickest) a.thick = nearest;
    }
    std::vector<uint32_t> number(plan.sheets.size(), ~0u);
    for (uint32_t i = 0; i < plan.sheets.size(); i++) {
      uint32_t& n = number[one.of(i)];
      if (n == ~0u) n = plan.windows++;
      plan.sheets[i].window = n;
    }
    rims();
  }

  // Whether the two sides of a slab lie before each other.
  static bool over(const Sheet& a, const Sheet& b) {
    const Vec3 d = sub(b.middle, a.middle);
    const double bx =
        std::fabs(dot(b.across, a.across)) * b.half[0] + std::fabs(dot(b.up, a.across)) * b.half[1];
    const double by =
        std::fabs(dot(b.across, a.up)) * b.half[0] + std::fabs(dot(b.up, a.up)) * b.half[1];
    return std::fabs(dot(d, a.across)) < a.half[0] + bx - kTouch &&
           std::fabs(dot(d, a.up)) < a.half[1] + by - kTouch;
  }

  bool sheets_touch(uint32_t i, uint32_t j) const {
    for (const uint32_t a : members[i])
      for (const uint32_t b : members[j])
        if (boxes[a].near(boxes[b], kTouch) && touching(faces[a], faces[b])) return true;
    return false;
  }

  static double narrow(const Sheet& s) { return 2 * std::min(s.half[0], s.half[1]); }

  // A narrow sheet that touches a wider one of another plane is that slab's side.
  void rims() {
    std::vector<uint32_t> found;
    for (uint32_t i = 0; i < plan.sheets.size(); i++) {
      const Sheet& a = plan.sheets[i];
      if (a.kind != Kind::pane || width_of(i) > kRimWidth) continue;
      for (uint32_t j = 0; j < plan.sheets.size(); j++) {
        const Sheet& b = plan.sheets[j];
        if (i == j || b.window != a.window || b.kind != Kind::pane) continue;
        if (std::fabs(dot(a.normal, b.normal)) > 0.7 || width_of(j) < 2 * width_of(i)) continue;
        if (!sheets_touch(i, j)) continue;
        found.push_back(i);
        break;
      }
    }
    for (const uint32_t i : found) plan.sheets[i].kind = Kind::rim;
  }

  // How wide a sheet is across its longest side: a slanted rim's box is wider than the rim.
  double width_of(uint32_t i) const {
    double area = 0, longest = 0;
    for (const uint32_t f : members[i]) {
      const auto& p = faces[f].points;
      for (size_t k = 1; k + 1 < p.size(); k++)
        area += length(cross(sub(p[k], p[0]), sub(p[k + 1], p[0]))) / 2;
      for (size_t k = 0; k < p.size(); k++)
        for (size_t m = k + 1; m < p.size(); m++)
          longest = std::max(longest, length(sub(p[k], p[m])));
    }
    return longest > 0 ? std::min(area / longest * 1.2, narrow(plan.sheets[i])) : 0;
  }

  // Each sheet's outline: its faces' edges less what they share with each other, each length free
  // where another sheet of the window meets it.
  void outlines() {
    for (uint32_t i = 0; i < plan.sheets.size(); i++) {
      Sheet& s = plan.sheets[i];
      s.first_edge = static_cast<uint32_t>(plan.edges.size());
      for (const uint32_t f : members[i]) {
        const auto& p = faces[f].points;
        for (size_t k = 0; k < p.size(); k++) edge(i, f, p[k], p[(k + 1) % p.size()]);
      }
      s.edges = static_cast<uint32_t>(plan.edges.size()) - s.first_edge;
    }
  }

  // Whether the wall is right outside the sheet's outline at `at`, on a length that runs `along`.
  bool buried(uint32_t sheet, uint32_t face, const Vec3& at, const Vec3& along) const {
    if (!solid) return false;
    const Sheet& s = plan.sheets[sheet];
    Vec3 inside{0, 0, 0};
    for (const Vec3& p : faces[face].points)
      inside = mad(inside, p, 1.0 / static_cast<double>(faces[face].points.size()));
    Vec3 out = cross(along, s.normal);
    out = mul(out, (dot(out, sub(at, inside)) < 0 ? -1 : 1) / std::max(length(out), 1e-9));
    return solid(mad(mad(at, out, kJustOutside), s.normal, -std::min(s.thick, 0.1) / 2));
  }

  // A slab's sides that lie against a wall are never seen: they are let go.
  void bury_rims() {
    if (!solid) return;
    std::erase_if(plan.sheets, [&](const Sheet& s) {
      return s.kind == Kind::rim && solid(mad(s.middle, s.normal, kJustOutside));
    });
  }

  void edge(uint32_t sheet, uint32_t face, const Vec3& a, const Vec3& b) {
    // The cuts along the edge, then each length between two of them on its own.
    std::vector<double> cuts = {0, 1};
    struct Span {
      double from, to;
      bool inner;
    };
    std::vector<Span> met;
    for (uint32_t j = 0; j < plan.sheets.size(); j++) {
      if (plan.sheets[j].window != plan.sheets[sheet].window) continue;
      for (const uint32_t g : members[j]) {
        if (g == face || !boxes[face].near(boxes[g], kTouch)) continue;
        const auto& q = faces[g].points;
        for (size_t k = 0; k < q.size(); k++) {
          Span s{0, 0, j == sheet};
          if (!shared(a, b, q[k], q[(k + 1) % q.size()], s.from, s.to)) continue;
          met.push_back(s);
          cuts.push_back(s.from);
          cuts.push_back(s.to);
        }
      }
    }
    std::sort(cuts.begin(), cuts.end());
    const Sheet& s = plan.sheets[sheet];
    const double len = length(sub(b, a));
    for (size_t k = 0; k + 1 < cuts.size(); k++) {
      if ((cuts[k + 1] - cuts[k]) * len < kTouch) continue;
      const double mid = (cuts[k] + cuts[k + 1]) / 2;
      bool inner = false, open = false;
      for (const Span& m : met) {
        if (mid < m.from || mid > m.to) continue;
        inner = inner || m.inner;
        open = true;
      }
      if (inner) continue;
      Edge e;
      e.free = open && !buried(sheet, face, mad(a, sub(b, a), mid), sub(b, a));
      const Vec3 at = sub(mad(a, sub(b, a), cuts[k]), s.middle);
      const Vec3 to = sub(mad(a, sub(b, a), cuts[k + 1]), s.middle);
      e.a[0] = dot(at, s.across);
      e.a[1] = dot(at, s.up);
      e.b[0] = dot(to, s.across);
      e.b[1] = dot(to, s.up);
      plan.edges.push_back(e);
    }
  }

  // The stands: a window's widest sheet says where they stand and along what they are set out.
  void stands() {
    struct Row {
      Vec3 middle, normal, way;
      double half = 0;
      std::vector<uint32_t> windows;
    };
    std::vector<Row> rows;
    std::vector<uint32_t> widest(plan.windows, ~0u);
    auto size = [](const Sheet& s) { return s.half[0] * s.half[1]; };
    for (uint32_t i = 0; i < plan.sheets.size(); i++) {
      uint32_t& w = widest[plan.sheets[i].window];
      if (w == ~0u || size(plan.sheets[i]) > size(plan.sheets[w]) * 1.001) w = i;
    }
    for (uint32_t w = 0; w < plan.windows; w++) {
      const Sheet& s = plan.sheets[widest[w]];
      Row r;
      const bool wide = s.half[0] >= s.half[1];
      r.way = wide ? s.across : s.up;
      r.half = wide ? s.half[0] : s.half[1];
      r.normal = s.normal;
      const double in = s.kind == Kind::painted ? kPaintedStandOff
                        : s.thick > kCommonPane ? -s.thick / 2
                                                : 0;
      r.middle = mad(s.middle, s.normal, in);
      r.windows = {w};
      bool taken = false;
      for (Row& o : rows) {  // one row for windows side by side in one plane
        if (taken || std::fabs(dot(o.normal, r.normal)) < kSameWay) continue;
        const Vec3 d = sub(r.middle, o.middle);
        if (std::fabs(dot(d, o.normal)) > 0.15 || length(d) > kStandShare) continue;
        o.windows.push_back(w);
        taken = true;
      }
      if (!taken) rows.push_back(r);
    }
    std::vector<uint32_t> row_of(plan.windows, 0), first(rows.size(), 0), count(rows.size(), 1);
    for (uint32_t k = 0; k < rows.size(); k++) {
      const Row& r = rows[k];
      first[k] = static_cast<uint32_t>(plan.stands.size());
      count[k] = static_cast<uint32_t>(std::max(1.0, std::ceil(2 * r.half / kStandEvery - 0.35)));
      for (uint32_t i = 0; i < count[k]; i++)
        plan.stands.push_back(mad(r.middle, r.way, r.half * ((2.0 * i + 1) / count[k] - 1)));
      for (const uint32_t w : r.windows) row_of[w] = k;
    }
    for (Sheet& s : plan.sheets) {
      const uint32_t k = row_of[s.window];
      const Row& r = rows[k];
      s.first_stand = first[k];
      s.stands = count[k];
      const double step = 2 * r.half / count[k];
      s.stand_way = mul(r.way, 1 / std::max(step, 1e-6));
      s.stand_from = -dot(plan.stands[first[k]], s.stand_way);
    }
  }
};

}  // namespace

Plan plan_glass(std::span<const Face> faces, const Solid& solid) {
  Builder b{faces, solid, {}, {}, {}, {}};
  for (const Face& f : faces) {
    b.boxes.emplace_back();
    for (const Vec3& p : f.points) b.boxes.back().take(p);
  }
  b.sheets();
  b.windows();
  b.outlines();
  b.stands();
  b.bury_rims();
  return std::move(b.plan);
}

void turn_column(Sheet& s, const double eye[3]) {
  const double x = eye[0] - s.axis.x, z = eye[2] - s.axis.z;
  const double off = std::sqrt(x * x + z * z);
  s.normal = off > 1e-6 ? Vec3{x / off, 0, z / off} : Vec3{0, 0, 1};
  s.across = {s.normal.z, 0, -s.normal.x};
  // Its nearest line to the eye; from within the column, a little before the eye.
  const double out = std::min(s.half[0], 0.9 * off);
  s.middle = {s.axis.x + s.normal.x * out, s.axis.y, s.axis.z + s.normal.z * out};
}

void add_column(Plan& plan, const Column& c) {
  Sheet s;
  s.kind = Kind::portal;
  s.window = plan.windows++;
  s.axis = c.middle;
  s.round[0] = c.foot;
  s.round[1] = c.top;
  s.up = {0, 1, 0};
  s.half[0] = (c.foot + c.top) / 2;
  s.half[1] = c.half;
  s.thick = 2 * s.half[0];
  s.first_corner = static_cast<uint32_t>(plan.corners.size());
  s.first_edge = static_cast<uint32_t>(plan.edges.size());
  s.first_stand = static_cast<uint32_t>(plan.stands.size());
  s.stands = 1;
  plan.stands.push_back(c.middle);
  const double ahead[3] = {c.middle.x, c.middle.y, c.middle.z + 9};
  turn_column(s, ahead);
  plan.sheets.push_back(s);
}

}  // namespace ge::glass
