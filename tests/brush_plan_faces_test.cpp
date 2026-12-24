// The scene's faces by the plan's squares (kits/brush/app/plan_faces.hpp): the first face straight
// up is the one a walk over every triangle finds, on a made map of a few thousand faces of every
// size and slant, from points inside it, on its corners and outside it; no face, nothing over.
//
// ge:summary Tests the ray straight up through the plan's grid against every triangle of the scene
// ge:keywords test brush plan_faces first_over ray-up brute-force plan-grid
// ge:skill brush testing
#include "brush/app/plan_faces.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

#include "check.hpp"
#include "core/prng.hpp"

namespace ba = ge::brush::app;

namespace {

ba::Over by_every_face(const ba::Scene& s, double x, double z, double y0) {
  ba::Over out;
  for (size_t t = 0; t + 2 < s.indices.size(); t += 3) {
    const ba::DrawVertex& a = s.vertices[s.indices[t]];
    if (a.kind != uint32_t(ba::kSolid) && a.kind != uint32_t(ba::kSky)) continue;
    const ba::DrawVertex& b = s.vertices[s.indices[t + 1]];
    const ba::DrawVertex& c = s.vertices[s.indices[t + 2]];
    const double d = (b.pos[2] - c.pos[2]) * (a.pos[0] - c.pos[0]) +
                     (c.pos[0] - b.pos[0]) * (a.pos[2] - c.pos[2]);
    if (std::fabs(d) < 1e-12) continue;
    const double wa =
        ((b.pos[2] - c.pos[2]) * (x - c.pos[0]) + (c.pos[0] - b.pos[0]) * (z - c.pos[2])) / d;
    const double wb =
        ((c.pos[2] - a.pos[2]) * (x - c.pos[0]) + (a.pos[0] - c.pos[0]) * (z - c.pos[2])) / d;
    const double wc = 1 - wa - wb;
    if (wa < 0 || wb < 0 || wc < 0) continue;
    const double y = wa * a.pos[1] + wb * b.pos[1] + wc * c.pos[1];
    if (y > y0 && y < out.y) out = {y, int(a.kind)};
  }
  return out;
}

}  // namespace

TEST(the_first_face_up_is_the_one_every_triangle_gives) {
  ge::core::Rng rng = ge::core::make_rng(11);
  const auto pick = [&](double lo, double hi) { return lo + (hi - lo) * ge::core::next(rng); };
  ba::Scene s;
  for (int f = 0; f < 3000; ++f) {
    const double x = pick(-60, 40), y = pick(0, 20), z = pick(-10, 90);
    const double size = f % 50 == 0 ? 60 : f % 3 == 0 ? 0.2 : 4;
    const ba::Kind kind = f % 7 == 0 ? ba::kSky : f % 11 == 0 ? ba::kWater : ba::kSolid;
    for (int k = 0; k < 3; ++k) {
      ba::DrawVertex v{};
      // Every fourth stands upright on an axis, as a wall does.
      v.pos[0] = float(f % 4 == 0 ? x : x + pick(-size, size));
      v.pos[1] = float(y + pick(-1, 1));
      v.pos[2] = float(z + pick(-size, size));
      v.kind = kind;
      s.indices.push_back(uint32_t(s.vertices.size()));
      s.vertices.push_back(v);
    }
  }
  const ba::PlanFaces g = ba::plan_faces(s);
  CHECK(g.nx > 8 && g.nz > 8);
  int met = 0, wrong = 0;
  const auto same = [&](double x, double z, double y0) {
    const ba::Over a = ba::first_over(g, x, z, y0), b = by_every_face(s, x, z, y0);
    met += b.kind >= 0;
    wrong += a.kind != b.kind || ge::test::bits(a.y) != ge::test::bits(b.y);
  };
  for (int k = 0; k < 2000; ++k) same(pick(-130, 110), pick(-80, 160), pick(-2, 20));
  for (size_t k = 0; k < s.vertices.size(); k += 9)
    same(s.vertices[k].pos[0], s.vertices[k].pos[2], -2);
  CHECK(wrong == 0);
  CHECK(met > 500);
}

TEST(nothing_is_over_a_point_of_a_scene_with_no_such_face) {
  const ba::Scene none;
  const ba::PlanFaces g = ba::plan_faces(none);
  CHECK(ba::first_over(g, 0, 0, 0).kind == -1);
}
