// The choice among another game's weapons (rtcw_worn_choice.hpp).
//
// ge:summary Harm a second at a range out of a worn weapon's own numbers, and the aim ahead
// ge:keywords rtcw classic-remix worn-choice harm-a-second hit-share flight-time
// ge:skill bots shooter
// ge:test tests/rtcw_worn_choice_test.cpp
#include "shooters_edge/rtcw/defs/rtcw_worn_choice.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <numbers>

#include "shooters_edge/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/rtcw/defs/rtcw_worn_hands.hpp"

namespace ge::classic {

namespace {

namespace sh = ge::shooter;

constexpr float kHalfWide = 16, kHalfTall = 28;  // a body
constexpr float kDodges = 110;                   // units a second it is from where it was aimed at
constexpr float kFalls = 800;                    // units a second, each second
constexpr float kLobLost = 900;  // a thrown one is a guess: as much again lost each this far
constexpr float kWholeBody = 120;

// The share of what strays up to `most` either way that is still within `half`.
float within(float half, float most) { return most <= half ? 1 : half / most; }

float line_share(const RtcwWornArm& arm, float away) {
  if (away > arm.reach) return 0;
  constexpr float kDegree = std::numbers::pi_v<float> / 180;
  const float wide = kHalfWide + arm.aside;
  const float apart = arm.apart * kDegree * away;
  return within(wide, arm.across * away + apart) * within(kHalfTall, arm.up * away);
}

float flight_s(const RtcwWornArm& arm, float away) {
  return arm.charge.speed > 0 ? away / arm.charge.speed : 0;
}

}  // namespace

bool rtcw_worn_reaches(const RtcwWornArm& arm, float away) {
  constexpr float kArm = 16;  // a cut meets the body's side before its middle
  if (arm.shot == RtcwWornShot::kCut) return away <= arm.reach + kArm;
  if (arm.shot == RtcwWornShot::kLines) return away <= arm.reach;
  return flight_s(arm, away) * 1000 < float(arm.burns_ms);
}

float rtcw_worn_worth(const RtcwWornArm& arm, float away) {
  constexpr float kNextToNothing = 0.02f, kRoom = 40, kHalfBlast = 0.5f;
  if (!rtcw_worn_reaches(arm, away) || arm.gap_ms <= 0) return 0;
  float harm = float(arm.damage * std::max(arm.lines, 1));
  if (arm.shot == RtcwWornShot::kLines) harm *= line_share(arm, away);
  if (arm.shot == RtcwWornShot::kSent) {
    const RtcwCharge& c = arm.charge;
    const float gone = flight_s(arm, away) * (kDodges + arm.scatter);
    harm = float(arm.strike) + float(arm.luck) * 0.5f;
    harm *= within(kHalfWide, std::max(gone, kHalfWide));
    if (c.blast > 0) harm += float(c.blast) * kHalfBlast * within(c.reach * kHalfBlast, gone);
    harm += float(c.rays + c.sweeps) * kHalfBlast;
    if (c.thrown) harm /= 1 + away / kLobLost;
    if (c.blast > 0 && away < c.reach + kRoom) harm *= kNextToNothing;
  }
  return std::min(harm, kWholeBody) * 1000 / float(arm.gap_ms);
}

bool rtcw_worn_nearer(const RtcwWornArm& arm, float away) {
  constexpr float kNearer = 0.6f, kMuchMore = 1.5f;
  return rtcw_worn_worth(arm, away * kNearer) > rtcw_worn_worth(arm, away) * kMuchMore;
}

int32_t rtcw_worn_best(const RtcwWorn& worn, RtcwRelease release, const RtcwPlayerState& ps,
                       float away) {
  constexpr float kStays = 1.35f;
  constexpr int32_t kGuns = 32;
  // What hangs on another gun, as a scope does, is that gun.
  static constexpr int32_t kSingleParts[] = {kRtcwWeaponSnooperscope, kRtcwWeaponFg42scope,
                                             kRtcwWeaponSilencer, kRtcwWeaponAkimbo};
  static constexpr int32_t kMultiParts[] = {kRtcwMpWeaponSnooperscope, kRtcwMpWeaponFg42scope,
                                            kRtcwMpWeaponSilencer, kRtcwMpWeaponAkimbo};
  const auto& parts = release == RtcwRelease::kSingle ? kSingleParts : kMultiParts;
  int32_t best = 0;
  float most = -1;
  for (int32_t w = 1; w < kGuns; ++w) {
    if (((uint32_t(ps.weapons[0]) >> w) & 1U) == 0) continue;
    if (w != ps.weapon && std::ranges::count(parts, w) != 0) continue;
    const RtcwWornArm* arm = rtcw_worn_arm(&worn, w);
    if (arm == nullptr || (arm->cost > 0 && rtcw_worn_rounds(ps, w, release) < arm->cost)) continue;
    const float worth = rtcw_worn_worth(*arm, away) * (w == ps.weapon ? kStays : 1);
    if (worth <= most) continue;
    most = worth;
    best = w;
  }
  return best;
}

sh::Vec3f rtcw_worn_aim(const RtcwWornArm& arm, sh::Vec3f eye, sh::Vec3f at, sh::Vec3f speed) {
  if (arm.shot != RtcwWornShot::kSent || arm.charge.speed <= 0) return at;
  constexpr int kLooks = 3;
  constexpr float kFeet = 20;
  const bool thrown = arm.charge.thrown;
  if (arm.charge.blast > 0 && !thrown && at.z < eye.z + kFeet) at.z -= kFeet;
  sh::Vec3f to = at;
  for (int n = 0; n < kLooks; ++n) {
    const float away = sh::length(to - eye), t = away / arm.charge.speed;
    to = at + speed * t;
    if (thrown) to.z += t * (kFalls * 0.5f * t - arm.lift) - arm.loft * away;
  }
  return to;
}

}  // namespace ge::classic
