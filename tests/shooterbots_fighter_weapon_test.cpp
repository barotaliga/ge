// The weapon for the range (bot/brain/fighter_weapon.cpp): the beam and the launcher both loaded,
// the beam is the choice within its reach and the launcher past it.
//
// ge:summary Tests the fighter's weapon for the range: the beam within its reach, else the launcher
// ge:keywords test choose_weapon beam launcher range weapon-choice
// ge:skill shooterbots testing
#include <array>
#include <cstdint>

#include "bot/brain/fighter.hpp"
#include "bot/brain/fighter_parts.hpp"
#include "check.hpp"
#include "shooterbots/bot_arsenal.hpp"

namespace sb = ge::shooterbots;
namespace fp = ge::shooterbots::fighter_parts;

namespace {

constexpr int32_t kLauncher = 1, kBeam = 2;

struct Armed {
  std::array<sb::BotWeapon, 2> guns{};
  sb::BotArsenal arsenal;
  sb::Fighter f;
  sb::Stats st;
  Armed() {
    guns[0].bit = kLauncher;
    guns[0].number = 7;
    guns[0].ammo = 0;
    guns[0].cost = 1;
    guns[0].shot_speed = 1000;
    guns[0].range = 4000;
    guns[0].blast = true;
    guns[0].curve = sb::WeaponCurve::rocket;
    guns[1].bit = kBeam;
    guns[1].number = 8;
    guns[1].ammo = 1;
    guns[1].cost = 1;
    guns[1].range = 600;
    guns[1].curve = sb::WeaponCurve::beam;
    arsenal.weapons = guns;
    arsenal.launcher = kLauncher;
    arsenal.beam = kBeam;
    f.arsenal = st.arsenal = &arsenal;
    f.features = {};
    st.health = 100;
    st.items = kLauncher | kBeam;
    st.ammo[0] = st.ammo[1] = 50;
  }
  // The number asked for with `held` in hand and a foe `range` off; 0 none.
  int asked(int32_t held, float range) {
    st.weapon = held;
    f.want_weapon = 0;
    f.impulse_at = -1e9;
    fp::choose_weapon(f, st, range, 10, nullptr);
    return f.want_weapon;
  }
};

}  // namespace

TEST(the_beam_is_taken_up_within_its_reach_and_the_launcher_past_it) {
  Armed a;
  CHECK(a.asked(kLauncher, 300) == 8);
  CHECK(a.asked(kLauncher, 500) == 8);
  CHECK(a.asked(kLauncher, 560) == 0);
  CHECK(a.asked(kBeam, 560) == 0);  // in hand, it is kept up a little further
  CHECK(a.asked(kBeam, 700) == 7);
}

TEST(the_launcher_stays_up_with_no_charge_for_the_beam) {
  Armed a;
  a.st.ammo[1] = 0;
  CHECK(a.asked(kLauncher, 300) == 0);
}

TEST(a_beam_whose_bolts_fly_is_no_such_beam) {
  Armed a;
  a.guns[1].shot_speed = 1000;
  CHECK(a.asked(kLauncher, 400) == 0);
}
