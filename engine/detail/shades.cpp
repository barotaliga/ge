// How dark a shade is, whose are laid first, and one laid down over a level's triangles.
//
// ge:summary Defines the shades' law, the frame's laying nearest first, and the lay on receivers
// ge:keywords detail shade shadow blob lay height distance budget receivers mask
// ge:skill detail
// ge:test tests/detail_shades_test.cpp
#include "detail/shades.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "detail/clip.hpp"

namespace ge::detail {
namespace {

// A face whose up is less than this is a wall: a shade falls past it.
constexpr double kLooksUp = 0.2;

double share_between(double from, double to, double v) {
  return to > from ? core::clamp((v - from) / (to - from), 0, 1) : (v >= from ? 1 : 0);
}

// How dark a part is `height_m` over its ground, seen from where it is seen whole.
double dark_at(const ShadeKind& k, double height_m) {
  return core::clamp(1 - (height_m - k.pale_from_m) / k.pale_over_m, 0, k.most);
}

double seen_at(const ShadeSpan& s, double away) {
  return std::min(share_between(s.come, s.whole, away), 1 - share_between(s.wane, s.gone, away));
}

bool ground_of(void* ctx, const Vec3& from, double reach_m, Vec3* at, Vec3* normal) {
  auto& r = *static_cast<ShadeReceivers*>(ctx);
  const Hit h = raycast(*r.receivers, from, {0, -1, 0}, reach_m, r.scratch);
  if (!h.hit) return false;
  *at = h.at;
  *normal = normal_of(*r.receivers->mesh, h.tri);
  return normal->y > 0;  // met from behind, the part is inside something
}

// Whether the whole loop lies under other faces, below the height of what shades it: its middle and
// every corner, taken a little inward. One partly covered is laid whole; the covered part is behind
// what covers it when drawn.
bool covered(ShadeReceivers& r, double top) {
  Vec3 middle{0, 0, 0};
  for (const Vec3& p : r.loop) middle = add(middle, p);
  middle = mul(middle, 1.0 / static_cast<double>(r.loop.size()));
  const auto under = [&](const Vec3& p) {
    const Vec3 from{p.x, p.y + 0.01, p.z};
    return top > from.y && raycast(*r.receivers, from, {0, 1, 0}, top - from.y, r.scratch_up).hit;
  };
  return under(middle) && std::ranges::all_of(r.loop, [&](const Vec3& p) {
           return under(mad(p, sub(middle, p), 0.02));
         });
}

void lay_down(void* ctx, const ShadeLaw& law, const ShadeSpot& s, std::vector<ShadeVertex>& out) {
  auto& r = *static_cast<ShadeReceivers*>(ctx);
  const TriMesh& mesh = *r.receivers->mesh;
  const Vec3 ahead{core::libm::sin(s.turn_rad), 0, core::libm::cos(s.turn_rad)};
  const Vec3 right{ahead.z, 0, -ahead.x};
  // The column under the blot: its four sides, the part's own height above, and below the depth
  // where the part's dark is gone.
  const double deep = std::min(law.reach_m, s.kind->pale_from_m + s.kind->pale_over_m);
  const Vec3 sides[6] = {right, mul(right, -1), ahead, mul(ahead, -1), {0, 1, 0}, {0, -1, 0}};
  double limits[6];
  for (int k = 0; k < 4; ++k) limits[k] = dot(sides[k], s.from) + s.half_m;
  limits[4] = s.from.y;
  limits[5] = deep - s.from.y;
  const double wide = s.half_m * (std::fabs(ahead.x) + std::fabs(ahead.z));
  triangles_in(*r.receivers, {s.from.x - wide, s.from.y - deep, s.from.z - wide},
               {s.from.x + wide, s.from.y, s.from.z + wide}, r.scratch);
  const auto vertex = [&](const Vec3& p, const Vec3& n) {
    const Vec3 off = sub(p, s.from);
    return ShadeVertex{mad(p, n, law.lift_m), 0.5 + dot(off, right) / (2 * s.half_m),
                       0.5 - dot(off, ahead) / (2 * s.half_m), s.times * dark_at(*s.kind, -off.y)};
  };
  for (const uint32_t t : r.scratch.found) {
    const Vec3 n = normal_of(mesh, t);
    if (n.y < kLooksUp) continue;
    r.loop.assign({corner(mesh, t, 0), corner(mesh, t, 1), corner(mesh, t, 2)});
    for (int k = 0; k < 6 && r.loop.size() >= 3; ++k) {
      clip_loop(r.loop, sides[k], limits[k], r.next);
      r.loop.swap(r.next);
    }
    if (r.loop.size() < 3 || covered(r, s.from.y)) continue;
    const ShadeVertex first = vertex(r.loop[0], n);
    ShadeVertex last = vertex(r.loop[1], n);
    for (size_t k = 2; k < r.loop.size(); ++k) {
      const ShadeVertex here = vertex(r.loop[k], n);
      out.insert(out.end(), {first, last, here});
      last = here;
    }
  }
}

}  // namespace

double shade_strength(const ShadeKind& k, double height_m, double away_m) {
  return dark_at(k, height_m) * seen_at(k.seen, away_m);
}

ShadeLaw figure_shades(double tall_m) {
  const double s = tall_m / 1.8;
  ShadeLaw law;
  law.kinds.resize(3);
  ShadeKind& foot = law.kinds[kFootShade];
  foot = {0.22 * s, 0.55, 0.12 * s, 0.25 * s, {0, 0, 7, 14}, true};
  ShadeKind& trunk = law.kinds[kTrunkShade];
  trunk = {0.45 * s, 0.4, 0.2 * s, 2.0 * s, {0, 0, 7, 14}, false};
  ShadeKind& far = law.kinds[kFarShade];
  far = {0.45 * s, 0.5, 0.2 * s, 2.0 * s, {7, 14, 26, 40}, false};
  law.reach_m = 2.3 * s;
  return law;
}

ShadeWorld receivers_world(ShadeReceivers& r) { return {&r, ground_of, lay_down}; }

void lay_shades(Shades& out, const ShadeLaw& law, const ShadeWorld& world, const Vec3& eye,
                std::span<const ShadeBody> bodies) {
  out.verts.clear();
  out.laid.clear();
  out.order.clear();
  out.left_out = 0;
  for (uint32_t b = 0; b < bodies.size(); ++b)
    out.order.push_back({length(sub(bodies[b].at, eye)), b});
  std::sort(out.order.begin(), out.order.end());
  for (const auto& [away, b] : out.order) {
    const ShadeBody& body = bodies[b];
    ShadeSpot spot;
    spot.body = b;
    Vec3 under{}, normal{};
    bool found = false, asked = false;
    for (uint32_t p = 0; p < body.parts.size(); ++p) {
      const ShadePart& part = body.parts[p];
      if (part.kind >= law.kinds.size()) continue;
      const ShadeKind& kind = law.kinds[part.kind];
      const double share = part.times * seen_at(kind.seen, away);
      if (share <= 0) continue;  // no line for what cannot be seen
      if (!body.one_ground || !asked) {
        found = world.ground(world.ctx, body.one_ground ? body.at : part.at, law.reach_m, &under,
                             &normal);
        asked = true;
      }
      if (!found) continue;
      spot.strength = part.times * shade_strength(kind, part.at.y - under.y, away);
      if (spot.strength <= 0) continue;
      spot.part = p;
      spot.kind = &kind;
      spot.from = part.at;
      spot.ground = {part.at.x, under.y + law.lift_m, part.at.z};
      spot.normal = normal;
      spot.half_m = kind.half_m * part.scale;
      spot.turn_rad = part.turn_rad;
      spot.times = share;
      const size_t start = out.verts.size();
      world.lay(world.ctx, law, spot, out.verts);
      if (out.verts.size() > law.most_verts) {
        out.verts.resize(start);
        ++out.left_out;
      } else if (out.verts.size() > start) {
        out.laid.push_back({part.kind, b, static_cast<uint32_t>(start),
                            static_cast<uint32_t>(out.verts.size() - start)});
      }
    }
  }
}

double shade_mask(bool foot, double u, double v) {
  const double x = (u - 0.5) * (foot ? 4.4 : 2), y = (v - 0.5) * 2;
  const double in = 1 - (x * x + y * y);
  return in > 0 ? in * in * (3 - 2 * in) : 0;
}

}  // namespace ge::detail
