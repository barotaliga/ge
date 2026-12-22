// kits/brush/app/cube_faces.hpp's choice for a light's shadow cube: whatever point of the map lies
// within the light's reach is drawn on the side that looks its way, the faces past the reach are
// left out, a run never takes in the kinds between the solid faces and the sky's, and near runs
// are joined.
//
// ge:summary Tests for the faces each side of a light's shadow cube draws
// ge:keywords test brush bsp cube_runs shadow_faces cube-shadow reach moving-light
// ge:skill brush testing
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "brush/app/cube_faces.hpp"
#include "check.hpp"

namespace {

namespace ba = ge::brush::app;

// A small generator of numbers from 0 to 1.
struct Next {
  uint32_t state = 7;
  double operator()() {
    state = state * 1664525u + 1013904223u;
    return double(state >> 8) / double(1u << 24);
  }
};

bool drawn(const std::vector<uint32_t>& runs, const uint32_t first[7], int f, uint32_t index) {
  for (uint32_t r = first[f]; r < first[f + 1]; r += 2)
    if (index >= runs[r] && index < runs[r] + runs[r + 1]) return true;
  return false;
}

ba::ShadowFace box_at(float x, uint32_t first, uint32_t count, bool sky = false) {
  return {{x, -0.5f, -0.5f}, {x + 1, 0.5f, 0.5f}, first, count, sky};
}

}  // namespace

TEST(every_point_in_reach_is_drawn_on_the_side_that_looks_its_way) {
  Next next;
  ba::ShadowFaces faces;
  uint32_t at = 0;
  for (int n = 0; n < 600; ++n) {
    ba::ShadowFace f;
    for (int k = 0; k < 3; ++k) {
      const double c = (next() - 0.5) * 60, h = next() < 0.3 ? 0 : next() * 3;
      f.lo[k] = float(c - h);
      f.hi[k] = float(c + h);
    }
    f.first = at;
    f.count = 6 + 3 * uint32_t(next() * 60);
    at += f.count;
    faces.add(f);
  }
  uint32_t most = 0;
  for (int light = 0; light < 20; ++light) {
    const float key[4] = {float((next() - 0.5) * 40), float((next() - 0.5) * 40),
                          float((next() - 0.5) * 40), float(2 + next() * 12)};
    std::vector<uint32_t> runs{1, 2};  // another light's before it
    uint32_t first[7];
    ba::cube_runs(faces, key, runs, first);
    CHECK(first[0] == 2);
    CHECK(first[6] == runs.size());
    for (int f = 0; f < 6; ++f) {
      uint32_t indices = 0;
      for (uint32_t r = first[f]; r < first[f + 1]; r += 2) {
        indices += runs[r + 1];
        CHECK(runs[r] + runs[r + 1] <= at);
        if (r > first[f]) CHECK(runs[r] > runs[r - 2] + runs[r - 1] + ba::kCubeRunGap);
      }
      most = indices > most ? indices : most;
    }
    for (const ba::ShadowFace& b : faces.face)
      for (int s = 0; s < 40; ++s) {
        double q[3], d2 = 0;
        for (int k = 0; k < 3; ++k) {
          q[k] = b.lo[k] + (double(b.hi[k]) - b.lo[k]) * next() - key[k];
          d2 += q[k] * q[k];
        }
        if (d2 >= double(key[3]) * key[3]) continue;
        for (int f = 0; f < 6; ++f) {
          const size_t i = size_t(f / 2);
          const double along = f % 2 == 0 ? q[i] : -q[i];
          if (along < std::abs(q[(i + 1) % 3]) || along < std::abs(q[(i + 2) % 3])) continue;
          CHECK(drawn(runs, first, f, b.first));
          CHECK(drawn(runs, first, f, b.first + b.count - 1));
        }
      }
  }
  CHECK(most > 0);
  CHECK(most < at / 2);  // a side draws a part of the map, never most of it
}

TEST(near_runs_are_joined_but_never_over_what_casts_nothing) {
  ba::ShadowFaces faces;
  faces.add(box_at(2, 0, 30));
  faces.add(box_at(40, 30, 60));  // out of reach, and short: drawn along with its neighbours
  faces.add(box_at(3, 90, 30));
  faces.add(box_at(50, 120, 300));  // out of reach, and long: a new run after it
  faces.add(box_at(4, 420, 30));
  faces.add(box_at(5, 460, 30, true));  // the sky's, past a few indices of water
  const float key[4] = {0, 0, 0, 10};
  std::vector<uint32_t> runs;
  uint32_t first[7];
  ba::cube_runs(faces, key, runs, first);
  const std::vector<uint32_t> want{0, 120, 420, 30, 460, 30};
  CHECK(first[1] - first[0] == want.size());
  CHECK(std::vector<uint32_t>(runs.begin(), runs.begin() + first[1]) == want);
  CHECK(first[6] == first[1]);  // nothing to the other sides
}
