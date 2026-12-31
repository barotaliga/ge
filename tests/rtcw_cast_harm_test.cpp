// A character's death worked out from the killing hit (rtcw_cast_harm.hpp).
//
// ge:summary Test: which characters lie, burst or rise again, and what a dead hand drops
// ge:keywords test rtcw cast death second-life rebirth gib zombie dropped-weapon
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_cast_harm.hpp"
#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace gc = ge::classic;
namespace sv = shooters_edge::server;
using Who = gc::RtcwCastCharacter;
using Fall = sv::RtcwFall;

namespace {

ge::core::Rng dice = ge::core::make_rng(7);

sv::RtcwFatal shot(Who who, int32_t health, int32_t take, int32_t now = 1000) {
  sv::RtcwFatal f;
  f.character = who;
  f.health = health;
  f.take = take;
  f.now = now;
  return f;
}

// `who` in one piece, hit for the first time.
sv::RtcwFell first(const sv::RtcwFatal& f) {
  sv::RtcwLife life;
  return sv::rtcw_cast_falls(life, f, dice);
}

gc::RtcwPlayerState holding(int32_t weapon, int32_t rounds_of, int32_t rounds) {
  gc::RtcwPlayerState ps;
  ps.weapons[weapon / 32] = static_cast<int32_t>(1U << (weapon % 32));
  ps.ammo[gc::rtcw_sp_ammo_slot(rounds_of)] = rounds;
  return ps;
}

}  // namespace

TEST(most_lie_and_a_hard_hit_bursts_them_but_not_the_largest) {
  CHECK(first(shot(Who::kSoldier, -39, 60)).fall == Fall::kLies);
  CHECK(first(shot(Who::kSoldier, -40, 60)).fall == Fall::kBursts);
  for (const Who big : {Who::kHeinrich, Who::kHelga, Who::kSuperSoldier, Who::kProtosoldier}) {
    const sv::RtcwFell f = first(shot(big, -200, 300));
    CHECK(f.fall == Fall::kLies && f.health == -1);
  }
  sv::RtcwLife life;
  sv::rtcw_cast_falls(life, shot(Who::kSoldier, -5, 20), dice);
  CHECK(life.down() && life.died_at == 1000 && life.rises_at == 0);
  sv::RtcwFatal again = shot(Who::kSoldier, -25, 20, 3000);
  again.lying = true;
  CHECK(sv::rtcw_cast_falls(life, again, dice).fall == Fall::kNothing && life.died_at == 1000);
}

TEST(a_zombie_gets_up_once) {
  sv::RtcwLife life;
  CHECK(sv::rtcw_cast_falls(life, shot(Who::kZombie, -5, 20), dice).fall == Fall::kWaits);
  CHECK(life.rises_at >= 6000 && life.rises_at < 8000 && life.last);
  // up again, any death is its last
  life.died_at = life.rises_at = 0;
  const sv::RtcwFell last = sv::rtcw_cast_falls(life, shot(Who::kZombie, -1, 5, 20000), dice);
  CHECK(last.fall == Fall::kBursts && last.health == -999 && life.over);
  // and what is in pieces takes nothing more
  const sv::RtcwFell more = sv::rtcw_cast_falls(life, shot(Who::kZombie, -1019, 20, 21000), dice);
  CHECK(more.fall == Fall::kNothing && more.health == -999 && life.died_at == 20000);
}

TEST(a_zombie_bursts_from_a_blast_or_a_hit_as_it_lies) {
  sv::RtcwFatal blast = shot(Who::kZombie, -1, 21);
  blast.blast = true;
  CHECK(first(blast).fall == Fall::kBursts);
  blast.take = 20;
  CHECK(first(blast).fall == Fall::kWaits);
  CHECK(first(shot(Who::kZombie, -40, 90)).fall == Fall::kBursts);
  sv::RtcwLife life;
  sv::rtcw_cast_falls(life, shot(Who::kZombie, -5, 20), dice);
  sv::RtcwFatal lying = shot(Who::kZombie, -6, 1, 2000);
  lying.lying = true;
  CHECK(sv::rtcw_cast_falls(life, lying, dice).fall == Fall::kBursts && life.rises_at == 0);
  sv::RtcwLife once;
  once.last = true;  // the level says it never rises
  CHECK(sv::rtcw_cast_falls(once, shot(Who::kZombie, -5, 20), dice).fall == Fall::kBursts);
  CHECK(sv::rtcw_cast_risen_health(180) == 130 && sv::rtcw_cast_risen_health(60) == 30);
}

TEST(the_weapon_dropped) {
  constexpr int32_t kMp40 = gc::kRtcwWeaponMp40;
  const auto drops = [](Who who, int32_t weapon, int32_t rounds_of, int32_t rounds) {
    return sv::rtcw_cast_dropped(who, holding(weapon, rounds_of, rounds), weapon);
  };
  CHECK(drops(Who::kSoldier, kMp40, kMp40, 30) == kMp40);
  CHECK(drops(Who::kSoldier, kMp40, kMp40, 0) == 0);
  CHECK(drops(Who::kLoper, kMp40, kMp40, 30) == 0);
  CHECK(drops(Who::kSoldier, gc::kRtcwWeaponFg42scope, gc::kRtcwWeaponFg42, 9) ==
        gc::kRtcwWeaponFg42);
  CHECK(drops(Who::kAmerican, gc::kRtcwWeaponAkimbo, gc::kRtcwWeaponColt, 9) ==
        gc::kRtcwWeaponColt);
  CHECK(drops(Who::kHelga, gc::kRtcwWeaponMonsterAttack1, kMp40, 9) == 0);
  CHECK(sv::rtcw_cast_dropped(Who::kSoldier, holding(kMp40, kMp40, 30), gc::kRtcwWeaponLuger) == 0);
}
