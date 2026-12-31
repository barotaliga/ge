// The bsp plugin's map from above (kits/bsp/app/overview_floors.hpp): a room's floor with
// two beams crossing overhead and a wide walkway beside them. Asked to look under beams, the
// columns under the beams (and under the square where they cross) show the floor, the walkway
// stays; not asked, the beams are the highest floor as before.
//
// ge:summary Tests: overview_floors shows the floor under thin beams overhead when asked
// ge:keywords overview test overview_floors under-beams beam walkway top-down
// ge:skill bsp testing
#include <cstdint>
#include <vector>

#include "bsp/app/draw_data.hpp"
#include "bsp/app/overview_floors.hpp"
#include "bsp/map.hpp"
#include "check.hpp"
#include "overview/plate.hpp"

namespace ba = ge::bsp::app;
namespace ov = ge::overview;

namespace {

// A rectangle that looks up, map units, at height `z`.
void slab(ba::Scene& s, float x0, float y0, float x1, float y1, float z) {
  const auto k = float(ge::bsp::kUnitM);
  const float corners[4][2] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
  const auto first = uint32_t(s.vertices.size());
  for (const auto& c : corners) {
    ba::DrawVertex v = {};
    v.pos[0] = c[0] * k, v.pos[1] = z * k, v.pos[2] = c[1] * k;
    v.nrm[1] = 1;
    v.kind = ba::kSolid;
    s.vertices.push_back(v);
  }
  for (const uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) s.indices.push_back(first + i);
}

// The floor at 0 (512 square), a beam along x and one along y at 128 (16 wide), and a walkway at
// 128 that is 96 wide.
ba::Scene room() {
  ba::Scene s;
  slab(s, 0, 0, 512, 512, 0);
  slab(s, 0, 248, 384, 264, 128);
  slab(s, 248, 0, 264, 512, 128);
  slab(s, 400, 0, 496, 512, 128);
  return s;
}

float top_at(const ov::Floors& f, const ov::Frame& fr, double x, double y) {
  const int column = int(double(fr.px(x)) * f.ss), row = int(double(fr.py(y)) * f.ss);
  return f.top[size_t(row) * size_t(f.w) + size_t(column)];
}

}  // namespace

TEST(the_floor_shows_under_thin_beams_and_their_crossing_when_asked) {
  const ba::Scene s = room();
  const double lo[3] = {0, 0, 0}, hi[3] = {512, 512, 128};
  const ov::Frame fr = ov::frame_for(lo, hi, 256);
  const ov::Floors plain = ba::overview_floors(s, fr, 2);
  CHECK(top_at(plain, fr, 100, 256) == 128.0f && top_at(plain, fr, 256, 256) == 128.0f);
  const ov::Floors under = ba::overview_floors(s, fr, 2, true);
  CHECK(top_at(under, fr, 100, 256) == 0.0f);    // under the beam along x
  CHECK(top_at(under, fr, 256, 100) == 0.0f);    // under the beam along y
  CHECK(top_at(under, fr, 256, 256) == 0.0f);    // where they cross
  CHECK(top_at(under, fr, 448, 256) == 128.0f);  // the walkway is a floor of its own
  CHECK(top_at(under, fr, 100, 100) == 0.0f);
}

TEST(a_roof_over_the_ceiling_asked_for_is_left_out) {
  const ba::Scene s = room();
  const double lo[3] = {0, 0, 0}, hi[3] = {512, 512, 128};
  const ov::Frame fr = ov::frame_for(lo, hi, 256);
  CHECK(top_at(ba::overview_floors(s, fr, 2, false, 100), fr, 448, 256) == 0.0f);
  CHECK(top_at(ba::overview_floors(s, fr, 2, false, 130), fr, 448, 256) == 128.0f);
}
