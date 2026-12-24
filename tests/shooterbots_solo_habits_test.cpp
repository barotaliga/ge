// THE SOLO PLAYER'S HABITS WHERE A LEVEL IS HARD ON HIM (kits/shooterbots/solo_player.hpp): what he
// does when a sleeper does not wake, a press or a leap comes to nothing, a foe is not to be hurt or
// a save would be of no use. Each in a room of boxes whose own rules are bent for it.
//
// ge:summary Tests: the solo player gives up what is in vain, wakes sleepers, hides, closes in
// ge:keywords test solo habits asleep in-vain another-place leap ledge under-water cover heat
// ge:keywords scatter reload-ahead doomed save-moment no-two-alike under-fire undoing trap cut-off
// ge:skill shooterbots bots testing
#include <cmath>
#include <functional>
#include <set>

#include "check.hpp"
#include "shooterbots_solo_hall.hpp"

namespace sb = ge::shooterbots;
using ge::shooter::Vec3f;
using ge::tests::SoloHall;
using sb::SoloKind;
using sb::SoloState;
using sb::SoloWork;

namespace {

constexpr int kMsec = 14;
constexpr float kTick = 0.014f;

// A hall played a turn at a time, with what a test bends: the view he is shown, the keys he gives.
struct Stage : SoloHall {
  std::function<void(sb::SoloView&)> shown;
  std::function<void(sb::SoloKeys&)> pressed;
  sb::SoloPlan plan;
  sb::SoloHabits habits;
  sb::SoloRules rules;

  static bool see(void* ctx, sb::SoloView& v) {
    auto& h = *static_cast<Stage*>(ctx);
    if (!look(static_cast<SoloHall*>(&h), v)) return false;
    if (h.shown) h.shown(v);
    return true;
  }
  static bool act(void* ctx, const sb::SoloKeys& keys, int msec) {
    auto& h = *static_cast<Stage*>(ctx);
    sb::SoloKeys k = keys;
    if (h.pressed) h.pressed(k);
    return play(static_cast<SoloHall*>(&h), k, msec);
  }
  void plans(const char* steps) {
    std::string error;
    CHECK_MSG(sb::solo_plan(steps, &plan, &error), error);
  }
  sb::SoloReport played(const char* steps = "") {
    plans(steps);
    sb::SoloHost host = SoloHall::host();
    host.ctx = this;
    host.look = see;
    host.play = act;
    host.save = [](void* ctx, std::vector<uint8_t>& out) {
      return save(static_cast<SoloHall*>(static_cast<Stage*>(ctx)), out);
    };
    host.load = [](void* ctx, const std::vector<uint8_t>& from) {
      return load(static_cast<SoloHall*>(static_cast<Stage*>(ctx)), from);
    };
    host.end = [](void* ctx) { return end(static_cast<SoloHall*>(static_cast<Stage*>(ctx))); };
    return sb::solo_run(host, plan, rules, habits);
  }
  // `seconds` of him with no run around: `each` sees him after every turn, and ends it with false.
  void watch(sb::SoloPlayer& he, float seconds,
             const std::function<bool(const sb::SoloKeys&)>& each) {
    sb::SoloView v;
    CHECK(see(this, v));
    sb::SoloGround ground(v.body);
    for (int turns = static_cast<int>(seconds / kTick); turns > 0; turns--) {
      const sb::SoloKeys keys = he.turn(v, ground, kTick);
      if (!each(keys)) return;
      act(this, keys, kMsec);
      see(this, v);
    }
  }
};

void one_room(SoloHall& h) {
  h.hall.room(0, -256, 0, 1024, 256, 192);
  h.add(SoloKind::exit, SoloWork::touch, {940, -200, 0}, {1000, -140, 64}, "way_out");
}

void gets_out(const sb::SoloReport& r, float within) {
  CHECK_MSG(r.out, r.why_not);
  CHECK_MSG(r.level_s < within, "took " + std::to_string(r.level_s) + " s");
}

}  // namespace

TEST(beside_a_sleeper_that_no_link_wakes_he_looks_for_what_a_script_waits_for) {
  Stage h;
  one_room(h);
  h.hall.solid(300, 100, 0, 316, 256, 192);  // behind it, one whose death the level waits for
  h.s.things[0].state = SoloState::off;
  h.foe({200, 200, 24}, 60, 0);
  h.start({600, 0, 24});
  h.pressed = [&](sb::SoloKeys&) {
    if (h.s.things[1].health <= 0) h.call("way_out");
  };
  gets_out(h.played(), 20);
}

TEST(a_press_in_vain_is_tried_from_another_place) {
  for (const bool step : {true, false}) {
    Stage h;
    one_room(h);
    h.hall.solid(700, -256, 0, 716, -32, 192);
    h.hall.solid(700, 32, 0, 716, 256, 192);
    h.hall.solid(700, -32, 96, 716, 32, 192);
    h.add(SoloKind::door, SoloWork::none, {700, -32, 0}, {716, 32, 96}, "gate");
    h.add(SoloKind::lever, SoloWork::hand, {400, 240, 32}, {424, 256, 56}, "", "gate");
    h.start({64, 0, 24});
    // His hand does nothing from the side he comes from.
    h.pressed = [&](sb::SoloKeys& k) { k.use = k.use && h.s.me.origin.x > 412; };
    gets_out(h.played(step ? "work gate" : ""), 25);
    CHECK(h.s.things[2].worked == 1);
  }
}

TEST(the_place_a_step_names_counts_for_more_than_what_he_tried) {
  Stage h;
  one_room(h);
  h.hall.solid(700, -256, 0, 716, -32, 192);
  h.hall.solid(700, 32, 0, 716, 256, 192);
  h.hall.solid(700, -32, 96, 716, 32, 192);
  h.add(SoloKind::door, SoloWork::none, {700, -32, 0}, {716, 32, 96}, "gate");
  h.add(SoloKind::lever, SoloWork::hand, {300, 240, 32}, {324, 256, 56}, "", "gate").rests = 1;
  h.add(SoloKind::lever, SoloWork::hand, {600, -256, 32}, {624, -240, 56}, "", "gate").rests = 1;
  h.prize({800, 0, 8}, sb::SoloGive::key, 1, "coin");
  h.start({64, 0, 24});
  gets_out(h.played("touch coin\nwork gate near 312 250 40\nleave"), 30);
  CHECK(h.s.things[2].worked == 2 && h.s.things[3].worked == 0);
}

TEST(what_shuts_him_off_is_asked_a_little_at_a_time_and_answered_the_same) {
  Stage h;
  one_room(h);
  h.hall.solid(700, -256, 0, 716, -32, 192);
  h.hall.solid(700, 32, 0, 716, 256, 192);
  h.hall.solid(700, -32, 96, 716, 32, 192);
  h.add(SoloKind::door, SoloWork::none, {700, -32, 0}, {716, 32, 96}, "gate");
  h.add(SoloKind::lever, SoloWork::hand, {8, 200, 32}, {24, 224, 56}, "", "gate");
  h.start({64, 0, 24});
  sb::SoloView v;
  CHECK(Stage::see(&h, v));
  const sb::WayGoal goal = sb::way_to_box({940, -200, 0}, {1000, -140, 64});
  sb::WayMemory one(v.body), other(v.body);
  sb::WaySearch at_once(one), spread(other);
  const sb::WayBars whole = sb::way_barred(v.way, at_once, v.me.at, goal, 100, {});
  CHECK(whole.reached && whole.things.size() == 1 && whole.things[0] == 1);
  sb::WayBarAsk ask;
  ask.begin(v.way, spread, v.me.at, goal, 100, {});
  int turns = 1;
  for (size_t before = 0; !ask.work(v.way, 50); turns++) {
    CHECK(ask.opened() - before <= 50);
    before = ask.opened();
  }
  CHECK(turns > 3);
  CHECK(ask.bars().reached && ask.bars().things == whole.things);
  CHECK(ask.bars().way.opened == whole.way.opened);
  // And so does he, on however short a ration.
  h.habits.looks_a_turn = 50;
  gets_out(h.played(), 20);
}

// A level that takes long to look over, with no way out of the room, and something that never
// rests.
TEST(a_large_level_is_not_looked_over_anew_each_time_something_stirs) {
  Stage h;
  one_room(h);
  h.hall.solid(500, -256, 0, 516, 256, 192);
  h.add(SoloKind::door, SoloWork::none, {200, 240, 0}, {260, 250, 100}, "flap");
  h.habits.looks_a_turn = 5;
  h.habits.looks_large = 5;
  h.start({100, 0, 24});
  bool open = false;
  h.shown = [&](sb::SoloView& v) {
    open = !open;
    for (sb::WayThing& t : h.moved) t.state = open ? 1 : 0;
    v.way.things = h.moved;
  };
  h.plans("");
  sb::SoloPlayer he(h.habits);
  he.begin(&h.plan, 0);
  sb::SoloView v;
  CHECK(Stage::see(&h, v));
  sb::SoloGround ground(v.body);
  for (int turn = 0; turn < 200; turn++) {
    Stage::act(&h, he.turn(v, ground, kTick), kMsec);
    Stage::see(&h, v);
  }
  CHECK_MSG(ground.asked < 20, std::to_string(ground.asked) + " looks in three seconds");
}

TEST(a_ledge_he_does_not_get_up_on_is_gone_round) {
  Stage h;
  h.hall.room(0, -256, 0, 1024, 256, 256);
  // A ledge across the room; steps at the far side of it.
  h.hall.solid(500, -256, 0, 1024, 256, 40);
  h.hall.solid(400, 192, 0, 500, 256, 14);
  h.hall.solid(450, 192, 0, 500, 256, 28);
  h.add(SoloKind::exit, SoloWork::touch, {940, -200, 40}, {1000, -140, 104}, "");
  h.start({64, -200, 24});
  h.pressed = [](sb::SoloKeys& k) { k.jump = false; };
  gets_out(h.played(), 30);
}

TEST(a_leap_that_keeps_missing_gives_way_to_the_way_round) {
  Stage h;
  h.hall.room(0, -256, 0, 1024, 256, 400);
  h.hall.solid(0, -256, 0, 300, 256, 100);
  h.hall.solid(440, -256, 0, 1024, 256, 100);
  h.hall.solid(300, 200, 0, 440, 256, 100);   // the bridge, at the far side
  h.hall.solid(300, -256, 0, 340, -200, 36);  // and blocks back up out of the pit
  h.hall.solid(300, -200, 0, 340, -140, 68);
  h.add(SoloKind::exit, SoloWork::touch, {940, -200, 100}, {1000, -140, 164}, "");
  h.start({64, -200, 124});
  int falls = 0;
  bool up = true;
  h.pressed = [&](sb::SoloKeys&) {
    Vec3f& at = h.s.me.origin;
    if (at.x > 356 && at.z > 100 && at.y < 180)
      h.s.me.velocity.x = std::min(h.s.me.velocity.x, 0.f);
    // A fall is from the top to the bottom, whatever he does to get up again.
    if (at.z > 120) up = true;
    if (up && at.z < 50) falls++, up = false;
  };
  gets_out(h.played(), 60);
  CHECK_MSG(falls >= 1 && falls <= 3, std::to_string(falls) + " falls");
}

TEST(before_a_door_under_water_he_keeps_his_height) {
  Stage h;
  h.hall.room(0, -64, 0, 800, 64, 256);
  h.hall.water(0, -64, 0, 800, 64, 200);
  h.hall.solid(400, -64, 0, 416, -32, 256);
  h.hall.solid(400, 32, 0, 416, 64, 256);
  h.hall.solid(400, -32, 160, 416, 32, 256);
  h.hall.solid(400, -32, 0, 416, 32, 96);
  h.add(SoloKind::door, SoloWork::hand, {400, -32, 96}, {416, 32, 160}, "");
  h.add(SoloKind::exit, SoloWork::touch, {700, -64, 80}, {760, 64, 200}, "");
  h.start({64, 0, 124});
  // Three seconds it takes to open, and stands shut until then.
  double from = -1;
  float highest = -1000, lowest = 1000;
  h.pressed = [&](sb::SoloKeys& k) {
    if (k.use && from < 0 && h.s.me.origin.x > 330) from = h.s.now;
    k.use = k.use && from >= 0 && h.s.now - from > 3;
    if (from < 0 || h.s.now - from > 3) return;
    highest = std::max(highest, h.s.me.origin.z);
    lowest = std::min(lowest, h.s.me.origin.z);
  };
  h.shown = [&](sb::SoloView& v) {
    if (from >= 0 && h.s.now - from < 3) h.rows[0].state = SoloState::going;
    v.things = h.rows;
  };
  gets_out(h.played(), 20);
  CHECK_MSG(highest - lowest < 16, std::to_string(highest - lowest) + " units down");
}

TEST(health_in_a_line_of_fire_is_left_for_what_lies_behind_a_wall) {
  Stage h;
  one_room(h);
  h.hall.solid(300, -256, 0, 316, 60, 192);
  h.foe({900, 200, 24}, 1e6f, 0);
  h.prize({500, 150, 8}, sb::SoloGive::health, 25);
  h.prize({60, -200, 8}, sb::SoloGive::health, 25);
  h.s.health = 45;
  h.start({250, -100, 24});
  sb::SoloPlayer he;
  h.plans("stand 250 -100 24 stay 60");
  he.begin(&h.plan);
  h.watch(he, 8, [&](const sb::SoloKeys&) { return h.s.things[3].state != SoloState::gone; });
  CHECK(h.s.things[3].state == SoloState::gone);
  CHECK(h.s.things[2].state == SoloState::ready);
}

TEST(a_foe_lost_sight_of_for_a_blink_is_let_be_all_the_same) {
  Stage h;
  one_room(h);
  h.foe({700, 0, 24}, 100, 0).proof = true;
  h.add(SoloKind::door, SoloWork::none, {600, -256, 0}, {616, 256, 192}, "");
  h.s.spare = 1000;
  h.start({400, 0, 24});
  sb::SoloPlayer he;
  h.plans("stand 400 0 24 stay 60");
  he.begin(&h.plan);
  // The door between them: open for a second, shut for the next.
  float fought = 0;
  h.watch(he, 25, [&](const sb::SoloKeys&) {
    h.s.things[2].state = std::fmod(h.s.now, 2) < 1 ? SoloState::done : SoloState::ready;
    fought += he.foe() == 1 ? kTick : 0;
    return true;
  });
  CHECK_MSG(fought > 5 && fought < 14, std::to_string(fought) + " s");
}

TEST(he_steps_out_of_sight_while_his_gun_cools_or_theirs_is_up_to_speed) {
  for (const int why : {0, 1, 2}) {
    Stage h;
    one_room(h);
    h.hall.solid(300, -128, 0, 380, -20, 192);
    h.foe({900, 0, 24}, 1e6f, 0);
    h.s.in_it = 1000;
    h.start({340, 24, 24});
    h.shown = [&](sb::SoloView&) {
      if (why == 1) h.guns[0].heat = 0.95f;
      if (why == 2) h.rows[1].spun_up = true;
    };
    sb::SoloPlayer he;
    h.plans("stand 340 24 24 stay 60");
    he.begin(&h.plan);
    bool hidden = false;
    h.watch(he, 3, [&](const sb::SoloKeys&) {
      hidden = hidden ||
               SoloHall::meets(&h, h.s.me.origin + Vec3f{0, 0, 22}, {900, 0, 24}) == sb::kSoloWalls;
      return true;
    });
    CHECK_MSG(hidden == (why != 0), std::to_string(why));
  }
}

TEST(with_a_gun_that_scatters_he_goes_up_to_a_very_tough_one) {
  for (const bool scatters : {true, false}) {
    Stage h;
    one_room(h);
    h.foe({700, 0, 24}, 5000, 0);
    h.gun.curve = scatters ? sb::WeaponCurve::heavy : sb::WeaponCurve::hitscan;
    h.s.spare = 1000;
    h.start({300, 0, 24});
    sb::SoloPlayer he;
    h.plans("slay foe");
    he.begin(&h.plan);
    h.watch(he, 4, [](const sb::SoloKeys&) { return true; });
    const float far = 700 - h.s.me.origin.x;
    CHECK_MSG(scatters ? far < 220 : far > 300, std::to_string(far));
  }
}

TEST(in_a_long_quiet_he_loads_the_guns_he_does_not_hold) {
  Stage h;
  one_room(h);
  h.start({300, 0, 24});
  sb::BotWeapon big = h.gun;
  big.bit = 2;
  big.number = 2;
  big.curve = sb::WeaponCurve::rocket;
  sb::SoloGun both[2];
  int32_t held = 1;
  float in_it = 1;
  h.shown = [&](sb::SoloView& v) {
    both[0] = h.guns[0];
    both[1] = {&big, 9, in_it, 8};
    v.guns = both;
    v.me.gun = held;
  };
  sb::SoloPlayer he;
  h.plans("stand 300 0 24 stay 60");
  he.begin(&h.plan);
  double asked = -1;
  h.watch(he, 10, [&](const sb::SoloKeys& k) {
    if (k.gun == 2) {
      if (asked < 0) asked = h.s.now;
      held = 2;
    }
    if (held == 2 && k.reload) in_it = 8;
    return in_it < 8;
  });
  CHECK(asked > 0 && in_it == 8);
  // One that the game will not hand him is not asked for without end.
  held = 1;
  in_it = 1;
  he.begin(&h.plan);
  float asks = 0;
  h.watch(he, 30, [&](const sb::SoloKeys& k) {
    asks += k.gun == 2 ? kTick : 0;
    return true;
  });
  CHECK_MSG(asks > 1 && asks < 10, std::to_string(asks) + " s");
}

TEST(told_to_clear_a_place_he_goes_up_to_a_foe_he_does_not_see_from_where_he_should) {
  Stage h;
  one_room(h);
  h.foe({900, 0, 24}, 60, 0);
  h.start({64, 0, 24});
  // A pane that the search knows nothing of stops his sight and his shots.
  h.shown = [](sb::SoloView& v) {
    v.meets = [](const void* ctx, Vec3f from, Vec3f to) {
      if (from.x < 700 && to.x > 700) return sb::kSoloWalls;
      return SoloHall::meets(ctx, from, to);
    };
  };
  gets_out(h.played("clear"), 20);
  CHECK(h.s.things[1].health <= 0);
}

TEST(no_two_tries_of_one_save_are_alike) {
  Stage h;
  one_room(h);
  h.start({64, 0, 24});
  h.plans("");
  sb::SoloView v;
  CHECK(Stage::see(&h, v));
  sb::SoloGround ground(v.body);
  const double at = v.now;
  std::set<int> waits;
  for (uint32_t turn = 1; turn <= 100; turn++) {
    sb::SoloPlayer he;
    he.begin(&h.plan);
    he.begin_again(at, turn);
    int ticks = 0;
    for (v.now = at; he.turn(v, ground, kTick).ahead == 0; ticks++) v.now += 0.014;
    CHECK(ticks < 400);
    waits.insert(ticks);
  }
  CHECK_MSG(waits.size() == 100, std::to_string(waits.size()));
}

TEST(nothing_is_saved_while_the_level_is_as_good_as_lost_or_his_breath_is) {
  for (const int why : {0, 1, 2}) {
    Stage h;
    one_room(h);
    h.start({64, 0, 24});
    h.rules.saves_every = 1;
    h.shown = [&](sb::SoloView& v) {
      v.doomed = why == 1;
      v.me.under = why == 2;
      v.body.air_s = 2;
    };
    const sb::SoloReport r = h.played("stand 300 0 24 stay 6");
    gets_out(r, 15);
    CHECK_MSG(why == 0 ? r.saves > 4 : r.saves <= 2, std::to_string(r.saves));
  }
}

TEST(what_cost_him_a_game_twice_he_goes_round_in_the_next) {
  Stage h;
  one_room(h);
  h.start({64, -170, 24});
  // The straight way is deadly in the middle of the room, and nothing shows it.
  h.pressed = [&](sb::SoloKeys&) {
    const Vec3f at = h.s.me.origin;
    if (std::fabs(at.x - 500) < 20 && std::fabs(at.y + 170) < 40) h.s.health = 0;
  };
  const sb::SoloReport r = h.played();
  gets_out(r, 30);
  CHECK_MSG(r.loads == 2, std::to_string(r.loads) + " loads");
}

TEST(a_lever_that_undoes_him_is_left_for_another) {
  Stage h;
  one_room(h);
  h.s.things[0].state = SoloState::off;
  // Neither says what it is for: the near one drowns him where he stands, the far one lets him out.
  h.add(SoloKind::lever, SoloWork::hand, {200, 240, 24}, {232, 256, 56}, "", "flood");
  h.add(SoloKind::lever, SoloWork::hand, {700, 240, 24}, {732, 256, 56}, "", "nothing");
  h.start({216, 100, 24});
  float flooded = 0;
  h.pressed = [&](sb::SoloKeys&) {
    flooded = h.s.things[1].worked > 0 ? flooded + kTick : 0;
    if (flooded > 1) h.s.health = 0;
    if (h.s.things[2].worked > 0) h.call("way_out");
  };
  const sb::SoloReport r = h.played();
  gets_out(r, 60);
  CHECK_MSG(r.loads <= 3, std::to_string(r.loads) + " loads");
}

TEST(a_leap_he_can_not_come_back_from_is_not_taken_twice) {
  Stage h;
  h.hall.room(0, -256, 0, 1024, 256, 320);
  h.hall.solid(0, -256, 0, 300, 256, 148);
  h.hall.solid(440, -256, 0, 1024, 256, 72);
  // Stairs back up at the far side, behind a wall, with a door at their head.
  h.hall.solid(300, 184, 0, 440, 200, 320);
  float x = 300, top = 142;
  for (int i = 0; i < 5; i++, x += 28, top -= 14) h.hall.solid(x, 200, 0, x + 28, 256, top);
  h.add(SoloKind::door, SoloWork::none, {300, 200, 140}, {308, 256, 320}, "stairs");
  h.add(SoloKind::lever, SoloWork::hand, {40, 240, 172}, {72, 256, 204}, "", "stairs");
  h.prize({700, -200, 96}, sb::SoloGive::key, 1, "key");
  h.add(SoloKind::exit, SoloWork::touch, {20, -240, 148}, {60, -200, 212}, "").needs = "key";
  h.start({200, -200, 172});
  h.rules.step_s = 20;
  const sb::SoloReport r = h.played();
  gets_out(r, 40);
  CHECK_MSG(r.stuck == 1, std::to_string(r.stuck) + " times stuck");
}

TEST(on_a_pillar_with_nowhere_to_go_he_stays_on_it) {
  Stage h;
  h.hall.room(0, -256, 0, 1024, 256, 1600);
  h.hall.solid(472, -32, 0, 536, 32, 1300);
  h.add(SoloKind::exit, SoloWork::touch, {940, -200, 0}, {1000, -140, 64}, "").needs = "never";
  h.start({504, 0, 1324});
  sb::SoloPlayer he;
  h.plans("");
  he.begin(&h.plan);
  h.watch(he, 20, [](const sb::SoloKeys&) { return true; });
  CHECK_MSG(h.s.me.origin.z > 1300, "at " + std::to_string(h.s.me.origin.z));
}

// A carrier that stands a while before it leaves, with health to fetch and a lever to try beside
// it.
TEST(on_what_he_is_to_ride_he_stays_and_beside_it_he_waits) {
  for (const bool on : {true, false}) {
    Stage h;
    one_room(h);
    h.add(SoloKind::lift, SoloWork::none, {80, -60, -8}, {200, 60, 2}, "car");
    h.prize({400, 0, 8}, sb::SoloGive::health, 50);
    h.add(SoloKind::lever, SoloWork::hand, {600, 200, 20}, {640, 216, 60}, "", "nothing");
    h.s.health = 40;
    h.start(on ? Vec3f{140, 0, 26.1f} : Vec3f{300, -200, 24.1f});
    // It stands ready and nothing says how to get onto it: up in the air for him who is not on it.
    constexpr int32_t kCar = 1;
    h.shown = [&](sb::SoloView& v) {
      v.way.carries = {};
      sb::SoloThing& car = h.rows[kCar];
      car.state = SoloState::ready;
      if (on) v.me.on = kCar;
      if (!on) car.lo.z += 400, car.hi.z += 400;
      v.things = h.rows;
    };
    h.plans("ride car to 2000 0 0");
    sb::SoloPlayer he;
    he.begin(&h.plan, 0);
    const Vec3f from = h.s.me.origin;
    float strayed = 0;
    h.watch(he, 20, [&](const sb::SoloKeys&) {
      if (on) strayed = std::max(strayed, ge::shooter::length(h.s.me.origin - from));
      return true;
    });
    CHECK_MSG(strayed < 8, "went " + std::to_string(strayed) + " from where he was carried");
    for (const SoloHall::Thing& t : h.s.things) CHECK(t.kind != SoloKind::lever || t.worked == 0);
  }
}

// Up behind a sill he is seen and shot at, and nothing hurts him. Then he ducks, which sends the
// player to the lever for the way there, and is up again.
TEST(the_foe_a_step_names_is_not_let_be_for_long) {
  Stage h;
  one_room(h);
  h.hall.solid(700, -256, 0, 716, -32, 192);
  h.hall.solid(700, 32, 0, 716, 256, 192);
  h.hall.solid(840, -32, 0, 880, 32, 100);
  h.add(SoloKind::door, SoloWork::none, {700, -32, 0}, {716, 32, 96}, "gate");
  h.add(SoloKind::lever, SoloWork::hand, {8, 200, 32}, {24, 224, 56}, "", "gate");
  h.foe({860, 0, 124}, 60, 0).proof = true;
  constexpr size_t kBoss = 3;
  h.s.things[kBoss].name = "boss";
  h.start({300, -200, 24});
  h.s.spare = 400;
  h.pressed = [&](sb::SoloKeys& k) {
    k.use = false;  // nothing he presses answers
    SoloHall::Thing& boss = h.s.things[kBoss];
    const bool down = h.s.now > 8 && h.s.now < 14;
    boss.lo.z = down ? 0.0f : 100.0f;
    boss.hi.z = boss.lo.z + 56;
    boss.proof = h.s.now < 14;
  };
  h.plans("slay boss");
  sb::SoloPlayer he;
  he.begin(&h.plan, 0);
  h.watch(he, 18, [&](const sb::SoloKeys&) { return h.s.things[kBoss].health > 0; });
  CHECK_MSG(h.s.things[kBoss].health <= 0, "he had turned his back on him");
}

// Where one shoots at him from he may win the next time, and it is no place to keep from.
TEST(what_a_foe_does_is_not_held_against_the_level) {
  Stage h;
  one_room(h);
  h.foe({980, 200, 24}, 5000, 0).proof = true;
  h.start({64, -170, 24});
  h.shown = [&](sb::SoloView& v) {  // out of sight again as it happens
    if (h.s.me.origin.x > 440) h.rows[1].state = SoloState::off;
    v.things = h.rows;
  };
  int fell = 0;
  h.pressed = [&](sb::SoloKeys&) {
    const Vec3f at = h.s.me.origin;
    if (h.s.health <= 0 || std::fabs(at.x - 500) >= 20 || std::fabs(at.y + 170) >= 40) return;
    if (++fell < 4) h.s.health = 0;
  };
  const sb::SoloReport r = h.played();
  gets_out(r, 30);
  CHECK_MSG(r.loads == 3, std::to_string(r.loads) + " loads");
}

// The big one's friends are at him as he falls: that fight is not fought again for theirs.
TEST(the_foe_of_a_step_once_slain_stays_slain) {
  Stage h;
  one_room(h);
  h.foe({500, 0, 24}, 60, 0).name = "boss";
  h.foe({940, 200, 24}, 400, 0);
  h.start({64, 0, 24});
  int fell = 0;
  double slain = -1;
  h.pressed = [&](sb::SoloKeys&) {
    if (h.s.things[1].health > 0)
      slain = -1;
    else if (slain < 0) {
      slain = h.s.now;
      h.s.health = std::min(h.s.health, 15.f);  // hardly any left
    }
    if (slain >= 0 && fell == 0 && h.s.now > slain + 1) {
      fell++;
      h.s.health = 0;
    }
  };
  h.rules.loads = 1;
  bool again = false;
  h.shown = [&](sb::SoloView& v) {
    again = again || (fell > 0 && h.s.health > 0 && h.s.things[1].health > 0);
    v.things = h.rows;
  };
  const sb::SoloReport r = h.played("slay boss");
  CHECK_MSG(
      fell == 1 && r.saves >= 2 && !again,
      std::to_string(fell) + " " + std::to_string(r.saves) + (again ? " again " : " ") + r.why_not);
}
