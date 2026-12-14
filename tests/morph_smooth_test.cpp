// Smooth normals (kits/morph/smooth.hpp) on the fixture octahedron: every frame's vertex normals
// are unit and point outward, and the copies of a position on the seam share one.
//
// ge:summary Tests the morph model's frame normals
// ge:keywords test morph smooth normals seam
// ge:skill morph testing
#include <cmath>
#include <vector>

#include "check.hpp"
#include "morph/smooth.hpp"
#include "morph/write.hpp"

namespace mo = ge::morph;

TEST(frame_normals_are_unit_outward_and_shared_on_the_seam) {
  const mo::Model m = mo::sample_model();
  for (const mo::Frame& f : m.frames) {
    const std::vector<float> n = mo::frame_normals(m, f);
    CHECK(n.size() == f.positions.size());
    for (size_t v = 0; v < m.vertex_count(); v++) {
      const float len = std::sqrt(n[v * 3] * n[v * 3] + n[v * 3 + 1] * n[v * 3 + 1] +
                                  n[v * 3 + 2] * n[v * 3 + 2]);
      CHECK(std::fabs(len - 1.0f) < 1e-5f);
      const float out = n[v * 3] * f.positions[v * 3] + n[v * 3 + 1] * f.positions[v * 3 + 1] +
                        n[v * 3 + 2] * f.positions[v * 3 + 2];
      CHECK(out > 0);
      for (size_t w = 0; w < m.vertex_count(); w++) {
        if (m.source_vertex[w] == m.source_vertex[v]) {
          CHECK(n[w * 3] == n[v * 3] && n[w * 3 + 1] == n[v * 3 + 1] &&
                n[w * 3 + 2] == n[v * 3 + 2]);
        }
      }
    }
  }
}
