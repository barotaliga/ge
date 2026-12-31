// How hard this game's characters are, and a guest matched to one (rtcw_cast_might.hpp).
//
// ge:summary Which lent row a character fights as, its damage a second, and a guest's match
// ge:keywords rtcw rtcw_cast_harm rtcw_guest_matched monster-might lent_might
// ge:skill classic shooter
// ge:test tests/rtcw_cast_might_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_cast_might.hpp"

#include <algorithm>
#include <iterator>

#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_lent_monsters.hpp"
#include "shooters_edge/profiles/remix_monsters.hpp"

namespace shooters_edge::server {

namespace gc = ge::classic;

namespace {

using C = gc::RtcwCastCharacter;

struct FightsAs {
  C character;
  std::string_view row;
};
constexpr FightsAs kFightsAs[] = {
    {C::kSoldier, "ai_soldier"},
    {C::kFrogman, "ai_soldier"},
    {C::kEliteGuard, "ai_eliteguard"},
    {C::kBlackGuard, "ai_blackguard"},
    {C::kVenom, "ai_venom"},
    {C::kZombie, "ai_zombie"},
    {C::kWarriorZombie, "ai_warzombie"},
    {C::kLoper, "ai_loper"},
    {C::kProtosoldier, "ai_protosoldier"},
    {C::kSuperSoldier, "ai_supersoldier"},
};
// A plain soldier with another gun than his machine pistol.
struct Armed {
  int32_t weapon;
  std::string_view row;
};
constexpr Armed kArmed[] = {
    {gc::kRtcwWeaponLuger, "ai_officer"},        {gc::kRtcwWeaponSilencer, "ai_officer"},
    {gc::kRtcwWeaponColt, "ai_officer"},         {gc::kRtcwWeaponMauser, "ai_sniper"},
    {gc::kRtcwWeaponSniperrifle, "ai_sniper"},   {gc::kRtcwWeaponGarand, "ai_sniper"},
    {gc::kRtcwWeaponSnooperscope, "ai_sniper"},  {gc::kRtcwWeaponFg42, "ai_blackguard"},
    {gc::kRtcwWeaponFg42scope, "ai_blackguard"}, {gc::kRtcwWeaponFlamethrower, "ai_venom"},
};

}  // namespace

std::string_view rtcw_cast_fights_as(gc::RtcwCastCharacter character, int32_t weapon) {
  const auto* as = std::ranges::find(kFightsAs, character, &FightsAs::character);
  if (as == std::end(kFightsAs)) return {};  // nobody stands for the rest
  const auto* armed = std::ranges::find(kArmed, weapon, &Armed::weapon);
  return as->row == "ai_soldier" && armed != std::end(kArmed) ? armed->row : as->row;
}

float rtcw_cast_harm(gc::RtcwCastCharacter character, int32_t weapon) {
  const gc::LentMonster* row =
      gc::lent_monster(rtcw_lent_monsters(), rtcw_cast_fights_as(character, weapon));
  return row != nullptr ? gc::lent_might(*row).harm : 0;
}

gc::MonsterMatch rtcw_guest_matched(std::string_view guest, gc::RtcwCastCharacter character,
                                    int32_t weapon, int32_t health) {
  gc::MonsterMight own = profiles::monster_might(guest);
  own.mends = false;  // not here
  gc::MonsterMight replaced;
  replaced.health.fill(static_cast<float>(health));
  replaced.harm = rtcw_cast_harm(character, weapon);
  return gc::match_might(own, replaced, 0);  // the level's own health, the same at every skill
}

}  // namespace shooters_edge::server
