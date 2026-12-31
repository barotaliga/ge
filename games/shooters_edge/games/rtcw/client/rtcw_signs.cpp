// See rtcw_signs.hpp.
//
// ge:summary What is so of a player for the sign over his head, and where its picture's corners lie
// ge:keywords rtcw rtcw_signs head-icon voice-icon talk-balloon billboard
// ge:skill render shooter
#include "shooters_edge/games/rtcw/client/rtcw_signs.hpp"

#include <span>

#include "shooters_edge/games/rtcw/defs/rtcw_mp_classes.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;

uint32_t rtcw_sign_marks(const gc::RtcwEntityState& player, const RtcwSignCall& call,
                         const RtcwSignEye& looking, int32_t now_ms) {
  constexpr int32_t kProtectedMs = 3000;
  const bool helped = (player.powerups & 1 << gc::kRtcwPowerInvulnerable) != 0;
  const bool lies = (player.flags & gc::kRtcwFlagDead) != 0 && player.number == player.client;
  const bool can_help = looking.play_as == gc::kRtcwMpMedic && looking.health > 0;
  uint32_t marks = 0;
  const auto mark = [&marks](bool so, uint32_t bit) { marks |= so ? bit : 0U; };
  mark((player.flags & gc::kRtcwFlagUnheard) != 0, sh::kSignQuiet);
  mark((player.flags & gc::kRtcwFlagTyping) != 0, sh::kSignTyping);
  mark(call.picture != nullptr && now_ms < call.until_ms, sh::kSignCall);
  mark(lies && can_help, sh::kSignWaiting);
  mark(helped && now_ms - player.effect_times[2] < kProtectedMs, sh::kSignGuarded);
  return marks;
}

RtcwSign rtcw_sign_over(const gc::RtcwEntityState& player, int32_t side, const RtcwSignCall& call,
                        const RtcwSignEye& looking, int32_t now_ms) {
  const bool alone = looking.release == gc::RtcwRelease::kSingle;
  const std::span<const sh::SignRule> rules(kRtcwSignRules);
  const int which = sh::sign_over(
      alone ? rules.first(1) : rules,
      {.marks = rtcw_sign_marks(player, call, looking, now_ms), .ally = side == looking.side});
  if (which == sh::kNoSign) return {};
  RtcwSign sign = kRtcwSigns[static_cast<size_t>(which)];
  sign.entity = player.number;
  if (which == kRtcwSignCalls) sign.picture = call.picture;
  if (alone) sign.shape = rtcw_sign_shape(0, kRtcwLoneSignHalf);
  return sign;
}

RtcwSign rtcw_documents_over(int32_t entity, bool crouches) {
  constexpr float kCrouchedTop = 30;
  RtcwSign mark = kRtcwSigns[kRtcwSignDocuments];
  mark.entity = entity;
  if (crouches) mark.top = kCrouchedTop;
  return mark;
}

void rtcw_sign_corners(const RtcwSign& sign, const float (&at)[3], const RtcwGlowEye& eye,
                       float (&out)[4][3]) {
  const float half = sign.shape.radius;
  constexpr float kSides[4][2] = {{1, 1}, {1, -1}, {-1, -1}, {-1, 1}};  // left, up
  for (size_t c = 0; c < 4; ++c)
    for (size_t i = 0; i < 3; ++i)
      out[c][i] = at[i] + (i == 2 ? sign.lift() : 0.0F) +
                  half * (kSides[c][0] * eye.axes[1][i] + kSides[c][1] * eye.axes[2][i]);
}

}  // namespace shooters_edge::client
