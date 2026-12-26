// The blast's last word on a command (bot/brain/launcher_fire.hpp): a trigger pressed on the
// command that asks for the lob would throw it, so with a wall before his nose it is let go; and
// how near and at what range the weapon for a foe is chosen.
//
// ge:summary Tests the trigger let go while a blast is asked for, the lob's room, the range kept
// ge:keywords test over_sill gun-line sill
// ge:keywords test blast_ask_held blast_room weapon_range lob grenade own-splash weapon-change
// ge:skill shooterbots bots testing
#include "bot/brain/launcher_fire.hpp"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bot/brain/buttons.hpp"
#include "bot/brain/fighter.hpp"
#include "check.hpp"
#include "shooter/rules_world.hpp"
#include "shooter_loop_bench.hpp"

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace lb = ge::test::loop;

namespace {

struct View {
  explicit View(const sh::Server& server) : sv(server) {}
  const sh::Server& sv;
  sh::RulesWorld world;
  std::vector<std::string> models{"", "ogre", "zombie"}, sounds{""};
  std::string map_name = "test";
};

constexpr sb::BotWeapon kGuns[] = {
    {.bit = 1, .number = 3, .name = "ssg", .ammo = 0, .cost = 2},
    {.bit = 2,
     .number = 6,
     .name = "gl",
     .ammo = 1,
     .cost = 1,
     .range = 600,
     .blast = true,
     .curve = sb::WeaponCurve::lob},
};

// Him at the origin looking east at a wall `off` units away.
struct Room {
  lb::Bench bench;
  std::unique_ptr<View> view;
  std::unique_ptr<sb::Fighter> f = std::make_unique<sb::Fighter>();
  sb::BotArsenal arsenal;
  sb::Stats st;
  explicit Room(float off) {
    bench.start({lb::box({-1024, -1024, -64}, {1024, 1024, 0}),
                 lb::box({off, -200, 0}, {off + 16, 200, 128})});
    sh::spawn_edict(bench.sv);
    view = std::make_unique<View>(bench.sv);
    view->world.entities.resize(static_cast<size_t>(bench.sv.num_edicts));
    view->world.entities[1].free = false;
    view->world.entities[1].origin = {0, 0, 24};
    arsenal.weapons = kGuns;
    arsenal.lob = 2;
    arsenal.blast_only = [](std::string_view model) { return model == "zombie"; };
    f->arsenal = &arsenal;
    f->features.set(sb::Feature::blastsafe, true);
    st.arsenal = &arsenal;
    st.weapon = 1;
  }
  bool fires(int impulse) {
    sh::MoveCmd cmd;
    cmd.buttons = sh::kButtonAttack;
    cmd.impulse = static_cast<uint8_t>(impulse);
    sb::blast_ask_held(*f, sb::BotView(*view), 1, st, 10, cmd);
    return (cmd.buttons & sh::kButtonAttack) != 0;
  }
};

}  // namespace

TEST(the_trigger_is_let_go_while_a_lob_that_would_burst_by_him_is_asked_for) {
  Room near(80);
  CHECK(!near.fires(6));
  CHECK(near.fires(0));  // the scattergun in hand
  near.f->asked_weapon = 6;
  near.f->impulse_at = 9.95;
  CHECK(!near.fires(0));  // asked a moment ago: it may be up by now
  CHECK(Room(500).fires(6));
}

TEST(a_lob_wants_more_room_from_a_monster_that_closes_than_from_one_only_it_puts_down) {
  Room r(500);
  sb::Contact c;
  c.ent = 2;
  sh::WorldEntity& foe = r.view->world.entities[2];
  foe.modelindex = 1;
  CHECK(sb::blast_room(*r.f, sb::BotView(*r.view), &c) == sb::kBlastNear);  // a match's enemy
  r.f->range_fall = true;
  CHECK(sb::blast_room(*r.f, sb::BotView(*r.view), &c) == sb::kLobClosing);
  foe.modelindex = 2;
  CHECK(sb::blast_room(*r.f, sb::BotView(*r.view), &c) == sb::kBlastNear);
}

TEST(a_launcher_not_in_hand_is_taken_up_only_with_room_to_spare) {
  Room r(500);
  r.st.items = 1 | 2;
  r.st.ammo[0] = 10;
  CHECK(sb::blast_margin(*r.f, r.st, kGuns[1]) == 0);  // a match: as good as it is
  r.f->range_fall = true;
  CHECK(sb::blast_margin(*r.f, r.st, kGuns[1]) == sb::kBlastTakeUp);
  r.f->foe_undead = true;  // no other gun puts it down: no waiting for more room (e3m2)
  CHECK(sb::blast_margin(*r.f, r.st, kGuns[1]) == 0);
  r.f->foe_undead = false;
  r.st.ammo[0] = 1;  // the other gun is empty
  CHECK(sb::blast_margin(*r.f, r.st, kGuns[1]) == 0);
  r.st.ammo[0] = 10;
  r.st.weapon = 2;  // in his hands already: kept, or the two change places twice a second
  CHECK(sb::blast_margin(*r.f, r.st, kGuns[1]) == 0);
}

TEST(a_rocket_is_not_fired_past_a_corner_the_eye_only_just_clears) {
  lb::Bench bench;
  bench.start({lb::box({-1024, -1024, -64}, {1024, 1024, 0}), lb::box({60, 6, 0}, {76, 200, 128})});
  View view(bench.sv);
  view.world.entities.resize(static_cast<size_t>(bench.sv.num_edicts));
  view.world.entities[1].free = false;
  sb::Fighter f;
  f.features.set(sb::Feature::blastsafe, true);
  view.world.entities[1].origin = {0, 0, 24};
  CHECK_MSG(sb::blast_bursts_near(f, sb::BotView(view), 1, {}, 600),
            "the corner is 6 units beside his line: on the run the rocket meets it (e2m5)");
  view.world.entities[1].origin = {0, -20, 24};
  CHECK(!sb::blast_bursts_near(f, sb::BotView(view), 1, {}, 600));
}

TEST(with_the_quad_a_blast_is_kept_further_off) {
  Room r(200);
  CHECK(r.fires(6));
  r.st.items |= 4194304;
  sb::blast_rooms(*r.f, sb::BotView(*r.view), r.st, nullptr);
  CHECK_MSG(!r.fires(6),
            "a rocket that bursts 200 off is fired with the quad on: four times his own "
            "blast (e1m6: dead from 69 health)");
  r.st.items = 0;
  sb::blast_rooms(*r.f, sb::BotView(*r.view), r.st, nullptr);
  CHECK(r.fires(6));
}

TEST(low_on_health_he_keeps_his_own_blast_further_off) {
  Room r(200);
  r.st.health = 10;
  sb::blast_rooms(*r.f, sb::BotView(*r.view), r.st, nullptr);
  CHECK(r.f->blast_near == sb::kBlastNear);  // a match: his fight as it was
  r.f->range_fall = true;
  sb::blast_rooms(*r.f, sb::BotView(*r.view), r.st, nullptr);
  CHECK_MSG(!r.fires(6), "10 health and a grenade that bursts 200 off: all of it gone (e4m3)");
  r.st.health = 100;
  sb::blast_rooms(*r.f, sb::BotView(*r.view), r.st, nullptr);
  CHECK(r.fires(6));
}

TEST(against_one_only_a_heavy_blow_puts_down_the_blast_comes_first_and_the_stream_last) {
  sb::BotWeapon nails{.bit = 4, .number = 4, .name = "ng", .ammo = 2, .cost = 1};
  nails.curve = sb::WeaponCurve::spiker;
  sb::BotWeapon barrel = kGuns[0];
  barrel.curve = sb::WeaponCurve::double_;
  CHECK(sb::undead_score(kGuns[1]) > sb::undead_score(barrel));
  CHECK(sb::undead_score(barrel) > sb::undead_score(nails));
}

TEST(the_weapon_stays_chosen_for_the_last_foe_a_moment_after_he_is_gone) {
  Room r(500);
  sb::Contact c;
  CHECK(sb::weapon_range(*r.f, &c, 60, 10) == 60);
  CHECK(sb::weapon_range(*r.f, nullptr, 400, 11) == 60);
  CHECK(sb::weapon_range(*r.f, nullptr, 400, 13) == 400);
}

TEST(a_shot_at_arm_s_length_is_not_a_blast) {
  Room r(80);
  r.st.items = 1 | 2;
  r.st.ammo[0] = 10;
  r.st.ammo[1] = 10;
  CHECK(!sb::blast_in_hand(*r.f, r.st, 10));
  r.f->asked_weapon = 6;
  r.f->impulse_at = 9.9;
  CHECK(sb::blast_in_hand(*r.f, r.st, 10));  // on its way up
  CHECK(!sb::blast_in_hand(*r.f, r.st, 12));
  r.st.weapon = 2;
  CHECK(sb::blast_in_hand(*r.f, r.st, 12));
  CHECK(sb::close_gun(r.st) == 3);
  r.st.ammo[0] = 0;
  CHECK(sb::close_gun(r.st) == -1);  // nothing else that fires
}

TEST(the_last_shells_are_kept_for_a_button_to_shoot_on_the_way) {
  // e4m8: the last of them went at a knight, and the pit under the button's floor had no way out.
  const Room r(512);
  const sb::BotWeapon& ssg = kGuns[0];
  sb::Stats st = r.st;
  st.items = ssg.bit;
  st.ammo[0] = 4;
  CHECK(sb::spends(*r.f, st, ssg));
  r.f->keep_shots = true;
  CHECK(!sb::spends(*r.f, st, ssg));
  st.ammo[0] = 5;
  CHECK(sb::spends(*r.f, st, ssg));
  // At the button itself they are for it, until someone is aimed at.
  st.ammo[0] = 4;
  sb::ButtonSpot b;
  b.shoot = true;
  r.f->button_spots.push_back(b);
  r.f->poke = 0;
  CHECK(sb::spends(*r.f, st, ssg));
  r.f->bot.aiming = true;
  CHECK(!sb::spends(*r.f, st, ssg));
}

TEST(a_button_pressed_by_touch_is_never_fired_at) {
  Room r(80);
  sb::ButtonSpot b;
  b.ent = 2;
  b.at = {80, 0, 46};
  r.f->button_spots.push_back(b);
  r.f->poke = 0;
  r.f->poke_until = 100;
  r.f->poke_looked = true;
  sh::MoveCmd cmd;
  sb::button_poke_cmd(*r.f, sb::BotView(*r.view), 1, 10, cmd);
  CHECK(cmd.forward != 0);  // walked into
  CHECK_MSG((cmd.buttons & sh::kButtonAttack) == 0,
            "he fires at a button that opens to a touch: with a launcher in hand it bursts at his "
            "feet (buttons.cpp poke_trigger)");
}

// fact1's walk over the slag: the keys for a button seen over its edge carried him past the ledge
// under it.
TEST(a_button_leaves_a_fall_onto_a_ledge_to_the_route) {
  Room r(80);
  sb::ButtonSpot b;
  b.ent = 2;
  b.at = {80, 0, 46};
  r.f->button_spots.push_back(b);
  r.f->poke = 0;
  r.f->poke_until = 100;
  r.f->poke_looked = true;
  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].links = 1;
  g.nodes[1].origin = {-40, 0, -100};
  sb::NavLink down;
  down.to = 1;
  down.kind = sb::NavKind::drop;
  g.links = {down};
  sb::Pilot& p = r.f->bot.pilot.pilot;
  p.g = &g;
  p.route = {0, 1};
  p.mode = sb::PilotMode::walk;
  sh::MoveCmd cmd;
  cmd.forward = -200;
  sb::button_poke_cmd(*r.f, sb::BotView(*r.view), 1, 10, cmd);
  CHECK(cmd.forward == -200);
  g.links[0].kind = sb::NavKind::walk;
  sb::button_poke_cmd(*r.f, sb::BotView(*r.view), 1, 10, cmd);
  CHECK(cmd.forward > 0);  // on level ground the button has his keys
}

// e3m4's lift: he leaned on its button all the way up, and the edge of the button's hole over his
// head held the lift.
TEST(on_a_rising_lift_he_backs_off_the_button_he_pressed) {
  Room r(500);
  sb::ButtonSpot b;
  b.ent = 3;
  b.at = {20, 0, 46};
  b.push = {1, 0, 0};
  r.f->button_spots.push_back(b);
  r.f->poke = 0;
  r.f->poke_until = 100;
  r.f->poke_looked = true;
  r.f->bot.pilot.pilot.set.lip_walk = 1;
  const auto car = static_cast<size_t>(sh::spawn_edict(r.bench.sv));
  sh::Edict& he = r.bench.sv.edicts[1];
  he.origin = {0, 0, 24};
  he.flags |= sh::kFlagOnGround;
  he.groundentity = static_cast<int>(car);
  r.bench.sv.edicts[car].absmin = {-64, -64, -16};
  r.bench.sv.edicts[car].absmax = {64, 64, 0};
  r.view->world.entities.resize(static_cast<size_t>(r.bench.sv.num_edicts));
  const auto keys = [&](float rise) {
    r.bench.sv.edicts[car].velocity = {0, 0, rise};
    sh::MoveCmd cmd;
    sb::button_poke_cmd(*r.f, sb::BotView(*r.view), 1, 10, cmd);
    return cmd.forward;
  };
  CHECK(keys(0) > 0);  // pressed while it stands
  CHECK(keys(100) < 0);
}

TEST(a_plate_in_the_floor_is_not_run_past) {
  Room r(500);
  sb::ButtonSpot b;
  b.ent = 2;
  b.at = {60, 0, 0};
  r.f->button_spots.push_back(b);
  r.f->poke = 0;
  r.f->poke_until = 100;
  r.f->poke_looked = true;
  const auto ahead = [&](float run) {
    r.view->world.entities[1].velocity = {run, 0, 0};
    sh::MoveCmd cmd;
    sb::button_poke_cmd(*r.f, sb::BotView(*r.view), 1, 10, cmd);
    return cmd.forward;
  };
  CHECK(ahead(0) > 0);
  CHECK(ahead(400) < 0);  // his run carries him over it: he brakes
}

// hangar2: every flip up the shaft was pressed with the launcher still coming up in his hands, and
// no rocket left it.
TEST(a_launcher_on_its_way_up_is_not_ready_for_a_rocket_jump) {
  const sb::BotWeapon guns[] = {
      {.bit = 1, .number = 3, .name = "ssg", .ammo = 0},
      {.bit = 2, .number = 7, .name = "rl", .ammo = 1, .refire_s = 0.8f, .raise_s = 0.6f}};
  sb::BotArsenal arsenal;
  arsenal.weapons = guns;
  arsenal.launcher = 2;
  auto f = std::make_unique<sb::Fighter>();
  f->arsenal = &arsenal;
  f->features.set(sb::Feature::rjready, true);
  sb::Stats st;
  st.arsenal = &arsenal;
  st.items = 3;
  st.ammo[1] = 5;
  st.weapon = 1;
  CHECK(!sb::launcher_up(*f, st, 9));
  sb::weapon_rhythm(*f, st, guns[0], 9);
  st.weapon = 2;
  CHECK(!sb::launcher_up(*f, st, 10));  // just come to hand
  CHECK(!sb::weapon_rhythm(*f, st, guns[1], 10));
  CHECK(!sb::launcher_up(*f, st, 10.3));
  CHECK(sb::launcher_up(*f, st, 10.61));
  st.ammo[1] = 4;
  CHECK(sb::weapon_rhythm(*f, st, guns[1], 11));  // a rocket gone: its refire
  CHECK(!sb::launcher_up(*f, st, 11.5));
  CHECK(sb::launcher_up(*f, st, 11.81));
}

TEST(a_gun_that_climbs_is_held_down_by_as_much_and_level_again_after_a_pause) {
  sb::BotWeapon gun{.bit = 4, .number = 4, .name = "mg", .ammo = 2, .cost = 1};
  gun.climb = 1.5f;
  gun.climb_most = 9;
  Room r(500);
  r.st.ammo[2] = 50;
  CHECK(sb::gun_climb(*r.f, &gun, r.st, 10) == 0);
  r.st.ammo[2] = 47;
  CHECK(sb::gun_climb(*r.f, &gun, r.st, 10.3) == 0);  // a match's machine gun does not climb
  r.f->range_fall = true;
  sb::gun_climb(*r.f, &gun, r.st, 10.3);
  r.st.ammo[2] = 45;
  CHECK(sb::gun_climb(*r.f, &gun, r.st, 10.5) == 3);
  r.st.ammo[2] = 20;
  CHECK(sb::gun_climb(*r.f, &gun, r.st, 10.6) == 13.5f);  // no further than the game takes it
  CHECK(sb::gun_climb(*r.f, &gun, r.st, 11) == 0);
}

TEST(a_shotguns_click_waits_for_the_body_and_a_streams_does_not) {
  sb::BotWeapon barrel = kGuns[0];
  barrel.refire_s = 1;
  sb::BotWeapon stream = barrel;
  stream.refire_s = 0.1f;
  const float near = sb::click_wide(barrel, 100, 0, 5), far = sb::click_wide(barrel, 800, 0, 5);
  CHECK(far < near && far < 2);
  CHECK(sb::click_wide(stream, 800, 0, 5) > 5);
}

TEST(a_rocket_is_let_go_well_within_the_tolerance_of_its_blast_not_on_the_way_to_it) {
  sb::BotWeapon launcher = kGuns[0];
  launcher.blast = true;
  launcher.curve = sb::WeaponCurve::rocket;
  launcher.shot_speed = 1000;
  CHECK(sb::click_wide(launcher, 250, 2, 23) < 12);
  launcher.curve = sb::WeaponCurve::lob;  // a grenade is lobbed on the sweep, as it was
  CHECK(sb::click_wide(launcher, 250, 2, 23) > 23);
}

TEST(a_boss_is_aimed_at_its_middle) {
  Room r(500);
  const int foe = r.bench.sv.num_edicts - 1;
  r.f->bot.target = foe;
  r.bench.ent(foe).modelindex = 1;
  CHECK(sb::foe_middle(*r.f, sb::BotView(*r.view)) == 0);
  r.arsenal.middle = [](std::string_view model) { return model == "ogre" ? 36.f : 0.f; };
  CHECK(sb::foe_middle(*r.f, sb::BotView(*r.view)) == 36);
  r.f->bot.target = 1;  // a player
  CHECK(sb::foe_middle(*r.f, sb::BotView(*r.view)) == 0);
}

TEST(over_a_sill_he_aims_at_what_his_gun_can_reach) {
  // Him east of a sill, a guard beyond it on a floor `up` over his.
  const auto aims = [](float sill, float up) {
    lb::Bench bench;
    bench.start(
        {lb::box({-1024, -1024, -64}, {1024, 1024, 0}), lb::box({80, -200, 0}, {96, 200, sill})});
    View view(bench.sv);
    view.world.entities.resize(static_cast<size_t>(bench.sv.num_edicts) + 1);
    view.world.entities[1].free = false;
    view.world.entities[1].origin = {0, 0, 24};
    const auto f = std::make_unique<sb::Fighter>();
    sb::Contact c;
    c.ent = f->bot.target = 2;
    c.visible = true;
    c.seen.x = 200;
    c.seen.z = 24 + up;
    f->bot.senses.contacts.push_back(c);
    return sb::over_sill(*f, sb::BotView(view), 1, 0);
  };
  CHECK(aims(16, 0) == 0);  // his middle is clear of it
  const float chest = aims(32, 0), head = aims(38, 0);
  CHECK_MSG(chest > 0 && head > chest, "over the sill, no higher than it asks");
  CHECK(aims(120, 0) == 0);  // nothing of him to be hit
}
