// The outline of the water at a level: each hull cut to a polygon, the shared sides taken out.
//
// ge:summary Hulls cut at the water's level, the sides they share taken out of the outline
// ge:keywords water sheet walls plan polygon clip union shared-side shore
// ge:skill render water
// ge:test tests/render_water_plan_test.cpp
#include "render/water_plan.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace ge::render {

namespace {

constexpr double kUnder = 0.02;   // m under the level the hulls are cut at
constexpr double kReach = 4096;   // m: the plane a hull is cut out of
constexpr double kAside = 0.01;   // m past a side a neighbour's water is looked for
constexpr double kShort = 0.004;  // m: a piece shorter than this is dropped

struct P2 {
  double x = 0, z = 0;
};
// A convex polygon of the plan and its box.
struct Cut {
  std::vector<P2> at;
  double x0 = 1e300, z0 = 1e300, x1 = -1e300, z1 = -1e300;
};

// `poly` where a x + b z <= d.
std::vector<P2> clipped(const std::vector<P2>& poly, double a, double b, double d) {
  std::vector<P2> out;
  out.reserve(poly.size() + 1);
  for (size_t i = 0; i < poly.size(); ++i) {
    const P2 p = poly[i], q = poly[(i + 1) % poly.size()];
    const double dp = a * p.x + b * p.z - d, dq = a * q.x + b * q.z - d;
    if (dp <= 0) out.push_back(p);
    if ((dp < 0 && dq > 0) || (dp > 0 && dq < 0)) {
      const double t = dp / (dp - dq);
      out.push_back({p.x + t * (q.x - p.x), p.z + t * (q.z - p.z)});
    }
  }
  return out;
}

double area2(const std::vector<P2>& poly) {
  double sum = 0;
  for (size_t i = 0; i < poly.size(); ++i) {
    const P2 p = poly[i], q = poly[(i + 1) % poly.size()];
    sum += p.x * q.z - q.x * p.z;
  }
  return sum;
}

// A hull at the height `y`, wound the positive way round; empty where it does not reach.
Cut cut_at(const water::Hull& hull, double y) {
  Cut out;
  out.at = {{-kReach, -kReach}, {kReach, -kReach}, {kReach, kReach}, {-kReach, kReach}};
  for (const water::Plane& p : hull.planes) {
    const double rest = p.d - p.ny * y;
    if (std::fabs(p.nx) < 1e-9 && std::fabs(p.nz) < 1e-9) {
      if (rest < 0) return {};
      continue;
    }
    out.at = clipped(out.at, p.nx, p.nz, rest);
    if (out.at.size() < 3) return {};
  }
  const double area = area2(out.at);
  if (std::fabs(area) < 1e-5) return {};
  if (area < 0) std::reverse(out.at.begin(), out.at.end());
  for (const P2& p : out.at) {
    out.x0 = std::min(out.x0, p.x);
    out.x1 = std::max(out.x1, p.x);
    out.z0 = std::min(out.z0, p.z);
    out.z1 = std::max(out.z1, p.z);
  }
  return out;
}

// The part (from, to: shares of it) of the piece a, b that lies in `poly`; from >= to: none.
std::pair<double, double> within(P2 a, P2 b, const Cut& poly) {
  double from = 0, to = 1;
  for (size_t i = 0; i < poly.at.size(); ++i) {
    const P2 p = poly.at[i], q = poly.at[(i + 1) % poly.at.size()];
    // Inside is to the left of p, q.
    const double nx = q.z - p.z, nz = p.x - q.x;
    const double da = nx * (a.x - p.x) + nz * (a.z - p.z);
    const double db = nx * (b.x - p.x) + nz * (b.z - p.z);
    if (da > 0 && db > 0) return {1, 0};
    if (da > 0) from = std::max(from, da / (da - db));
    if (db > 0) to = std::min(to, da / (da - db));
  }
  return {from, to};
}

void add_hulls(std::span<const Cut> cuts, std::vector<PlanWall>& walls) {
  std::vector<std::pair<double, double>> wet;
  for (size_t c = 0; c < cuts.size(); ++c) {
    const Cut& cut = cuts[c];
    for (size_t i = 0; i < cut.at.size(); ++i) {
      const P2 a = cut.at[i], b = cut.at[(i + 1) % cut.at.size()];
      const double dx = b.x - a.x, dz = b.z - a.z, len = std::hypot(dx, dz);
      if (len < kShort) continue;
      // The side moved a finger out: wherever that is another hull's water there is no wall.
      const P2 out = {dz / len * kAside, -dx / len * kAside};
      const P2 oa = {a.x + out.x, a.z + out.z}, ob = {b.x + out.x, b.z + out.z};
      const double lx = std::min(oa.x, ob.x), hx = std::max(oa.x, ob.x);
      const double lz = std::min(oa.z, ob.z), hz = std::max(oa.z, ob.z);
      wet.clear();
      for (size_t k = 0; k < cuts.size(); ++k) {
        const Cut& other = cuts[k];
        if (k == c || lx > other.x1 || hx < other.x0 || lz > other.z1 || hz < other.z0) continue;
        const auto part = within(oa, ob, other);
        if (part.second > part.first) wet.push_back(part);
      }
      std::sort(wet.begin(), wet.end());
      const auto lay = [&](double from, double to) {
        if ((to - from) * len < kShort) return;
        walls.push_back({static_cast<float>(a.x + from * dx), static_cast<float>(a.z + from * dz),
                         static_cast<float>(a.x + to * dx), static_cast<float>(a.z + to * dz)});
      };
      double at = 0;
      for (const auto& [from, to] : wet) {
        if (from > at) lay(at, from);
        at = std::max(at, to);
      }
      if (at < 1) lay(at, 1);
    }
  }
}

}  // namespace

WaterPlan plan_walls(std::span<const water::Body* const> bodies, double level) {
  WaterPlan plan;
  std::vector<Cut> cuts;
  for (const water::Body* body : bodies) {
    for (const water::Hull& hull : body->hulls) {
      Cut cut = cut_at(hull, level - kUnder);
      if (!cut.at.empty()) cuts.push_back(std::move(cut));
    }
  }
  plan.sheer = !cuts.empty();
  add_hulls(cuts, plan.walls);
  for (const water::Body* body : bodies) {
    const std::vector<water::Point>& s = body->shore;
    if (!body->hulls.empty() || s.size() < 3) continue;
    double sum = 0;
    for (size_t i = 0, j = s.size() - 1; i < s.size(); j = i++)
      sum += s[j].x * s[i].z - s[i].x * s[j].z;
    for (size_t i = 0, j = s.size() - 1; i < s.size(); j = i++) {
      const water::Point &a = sum >= 0 ? s[j] : s[i], &b = sum >= 0 ? s[i] : s[j];
      plan.walls.push_back({static_cast<float>(a.x), static_cast<float>(a.z),
                            static_cast<float>(b.x), static_cast<float>(b.z)});
    }
  }
  if (plan.walls.empty()) return plan;
  double* box = plan.box;
  box[0] = box[1] = 1e300;
  box[2] = box[3] = -1e300;
  for (const PlanWall& w : plan.walls) {
    box[0] = std::min({box[0], double{w.x0}, double{w.x1}});
    box[1] = std::min({box[1], double{w.z0}, double{w.z1}});
    box[2] = std::max({box[2], double{w.x0}, double{w.x1}});
    box[3] = std::max({box[3], double{w.z0}, double{w.z1}});
  }
  return plan;
}

}  // namespace ge::render
