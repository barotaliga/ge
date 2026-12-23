// ONE SMALL STEP OF A CORPSE, internal to corpse_step.cpp: the parts move freely, then each joint,
// range, meeting of limbs and touch is put right once.
//
// ge:summary The corpse solver's one small step (internal)
// ge:keywords ragdoll solver substep joint contact internal
// ge:skill assets
// ge:test tests/ragdoll_corpse_test.cpp
#pragma once

#include "ragdoll/corpse.hpp"

namespace ge::ragdoll {

// `tip` is a pull on the trunk alone, beside gravity.
void small_step(Corpse& c, const CorpseSettings& settings, double h, const Vec3& tip);

// The speed of the point `r` from part `i`'s centre (world axes).
inline Vec3 speed_at(const FleshPart& f, const Vec3& r) {
  return detail::add(f.v, detail::cross(f.w, r));
}

// `v` through part `i`'s inverse inertia, world axes.
Vec3 spun(const Solid& s, const Quat& q, const Vec3& v);

}  // namespace ge::ragdoll
