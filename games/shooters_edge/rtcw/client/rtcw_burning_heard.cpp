// See rtcw_burning_heard.hpp. A hum keeps the loudness it began with, so none here changes as the
// flames grow: another takes over once the body runs or stops.
//
// ge:summary Which hums a body on fire has, and how loud each is
// ge:keywords rtcw rtcw_burning_heard fire crackle burning-body loudness
// ge:skill audio render
#include "shooters_edge/rtcw/client/rtcw_burning_heard.hpp"

namespace shooters_edge::client {

void rtcw_burning_heard(const RtcwBurning& body, ge::classic::RtcwRelease release,
                        std::vector<RtcwEffectHum>* out) {
  constexpr const char* kBurns = "sound/weapons/flamethrower/fl_fire.wav";
  constexpr const char* kBlows = "sound/weapons/flamethrower/fl_blow.wav";
  constexpr const char* kCrackles = "sound/world/firecrack1.wav";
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

}  // namespace shooters_edge::client
