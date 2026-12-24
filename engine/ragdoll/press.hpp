// The floors a corpse lies on, and skin pressed flat against them.
//
// ge:summary The surfaces under each part of a corpse, for skin that must not sink into them
// ge:keywords ragdoll floor press flatten contact skin touch
// ge:skill assets
// ge:test tests/ragdoll_hide_test.cpp
#pragma once

#include <array>
#include <cstddef>

#include "ragdoll/corpse.hpp"

namespace ge::ragdoll {

class Press {
 public:
  explicit Press(const Corpse& c) {
    const auto n = static_cast<size_t>(c.parts);
    for (size_t i = 0; i < n; ++i) lay(c, i, i);
    for (size_t i = 1; i < n; ++i) {
      if (c.body->part[i].parent < 0 || c.joint[i].torn) continue;
      const auto up = static_cast<size_t>(c.body->part[i].parent);
      lay(c, i, up);
      lay(c, up, i);
    }
  }

  // A point of `part`'s skin, out of the floors it or the parts beside it lie on.
  Vec3 out(size_t part, Vec3 p) const {
    const Floors& f = floors_[part];
    for (size_t k = 0; k < f.n; ++k) {
      const Vec3 d = detail::sub(p, f.on[k].at);
      const double up = detail::dot(d, f.on[k].normal);
      if (up >= 0 || up < -f.on[k].deep) continue;
      if (detail::dot(d, d) - up * up > f.on[k].wide * f.on[k].wide) continue;
      p = detail::mad(p, f.on[k].normal, -up);
    }
    return p;
  }

 private:
  struct Floor {
    Vec3 at, normal;
    double deep = 0, wide = 0;
  };
  struct Floors {
    std::array<Floor, 12> on;
    size_t n = 0;
  };
  std::array<Floors, kMostParts> floors_;

  void lay(const Corpse& c, size_t part, size_t from) {
    const Solid& s = c.body->part[from];
    Floors& f = floors_[part];
    for (size_t b = 0; b < static_cast<size_t>(s.balls); ++b)
      for (const Touch& t : c.touch[from * kPartBalls + b])
        if (t.on && t.normal.y > 0.5 && f.n < f.on.size())
          f.on[f.n++] = {detail::mad(t.at, t.normal, -s.ball_r), t.normal,
                         part == from ? 2 * s.reach : 1.3 * s.ball_r,
                         part == from ? 2 * s.reach : 3 * s.ball_r};
  }
};

}  // namespace ge::ragdoll
