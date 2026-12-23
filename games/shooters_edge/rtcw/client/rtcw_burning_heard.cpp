// See rtcw_burning_heard.hpp. A hum keeps the loudness it began with, so none here changes as the
// flames grow: another takes over once the body runs or stops.
//
// ge:summary Which hums a body on fire has, and how loud each is
// ge:keywords rtcw rtcw_burning_heard fire crackle burning-body loudness
// ge:skill audio render
#include "shooters_edge/rtcw/client/rtcw_burning_heard.hpp"

#include <algorithm>

namespace shooters_edge::client {

namespace {
constexpr const char* kBurns = "sound/weapons/flamethrower/fl_fire.wav";
constexpr const char* kBlows = "sound/weapons/flamethrower/fl_blow.wav";
constexpr const char* kCrackles = "sound/world/firecrack1.wav";
}  // namespace

void rtcw_burning_heard(const RtcwBurning& body, ge::classic::RtcwRelease release,
                        std::vector<RtcwEffectHum>* out) {
  // An entity's hums go by its number and one of these.
  enum Part : uint8_t { kSkin, kWake, kEars, kParts };
  const auto hum = [&](Part part, const char* name, float loud) {
    out->push_back(
        {.name = name, .at = body.at, .cause = body.entity * kParts + part, .loud = loud});
  };
  constexpr float kFaint = 40.0F / 255, kStanding = 0.3F, kRunning = 0.6F, kAtTheEars = 0.7F;
  hum(kSkin, kCrackles, release == ge::classic::RtcwRelease::kSingle && !body.viewer ? kFaint : 1);
  const bool runs = body.upright < 0.7F;
  hum(kWake, runs ? kBlows : kBurns, runs ? kRunning : kStanding);
  if (body.viewer) hum(kEars, kBurns, kAtTheEars);
}

void rtcw_piece_heard(const RtcwBurningPiece& piece, ge::classic::RtcwRelease release,
                      std::vector<RtcwEffectHum>* out) {
  // Past every body's. As a piece burns down, a fainter hum takes over from the last.
  constexpr int32_t kPastBodies = 1 << 16, kSteps = 3, kHums = 2 * kSteps;
  const auto down = static_cast<int32_t>((1 - piece.strength) * kSteps);
  const int32_t step = std::clamp(down, 0, kSteps - 1);
  const float loud = 1 - static_cast<float>(step) / kSteps;
  const auto hum = [&](int32_t part, const char* name, float most) {
    out->push_back({.name = name,
                    .at = piece.at,
                    .cause = kPastBodies + piece.number * kHums + step * 2 + part,
                    .loud = most * loud});
  };
  const bool single = release == ge::classic::RtcwRelease::kSingle;
  hum(0, kCrackles, single ? 5.0F / 255 : 20.0F / 255);
  if (piece.flies) hum(1, kBlows, 0.3F);
}

}  // namespace shooters_edge::client
