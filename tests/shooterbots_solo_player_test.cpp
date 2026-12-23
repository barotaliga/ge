// THE SOLO PLAYER IN A LEVEL OF BOXES (kits/shooterbots/solo_player.hpp): what he does with nothing
// but the level's own links to go by. Two rooms, 0..512 and 528..1024 along x, with a wall between
// that has an opening 64 wide at y 0.
//
// ge:summary Tests: the solo player finds keys, levers, relays; heals, loads, fights, rides a lift
// ge:keywords test solo player key lever relay counter door hand shot foe lift heal reload
// ge:skill shooterbots bots testing
#include <cmath>

#include "check.hpp"
#include "shooterbots_solo_hall.hpp"

namespace sb = ge::shooterbots;
using ge::shooter::Vec3f;
using ge::tests::SoloHall;
using sb::SoloKind;
using sb::SoloState;
using sb::SoloWork;

namespace {

constexpr Vec3f kStart{64, 0, 24};

// The two rooms, with the way out in the far one.
void rooms(SoloHall& h) {
  h.hall.room(0, -256, 0, 1024, 256, 192);
  h.hall.solid(512, -256, 0, 528, -32, 192);
  h.hall.solid(512, 32, 0, 528, 256, 192);
  h.hall.solid(512, -32, 96, 528, 32, 192);
  h.add(SoloKind::exit, SoloWork::touch, {940, -200, 0}, {1000, -140, 64}, "");
}
SoloHall::Thing& gate(SoloHall& h, SoloWork work, const std::string& name) {
  return h.add(SoloKind::door, work, {512, -32, 0}, {528, 32, 96}, name);
}

void gets_out(const sb::SoloReport& r, float within) {
  CHECK_MSG(r.out, r.why_not);
  CHECK_MSG(r.level_s < within, "took " + std::to_string(r.level_s) + " s");
}

}  // namespace

TEST(with_nothing_in_the_way_he_walks_out) {
  SoloHall h;
  rooms(h);
  h.start(kStart);
  const sb::SoloReport r = h.run();
  gets_out(r, 5);
  CHECK(r.loads == 0 && r.saves == 1 && r.steps == 0);
}

TEST(a_door_is_opened_by_hand_and_another_by_a_shot) {
  for (const SoloWork work : {SoloWork::hand, SoloWork::shot, SoloWork::touch}) {
    SoloHall h;
    rooms(h);
    gate(h, work, "");
    h.start(kStart);
    gets_out(h.run(), 8);
    CHECK(h.s.things[1].worked == 1);
  }
}

TEST(a_lever_in_the_corner_opens_the_gate_it_has_for_a_target) {
  for (const SoloWork work : {SoloWork::hand, SoloWork::shot, SoloWork::touch}) {
    SoloHall h;
    rooms(h);
    gate(h, SoloWork::none, "gate");
    h.add(SoloKind::lever, work, {8, 200, 32}, {24, 224, 56}, "", "gate");
    // Nearer, and no use to him.
    h.add(SoloKind::lever, work, {200, -250, 32}, {224, -234, 56}, "", "elsewhere");
    h.start(kStart);
    gets_out(h.run(), 12);
    CHECK(h.s.things[2].worked == 1);
    CHECK(h.s.things[3].worked == 0);
  }
}

TEST(a_key_is_fetched_from_behind_the_door_that_a_counter_of_two_levers_opens) {
  SoloHall h;
  rooms(h);
  gate(h, SoloWork::touch, "").needs = "red";
  // A closet in the first room's corner, shut until both levers are down.
  h.hall.solid(0, 120, 0, 120, 136, 192);
  h.hall.solid(120, 120, 0, 136, 150, 192);
  h.hall.solid(120, 214, 0, 136, 256, 192);
  h.hall.solid(120, 150, 96, 136, 214, 192);
  h.add(SoloKind::door, SoloWork::none, {120, 150, 0}, {136, 214, 96}, "closet");
  h.prize({40, 200, 8}, sb::SoloGive::key, 1, "red");
  h.add(SoloKind::zone, SoloWork::none, {}, {}, "count", "closet").waits_for = 2;
  h.add(SoloKind::lever, SoloWork::hand, {300, -254, 32}, {324, -240, 56}, "", "count");
  h.add(SoloKind::lever, SoloWork::hand, {400, 240, 32}, {424, 254, 56}, "", "count");
  h.start(kStart);
  gets_out(h.run(), 30);
  CHECK(h.s.keys.size() == 1);
}

TEST(with_no_link_to_go_by_he_tries_what_he_finds_and_then_fights_who_is_left) {
  SoloHall h;
  rooms(h);
  gate(h, SoloWork::none, "gate");
  // The lever calls a name that nothing in the list stands for, and the rules open the gate.
  h.add(SoloKind::lever, SoloWork::hand, {300, -254, 32}, {324, -240, 56}, "", "script");
  h.start(kStart);
  sb::SoloPlan plan;
  std::string error;
  CHECK(sb::solo_plan("", &plan, &error));
  sb::SoloHost host = h.host();
  host.play = [](void* ctx, const sb::SoloKeys& keys, int msec) {
    auto& hall = *static_cast<SoloHall*>(ctx);
    if (hall.s.things[2].worked > 0) hall.call("gate");
    return SoloHall::play(ctx, keys, msec);
  };
  gets_out(sb::solo_run(host, plan), 25);

  SoloHall dead;
  rooms(dead);
  gate(dead, SoloWork::none, "gate");
  dead.foe({300, 200, 24}, 60, 0).target = "gate";
  dead.start(kStart);
  gets_out(dead.run(), 20);
}

TEST(a_step_wakes_what_sleeps_before_he_goes_there) {
  SoloHall h;
  rooms(h);
  h.s.things[0].state = SoloState::off;
  h.s.things[0].name = "way_out";
  h.add(SoloKind::zone, SoloWork::touch, {200, 180, 0}, {240, 220, 64}, "", "way_out");
  h.start(kStart);
  gets_out(h.run(), 15);
}

TEST(a_lift_is_waited_for_stood_on_and_left_at_the_top) {
  SoloHall h;
  h.hall.room(0, -256, 0, 1024, 256, 512);
  h.hall.solid(600, -256, 0, 1024, 256, 200);
  h.add(SoloKind::exit, SoloWork::touch, {940, -200, 200}, {1000, -140, 264}, "");
  h.add(SoloKind::lift, SoloWork::touch, {500, -50, -8}, {598, 50, 2}, "").rise = 198;
  h.start(kStart);
  gets_out(h.run(), 20);
  // It has gone up without him: he waits beside it, not under it.
  SoloHall away;
  away.hall.room(0, -256, 0, 1024, 256, 512);
  away.hall.solid(600, -256, 0, 1024, 256, 200);
  away.add(SoloKind::exit, SoloWork::touch, {940, -200, 200}, {1000, -140, 264}, "");
  SoloHall::Thing& up =
      away.add(SoloKind::lift, SoloWork::touch, {500, -50, 190}, {598, 50, 200}, "");
  up.rise = up.amount = 198;
  up.state = SoloState::done;
  up.until = 6;
  away.start(kStart);
  gets_out(away.run(), 25);
}

TEST(hurt_he_heals_and_whole_he_does_not) {
  for (const float health : {40.f, 100.f}) {
    SoloHall h;
    rooms(h);
    h.prize({250, 220, 8}, sb::SoloGive::health, 50);
    h.s.health = health;
    h.start(kStart);
    gets_out(h.run(), 10);
    CHECK((h.s.things[1].state == SoloState::gone) == (health < 100));
  }
}

TEST(a_thing_he_can_not_get_at_does_not_hold_him) {
  SoloHall h;
  rooms(h);
  h.hall.solid(200, 200, 0, 300, 256, 120);  // a shelf far over his head
  h.prize({250, 230, 130}, sb::SoloGive::health, 50);
  h.s.health = 50;
  h.start(kStart);
  gets_out(h.run(), 12);
}

TEST(foes_are_fought_with_a_gun_that_is_loaded_in_between) {
  SoloHall h;
  rooms(h);
  h.foe({900, 0, 24}, 90, 6);
  h.foe({900, 180, 24}, 90, 6);
  h.s.spare = 60;
  h.start(kStart);
  gets_out(h.run("clear"), 40);
  CHECK(h.s.things[1].health <= 0 && h.s.things[2].health <= 0);
  CHECK(h.s.spare < 60);
}

TEST(one_who_strikes_with_his_hands_is_kept_off) {
  SoloHall h;
  rooms(h);
  SoloHall::Thing& f = h.foe({450, 0, 24}, 200, 60);
  f.keep_off = 200;
  h.start({250, 0, 24});
  const sb::SoloReport r = h.run("clear");
  gets_out(r, 30);
  CHECK_MSG(r.loads == 0 && h.s.health > 30, "health " + std::to_string(h.s.health));
}

TEST(one_that_nothing_hurts_is_let_be_and_passed) {
  SoloHall h;
  rooms(h);
  h.foe({800, 200, 24}, 100, 0.2f).proof = true;
  h.s.spare = 400;
  h.start(kStart);
  gets_out(h.run(), 25);
}

TEST(the_same_past_gives_the_same_run) {
  uint64_t hash[2];
  for (uint64_t& at : hash) {
    SoloHall h;
    rooms(h);
    gate(h, SoloWork::none, "gate");
    h.add(SoloKind::lever, SoloWork::hand, {8, 200, 32}, {24, 224, 56}, "", "gate");
    h.foe({900, 0, 24}, 90, 6);
    h.start(kStart);
    at = h.run().trail_hash;
  }
  CHECK(hash[0] == hash[1]);
}
