// Quake's and Quake II's monsters in the place of this game's enemies: who stands for whom, what
// each does and how often it decides to.
//
// ge:summary Tests: the rows of the older games' monsters standing for this game's enemies
// ge:keywords rtcw classic-remix sv_monsters worn-casts guest attack-choice flinch test
// ge:skill classic shooter
#include <algorithm>
#include <string>
#include <string_view>

#include "check.hpp"
#include "shooters_edge/rtcw/defs/rtcw_worn_casts.hpp"

namespace gc = ge::classic;
using Who = gc::RtcwCastCharacter;
using Hit = gc::RtcwGuestHit;

namespace {

const gc::RtcwGuest& named(std::string_view name) {
  const int32_t n = gc::rtcw_guest_named(name);
  CHECK_MSG(n > 0, std::string(name));
  return gc::rtcw_guest(n);
}
const gc::RtcwGuestAttack& first_shot(std::string_view name) {
  return named(name).attacks[gc::kRtcwGuestBlows];
}

// How many times out of `asks` it begins an attack that is `wanted` (-1: any).
int begins(std::string_view name, gc::RtcwGuestView v, int asks, int wanted = -1) {
  ge::core::Rng dice{11};
  const int32_t guest = gc::rtcw_guest_named(name);
  int n = 0;
  for (int i = 0; i < asks; ++i) {
    int32_t wait = 0;
    const int32_t a = gc::rtcw_guest_picks(guest, v, dice, wait);
    n += int(wanted < 0 ? a >= 0 : a == wanted);
  }
  return n;
}

gc::RtcwGuestView at(float away) {
  gc::RtcwGuestView v;
  v.away = v.eyes = v.ground = away;
  v.feet = v.his_feet = 0, v.top = 80, v.his_height = 72;
  v.skill = 1;
  v.clear = v.faces = v.ready = true;
  return v;
}

}  // namespace

TEST(enemies_have_a_guest_and_the_storys_people_none) {
  for (const std::string_view game : {"q1", "q2"}) {
    for (const Who w : {Who::kSoldier, Who::kZombie, Who::kWarriorZombie, Who::kVenom, Who::kLoper,
                        Who::kEliteGuard, Who::kBlackGuard, Who::kProtosoldier, Who::kSuperSoldier,
                        Who::kFrogman}) {
      const int32_t guest = gc::rtcw_guest_for(game, w, gc::kRtcwWeaponMp40);
      CHECK_MSG(guest > 0, std::string(game) + " " + std::to_string(int(w)));
      CHECK(gc::rtcw_guest(guest).game == game);
    }
    for (const Who w :
         {Who::kNone, Who::kAmerican, Who::kPartisan, Who::kCivilian, Who::kHelga, Who::kHeinrich})
      CHECK(gc::rtcw_guest_for(game, w, gc::kRtcwWeaponMp40) == 0);
  }
  CHECK(gc::rtcw_guest_for("", Who::kSoldier, gc::kRtcwWeaponMp40) == 0);
  CHECK(gc::rtcw_guest_for("q3", Who::kSoldier, gc::kRtcwWeaponMp40) == 0);
}

TEST(a_soldiers_gun_says_which_guard_he_is) {
  const auto of = [](int32_t weapon) {
    return gc::rtcw_guest(gc::rtcw_guest_for("q2", Who::kSoldier, weapon)).name;
  };
  CHECK(of(gc::kRtcwWeaponLuger) == "monster_soldier_light");
  CHECK(of(gc::kRtcwWeaponMauser) == "monster_soldier");
  CHECK(of(gc::kRtcwWeaponMp40) == "monster_soldier_ss");
}

TEST(every_guest_is_whole) {
  CHECK(gc::rtcw_guest_count() > 15);
  for (int32_t i = 1; i <= gc::rtcw_guest_count(); ++i) {
    const gc::RtcwGuest& g = gc::rtcw_guest(i);
    const std::string name(g.name);
    CHECK_MSG(g.health > 0 && g.gib <= 0 && g.run > 0 && g.walk > 0, name);
    CHECK_MSG(!g.model.empty() && !g.sights[0].empty(), name);
    CHECK_MSG(!g.pains[0].empty() && !g.deaths[0].empty(), name);
    CHECK_MSG(g.stand.set() && g.walks.set() && g.runs.set() && g.falls[0].set(), name);
    int attacks = 0;
    for (int32_t a = 0; a < gc::kRtcwGuestAttacks; ++a) {
      const gc::RtcwGuestAttack& does = g.attacks[size_t(a)];
      if (does.hit == Hit::kNone) continue;
      ++attacks;
      const std::string which = name + " " + std::to_string(a);
      CHECK_MSG(does.run.set() && does.most >= does.least && does.most > 0, which);
      CHECK_MSG(does.shots_least > 0 && does.shots_most >= does.shots_least, which);
      CHECK_MSG(!does.cry.empty() || !does.shot.empty(), which);
      CHECK_MSG((does.hit == Hit::kSent) == !does.model.empty(), which);
      CHECK_MSG((a < gc::kRtcwGuestBlows) == (does.hit == Hit::kBlow), which);
      if (does.hit != Hit::kSent) continue;
      CHECK_MSG(does.charge.speed > 0, which);
      const int32_t told = gc::rtcw_guest_missile(i, a);
      CHECK_MSG(gc::rtcw_guest_sender(told) == &does, which);
      const int32_t number = gc::rtcw_guest_charge_number(&does.charge);
      CHECK_MSG(number > gc::kRtcwGuestCharges && gc::rtcw_guest_charge(number) == &does.charge,
                which);
    }
    CHECK_MSG(attacks > 0, name);
  }
  CHECK(gc::rtcw_guest_sender(0) == nullptr && gc::rtcw_guest_sender(1) == nullptr);
  CHECK(gc::rtcw_guest_charge(gc::kRtcwGuestCharges) == nullptr);
  CHECK(gc::rtcw_guest_charge(1) == nullptr);
}

TEST(what_they_send_flies_as_in_their_own_games) {
  const gc::RtcwCharge& bolt = first_shot("monster_enforcer").charge;
  CHECK(!bolt.thrown && bolt.inert && bolt.speed == 600);
  CHECK(first_shot("monster_enforcer").most == 15);
  const gc::RtcwCharge& grenade = first_shot("monster_ogre").charge;
  CHECK(grenade.thrown && grenade.touchy && !grenade.inert);
  CHECK(grenade.blast == 40 && grenade.reach == 80);
  const gc::RtcwCharge& flesh = first_shot("monster_zombie").charge;
  CHECK(flesh.thrown && flesh.inert && flesh.blast == 0);
  const gc::RtcwCharge& rocket = first_shot("monster_chick").charge;
  CHECK(!rocket.thrown && rocket.blast == 50 && rocket.speed == 500);
}

TEST(their_bursts_and_pellets_are_counted) {
  CHECK(first_shot("monster_army").lines == 4);
  CHECK(first_shot("monster_soldier").lines == 12);
  CHECK(first_shot("monster_gunner").shots_most == 8 &&
        first_shot("monster_gunner").every_ms == 100);
  const gc::RtcwGuestAttack& burst = first_shot("monster_soldier_ss");
  CHECK(burst.shots_least == 3 && burst.shots_most == 10);
  CHECK(first_shot("monster_gladiator").pierces && !first_shot("monster_gladiator").bolt);
  CHECK(first_shot("monster_shambler").bolt && first_shot("monster_shambler").shots_most == 3);
}

TEST(a_blow_comes_near_and_a_shot_from_afar) {
  // A swordsman has nothing for a man out of reach, and always a blow for one in it.
  CHECK(begins("monster_knight", at(60), 20) == 20);
  CHECK(begins("monster_knight", at(200), 200) == 0);
  // The fiend leaps from its own distance and claws near.
  CHECK(begins("monster_demon1", at(200), 20, gc::kRtcwGuestBlows) == 20);
  CHECK(begins("monster_demon1", at(60), 20, 0) == 20);
  CHECK(begins("monster_demon1", at(600), 200) == 0);
  // A rifleman fires more often the nearer he is.
  const int near = begins("monster_army", at(300), 1000);
  const int mid = begins("monster_army", at(800), 1000);
  CHECK_MSG(near > 330 && near < 470, std::to_string(near));
  CHECK_MSG(mid > 60 && mid < 140, std::to_string(mid));
  CHECK(begins("monster_army", at(1200), 1000) == 0);
  // Quake II's by theirs: the skill doubles it.
  gc::RtcwGuestView v = at(300);
  const int plain = begins("monster_infantry", v, 1000);
  v.skill = 2;
  const int hard = begins("monster_infantry", v, 1000);
  CHECK_MSG(plain > 60 && plain < 140, std::to_string(plain));
  CHECK_MSG(hard > 150 && hard < 250, std::to_string(hard));
}

TEST(no_shot_without_a_line_or_before_its_time) {
  for (const std::string_view name : {"monster_army", "monster_gunner"}) {
    gc::RtcwGuestView v = at(300);
    v.clear = false;
    CHECK(begins(name, v, 200) == 0);
    v = at(300);
    v.ready = false;
    CHECK(begins(name, v, 200) == 0);
  }
  gc::RtcwGuestView v = at(90);
  CHECK(begins("monster_gladiator", v, 500) == 0);  // too near for its rail, too far for its claw
}

TEST(a_shot_is_followed_by_a_wait) {
  ge::core::Rng dice{5};
  const int32_t guest = gc::rtcw_guest_named("monster_gunner");
  int32_t most = 0;
  for (int i = 0; i < 2000; ++i) {
    int32_t wait = -1;
    if (gc::rtcw_guest_picks(guest, at(300), dice, wait) < 0) continue;
    CHECK(wait >= 0 && wait < 2000);
    most = std::max(most, wait);
  }
  CHECK(most > 1000);
}

TEST(loops_go_round_by_their_chance) {
  ge::core::Rng dice{3};
  const int32_t gunner = gc::rtcw_guest_named("monster_gunner");
  int on = 0;
  for (int i = 0; i < 1000; ++i)
    on += int(gc::rtcw_guest_goes_on(gunner, gc::kRtcwGuestBlows, 0, at(300), dice));
  CHECK_MSG(on > 430 && on < 570, std::to_string(on));
  const int32_t tank = gc::rtcw_guest_named("monster_tank");
  gc::RtcwGuestView v = at(300);
  for (int i = 0; i < 50; ++i) CHECK(!gc::rtcw_guest_goes_on(tank, 2, 0, v, dice));
  v.skill = 2;
  for (int i = 0; i < 50; ++i) CHECK(!gc::rtcw_guest_goes_on(tank, 2, 1, v, dice));  // once at most
}

TEST(pain_shows_and_wears_off) {
  ge::core::Rng dice{9};
  const auto hurt = [&](std::string_view name, int32_t damage, int32_t skill) {
    return gc::rtcw_guest_flinches(gc::rtcw_guest_named(name), damage, 50, skill, dice);
  };
  const gc::RtcwGuestFlinch army = hurt("monster_army", 14, 1);
  CHECK(army.cry == "soldier/pain1.wav" && army.run.set() && army.held_ms == 300);
  CHECK(army.wait_ms == 1000);
  CHECK(hurt("monster_army", 14, 3).wait_ms == 5000);
  const gc::RtcwGuestFlinch gunner = hurt("monster_gunner", 14, 1);
  CHECK(!gunner.cry.empty() && gunner.run.first == 177 && gunner.wait_ms == 3000);
  CHECK(!hurt("monster_gunner", 14, 3).run.set());  // at the hardest it only cries
  CHECK(!hurt("monster_zombie", 14, 1).run.set());
}
