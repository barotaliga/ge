// What the status bar of the game worn is told in Return to Castle Wolfenstein: which weapons are
// carried and in the hands, their rounds, the armour, and what was picked up.
//
// ge:summary Tests: a worn player's weapons, rounds, armour and pickups as a classic status
// ge:keywords rtcw classic-remix cr_items rtcw_over_status worn-over lent-weapons status-bar test
// ge:skill ui classic
#include "shooters_edge/games/rtcw/client/rtcw_over_status.hpp"

#include <cstdint>
#include <string_view>

#include "check.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_looks.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_items.hpp"
#include "shooters_edge/profiles/built_games.hpp"

namespace cl = shooters_edge::client;
namespace hud = shooters_edge::hud;
namespace gc = ge::classic;

namespace {

constexpr auto kSingle = gc::RtcwRelease::kSingle;

void carry(gc::RtcwPlayerState& ps, int32_t weapon) { ps.weapons[weapon / 32] |= 1 << weapon % 32; }

gc::RtcwPlayerState armed(int32_t weapon) {
  gc::RtcwPlayerState ps{};
  ps.stats[gc::kRtcwStatHealth] = 100;
  ps.weapon = weapon;
  carry(ps, weapon);
  return ps;
}

}  // namespace

TEST(every_worn_weapon_has_a_place_in_its_games_bar) {
  for (const std::string_view id : cl::rtcw_worn_games())
    for (const cl::RtcwWornLook& look : cl::rtcw_worn_looks(id))
      if (id != "q1") CHECK_MSG(cl::rtcw_over_number(look.arm) > 0, std::string(look.arm));
  CHECK(cl::rtcw_over_number("mauser") == 0);
}

TEST(nothing_is_told_with_nothing_worn_or_at_a_fixed_gun) {
  cl::RtcwOverStatus over;
  gc::RtcwPlayerState ps = armed(gc::kRtcwWeaponMauser);
  CHECK(!over.step({.player = &ps}, 1));
  for (const std::string_view id : cl::rtcw_worn_games()) {
    const gc::RtcwWorn* worn = gc::rtcw_worn(id, kSingle);
    CHECK(over.step({.worn = worn, .player = &ps}, 1));
    ps.entity_flags |= gc::kRtcwFlagMountedGun;
    CHECK(!over.step({.worn = worn, .player = &ps}, 1));
    ps.entity_flags = 0;
  }
}

#if SE_BUILT_Q1
TEST(quakes_bar_lights_the_weapon_held_and_flashes_when_hurt) {
  const gc::RtcwWorn* worn = gc::rtcw_worn("q1", kSingle);
  cl::RtcwOverStatus over;
  gc::RtcwPlayerState ps = armed(gc::kRtcwWeaponPanzerfaust);
  ps.stats[gc::kRtcwStatArmor] = 80;
  CHECK(over.step({.worn = worn, .player = &ps}, 1));
  CHECK(over.status.weapon == hud::Weapon::rocket_launcher);
  CHECK(!over.status.lent.set);
  CHECK(over.status.armour == 80 && over.status.armour_class != hud::ArmourClass::none);
  ps.stats[gc::kRtcwStatHealth] = 60;
  CHECK(over.step({.worn = worn, .player = &ps}, 2));
  CHECK(over.status.health == 60 && over.status.hurt_at == 2);
}
#endif

TEST(what_wears_off_by_itself_is_no_blow) {
  for (const std::string_view id : cl::rtcw_worn_games()) {
    const gc::RtcwWorn* worn = gc::rtcw_worn(id, kSingle);
    cl::RtcwOverStatus over;
    gc::RtcwPlayerState ps = armed(gc::kRtcwWeaponMauser);
    ps.stats[gc::kRtcwStatHealth] = 150, ps.stats[gc::kRtcwStatArmor] = 120;
    CHECK(over.step({.worn = worn, .player = &ps}, 1));
    ps.stats[gc::kRtcwStatHealth] = 149, ps.stats[gc::kRtcwStatArmor] = 119;
    CHECK(over.step({.worn = worn, .player = &ps}, 2));
    CHECK(over.status.hurt_at < 0);
    ps.stats[gc::kRtcwStatArmor] = 90;
    CHECK(over.step({.worn = worn, .player = &ps}, 3));
    CHECK(over.status.hurt_at == 3);
    ps.stats[gc::kRtcwStatHealth] = 140;
    CHECK(over.step({.worn = worn, .player = &ps}, 4));
    CHECK(over.status.hurt_at == 4);
  }
}

#if SE_BUILT_Q3
TEST(quake_threes_bar_is_told_its_own_numbers) {
  const gc::RtcwWorn* worn = gc::rtcw_worn("q3", kSingle);
  cl::RtcwOverStatus over;
  gc::RtcwPlayerState ps = armed(gc::kRtcwWeaponPanzerfaust);
  CHECK(over.step({.worn = worn, .player = &ps}, 1));
  CHECK(over.status.lent.set && over.status.lent.in_hand == 5);
  CHECK((over.status.lent.carried >> 5 & 1) != 0);
}
#endif
