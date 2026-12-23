// engine/blueprint/painter: the invented textures the reader learns from. A seed gives the same
// picture and the same truth on every machine, everything in it repeats without a seam, the small
// picture is the fine one made small, and over some seeds every material turns up.
//
// ge:summary Tests the painter: digests, seams, the small picture against the fine one, materials
// ge:keywords test blueprint painter synthetic seed digest seam tile truth kinds
// ge:skill testing textures
// test-links: ge_blueprint_painter
#include "blueprint/painter/painter.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>

#include "blueprint/maps.hpp"
#include "check.hpp"

namespace bp = ge::blueprint;
namespace pt = ge::blueprint::painter;

namespace {

// The mean step between the columns (or rows) `at` - 1 and `at`.
float step_at(const bp::Plane& p, int at, bool across) {
  float sum = 0;
  const int n = across ? p.h : p.w;
  for (int i = 0; i < n; ++i)
    sum += std::fabs(across ? p.wrapped(at, i) - p.wrapped(at - 1, i)
                            : p.wrapped(i, at) - p.wrapped(i, at - 1));
  return sum / static_cast<float>(n);
}

}  // namespace

TEST(a_seed_is_a_texture) {
  const pt::Painted a = pt::paint_one(5), b = pt::paint_one(5), c = pt::paint_one(6);
  CHECK(a.small.l.v == b.small.l.v);
  CHECK(a.height.v == b.height.v);
  CHECK(a.small.l.v != c.small.l.v);
}

TEST(what_it_paints_repeats_and_is_whole) {
  // Over many textures the border steps as much as any other line does.
  double border = 0, inside = 0;
  int kinds[static_cast<size_t>(bp::Kind::count)] = {};
  for (uint32_t seed = 1; seed <= 24; ++seed) {
    const pt::Painted p = pt::paint_one(seed);
    for (const bool across : {true, false}) {
      border += static_cast<double>(step_at(p.height, 0, across));
      for (int k = 1; k < 8; ++k)
        inside += static_cast<double>(step_at(p.height, k * 64 + 3, across)) / 7;
    }
    float off = 0;
    const bp::Plane back = bp::shrunk(p.lit.l, pt::kFine);
    for (size_t i = 0; i < back.v.size(); ++i)
      off += std::fabs(back.v[i] - p.small.l.v[i]) / static_cast<float>(back.v.size());
    CHECK(off < 0.08f);
    for (const bp::Plane* q : {&p.lit.l, &p.light, &p.height, &p.rough, &p.metal})
      for (const float v : q->v)
        if (!std::isfinite(v)) CHECK(false);
    for (const uint8_t k : p.kind) ++kinds[k];
  }
  std::printf("height steps %.4f over the border, %.4f elsewhere\n", border / 48, inside / 48);
  CHECK(border <
        3 * inside);  // panels and courses begin at the border, so it steps more, not wildly
  int seen = 0;
  for (const int n : kinds) seen += n > 0;
  CHECK(seen >= 7);
}
