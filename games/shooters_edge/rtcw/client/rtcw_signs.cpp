// See rtcw_signs.hpp.
//
// ge:summary The rules for the sign over a player's head, and where its picture's corners lie
// ge:keywords rtcw rtcw_signs head-icon voice-icon talk-balloon billboard
// ge:skill render shooter
#include "shooters_edge/rtcw/client/rtcw_signs.hpp"

#include "shooters_edge/rtcw/defs/rtcw_mp_classes.hpp"
#include "shooters_edge/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_items.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;

RtcwSign rtcw_sign_over(const gc::RtcwEntityState& player, int32_t side, const RtcwSignCall& call,
                        const RtcwSignEye& looking, int32_t now_ms) {
  constexpr float kOverHead = 48, kHigher = 56, kOverOneLying = 8;
  constexpr int32_t kProtectedMs = 3000;
  const auto sign = [&player](const char* picture, float lift) {
    return RtcwSign{.entity = player.number, .picture = picture, .lift = lift};
  };
  if ((player.flags & gc::kRtcwFlagUnheard) != 0) return sign(kRtcwSignPictures[0], kOverHead);
  if (looking.release == gc::RtcwRelease::kSingle) return {};
  if ((player.powerups & 1 << gc::kRtcwPowerInvulnerable) != 0 &&
      player.effect_times[2] + kProtectedMs > now_ms)
    return sign(kRtcwSignPictures[1], kHigher);
  if (side != looking.side) return {};
  if ((player.flags & gc::kRtcwFlagDead) != 0 && player.number == player.client &&
      looking.play_as == gc::kRtcwMpMedic && looking.health > 0)
    return sign(kRtcwSignPictures[2], kOverOneLying);
  if (call.picture != nullptr && call.until_ms > now_ms) return sign(call.picture, kHigher);
  if ((player.flags & gc::kRtcwFlagTyping) != 0) return sign(kRtcwSignPictures[3], kOverHead);
  return {};
}

RtcwSign rtcw_documents_over(int32_t entity, bool crouches) {
  constexpr float kOver = 56, kOverCrouched = 38, kHalf = 18.6F;
  return {.entity = entity,
          .picture = kRtcwDocuments,
          .lift = crouches ? kOverCrouched : kOver,
          .half = kHalf};
}

void rtcw_sign_corners(const RtcwSign& sign, const float (&at)[3], const RtcwGlowEye& eye,
                       gc::RtcwRelease release, float (&out)[4][3]) {
  const float usual = release == gc::RtcwRelease::kSingle ? 10.0F : 6.66F;
  const float half = sign.half > 0 ? sign.half : usual;
  constexpr float kSides[4][2] = {{1, 1}, {1, -1}, {-1, -1}, {-1, 1}};  // left, up
  for (size_t c = 0; c < 4; ++c)
    for (size_t i = 0; i < 3; ++i)
      out[c][i] = at[i] + (i == 2 ? sign.lift : 0.0F) +
                  half * (kSides[c][0] * eye.axes[1][i] + kSides[c][1] * eye.axes[2][i]);
}

}  // namespace shooters_edge::client
