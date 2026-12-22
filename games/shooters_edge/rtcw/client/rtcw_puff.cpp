// Puffs of smoke and flame by the eye (rtcw_puff.hpp).
//
// ge:summary A puff's picture, size, fade and corners at a moment; the pictures' names
// ge:keywords rtcw rtcw_puff smoke flame dye billboard corners picture-run
// ge:skill render
// ge:test tests/rtcw_trails_test.cpp
#include "shooters_edge/rtcw/client/rtcw_puff.hpp"

#include <algorithm>
#include <array>
#include <string_view>

#include "core/libm/libm.hpp"

namespace shooters_edge::client {

namespace {

struct Run {
  std::string_view name;
  int32_t pictures;  // numbered from 1; 0: one, without a number
};
constexpr std::array<Run, 3> kRuns = {{{"blacksmokeanim", 23}, {"twiltb2", 45}, {"smokePuff", 0}}};

constexpr float kDyePast = 8;        // a dye puff's size starts at this and ends this much over
constexpr float kInside = 1 / 1.5f;  // of a smoke's size: nearer than this the eye is in it
constexpr double kDegree = 0.017453292519943295;

}  // namespace

std::vector<std::string> rtcw_puff_pictures() {
  std::vector<std::string> out;
  for (const Run& run : kRuns) {
    if (run.pictures == 0) out.emplace_back(run.name);
    for (int32_t n = 1; n <= run.pictures; ++n)
      out.push_back(std::string(run.name).append(std::to_string(n)));
  }
  return out;
}

bool rtcw_puff_look(const RtcwPuff& puff, const RtcwGlowEye& eye, int32_t now_ms,
                    RtcwPuffLook* out) {
  const int32_t age = now_ms - puff.from_ms;
  if (age < 0 || age > puff.for_ms || puff.for_ms <= 0) return false;
  const float part = std::min(0.9999f, static_cast<float>(age) / static_cast<float>(puff.for_ms));
  const bool dye = puff.kind == RtcwPuffKind::kDye;
  const float size =
      dye ? puff.size * part + kDyePast : puff.size + (puff.grown - puff.size) * part;

  float at[3], off = 0, ahead = 0;
  for (size_t i = 0; i < 3; ++i) {
    at[i] = puff.at[i] + puff.drift[i] * static_cast<float>(age) * 0.001f;
    const float way = at[i] - eye.at[i];
    off += way * way;
    ahead += way * eye.axes[0][i];
  }
  const float inside = dye ? puff.size : size * kInside;
  if (off < inside * inside || ahead <= -size) return false;

  size_t row = 0;
  for (size_t k = 0; k < static_cast<size_t>(puff.kind); ++k)
    row += static_cast<size_t>(std::max(1, kRuns[k].pictures));
  const auto shown = static_cast<int32_t>(
      part * static_cast<float>(kRuns[static_cast<size_t>(puff.kind)].pictures));
  out->picture = row + static_cast<size_t>(shown);

  std::copy_n(puff.colour, 4, out->colour);
  if (dye) out->colour[3] = static_cast<uint8_t>(static_cast<float>(puff.colour[3]) * (1 - part));

  const double turn = static_cast<double>(puff.turn) * kDegree;
  const auto c = static_cast<float>(ge::core::libm::cos(turn)) * size;
  const auto s = static_cast<float>(ge::core::libm::sin(turn)) * size;
  constexpr float kSides[4][2] = {{1, -1}, {-1, -1}, {-1, 1}, {1, 1}};  // left, up
  for (size_t n = 0; n < 4; ++n) {
    const float left = kSides[n][0] * c - kSides[n][1] * s;
    const float up = kSides[n][0] * s + kSides[n][1] * c;
    for (size_t i = 0; i < 3; ++i)
      out->corners[n][i] = at[i] + left * eye.axes[1][i] + up * eye.axes[2][i];
  }
  return true;
}

}  // namespace shooters_edge::client
