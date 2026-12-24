// What the corpse's tests share: the mannequin tied to its skeleton once, and a corpse of it as it
// stands in one of its frames.
//
// ge:summary The mannequin and its corpse, for the engine/ragdoll corpse tests
// ge:keywords test ragdoll mannequin corpse support
// ge:skill assets testing
#pragma once

#include <array>
#include <cmath>
#include <vector>

#include "check.hpp"
#include "ragdoll/corpse.hpp"
#include "ragdoll/hide.hpp"
#include "ragdoll/mannequin.hpp"
#include "ragdoll/turn.hpp"

namespace ge::test {

struct Dummy {
  ragdoll::Mannequin man = ragdoll::make_mannequin();
  ragdoll::Hide hide = ragdoll::make_hide(man.skeleton, man.mesh());

  int32_t frames() const {
    return static_cast<int32_t>(man.at.size() / static_cast<size_t>(man.verts));
  }
  std::vector<detail::Vec3> pose(int32_t frame) const {
    CHECK_MSG(frame >= 0 && frame < frames(), "the dummy has no such frame");
    const auto first = man.at.begin() + static_cast<std::ptrdiff_t>(frame) * man.verts;
    return {first, first + man.verts};
  }
  int32_t part(const char* name) const { return man.skeleton.find(name); }
};

inline const Dummy& dummy() {
  static const Dummy d;
  return d;
}

inline ragdoll::Corpse dead(const Dummy& d, int32_t frame = 0, uint32_t seed = 1) {
  std::array<ragdoll::Placed, ragdoll::kMostParts> now;
  ragdoll::place_parts(d.hide, d.pose(frame), now);
  return ragdoll::make_corpse(d.hide.physique, now, {}, 0, {0, 0, 0}, seed);
}

// The widest gap between the two sides of a joint that holds, units.
inline double widest_gap(const ragdoll::Corpse& c) {
  double most = 0;
  for (size_t i = 1; i < static_cast<size_t>(c.parts); ++i) {
    const ragdoll::Solid& s = c.body->part[i];
    if (s.parent < 0 || c.joint[i].torn) continue;
    const ragdoll::Placed &a = c.part[static_cast<size_t>(s.parent)].at, &b = c.part[i].at;
    const detail::Vec3 gap = detail::sub(detail::add(a.p, ragdoll::turn_vec(a.q, s.at_parent)),
                                         detail::add(b.p, ragdoll::turn_vec(b.q, s.at_self)));
    most = std::max(most, detail::length(gap));
  }
  return most;
}

}  // namespace ge::test
