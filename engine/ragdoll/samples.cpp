// The made-up animated models: tubes laid round a limb table, bands of skin across the joints, and
// every frame posed by turning each limb about its joint on top of its parent.
//
// ge:summary The made-up animated models' tubes, bands and frames for the ragdoll rig tests
// ge:keywords ragdoll samples tubes bands strap frames sample_figure sample_hinge
// ge:skill assets
// ge:test tests/ragdoll_derive_test.cpp
#include "ragdoll/samples.hpp"

#include "core/libm/libm.hpp"
#include "core/quat.hpp"
#include "detail/vec.hpp"

namespace ge::ragdoll {

namespace {

using detail::add;
using detail::cross;
using detail::dot;
using detail::length;
using detail::mad;
using detail::mul;
using detail::normalized;
using detail::sub;

constexpr double kPi = 3.14159265358979323846;

struct Limb {
  int32_t parent;
  Vec3 pivot, a, b;  // its joint, and its tube's ends
  double radius;
  int32_t rings;
  Vec3 axis;         // what it turns about
  double bias, amp;  // its angle: bias + amp sin(2 pi cycles t + phase), radians
  double cycles, phase;
  int32_t strap = -1;  // a limb its last ring is joined to
  double swell = 0;    // its rings' radius breathes by this share
  int32_t label = -1;  // the limb its vertices count as (-1: its own): a gun held in a hand
};

// Eight directions round a tube, written out so the frames hold on every libm.
constexpr double kH = 0.70710678118654752;
constexpr double kRound[8][2] = {{1, 0},  {kH, kH},   {0, 1},  {-kH, kH},
                                 {-1, 0}, {-kH, -kH}, {0, -1}, {kH, -kH}};
constexpr int32_t kAround = 8;

struct Built {
  std::vector<Vec3> rest;
  std::vector<uint8_t> limb;
  std::vector<int32_t> ring_start;  // each limb's first vertex
  std::vector<uint32_t> tris;
};

// The ring of `l` nearest `p`: its first vertex.
int32_t nearest_ring(const Built& m, const Limb& l, int32_t li, const Vec3& p) {
  int32_t best = 0;
  double best_d = 1e300;
  for (int32_t r = 0; r <= l.rings; ++r) {
    const double t = static_cast<double>(r) / l.rings;
    const double d = length(sub(mad(l.a, sub(l.b, l.a), t), p));
    if (d < best_d) best_d = d, best = r;
  }
  return m.ring_start[li] + best * kAround;
}

// A fan of triangles from the ring at `from` to its nearest vertices of the ring at `to`.
void band(Built& m, int32_t from, int32_t to) {
  auto nearest = [&](int32_t v) {
    int32_t best = to;
    double best_d = 1e300;
    for (int32_t k = 0; k < kAround; ++k) {
      const double d = length(sub(m.rest[to + k], m.rest[v]));
      if (d < best_d) best_d = d, best = to + k;
    }
    return best;
  };
  for (int32_t k = 0; k < kAround; ++k) {
    const int32_t l0 = from + k, l1 = from + (k + 1) % kAround;
    const int32_t t0 = nearest(l0), t1 = nearest(l1);
    m.tris.insert(m.tris.end(), {static_cast<uint32_t>(l0), static_cast<uint32_t>(l1),
                                 static_cast<uint32_t>(t0)});
    if (t1 != t0)
      m.tris.insert(m.tris.end(), {static_cast<uint32_t>(l1), static_cast<uint32_t>(t1),
                                   static_cast<uint32_t>(t0)});
  }
}

SampleModel build(const char* name, const std::vector<Limb>& limbs, int32_t frames) {
  Built m;
  std::vector<Vec3> ring_centre, ring_out;  // each vertex's ring centre and its offset from it
  std::vector<int32_t> tube;                // each vertex's tube
  for (size_t li = 0; li < limbs.size(); ++li) {
    const Limb& l = limbs[li];
    m.ring_start.push_back(static_cast<int32_t>(m.rest.size()));
    const Vec3 dir = normalized(sub(l.b, l.a));
    const Vec3 u = detail::any_perpendicular(dir);
    const Vec3 w = cross(dir, u);
    for (int32_t r = 0; r <= l.rings; ++r) {
      const double t = static_cast<double>(r) / l.rings;
      const Vec3 c = mad(l.a, sub(l.b, l.a), t);
      for (int32_t k = 0; k < kAround; ++k) {
        const Vec3 off = mad(mul(u, l.radius * kRound[k][0]), w, l.radius * kRound[k][1]);
        m.rest.push_back(add(c, off));
        ring_centre.push_back(c);
        ring_out.push_back(off);
        tube.push_back(static_cast<int32_t>(li));
        m.limb.push_back(static_cast<uint8_t>(l.label >= 0 ? l.label : static_cast<int32_t>(li)));
        const int32_t me = static_cast<int32_t>(m.rest.size()) - 1;
        const int32_t next = me - k + (k + 1) % kAround;
        if (r > 0)
          m.tris.insert(m.tris.end(),
                        {static_cast<uint32_t>(me - kAround), static_cast<uint32_t>(next - kAround),
                         static_cast<uint32_t>(next), static_cast<uint32_t>(me - kAround),
                         static_cast<uint32_t>(next), static_cast<uint32_t>(me)});
      }
    }
  }
  for (size_t li = 0; li < limbs.size(); ++li) {
    const Limb& l = limbs[li];
    if (l.parent >= 0) band(m, m.ring_start[li], nearest_ring(m, limbs[l.parent], l.parent, l.a));
    if (l.strap >= 0) {
      const int32_t last = m.ring_start[li] + l.rings * kAround;
      band(m, last, nearest_ring(m, limbs[l.strap], l.strap, l.b));
    }
  }
  SampleModel s;
  s.name = name;
  s.verts = static_cast<int32_t>(m.rest.size());
  s.frames = frames;
  s.triangles = m.tris;
  s.limb = m.limb;
  for (const Limb& l : limbs) {
    if (l.label >= 0) continue;
    s.parent.push_back(l.parent);
    s.pivot.push_back(l.pivot);
  }
  s.limbs = static_cast<int32_t>(s.parent.size());
  s.frame.reserve(static_cast<size_t>(frames) * s.verts);
  std::vector<core::Quat> turn(limbs.size());
  std::vector<Vec3> shift(limbs.size());
  for (int32_t f = 0; f < frames; ++f) {
    const double t = static_cast<double>(f) / frames;
    std::vector<double> swell(limbs.size(), 1);
    for (size_t li = 0; li < limbs.size(); ++li) {
      const Limb& l = limbs[li];
      const double wave = core::libm::sin(2 * kPi * l.cycles * t + l.phase);
      const double angle = f == 0 ? l.bias : l.bias + l.amp * wave;
      const core::Quat q = core::from_axis_angle(l.axis.x, l.axis.y, l.axis.z, angle);
      swell[li] = 1 + l.swell * wave;
      // x -> R x + t: about the pivot, then the parent's.
      const Vec3 own = sub(l.pivot, core::rotate(q, l.pivot));
      if (l.parent < 0) {
        turn[li] = q;
        shift[li] = add(own, Vec3{0, f == 0 ? 0 : 0.6 * wave, 0});
      } else {
        turn[li] = core::multiply(turn[l.parent], q);
        shift[li] = add(core::rotate(turn[l.parent], own), shift[l.parent]);
      }
    }
    if (f == 0)
      for (size_t li = 0; li < limbs.size(); ++li) {
        const int32_t pa = limbs[li].parent;
        if (pa >= 0 && limbs[li].label < 0)
          s.pivot[li] = add(core::rotate(turn[pa], limbs[li].pivot), shift[pa]);
      }
    for (int32_t v = 0; v < s.verts; ++v) {
      const int32_t li = tube[v];
      const Vec3 p = add(ring_centre[v], mul(ring_out[v], swell[li]));
      s.frame.push_back(add(core::rotate(turn[li], p), shift[li]));
    }
  }
  return s;
}

}  // namespace

SampleModel sample_hinge(int32_t frames) {
  return build("hinge",
               {{-1, {0, 0, 0}, {0, 0, 0}, {0, 10, 0}, 1.5, 4, {1, 0, 0}, 0, 0, 1, 0},
                {0, {0, 10.25, 0}, {0, 10.5, 0}, {0, 20, 0}, 1.5, 4, {1, 0, 0}, 0.8, 0.8, 1, 0}},
               frames);
}

SampleModel sample_limb(int32_t frames) {
  return build("limb",
               {{-1, {0, 0, 0}, {0, 0, 0}, {0, 10, 0}, 1.5, 4, {1, 0, 0}, 0, 0, 1, 0},
                {0, {0, 10.25, 0}, {0, 10.5, 0}, {0, 20, 0}, 1.3, 4, {1, 0, 0}, 0.6, 0.6, 1, 0},
                {1, {0, 20.25, 0}, {0, 20.5, 0}, {0, 28, 0}, 1.1, 3, {0, 0, 1}, -0.5, 0.5, 2, 1.3}},
               frames);
}

SampleModel sample_figure(int32_t frames) {
  std::vector<Limb> l;
  // The torso sways and bobs; the head nods.
  l.push_back({-1, {0, 24, 0}, {0, 24, 0}, {0, 44, 0}, 5, 5, {0, 1, 0}, 0, 0.12, 2, 0});
  l.push_back({0, {0, 44.5, 0}, {0, 45, 0}, {0, 55, 0.5}, 3.2, 3, {1, 0, 0}, 0, 0.3, 1, 0.7});
  for (const double s : {-1.0, 1.0}) {
    const double ph = s > 0 ? kPi : 0;
    const int32_t thigh = static_cast<int32_t>(l.size());
    l.push_back({0,
                 {s * 3, 24.5, 0},
                 {s * 3, 24, 0},
                 {s * 3.3, 13, 0.6},
                 2.4,
                 4,
                 {1, 0, 0},
                 0,
                 0.55,
                 1,
                 ph});
    l.push_back({thigh,
                 {s * 3.3, 13, 0.6},
                 {s * 3.3, 12.5, 0.6},
                 {s * 3.3, 1, 0},
                 2,
                 4,
                 {1, 0, 0},
                 0.45,
                 0.45,
                 1,
                 ph + 1.2});
    const int32_t upper = static_cast<int32_t>(l.size());
    l.push_back({0,
                 {s * 8, 43.5, 0},
                 {s * 8.4, 43, 0},
                 {s * 8.8, 34, 0},
                 1.8,
                 3,
                 {1, 0, 0},
                 0,
                 0.5,
                 1,
                 ph + kPi});
    l.push_back({upper,
                 {s * 8.8, 33.75, 0},
                 {s * 8.8, 33.5, 0},
                 {s * 9.2, 25, 1.2},
                 1.5,
                 3,
                 {1, 0, 0},
                 -0.5,
                 0.45,
                 1,
                 ph + kPi + 0.8});
  }
  // The right hand on the hip: its forearm's last ring strapped to the torso; a gun in it, held
  // forward, part of the forearm.
  l.back().strap = 0;
  const int32_t fore = static_cast<int32_t>(l.size()) - 1;
  Limb gun{fore, {9.2, 25, 1.2}, {9.2, 25.5, 1.5}, {9.2, 27, 13}, 1.2, 4, {1, 0, 0}, 0, 0, 1, 0};
  gun.label = fore;
  l.push_back(gun);
  return build("figure", l, frames);
}

SampleModel sample_blob(int32_t frames) {
  Limb b{-1, {0, 0, 0}, {0, 0, 0}, {0, 0, 16}, 5, 6, {0, 1, 0}, 0, 0.01, 1, 0};
  b.swell = 0.04;
  return build("blob", {b}, frames);
}

}  // namespace ge::ragdoll
