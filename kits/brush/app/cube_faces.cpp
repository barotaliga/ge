// The faces a light's shadow cube draws: cube_faces.hpp.
//
// ge:summary The map's faces each side of a light's shadow cube draws, as merged index runs
// ge:keywords bsp brush shadow cube-shadow cube_runs shadow_faces reach moving-light
// ge:skill brush render
// ge:test tests/brush_bsp_cube_faces_test.cpp
#include "brush/app/cube_faces.hpp"

#include <algorithm>

namespace ge::brush::app {
namespace {

// The box seen from the light: how near it comes along each axis (0 when it spans the light's
// own place there) and how far it goes each way, by side.
struct Seen {
  double least[3];
  double along[6];
};

Seen seen_from(const ShadowFace& face, const float at[3]) {
  Seen s{};
  for (size_t k = 0; k < 3; ++k) {
    const double lo = double(face.lo[k]) - at[k], hi = double(face.hi[k]) - at[k];
    s.least[k] = std::max({lo, 0.0, -hi});
    s.along[k * 2] = hi;
    s.along[k * 2 + 1] = -lo;
  }
  return s;
}

}  // namespace

void cube_runs(const ShadowFaces& faces, const float key[4], std::vector<uint32_t>& runs,
               uint32_t face_first[7]) {
  // The faces within the reach, found once for the six sides: every box's distance squared in one
  // plain loop (in floats, so held to a little over the reach), then the few near ones exactly.
  static thread_local std::vector<float> near;
  static thread_local std::vector<Seen> seen;
  static thread_local std::vector<uint32_t> which;
  const size_t count = faces.face.size();
  near.assign(count, 0);
  for (size_t k = 0; k < 3; ++k) {
    const float at = key[k];
    const float *lo = faces.lo[k].data(), *hi = faces.hi[k].data();
    float* out = near.data();
    for (size_t i = 0; i < count; ++i) {
      const float before = lo[i] - at, after = at - hi[i];
      const float off = before > after ? before : after;
      out[i] += off > 0 ? off * off : 0;
    }
  }
  seen.clear();
  which.clear();
  const double reach2 = double(key[3]) * key[3];
  const float roughly = float(reach2 * 1.001 + 0.01);
  for (size_t i = 0; i < count; ++i) {
    if (near[i] > roughly) continue;
    const Seen s = seen_from(faces.face[i], key);
    const double near2 =
        s.least[0] * s.least[0] + s.least[1] * s.least[1] + s.least[2] * s.least[2];
    if (near2 >= reach2) continue;
    seen.push_back(s);
    which.push_back(uint32_t(i));
  }
  for (int f = 0; f < 6; ++f) {
    face_first[f] = uint32_t(runs.size());
    bool last_sky = false;
    const size_t b = size_t(f / 2 + 1) % 3, c = size_t(f / 2 + 2) % 3;
    for (size_t k = 0; k < which.size(); ++k) {
      const double along = seen[k].along[f];
      if (along < 0 || seen[k].least[b] > along || seen[k].least[c] > along) continue;
      const ShadowFace& face = faces.face[which[k]];
      // Between the solid faces and the sky's lie the kinds that cast nothing: never joined over.
      const size_t n = runs.size();
      if (n > face_first[f] && face.sky == last_sky &&
          face.first - (runs[n - 2] + runs[n - 1]) <= kCubeRunGap)
        runs[n - 1] = face.first + face.count - runs[n - 2];
      else
        runs.insert(runs.end(), {face.first, face.count});
      last_sky = face.sky;
    }
  }
  face_first[6] = uint32_t(runs.size());
}

}  // namespace ge::brush::app
