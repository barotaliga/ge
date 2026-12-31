// The bots' pick among another game's weapons, by range, and the aim ahead of what they send.
//
// ge:summary Tests: the worn weapon worth most near and far, its blast kept clear of, its lead
// ge:keywords rtcw classic-remix worn-choice range lead blast bots test
// ge:skill bots shooter
#include <string>
#include <string_view>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_choice.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_hands.hpp"

namespace gc = ge::classic;

namespace {

constexpr gc::RtcwRelease kMatch = gc::RtcwRelease::kMulti;

// A player with every gun of a match, 50 rounds in each.
[[maybe_unused]] gc::RtcwPlayerState armed() {
  gc::RtcwPlayerState ps{};
  for (const int32_t w :
       {gc::kRtcwMpWeaponKnife, gc::kRtcwMpWeaponLuger, gc::kRtcwMpWeaponMp40,
        gc::kRtcwMpWeaponMauser, gc::kRtcwMpWeaponVenom, gc::kRtcwMpWeaponGrenadeLauncher,
        gc::kRtcwMpWeaponPanzerfaust, gc::kRtcwMpWeaponFlamethrower}) {
    ps.weapons[0] |= 1 << w;
    if (w != gc::kRtcwMpWeaponKnife) gc::rtcw_worn_carry(ps, w, kMatch, 50, 200);
  }
  return ps;
}

[[maybe_unused]] std::string_view pick(const gc::RtcwWorn& worn, const gc::RtcwPlayerState& ps,
                                       float away) {
  const gc::RtcwWornArm* arm = gc::rtcw_worn_arm(&worn, gc::rtcw_worn_best(worn, kMatch, ps, away));
  return arm != nullptr ? arm->name : "";
}

}  // namespace

#if SE_BUILT_Q3
TEST(the_range_picks_the_gun) {
  const gc::RtcwWorn& worn = *gc::rtcw_worn("q3", kMatch);
  const gc::RtcwPlayerState ps = armed();
  const std::string_view near = pick(worn, ps, 300);
  CHECK_MSG(near == "plasma gun" || near == "lightning gun", std::string(near));
  const std::string_view far = pick(worn, ps, 2000);
  CHECK_MSG(far == "railgun" || far == "machinegun", std::string(far));
}

TEST(a_blast_is_kept_clear_of) {
  const gc::RtcwWorn& worn = *gc::rtcw_worn("q3", kMatch);
  gc::RtcwPlayerState ps{};
  for (const int32_t w : {gc::kRtcwMpWeaponPanzerfaust, gc::kRtcwMpWeaponLuger}) {
    ps.weapons[0] |= 1 << w;
    gc::rtcw_worn_carry(ps, w, kMatch, 50, 200);
  }
  CHECK(pick(worn, ps, 60) != "rocket launcher");
  CHECK(pick(worn, ps, 400) == "rocket launcher");
}

TEST(a_rocket_is_sent_ahead_and_at_the_feet) {
  const gc::RtcwWornArm& rocket =
      *gc::rtcw_worn_arm(gc::rtcw_worn("q3", kMatch), gc::kRtcwMpWeaponPanzerfaust);
  const auto still = gc::rtcw_worn_aim(rocket, {0, 0, 50}, {900, 0, 24}, {});
  CHECK(still.y == 0 && still.z < 24);
  const auto runs = gc::rtcw_worn_aim(rocket, {0, 0, 50}, {900, 0, 24}, {0, 300, 0});
  CHECK_MSG(runs.y > 280 && runs.y < 360, std::to_string(runs.y));
  const gc::RtcwWornArm& rail =
      *gc::rtcw_worn_arm(gc::rtcw_worn("q3", kMatch), gc::kRtcwMpWeaponMauser);
  CHECK(gc::rtcw_worn_aim(rail, {}, {900, 0, 24}, {0, 300, 0}).y == 0);
}
#endif

#if SE_BUILT_Q1
TEST(a_shotguns_man_goes_nearer) {
  const gc::RtcwWornArm& pellets =
      *gc::rtcw_worn_arm(gc::rtcw_worn("q1", kMatch), gc::kRtcwMpWeaponLuger);
  CHECK(gc::rtcw_worn_nearer(pellets, 1500));
  CHECK(!gc::rtcw_worn_nearer(pellets, 150));
  const gc::RtcwWornArm& beam =
      *gc::rtcw_worn_arm(gc::rtcw_worn("q1", kMatch), gc::kRtcwMpWeaponFlamethrower);
  CHECK(!gc::rtcw_worn_reaches(beam, 700) && gc::rtcw_worn_nearer(beam, 700));
}
#endif

TEST(with_no_round_left_there_is_the_blade) {
  gc::RtcwPlayerState ps{};
  ps.weapons[0] = 1 << gc::kRtcwMpWeaponKnife | 1 << gc::kRtcwMpWeaponMp40;
  for (const char* game : {"q1", "q2", "q3"})
    if (const gc::RtcwWorn* worn = gc::rtcw_worn(game, kMatch); worn != nullptr)
      CHECK(gc::rtcw_worn_best(*worn, kMatch, ps, 50) == gc::kRtcwMpWeaponKnife);
}
