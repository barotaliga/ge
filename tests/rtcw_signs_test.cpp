// The signs over players' heads (games/rtcw/client/rtcw_signs.hpp).
//
// ge:summary Tests of the sign over a player's head: which shows, for whom, where its corners lie
// ge:keywords rtcw rtcw_signs head-icon voice-icon talk-balloon medic shield
// ge:skill render shooter testing
#include "shooters_edge/games/rtcw/client/rtcw_signs.hpp"

#include <string_view>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_classes.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"

namespace cl = shooters_edge::client;
namespace gc = ge::classic;

namespace {

constexpr int32_t kNow = 10000, kOurs = 2, kTheirs = 1;
constexpr cl::RtcwSignEye kSoldier{.side = kOurs, .play_as = 0, .health = 100};

std::string_view over(const gc::RtcwEntityState& player, const cl::RtcwSignCall& call = {},
                      const cl::RtcwSignEye& looking = kSoldier, int32_t side = kOurs) {
  const cl::RtcwSign sign = cl::rtcw_sign_over(player, side, call, looking, kNow);
  return sign.picture == nullptr ? std::string_view() : sign.picture;
}

gc::RtcwEntityState with(int32_t flags) {
  gc::RtcwEntityState s;
  s.number = s.client = 5;
  s.flags = flags;
  return s;
}

}  // namespace

TEST(a_call_and_typing_are_for_his_own_side) {
  const cl::RtcwSignCall call{.until_ms = kNow + 1, .picture = "a"};
  CHECK(over(with(0)).empty());
  CHECK(over(with(gc::kRtcwFlagTyping)) == "sprites/balloon3");
  CHECK(over(with(gc::kRtcwFlagTyping), {}, kSoldier, kTheirs).empty());
  CHECK(over(with(gc::kRtcwFlagTyping), call) == "a");
  CHECK(over(with(0), call, kSoldier, kTheirs).empty());
  CHECK(over(with(0), {.until_ms = kNow, .picture = "a"}).empty());
}

TEST(only_a_living_medic_sees_who_waits_for_help) {
  cl::RtcwSignEye medic{.side = kOurs, .play_as = gc::kRtcwMpMedic, .health = 80};
  gc::RtcwEntityState down = with(gc::kRtcwFlagDead);
  CHECK(over(down).empty());
  CHECK(over(down, {}, medic) == "sprites/medic_revive");
  CHECK(over(down, {}, medic, kTheirs).empty());
  down.number = 70;  // the body he left
  CHECK(over(down, {}, medic).empty());
  down.number = down.client;
  medic.health = 0;
  CHECK(over(down, {}, medic).empty());
}

TEST(the_lost_and_the_newly_helped_show_to_all) {
  gc::RtcwEntityState up = with(gc::kRtcwFlagTyping);
  up.powerups = 1 << gc::kRtcwPowerInvulnerable;
  up.effect_times[2] = kNow - 2999;
  CHECK(over(up, {}, kSoldier, kTheirs) == "sprites/shield");
  up.effect_times[2] = kNow - 3000;
  CHECK(over(up) == "sprites/balloon3");
  up.flags |= gc::kRtcwFlagUnheard;
  CHECK(over(up, {}, kSoldier, kTheirs) == "disconnected");
  constexpr cl::RtcwSignEye kAlone{.release = gc::RtcwRelease::kSingle};
  CHECK(over(up, {}, kAlone) == "disconnected");
  CHECK(over(with(gc::kRtcwFlagTyping), {}, kAlone, 0).empty());
}

TEST(a_sign_stands_upright_to_the_eye_over_his_middle) {
  const cl::RtcwGlowEye eye{.axes = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}}};
  const cl::RtcwSign sign = cl::kRtcwSigns[cl::kRtcwSignTyping];
  float corners[4][3];
  cl::rtcw_sign_corners(sign, {10, 20, 30}, eye, corners);
  CHECK_BITS(corners[0][0], 10.0F);
  CHECK_BITS(corners[0][1], 20 + 6.66F);
  CHECK_BITS(corners[0][2], 78 + 6.66F);
  CHECK_BITS(corners[2][1], 20 - 6.66F);
  CHECK_BITS(corners[2][2], 78 - 6.66F);
}

TEST(the_mark_of_the_documents_hangs_over_their_carrier_and_lower_as_he_crouches) {
  const cl::RtcwGlowEye eye{.axes = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}}};
  float up[4][3], down[4][3];
  cl::rtcw_sign_corners(cl::rtcw_documents_over(4, false), {0, 0, 10}, eye, up);
  cl::rtcw_sign_corners(cl::rtcw_documents_over(4, true), {0, 0, 10}, eye, down);
  CHECK_BITS((up[0][2] + up[2][2]) / 2, 66.0F);
  CHECK_BITS((down[0][2] + down[2][2]) / 2, 48.0F);
  CHECK(up[0][1] - up[2][1] > 2 * 6.66F);  // larger than any sign
}

TEST(every_sign_hangs_at_its_own_height) {
  CHECK_BITS(cl::kRtcwSigns[cl::kRtcwSignUnheard].lift(), 48.0F);
  CHECK_BITS(cl::kRtcwSigns[cl::kRtcwSignTyping].lift(), 48.0F);
  CHECK_BITS(cl::kRtcwSigns[cl::kRtcwSignShield].lift(), 56.0F);
  CHECK_BITS(cl::kRtcwSigns[cl::kRtcwSignCalls].lift(), 56.0F);
  CHECK_BITS(cl::kRtcwSigns[cl::kRtcwSignRevive].lift(), 8.0F);
  constexpr cl::RtcwSignEye kAlone{.release = gc::RtcwRelease::kSingle};
  const cl::RtcwSign lone = cl::rtcw_sign_over(with(gc::kRtcwFlagUnheard), 0, {}, kAlone, kNow);
  CHECK_BITS(lone.lift(), 48.0F);
  CHECK_BITS(lone.shape.radius, 10.0F);
}
