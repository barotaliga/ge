// A LOOP CUT BY A PLANE: the one step of clipping a convex polygon to a box, which every pass that
// lays something on a level's triangles takes six (or fewer) times a triangle (decals.hpp's marks,
// shades.hpp's shades).
//
// ge:summary A convex loop cut to one side of a plane, for the passes that lay marks and shades
// ge:keywords detail clip plane polygon loop sutherland-hodgman clip_loop
// ge:skill detail
// ge:test tests/detail_shades_test.cpp
#pragma once

#include <cstddef>
#include <vector>

#include "detail/vec.hpp"

namespace ge::detail {

// The part of the loop `in` where `n` . p <= `d`, into `out` (cleared first).
inline void clip_loop(const std::vector<Vec3>& in, const Vec3& n, double d,
                      std::vector<Vec3>& out) {
  out.clear();
  const size_t k = in.size();
  for (size_t i = 0; i < k; ++i) {
    const Vec3& a = in[i];
    const Vec3& b = in[(i + 1) % k];
    const double da = dot(n, a) - d, db = dot(n, b) - d;
    if (da <= 0) out.push_back(a);
    if ((da < 0 && db > 0) || (da > 0 && db < 0)) out.push_back(mad(a, sub(b, a), da / (da - db)));
  }
}

}  // namespace ge::detail
