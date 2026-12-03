// The CPU blend of a third-family model between two frames (blend.hpp).
//
// ge:summary Blends a third-family model's places and directions between two frames
// ge:keywords blend blend_frames backlerp md3 third-family quick_inverse_root
// ge:skill morph
// ge:test tests/morph_blend_test.cpp
#include "morph/blend.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>

namespace ge::morph {

float quick_inverse_root(float v) {
  uint32_t bits;
  std::memcpy(&bits, &v, sizeof bits);
  // The guess: the bits halved and taken from a fixed number; then one step toward the root.
  bits = uint32_t(0x5f3759df - (int32_t(bits) >> 1));
  float guess;
  std::memcpy(&guess, &bits, sizeof guess);
  const float half = v * 0.5f;
  return guess * (1.5f - half * guess * guess);
}

void blend_frames(const Model& m, int before, int frame, float back, Blended* out) {
  const auto frames = int(m.frames.size());
  out->positions.clear();
  out->directions.clear();
  if (frames == 0) return;
  if (before < 0 || before >= frames || frame < 0 || frame >= frames) before = frame = 0;
  const Frame& to = m.frames[size_t(frame)];
  const size_t count = to.positions.size() / 3;
  out->positions.resize(count * 3);
  out->directions.assign(count * 3, 0.0f);
  const bool single = before == frame || back == 0;
  if (single) {
    out->positions = to.positions;
    for (size_t v = 0; v < count && v < to.packed_normals.size(); ++v) {
      unpack_normal(to.packed_normals[v], &out->directions[v * 3]);
    }
    return;
  }
  const Frame& from = m.frames[size_t(before)];
  const float rest = 1.0f - back;
  for (size_t i = 0; i < count * 3 && i < from.positions.size(); ++i) {
    out->positions[i] = from.positions[i] * back + to.positions[i] * rest;
  }
  for (size_t v = 0; v < count && v < to.packed_normals.size() && v < from.packed_normals.size();
       ++v) {
    float newer[3], older[3];
    unpack_normal(to.packed_normals[v], newer);
    unpack_normal(from.packed_normals[v], older);
    float* dir = &out->directions[v * 3];
    for (int k = 0; k < 3; ++k) dir[k] = older[k] * back + newer[k] * rest;
    const float shrink = quick_inverse_root(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    for (int k = 0; k < 3; ++k) dir[k] *= shrink;
  }
}

float frame_reach(const Frame& f) {
  float sum = 0;
  for (size_t k = 0; k < 3; ++k) {
    const float low = f.min[k] < 0 ? -f.min[k] : f.min[k];
    const float high = f.max[k] < 0 ? -f.max[k] : f.max[k];
    const float far = low > high ? low : high;
    sum += far * far;
  }
  return float(std::sqrt(double(sum)));
}

int detail_level(int levels, float reach, float ahead, float upright_scale, float scale, int bias) {
  int level = 0;
  if (levels >= 2) {
    float share = 0;
    if (ahead > 0) {
      share = (reach < 0 ? -reach : reach) * upright_scale / ahead;
      if (share > 1.0f) share = 1.0f;
    }
    float part = 0;
    if (share != 0) part = 1.0f - share * (scale > 20 ? 20.0f : scale);
    part *= float(levels);
    level = int(part);
    level = level < 0 ? 0 : level >= levels ? levels - 1 : level;
  }
  level += bias;
  if (level >= levels) level = levels - 1;
  return level < 0 ? 0 : level;
}

}  // namespace ge::morph
