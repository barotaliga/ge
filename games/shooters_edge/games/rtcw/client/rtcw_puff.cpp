// Puffs of smoke and flame by the eye (rtcw_puff.hpp).
//
// ge:summary A puff's picture, size, fade and corners at a moment; the pictures' names
// ge:keywords rtcw rtcw_puff smoke flame dye billboard corners picture-run
// ge:skill render
// ge:test tests/rtcw_trails_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_puff.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

#include "core/libm/libm.hpp"

namespace shooters_edge::client {

namespace {

struct Run {
  std::string_view name;
  int32_t pictures;      // numbered from 1; 0: one, without a number
  float holds = 0;       // of its life: how long it keeps its strength before it fades
  bool dims = false;     // its colour goes with it, faster than its strength
  bool rises = false;    // it comes up to its strength in that time instead
  int32_t holds_ms = 0;  // the same as a time
  bool chosen = false;   // a puff keeps to one of its pictures
};
// By kind.
constexpr std::array<Run, kRtcwPuffKinds> kRuns = {{{"explode1", 23},
                                                    {"blacksmokeanim", 23},
                                                    {"twiltb2", 45},
                                                    {"expblue", 25},
                                                    {"blacksmokeanimb", 23},
                                                    {"smokePuff", 0},
                                                    {"smokeParticle", 0, 0, false, false, 100},
                                                    {"gfx/misc/tracer", 0, 0.5f, true},
                                                    {"dirt_splash", 0, 0.5f, true},
                                                    {"water_splash", 0, 0.5f, true},
                                                    {"smokePuff", 0},
                                                    {"bloodCloud", 0},
                                                    {"shotgunSmokePuff", 0, 0.2f, false, true},
                                                    {"smokePuff", 0},
                                                    {"smokePuffblack", 5, 0, false, false, 0, true},
                                                    {"smokePuffdirty", 0},
                                                    {"oilParticle", 0},
                                                    {"waterBubble", 0}}};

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

bool rtcw_puff_look(const RtcwPuff& puff, const RtcwGlowEye& eye, int32_t now_ms, RtcwPuffLook* out,
                    float reach) {
  const int32_t age = now_ms - puff.from_ms;
  if (age < 0 || age > puff.for_ms || puff.for_ms <= 0) return false;
  const float part = std::min(0.9999f, static_cast<float>(age) / static_cast<float>(puff.for_ms));
  const Run& run = kRuns[static_cast<size_t>(puff.kind)];
  const bool dye = puff.kind == RtcwPuffKind::kDye, played = run.pictures > 0 && !run.chosen;
  const auto grown = [part](float from, float to) { return from + (to - from) * part; };
  // One that comes up first spreads as it fades; till then it is smaller than it will start at.
  const float up_by =
      dye ? static_cast<float>(puff.rises_ms) / static_cast<float>(puff.for_ms) : 0.0f;
  const float faded = up_by < 1 ? (part - up_by) / (1 - up_by) : 0.0f;
  const float high = dye ? std::abs(puff.size * faded + kDyePast) : grown(puff.size, puff.grown);
  const float wide = puff.across > 0 ? grown(puff.across, puff.spread) : high;

  const float seconds = static_cast<float>(age) * 0.001f;
  float at[3], off = 0, ahead = 0;
  for (size_t i = 0; i < 3; ++i) {
    at[i] = puff.at[i] + puff.drift[i] * seconds +
            (puff.gains[i] - (i == 2 ? puff.pull : 0)) * seconds * seconds;
    const float way = at[i] - eye.at[i];
    off += way * way;
    ahead += way * eye.axes[0][i];
  }
  const float inside = dye ? puff.size : played ? high * kInside : 0;
  if (off < inside * inside || ahead <= (dye || played ? -high : 0)) return false;
  const bool far_too = dye || played || puff.kind == RtcwPuffKind::kBubble;
  if (!far_too && off > reach * reach) return false;

  size_t row = 0;
  for (size_t k = 0; k < static_cast<size_t>(puff.kind); ++k)
    row += static_cast<size_t>(std::max(1, kRuns[k].pictures));
  if (run.chosen) row += static_cast<size_t>(puff.choice);
  if (played) row += static_cast<size_t>(part * static_cast<float>(run.pictures));
  out->picture = row;

  std::copy_n(puff.colour, 4, out->colour);
  if (!played) {
    const int32_t holds_ms = puff.holds_ms >= 0 ? puff.holds_ms : run.holds_ms;
    const float most = puff.holds_ms >= 0 ? 0.9999f : 0.9f;
    const float holds =
        holds_ms > 0
            ? std::min(most, static_cast<float>(holds_ms) / static_cast<float>(puff.for_ms))
            : run.holds;
    float left =
        run.rises && part < holds ? part / holds : std::min(1.0f, (1 - part) / (1 - holds));
    if (up_by > 0) left = part < up_by ? part / up_by : 1 - faded;
    if (run.dims)
      for (size_t i = 0; i < 3; ++i)
        out->colour[i] = static_cast<uint8_t>(static_cast<float>(puff.colour[i]) * left * left);
    out->colour[3] = static_cast<uint8_t>(static_cast<float>(puff.colour[3]) * left);
  }

  const double turn = static_cast<double>(puff.turn + puff.spin * seconds) * kDegree;
  const auto c = static_cast<float>(ge::core::libm::cos(turn));
  const auto s = static_cast<float>(ge::core::libm::sin(turn));
  constexpr float kSides[4][2] = {{1, -1}, {-1, -1}, {-1, 1}, {1, 1}};  // left, up
  for (size_t n = 0; n < 4; ++n) {
    const float side = kSides[n][0] * wide, rise = kSides[n][1] * high;
    const float left = side * c - rise * s, up = side * s + rise * c;
    for (size_t i = 0; i < 3; ++i)
      out->corners[n][i] = at[i] + left * eye.axes[1][i] + up * eye.axes[2][i];
  }
  return true;
}

}  // namespace shooters_edge::client
