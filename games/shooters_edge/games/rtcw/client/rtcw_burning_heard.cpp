// See rtcw_burning_heard.hpp. Each hum's loudness is the frame's: the playback follows it.
//
// ge:summary Which hums a body on fire has, and how loud each is
// ge:keywords rtcw rtcw_burning_heard fire crackle burning-body loudness
// ge:skill audio render
#include "shooters_edge/games/rtcw/client/rtcw_burning_heard.hpp"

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
    out->push_back({.name = name,
                    .at = body.at,
                    .of = RtcwHummer::kBody,
                    .cause = body.entity * kParts + part,
                    .loud = loud});
  };
  constexpr float kFaint = 40.0F / 255, kStanding = 0.3F, kAtTheEars = 0.7F;
  hum(kSkin, kCrackles, release == ge::classic::RtcwRelease::kSingle && !body.viewer ? kFaint : 1);
  const float up = std::clamp(body.upright, 0.0F, 1.0F);
  const float blows = 1 - up, burns = kStanding * up * up;
  hum(kWake, blows > burns ? kBlows : kBurns, std::max(blows, burns));
  if (body.viewer) hum(kEars, kBurns, kAtTheEars);
}

void rtcw_piece_heard(const RtcwBurningPiece& piece, ge::classic::RtcwRelease release,
                      std::vector<RtcwEffectHum>* out) {
  const auto hum = [&](int32_t part, const char* name, float most) {
    out->push_back({.name = name,
                    .at = piece.at,
                    .of = RtcwHummer::kPiece,
                    .cause = piece.number * 2 + part,
                    .loud = most * piece.strength});
  };
  const bool single = release == ge::classic::RtcwRelease::kSingle;
  hum(0, kCrackles, single ? 5.0F / 255 : 20.0F / 255);
  if (piece.flies) hum(1, kBlows, 0.3F);
}

}  // namespace shooters_edge::client
