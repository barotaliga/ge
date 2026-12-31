// How hard the campaign's characters are, and Quake's and Quake II's monsters matched to them
// (rtcw_cast_might.hpp).
//
// ge:summary Test: every guest deals a second what the character it stands for does
// ge:keywords test rtcw rtcw_cast_harm rtcw_guest_matched monster-might cr_monsters_match
// ge:skill classic shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_cast_might.hpp"

#include <cmath>
#include <string>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_casts.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_guest.hpp"
#include "shooters_edge/profiles/remix_monsters.hpp"

namespace gc = ge::classic;
namespace sv = shooters_edge::server;
using Who = gc::RtcwCastCharacter;

namespace {

struct Fighter {
  Who who;
  int32_t weapon;
};
constexpr Fighter kFighters[] = {
    {Who::kSoldier, gc::kRtcwWeaponMp40},
    {Who::kSoldier, gc::kRtcwWeaponLuger},
    {Who::kSoldier, gc::kRtcwWeaponMauser},
    {Who::kEliteGuard, gc::kRtcwWeaponSten},
    {Who::kBlackGuard, gc::kRtcwWeaponFg42},
    {Who::kVenom, gc::kRtcwWeaponVenom},
    {Who::kFrogman, gc::kRtcwWeaponMp40},
    {Who::kZombie, gc::kRtcwWeaponMonsterAttack1},
    {Who::kWarriorZombie, gc::kRtcwWeaponMonsterAttack1},
    {Who::kLoper, gc::kRtcwWeaponMonsterAttack1},
    {Who::kProtosoldier, gc::kRtcwWeaponVenom},
    {Who::kSuperSoldier, gc::kRtcwWeaponVenom},
};

}  // namespace

TEST(every_character_an_older_monster_stands_for_does_some_harm) {
  for (const Fighter& f : kFighters)
    CHECK_MSG(sv::rtcw_cast_harm(f.who, f.weapon) > 0, std::to_string(static_cast<int>(f.who)));
  CHECK(sv::rtcw_cast_fights_as(Who::kSoldier, gc::kRtcwWeaponLuger) == "ai_officer");
  CHECK(sv::rtcw_cast_fights_as(Who::kSoldier, gc::kRtcwWeaponMauser) == "ai_sniper");
  CHECK(sv::rtcw_cast_fights_as(Who::kSoldier, gc::kRtcwWeaponMp40) == "ai_soldier");
}

#if SE_BUILT_Q1 && SE_BUILT_Q2

TEST(a_guest_is_as_hard_as_the_one_it_stands_for) {
  for (const char* game : {"q1", "q2"})
    for (const Fighter& f : kFighters) {
      sv::RtcwCampaignCast cast;
      cast.setup.character = f.who;
      cast.setup.health = 77;
      cast.setup.weapons.push_back({static_cast<gc::RtcwWeapon>(f.weapon), 1});
      if (!sv::rtcw_campaign_takes_guest(cast, game)) {
        CHECK_MSG(false, std::string(game) + " " + std::to_string(static_cast<int>(f.who)));
        continue;
      }
      const std::string name(gc::rtcw_guest(cast.guest).name);
      const float want = sv::rtcw_cast_harm(f.who, f.weapon);
      const float own = shooters_edge::profiles::monster_might(name).harm;
      CHECK_MSG(cast.setup.health == 77, name);
      CHECK_MSG(own > 0 && std::fabs(own * cast.harm - want) < 0.01F * want, name);
    }
}

#endif
