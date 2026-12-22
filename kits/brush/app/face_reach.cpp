// ge:summary Which light can reach a map's face: the sky by the visibility, a light by its box
// ge:keywords face reach sky-seen faces_seeing_sky light_reaches_face face-class cull pvs
// ge:skill brush render
// ge:test tests/brush_face_reach_test.cpp
#include "brush/app/face_reach.hpp"

#include <algorithm>
#include <cmath>

#include "brush/survey.hpp"

namespace ge::brush::app {

namespace {
// How far behind a face's plane a light may stand and still count, m: a flare lying on it.
constexpr float kBehindM = 0.1f;
}  // namespace

std::vector<uint8_t> faces_seeing_sky(const Map& map, std::span<const uint8_t> sky) {
  const size_t n = map.surfaces.size();
  if (std::none_of(sky.begin(), sky.end(), [](uint8_t s) { return s != 0; }))
    return std::vector<uint8_t>(n, 0);
  if (map.pvs.empty() || map.clusters <= 0) return std::vector<uint8_t>(n, 1);
  const auto marks_of = [&](const Leaf& l) {
    return std::span<const uint32_t>(map.marks).subspan(l.first_mark, l.marks);
  };
  // The clusters a sky face lies in, as a row of the visibility.
  std::vector<uint8_t> under(map.row_bytes, 0);
  for (const Leaf& l : map.leaves) {
    if (l.cluster < 0 || l.cluster >= map.clusters) continue;
    for (const uint32_t s : marks_of(l))
      if (s < sky.size() && sky[s] != 0)
        under[size_t(l.cluster) / 8] |= uint8_t(1u << (l.cluster % 8));
  }
  std::vector<uint8_t> out(n, 0), marked(n, 0);
  for (const Leaf& l : map.leaves) {
    if (l.marks == 0) continue;
    bool sees = l.cluster < 0 || l.cluster >= map.clusters;
    if (!sees) {
      const Cell cell = leaf_cell(map, l);
      sees = cell != Cell::empty && cell != Cell::solid;
      const uint8_t* row = map.pvs.data() + size_t(l.cluster) * map.row_bytes;
      for (size_t b = 0; b < map.row_bytes && !sees; ++b) sees = (row[b] & under[b]) != 0;
      sees = sees || ((under[size_t(l.cluster) / 8] >> (l.cluster % 8)) & 1) != 0;
    }
    for (const uint32_t s : marks_of(l)) {
      if (s >= n) continue;
      marked[s] = 1;
      if (sees) out[s] = 1;
    }
  }
  for (size_t s = 0; s < n; ++s)
    if (marked[s] == 0) out[s] = 1;
  return out;
}

bool light_reaches_face(const float at[3], float reach, const float lo[3], const float hi[3],
                        const float* plane) {
  if (plane != nullptr) {
    const float off = plane[0] * at[0] + plane[1] * at[1] + plane[2] * at[2] + plane[3];
    if (off > reach || off < -kBehindM) return false;
  }
  float d2 = 0;
  for (int k = 0; k < 3; ++k) {
    const float d = std::max({lo[k] - at[k], at[k] - hi[k], 0.0f});
    d2 += d * d;
  }
  return d2 <= reach * reach;
}

bool box_may_show(const float planes[5][4], const double eye[3], const float lo[3],
                  const float hi[3]) {
  constexpr double kSlack = 0.004;  // of the corner's distance: over a pixel at any size drawn
  for (int side = 0; side < 5; ++side) {
    const float* plane = planes[side];
    // The corner deepest inside the plane: outside there, the whole box is.
    double inside = plane[3], far = 0;
    for (int k = 0; k < 3; ++k) {
      const double corner = double(plane[k] >= 0 ? hi[k] : lo[k]) - eye[k];
      inside += plane[k] * corner;
      far += std::fabs(corner);
    }
    if (inside < -kSlack * far) return false;
  }
  return true;
}

}  // namespace ge::brush::app
