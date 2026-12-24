// A model made coarser (kits/morph/coarser.hpp) on a ball whose skin is cut from pole to pole: the
// triangles asked for, the shape kept, and no triangle across the cut.
//
// ge:summary Tests a morph model thinned to a share of its triangles
// ge:keywords test morph coarser simplify level-of-detail seam
// ge:skill morph testing
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

#include "check.hpp"
#include "morph/coarser.hpp"

namespace mo = ge::morph;

namespace {

constexpr int kRound = 32, kDown = 16;

// A ball of radius 10: the first and last column stand on one another, at the skin's two edges.
mo::Model ball() {
  mo::Model m;
  mo::Frame f;
  for (int j = 0; j <= kDown; ++j)
    for (int i = 0; i <= kRound; ++i) {
      const double down = std::numbers::pi * j / kDown;
      const double round = 2 * std::numbers::pi * (i % kRound) / kRound;
      const double ring = j == 0 || j == kDown ? 0 : std::sin(down);
      f.positions.push_back(float(10 * ring * std::cos(round)));
      f.positions.push_back(float(10 * ring * std::sin(round)));
      f.positions.push_back(float(10 * std::cos(down)));
      f.packed_normals.push_back(uint16_t(j * 100 + i));
      m.st.push_back(float(i) / kRound);
      m.st.push_back(float(j) / kDown);
    }
  const auto at = [](int i, int j) { return uint32_t(j * (kRound + 1) + i); };
  for (int j = 0; j < kDown; ++j)
    for (int i = 0; i < kRound; ++i) {
      if (j > 0) m.indices.insert(m.indices.end(), {at(i, j), at(i, j + 1), at(i + 1, j)});
      if (j < kDown - 1)
        m.indices.insert(m.indices.end(), {at(i + 1, j), at(i, j + 1), at(i + 1, j + 1)});
    }
  m.surfaces = {{"ball", {"ball"}, 0, uint32_t(m.st.size() / 2), 0, uint32_t(m.indices.size())}};
  m.frames = {f};
  return m;
}

}  // namespace

TEST(a_ball_keeps_its_shape_and_its_skin_with_a_quarter_of_its_triangles) {
  const mo::Model full = ball();
  const mo::Model far = mo::coarser(full, 0.25f);
  const size_t tris = far.indices.size() / 3;
  CHECK(tris <= full.indices.size() / 3 / 4);
  CHECK(tris > full.indices.size() / 3 / 5);
  CHECK(far.surfaces[0].index_count == far.indices.size());
  CHECK(far.surfaces[0].vertex_count == far.vertex_count());
  CHECK(far.frames[0].packed_normals.size() == far.vertex_count());

  const std::vector<float>& p = far.frames[0].positions;
  CHECK(p.size() == size_t(far.vertex_count()) * 3);
  double volume = 0;
  for (size_t t = 0; t < far.indices.size(); t += 3) {
    const float* a = &p[size_t(far.indices[t]) * 3];
    const float* b = &p[size_t(far.indices[t + 1]) * 3];
    const float* c = &p[size_t(far.indices[t + 2]) * 3];
    volume += double(a[0] * (b[1] * c[2] - b[2] * c[1]) + a[1] * (b[2] * c[0] - b[0] * c[2]) +
                     a[2] * (b[0] * c[1] - b[1] * c[0])) /
              6;
    float lo = 1, hi = 0;
    for (size_t k = 0; k < 3; ++k) {
      const float s = far.st[size_t(far.indices[t + k]) * 2];
      lo = std::min(lo, s), hi = std::max(hi, s);
    }
    CHECK_MSG(hi - lo < 0.5f, "a triangle reaches across the cut in the skin");
  }
  const double whole = 4.0 / 3 * std::numbers::pi * 1000;
  CHECK_MSG(volume > whole * 0.85 && volume < whole, std::to_string(volume));
  // Closed still: every edge between two places is walked once each way.
  size_t open = 0;
  const auto same = [&](uint32_t a, uint32_t b) {
    return std::equal(&p[size_t(a) * 3], &p[size_t(a) * 3] + 3, &p[size_t(b) * 3]);
  };
  for (size_t e = 0; e < far.indices.size(); ++e) {
    const uint32_t a = far.indices[e], b = far.indices[e % 3 == 2 ? e - 2 : e + 1];
    size_t back = 0;
    for (size_t o = 0; o < far.indices.size(); ++o)
      back += same(far.indices[o], b) && same(far.indices[o % 3 == 2 ? o - 2 : o + 1], a);
    open += back != 1;
  }
  CHECK(open == 0);
}

TEST(what_cannot_be_thinned_comes_back_as_it_is) {
  mo::Model two = ball();
  two.surfaces.push_back(two.surfaces[0]);
  CHECK(mo::coarser(two, 0.1f).indices == two.indices);
  CHECK(mo::coarser(mo::Model{}, 0.1f).indices.empty());
}
