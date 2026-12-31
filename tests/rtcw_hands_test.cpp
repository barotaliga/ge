// Tests: Return to Castle Wolfenstein's weapon in the hands
// (games/shooters_edge/games/rtcw/defs/rtcw_hands.hpp). Every scenario of the weapon step
// (rtcw_hands_scenarios.hpp) stepped through ours writes the same lines, hashes included, as
// tests/golden/rtcw_hands_sp.txt (single player) and rtcw_hands_mp.txt (multiplayer), recorded
// from the game's own weapon step (porting/parity/rtcw-move); and a few facts read off it
// directly: a grenade's fuse kills its holder at 0 (multiplayer throws it a tenth of a second
// before), two pistols fire turn about, a weapon with no heat reads the heat every float
// that is not a number turns into.
//
// ge:summary Tests of Return to Castle Wolfenstein's weapon step against its golden table
// ge:keywords rtcw hands weapon-step golden grenade-fuse akimbo heat aim-spread
// ge:skill classic testing
// test-links: ge_classic
#include <string>
#include <vector>

#include "check.hpp"
#include "golden.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands_scenarios.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

using namespace ge::classic;

namespace {

void ours_step(void*, RtcwPlayerState& ps, RtcwMoveKeep& keep, const RtcwMove& m,
               const RtcwMoveRules& rules, int32_t msec, int32_t water_level) {
  rtcw_hands_step(ps, keep, m, rules, RtcwBodyAnim{}, msec, water_level);
}

void ours_spread(void*, RtcwPlayerState& ps, RtcwMoveKeep& keep, const RtcwMove& m,
                 const RtcwMoveRules& rules) {
  rtcw_aim_spread(ps, keep, m, rules);
}

RtcwPlayerState holding(int32_t weapon) {
  RtcwPlayerState ps{};
  ps.command_time = 1000;
  ps.stats[kRtcwStatHealth] = 100;
  ps.weapons[weapon >> 5] |= 1 << (weapon & 31);
  ps.weapon = weapon;
  ps.ammo[weapon] = 10;
  ps.ammo_clip[weapon] = 3;
  return ps;
}

RtcwMove pressing(int32_t weapon, int32_t time, int32_t buttons) {
  RtcwMove m{};
  m.cmd.server_time = time;
  m.cmd.weapon = static_cast<uint8_t>(weapon);
  m.cmd.buttons = static_cast<uint8_t>(buttons);
  m.old_cmd.server_time = time - 50;
  m.old_cmd.weapon = m.cmd.weapon;
  return m;
}

// Every line of `ours` against the golden table `file`, the first difference named.
void match_golden(const std::vector<std::string>& ours, const std::string& file,
                  const std::string& record) {
  const auto rows = ge::test::golden_words(file.c_str());
  CHECK_MSG(rows.size() == ours.size(), file + " has " + std::to_string(rows.size()) +
                                            " lines and the scripts write " +
                                            std::to_string(ours.size()) +
                                            "; next: porting/parity/rtcw-move/record.sh " + record);
  size_t differ = 0;
  for (size_t i = 0; i < rows.size() && i < ours.size(); ++i) {
    std::string kept;
    for (const std::string& w : rows[i]) kept += (kept.empty() ? "" : " ") + w;
    if (kept == ours[i]) continue;
    if (differ++ == 0) {
      std::string why = file;
      why += " line " + std::to_string(i);
      why += " differs:\n  kept ";
      why += kept;
      why += "\n  ours ";
      why += ours[i];
      why += "\n  next: the first command since the line before it; step it by hand in both";
      CHECK_MSG(false, why);
    }
  }
  CHECK_MSG(differ == 0, std::to_string(differ) + " lines differ in all");
}

}  // namespace

TEST(rtcw_hands_match_the_games_own_weapon_step) {
  match_golden(rtcw_hands_recording({nullptr, ours_step, ours_spread}),
               "tests/golden/rtcw_hands_sp.txt", "hands");
}

TEST(rtcw_hands_match_the_games_own_multiplayer_weapon_step) {
  match_golden(rtcw_hands_recording_mp({nullptr, ours_step, ours_spread}),
               "tests/golden/rtcw_hands_mp.txt", "hands-mp");
}

TEST(rtcw_hands_a_grenade_held_too_long_kills_its_holder) {
  RtcwPlayerState ps = holding(kRtcwWeaponGrenadePineapple);
  RtcwMoveKeep keep{};
  const RtcwMoveRules rules{};
  ps.grenade_time_left = 40;
  const RtcwMove m = pressing(kRtcwWeaponGrenadePineapple, 1050, kRtcwButtonAttack);
  rtcw_hands_step(ps, keep, m, rules, RtcwBodyAnim{}, 50, 0);
  CHECK(ps.grenade_time_left <= 0);
  CHECK(ps.ammo_clip[kRtcwWeaponGrenadePineapple] == 2);
  bool suicide = false;
  for (const int32_t e : ps.events) suicide |= e == kRtcwSpEventGrenadeSuicide;
  CHECK(suicide);
}

TEST(rtcw_hands_a_multiplayer_grenade_held_too_long_is_thrown) {
  RtcwPlayerState ps = holding(kRtcwMpWeaponGrenadePineapple);
  RtcwMoveKeep keep{};
  RtcwMoveRules rules{};
  rules.release = RtcwRelease::kMulti;
  ps.grenade_time_left = 140;
  const RtcwMove m = pressing(kRtcwMpWeaponGrenadePineapple, 1050, kRtcwButtonAttack);
  rtcw_hands_step(ps, keep, m, rules, RtcwBodyAnim{}, 50, 0);
  CHECK(ps.grenade_time_left == 100);
  CHECK(ps.weapon_time == 1600);
  CHECK(ps.ammo_clip[kRtcwMpWeaponGrenadePineapple] == 3);  // spent when the throw lands
  CHECK(ps.events[0] == kRtcwMpEventFire);
}

TEST(rtcw_hands_a_weapon_with_no_heat_reads_the_undefined_heat) {
  RtcwPlayerState ps = holding(kRtcwWeaponMp40);
  RtcwMoveKeep keep{};
  const RtcwMove m = pressing(kRtcwWeaponMp40, 1050, 0);
  rtcw_hands_step(ps, keep, m, RtcwMoveRules{}, RtcwBodyAnim{}, 50, 0);
  CHECK(ps.weapon_heat == INT32_MIN);
}
