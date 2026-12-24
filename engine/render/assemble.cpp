// The arrival's timing, the triangles its flakes land on, and how many are drawn.
//
// ge:summary Defines a figure's assembly: the warp for its age, the landing triangles, the count
// ge:keywords assemble flakes picks area-weighted count timing
// ge:skill render
// ge:test tests/render_assemble_test.cpp
#include "render/assemble.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"

namespace ge::render {

namespace {

MorphWarp pieces(const AssembleLook& look, double age_s, double whole_s, float seed) {
  MorphWarp w;
  if (!(age_s < whole_s)) return w;
  w.shown = static_cast<float>(std::max(age_s, 0.0) / whole_s);
  w.seed = seed;
  // Over 0 even without flakes: it still comes in pieces.
  w.flakes = std::clamp(look.flakes, 1e-3f, 1.0f);
  std::copy_n(look.glow, 3, w.edge);
  std::copy_n(look.ash, 3, w.ash);
  return w;
}

}  // namespace

MorphWarp assemble_body(const AssembleLook& look, double age_s, float feet, float head,
                        float seed) {
  MorphWarp w = pieces(look, age_s, look.body_s, seed);
  w.axis[1] = -1;  // the far end comes first: the feet
  w.low = -head;
  w.high = -feet;
  return w;
}

MorphWarp assemble_held(const AssembleLook& look, double age_s, float back, float front,
                        float seed) {
  MorphWarp w = pieces(look, age_s, look.held_s, seed);
  w.axis[1] = 0;
  w.axis[2] = -1;
  w.chips = 90;  // it fills far more of the view than anybody
  for (float& c : w.edge) c *= 0.7f;
  w.low = -front;
  w.high = -back;
  return w;
}

float assemble_glow(const AssembleLook& look, double age_s) {
  if (!(age_s > 0) || !(age_s < look.body_s)) return 0;
  const double t = age_s / look.body_s;
  const double up = std::min(t / 0.08, 1.0), left = 1 - t;
  return static_cast<float>(up * left * (2 - left));
}

bool flake_picks(std::span<const float> positions, std::span<const uint32_t> indices,
                 std::vector<uint32_t>& out) {
  std::vector<double> until;
  until.reserve(indices.size() / 3);
  double sum = 0;
  for (size_t t = 0; t + 2 < indices.size(); t += 3) {
    double a[3], b[3];
    for (size_t k = 0; k < 3; ++k) {
      const double o = positions[size_t{indices[t]} * 3 + k];
      a[k] = positions[size_t{indices[t + 1]} * 3 + k] - o;
      b[k] = positions[size_t{indices[t + 2]} * 3 + k] - o;
    }
    const double n[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2],
                         a[0] * b[1] - a[1] * b[0]};
    const double area = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (area == area) sum += area;  // a face with no numbers takes none
    until.push_back(sum);
  }
  if (!(sum > 0)) return false;
  size_t t = 0;
  for (uint32_t i = 0; i < kFlakePicks; ++i) {
    const double at = sum * (i + 0.5) / kFlakePicks;
    while (t + 1 < until.size() && until[t] <= at) ++t;
    out.push_back(static_cast<uint32_t>(t));
  }
  return true;
}

uint32_t flake_count(const MorphWarp& warp, double away_m, double fov_y, uint32_t most) {
  if (!(warp.flakes > 0) || !(warp.shown > 0) || warp.shown >= 1) return 0;
  // Its height in the picture, 1 from the bottom to the top.
  const double tall = std::max(warp.high - warp.low, 1e-3f) /
                      (2 * std::max(away_m, 0.1) * core::libm::tan(fov_y * 0.5));
  const double share = std::clamp(tall * 2.5, 0.04, 1.0) * std::min(warp.flakes, 1.0f);
  return static_cast<uint32_t>(share * most);
}

}  // namespace ge::render
