// Quake II's grapple and techs as every game's rules read them (games/q2/defs/q2_hook.hpp,
// games/q2/defs/q2_tech_rules.hpp): the pull, when he hangs, the cable's start, each tech, the
// dose, and the set kept whole.
//
// ge:summary Tests the grapple's and the techs' rules shared by every game: pull, cable, doses, set
// ge:keywords q2_hook q2_tech grapple techs cr_grapple cr_techs test
// ge:skill shooter classic
#include "check.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/games/q2/defs/q2_hook.hpp"
#include "shooters_edge/games/q2/defs/q2_tech_rules.hpp"

namespace {

namespace gc = ge::classic;
using gc::Q2Hook;
using gc::Q2Tech;
using Vec = ge::shooter::Vec3f;

TEST(the_pull_goes_to_the_hook_and_he_hangs_near_it) {
  const Vec v = gc::q2_hook_pull(Vec{1, 0, 0}, 800);
  CHECK(v.x == 650 && v.y == 0 && v.z == -80);
  CHECK(gc::q2_hook_drawn(Q2Hook::bitten, 65) == Q2Hook::bitten);
  CHECK(gc::q2_hook_drawn(Q2Hook::bitten, 63) == Q2Hook::hanging);
  CHECK(gc::q2_hook_drawn(Q2Hook::hanging, 200) == Q2Hook::hanging);  // he sways, still held
  CHECK(gc::q2_hook_drawn(Q2Hook::flying, 1) == Q2Hook::flying);
  CHECK(gc::q2_hook_bites(gc::Q2HookMet::solid) && !gc::q2_hook_bites(gc::Q2HookMet::sky));
  CHECK(!gc::q2_hook_bites(gc::Q2HookMet::flesh));
}

TEST(the_cable_starts_at_the_gun) {
  const gc::ShotAxes<Vec> ahead{{1, 0, 0}, {0, -1, 0}, {0, 0, 1}};
  const Vec from = gc::q2_hook_cable_from(ahead, 1, 22);
  CHECK(from.x == 16 && from.y == -16 && from.z == 14);
}

TEST(each_tech_does_its_own_thing) {
  CHECK(gc::q2_tech_does(Q2Tech::amplifier, 20) == 40 &&
        gc::q2_tech_does(Q2Tech::shield, 20) == 20);
  CHECK(gc::q2_tech_shields(Q2Tech::shield, 1) && !gc::q2_tech_shields(Q2Tech::accel, 1));
  CHECK(gc::q2_tech_pace(Q2Tech::accel) == 2 && gc::q2_tech_pace(Q2Tech::none) == 1);
}

TEST(a_dose_takes_half_a_second_for_each_thing_it_mends) {
  float health = 147;
  int armour = 100;
  double next = 0;
  CHECK(gc::q2_tech_dose(health, armour, next, 10.0));
  CHECK(health == 150 && armour == 105 && next == 11);
  CHECK(!gc::q2_tech_dose(health, armour, next, 10.5));
  CHECK(gc::q2_tech_dose(health, armour, next, 11.0) && armour == 110 && next == 11.5);
  armour = 0;  // none worn
  CHECK(!gc::q2_tech_dose(health, armour, next, 20.0));
}

struct Floor {
  bool about[gc::kQ2Techs + 1] = {};
  int placed = 0;
  bool tech_about(Q2Tech t) const { return about[int(t)]; }
  void tech_place(Q2Tech t) {
    about[int(t)] = true;
    placed++;
  }
};

TEST(the_set_is_kept_whole_from_two_seconds_in) {
  Floor f;
  gc::q2_techs_whole(f, 1.9);
  CHECK(f.placed == 0);
  gc::q2_techs_whole(f, 2.0);
  CHECK(f.placed == 4);
  f.about[int(Q2Tech::accel)] = false;
  gc::q2_techs_whole(f, 9.0);
  CHECK(f.placed == 5 && f.about[int(Q2Tech::accel)]);
}

}  // namespace
