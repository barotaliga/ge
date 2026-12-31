// The tester of Return to Castle Wolfenstein's campaign (games/rtcw/server/rtcw_tester.hpp) and his
// ways (rtcw_tester_way.hpp), on a passage that holds one of everything a level puts in the way: a
// step, a ledge to jump up, a drop, a beam to duck under, a door, boards to break and a ladder.
//
// ge:summary Tests: Return to Castle Wolfenstein's tester finds his way and plays a level through
// ge:keywords rtcw tester playthrough pathfinding ladder crouch jump door breakable test
// ge:skill shooter bots testing
#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <vector>

#include "rtcw_tester_rig.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_tester_plans.hpp"

namespace {

using namespace rtcw_test;
using State = sv::sb::SoloState;

constexpr std::string_view kStays = R"( "wait" "-1")";  // the door, once open
constexpr std::string_view kUp = "stand 1150 0 264";
constexpr Vec3f kTop{1150, 0, 264};

// The passage along +x: a step, a ledge a jump up with a drop behind it, a beam, a cliff with a
// ladder up its face, the end.
std::vector<Box> still(bool flooded) {
  std::vector<Box> all = {{-100, 1300, -64, 64, -32, 0},
                          {200, 300, -64, 64, 0, 16},
                          {300, 400, -64, 64, 0, 52},
                          {500, 540, -64, 64, 52, 500},
                          {1000, 1300, -64, 64, 0, 240, gc::kRtcwSolid, gc::kRtcwSurfLadder},
                          {1290, 1300, -64, 64, 240, 500},
                          {-100, 1300, -80, -64, -32, 500},
                          {-100, 1300, 64, 80, -32, 500},
                          {-116, -100, -64, 64, -32, 500}};
  if (flooded) all.push_back({400, 500, -64, 64, 0, 90, gc::kRtcwWater});
  return all;
}

constexpr std::array<Box, 11> kMoving = {{
    {700, 712, -64, 64, 1, 120},       // 1: the door
    {800, 808, -64, 64, 1, 499},       // 2: boards
    {640, 648, 60, 64, 40, 48},        // 3: a button on the wall
    {516, 520, -64, 64, 1, 51},        // 4: a grate under the beam
    {100, 130, -8, 8, 0.5f, 2},        // 5: a plate on the floor
    {110, 130, -64, 64, 1, 100},       // 6: where a blade swings
    {410, 470, -64, 64, 30, 50},       // 7: under the ledge
    {560, 600, 30, 64, 1, 60},         // 8: an area by the wall
    {-100, -26, -64, -12.6f, 1, 200},  // 9, 10: two blocks at his back, just room between them
    {-100, -26, 24.4f, 64, 1, 200},
    {560, 640, 52, 64, 30, 70},  // 11: a bar along the wall
}};

class Passage : public Course {
 public:
  explicit Passage(std::string_view door_keys = kStays, std::string_view more = "",
                   std::string_view boards = "5", bool flooded = false)
      : Course(still(flooded), kMoving, things(door_keys, more, boards)) {}

 private:
  static std::string things(std::string_view door_keys, std::string_view more,
                            std::string_view boards) {
    return R"({ "classname" "func_explosive" "model" "*2" "spawnflags" "4" "type" "wood" "health" ")" +
           std::string(boards) + R"("}
{ "classname" "ai_trigger" "ainame" "player" "target" "reached" "origin" "1150 0 264"}
{ "classname" "func_door" "model" "*1" "angle" "-1")" +
           std::string(door_keys) + "} " + std::string(more);
  }
};

constexpr std::string_view kZombie =
    R"({ "classname" "ai_warzombie" "ainame" "dead" "origin" "150 0 24" "angle" "180"} )";

// A gun, and rounds enough.
void arm(Passage& p) {
  p.me().weapons[0] |= 1 << gc::kRtcwWeaponMp40;
  p.me().ammo[size_t(gc::rtcw_sp_ammo_slot(gc::kRtcwWeaponMp40))] = 300;
}

}  // namespace

TEST(his_way_has_every_gait_the_passage_asks_for) {
  Passage p;
  const auto way = p.way(kTop);
  CHECK(way.found);
  for (const WayGait gait :
       {WayGait::walk, WayGait::hop, WayGait::fall, WayGait::stoop, WayGait::climb})
    CHECK(Course::goes(way, gait));
  CHECK(way.steps.front().at.x == 0 && way.steps.back().at.z > 200);
}

// On an edge his own cell's middle may be over the drop: that is no gap to leap.
TEST(a_way_begins_at_the_very_edge) {
  Passage p;
  for (int32_t x = 401; x < 418; ++x) {
    p.stand({float(x), 0, 76.125f});
    CHECK(p.way({460, 0, 24}).found);
  }
}

TEST(he_plays_the_passage_to_its_end) {
  Passage p;
  CHECK(p.plays(kUp, 60'000));
  CHECK(p.r().door_parts.opened == 1);
}

TEST(a_grate_he_meets_crouched_is_broken) {
  Passage p(
      kStays,
      R"({ "classname" "func_explosive" "model" "*4" "spawnflags" "4" "type" "wood" "health" "5"})");
  CHECK(p.plays(kUp, 60'000));
}

TEST(a_bar_that_holds_a_door_locked_is_shot) {
  Passage p(
      R"( "wait" "-1" "key" "-1" "targetname" "gate")",
      R"({ "classname" "target_lock" "targetname" "loose" "target" "gate" "key" "0" "origin" "600 0 100"}
{ "classname" "func_explosive" "model" "*11" "spawnflags" "4" "type" "wood" "health" "5" "target" "loose"})");
  CHECK(!p.way(kTop).found);
  arm(p);
  CHECK(p.plays(kUp, 60'000));
}

TEST(what_nobody_opens_or_breaks_ends_the_way) {
  Passage locked(R"( "key" "-1")");
  CHECK(locked.way({600, 0, 24}).found && !locked.way(kTop).found);
  Passage tough(kStays, "", "0");
  CHECK(tough.way({740, 0, 24}).found && !tough.way(kTop).found);
}

TEST(out_of_a_gap_as_wide_as_himself_he_goes) {
  Passage p(kStays, R"({ "classname" "func_static" "model" "*9"}
{ "classname" "func_static" "model" "*10"})");
  p.stand({-70, 5.9f, 24.125f});
  CHECK(p.plays("stand 100 0 24", 6000));
}

TEST(shut_off_he_tries_the_switch_he_can_get_to) {
  Passage p(R"( "wait" "-1" "targetname" "gate")",
            R"({ "classname" "func_button" "model" "*3" "target" "gate" "wait" "-1"})");
  CHECK(!p.way(kTop).found);
  CHECK(p.thing("gate") != nullptr);
  CHECK(p.plays(kUp, 60'000));
}

TEST(shut_off_he_comes_to_the_place_that_unlocks_the_door) {
  Passage p(R"( "key" "-1" "wait" "-1" "targetname" "gate")",
            R"({ "classname" "target_lock" "targetname" "free" "target" "gate" "key" "0"} )"
            R"({ "classname" "trigger_once" "model" "*8" "target" "free"})");
  CHECK(!p.way(kTop).found);
  CHECK(p.plays(kUp, 60'000));
}

TEST(a_door_comes_down_through_the_dead) {
  Passage p(R"( "wait" "1")");
  sv::RtcwGameRules& r = p.r();
  const std::array<float, 3> by = {600, 0, 24};
  CHECK(sv::rtcw_door_use(r.door_parts, r.game.ents.data(), r.door_parts.parts.at(0).entity,
                          by.data(), 0, sv::RtcwDoorManner::kPlain,
                          r.game.level_time) == sv::RtcwDoorUse::kOpens);
  p.pass(800);
  CHECK(r.door_parts.parts[0].state == sv::RtcwDoorState::kOpen);
  gc::RtcwPlayerState& ps = r.game.clients[1];
  ps.stats[gc::kRtcwStatHealth] = -5;
  ps.origin[0] = 706;
  ps.origin[2] = 24;
  sv::RtcwEnt& body = r.game.ents[1];
  body.s.number = 1;
  body.s.type = gc::kRtcwTypePlayer;
  body.r.contents = gc::kRtcwCorpse;
  body.r.mins = {-18, -18, -24};
  body.r.maxs = {18, 18, -8};
  body.r.origin = {706, 0, 24};
  ge::gen3::space_link(r.space, body);
  p.pass(6000);
  CHECK(r.door_parts.parts[0].state == sv::RtcwDoorState::kShut);
}

TEST(two_doors_of_a_team_that_share_a_name_are_opened_once_by_the_level) {
  Passage p(R"( "wait" "-1" "key" "-1" "team" "pair" "targetname" "gate")",
            R"({ "classname" "func_door" "model" "*3" "angle" "-1" "wait" "-1" "key" "-1"
  "team" "pair" "targetname" "gate"})");
  sv::rtcw_use_named(p.r(), "gate", -1, -1);
  p.pass(3000);
  CHECK(p.r().door_parts.parts.size() == 2);
  for (const sv::RtcwDoorPart& part : p.r().door_parts.parts)
    CHECK(part.state == sv::RtcwDoorState::kOpen);
}

TEST(the_steps_of_every_level_read) {
  for (const sv::RtcwTesterLevel& l : sv::kRtcwTesterLevels) {
    sv::sb::SoloPlan plan;
    std::string why;
    CHECK_MSG(sv::sb::solo_plan(l.steps, &plan, &why), std::string(l.map) + ": " + why);
    CHECK(!plan.steps.empty() && plan.steps.back().what == sv::sb::SoloDo::leave);
  }
  CHECK(sv::rtcw_tester_level("hall").steps == "leave");
  CHECK(sv::rtcw_tester_level("forest").unseen && !sv::rtcw_tester_level("dam").unseen);
}

TEST(the_gun_is_the_one_for_the_distance) {
  gc::RtcwPlayerState ps;
  const auto takes = [&](int32_t gun, int32_t rounds) {
    ps.weapons[gun / 32] |= 1 << (gun % 32);
    ps.ammo_clip[size_t(gc::rtcw_sp_clip_slot(gun))] = rounds;
  };
  const auto best = [&](float away, int32_t stands = 0) {
    return sv::rtcw_tester_gun(ps, {.slot = 1, .stands = stands, .away = away});
  };
  CHECK(best(100) == gc::kRtcwWeaponKnife);
  takes(gc::kRtcwWeaponMp40, 32);
  CHECK(best(1500) == gc::kRtcwWeaponMp40);
  takes(gc::kRtcwWeaponFg42scope, 20);
  CHECK(best(100) == gc::kRtcwWeaponMp40 && best(1500) == gc::kRtcwWeaponFg42scope);
  // Between the two he keeps the one in his hands.
  CHECK(best(400) == gc::kRtcwWeaponMp40);
  ps.weapon = gc::kRtcwWeaponFg42scope;
  CHECK(best(400) == gc::kRtcwWeaponFg42scope);
  // What takes many rounds gets the gun that has them.
  takes(gc::kRtcwWeaponVenom, 200);
  CHECK(best(100) == gc::kRtcwWeaponMp40 && best(100, 180) == gc::kRtcwWeaponVenom);
  // The chosen one is worth more to him than all the others he carries.
  std::vector<sv::sb::SoloGun> guns;
  sv::rtcw_tester_arsenal(ps, gc::kRtcwWeaponMp40, guns);
  CHECK(guns.size() == 3);
  for (const sv::sb::SoloGun& g : guns)
    CHECK((g.row->curve == sv::sb::WeaponCurve::rail) == (g.row->number == gc::kRtcwWeaponMp40));
}

TEST(the_big_gun_is_loaded_early_and_put_away_hot) {
  gc::RtcwPlayerState ps;
  const auto takes = [&](int32_t gun, int32_t in_it, int32_t more) {
    ps.weapons[gun / 32] |= 1 << (gun % 32);
    ps.ammo_clip[size_t(gc::rtcw_sp_clip_slot(gun))] = in_it;
    ps.ammo[size_t(gc::rtcw_sp_ammo_slot(gun))] = more;
  };
  takes(gc::kRtcwWeaponMp40, 32, 0);
  takes(gc::kRtcwWeaponVenom, 20, 400);
  // With nobody about, the one that has little in it comes out; full, it goes away again.
  CHECK(sv::rtcw_tester_gun(ps, {}) == gc::kRtcwWeaponVenom);
  takes(gc::kRtcwWeaponVenom, 500, 0);
  CHECK(sv::rtcw_tester_gun(ps, {}) == gc::kRtcwWeaponMp40);
  // A giant gets it from far off, and another gun while it cools.
  const sv::RtcwTesterFoe giant{.slot = 1, .stands = 1300, .away = 900};
  sv::RtcwTesterFoe then = giant;
  then.hot = true;
  CHECK(sv::rtcw_tester_gun(ps, giant) == gc::kRtcwWeaponVenom);
  CHECK(sv::rtcw_tester_gun(ps, then) == gc::kRtcwWeaponMp40);
  // A rocket goes first, where it has room to fly and is in the tube.
  takes(gc::kRtcwWeaponPanzerfaust, 1, 0);
  CHECK(sv::rtcw_tester_gun(ps, giant) == gc::kRtcwWeaponVenom);
  then = giant;
  then.open = true;
  CHECK(sv::rtcw_tester_gun(ps, then) == gc::kRtcwWeaponPanzerfaust);
  takes(gc::kRtcwWeaponPanzerfaust, 0, 3);
  CHECK(sv::rtcw_tester_gun(ps, then) == gc::kRtcwWeaponVenom);
}

TEST(another_games_weapons_go_by_their_own_numbers) {
  const std::vector<Box> still = {{-116, 1200, -400, 400, -16, 0}};
  Course c(still, {}, "");
  sv::RtcwGameRules& r = c.r();
  gc::RtcwPlayerState& me = c.me();
  me.weapons[0] =
      (1 << gc::kRtcwWeaponKnife) | (1 << gc::kRtcwWeaponMp40) | (1 << gc::kRtcwWeaponPanzerfaust);
  me.ammo[size_t(gc::rtcw_sp_ammo_slot(gc::kRtcwWeaponMp40))] = 100;
  me.ammo[size_t(gc::rtcw_sp_ammo_slot(gc::kRtcwWeaponPanzerfaust))] = 20;
  me.weapon = gc::kRtcwWeaponPanzerfaust;
  const sv::RtcwTesterFoe near{.slot = 1, .shows = true, .away = 80};
  CHECK(sv::rtcw_tester_worn_gun(r, 0, near) == 0);  // none is worn
  for (const char* game : {"q1", "q2", "q3"}) {
    r.set.wear = game;
    // A blast is no use close by, and is not let go at a wall before him.
    const int32_t gun = sv::rtcw_tester_worn_gun(r, 0, near);
    CHECK(gun > 0 && gun != gc::kRtcwWeaponPanzerfaust);
    std::vector<sv::sb::SoloGun> guns;
    sv::rtcw_tester_worn_arsenal(r, 0, gun, guns);
    CHECK(guns.size() == 3);
    for (const sv::sb::SoloGun& g : guns)
      CHECK((g.row->curve == sv::sb::WeaponCurve::rail) == (g.row->number == gun));
    const sv::RtcwTesterFoe far{.slot = 1, .shows = true, .away = 600};
    CHECK(sv::rtcw_tester_worn_shoots(r, 0, far, {0, 0, 0}));
    CHECK(!sv::rtcw_tester_worn_shoots(r, 0, far, {89, 0, 0}));
    // A rocket goes ahead of one that crosses.
    gc::RtcwPlayerState& his = r.game.clients[1];
    his.origin[0] = r.game.ents[1].r.origin.x = 600;
    his.velocity[1] = 200;
    CHECK(sv::rtcw_tester_worn_lead(r, 0, far, {0, 0, 0}).y > 3);
  }
}

TEST(he_steps_aside_from_a_rocket) {
  Passage p;
  CHECK(sv::sh::length(sv::rtcw_tester_dodges(p.r(), 0)) == 0);
  constexpr gc::RtcwCharge kRocket{.name = "rocket", .thrown = false};
  constexpr int32_t kIt = 200;
  sv::RtcwMissileInAir& rocket = p.r().missiles.emplace_back();
  rocket.entity = kIt;
  rocket.charge = &kRocket;
  rocket.shooter = 1;
  sv::RtcwEnt& it = p.r().game.ents[kIt];
  it.r.origin = {500, 10, 24};
  it.s.pos.delta[0] = -900;
  CHECK(sv::rtcw_tester_dodges(p.r(), 0).y < -0.9f);  // it passes on his other side
  it.s.pos.delta[0] = 900;
  CHECK(sv::sh::length(sv::rtcw_tester_dodges(p.r(), 0)) == 0);
}

TEST(he_walks_round_what_a_step_sets_off) {
  Passage p(kStays, R"({ "classname" "func_button" "model" "*5" "angle" "-2" "wait" "-1"
"spawnflags" "8"})");
  const auto way = p.way({180, 0, 24});
  CHECK(way.found);
  for (const sv::sb::WayPace& at : way.steps)
    CHECK(at.at.x < 78 || at.at.x > 152 || at.at.y < -30 || at.at.y > 30);
  CHECK(p.plays("stand 180 0 24", 10'000));
  for (const sv::RtcwDoorPart& part : p.r().door_parts.parts)
    CHECK(part.state == sv::RtcwDoorState::kShut);
}

TEST(before_what_hurts_he_waits_till_it_is_still) {
  Passage p(kStays, R"({ "classname" "trigger_hurt" "model" "*6" "targetname" "blade" "dmg" "40"
"spawnflags" "2"})");
  const int32_t whole = p.health();
  CHECK(!p.plays("stand 180 0 24", 4000));
  CHECK(p.me().origin[0] < 90);
  for (const sv::RtcwSwitch& s : p.r().switches.all) sv::rtcw_use_entity(p.r(), s.entity, 0);
  CHECK(p.goes_on(6000) && p.health() == whole);
}

TEST(he_goes_down_a_ladder_from_its_top) {
  Passage p;
  p.stand(kTop + Vec3f{0, 0, 0.125f});
  const auto way = p.way({940, 0, 24});
  CHECK(Course::goes(way, WayGait::descend) && !Course::goes(way, WayGait::fall));
  p.me().stats[gc::kRtcwStatHealth] = 100;
  CHECK(p.plays("stand 940 0 24", 20'000) && p.health() == 100);
}

TEST(water_over_his_head_is_swum) {
  Passage dry, wet(kStays, "", "5", true);
  const auto over = wet.way({450, 0, 76});
  CHECK(Course::goes(over, WayGait::swim) && over.steps.back().at.z > 70);  // afloat
  CHECK(dry.way({450, 0, 24}).found && !dry.gets_to({450, 0, 24}, WayGait::swim));
  CHECK(wet.gets_to({450, 0, 24}, WayGait::swim));  // he dives for what lies there
}

TEST(a_side_step_is_taken_over_floor_alone) {
  Passage p;
  p.stand({1022, 0, 264.125f});  // at the edge of the cliff
  CHECK(sv::rtcw_tester_room(p.r(), 0, {-1, 0, 0}) == 0);
  CHECK(sv::rtcw_tester_room(p.r(), 0, {1, 0, 0}) == 72);
  const float wall = sv::rtcw_tester_room(p.r(), 0, {0, 1, 0});
  CHECK(wall > 40 && wall < 50);
}

TEST(one_of_the_cast_is_told_of_asleep_awake_and_gone) {
  Passage p(kStays, kZombie);
  p.pass(500);
  p.stand({60, 0, 24.125f});
  const sv::sb::SoloThing* it = p.thing("dead");
  CHECK(it != nullptr && it->kind == sv::sb::SoloKind::foe && it->state == State::ready &&
        it->keep_off > 100 && it->id >= sv::kRtcwCastIds);
  const int32_t slot = p.r().campaign.casts[0].slot;
  const sv::RtcwTesterFoe foe = sv::rtcw_tester_foe(p.r(), 0, -1);
  CHECK(foe.slot == slot && foe.brawls && foe.stands == 180);
  // One nobody sees fights nobody.
  p.tester.unseen = true;
  CHECK(p.thing("dead") == nullptr);
  p.tester.unseen = false;
  // Taken from the level he is done with, though nobody killed him.
  p.r().campaign.casts[0].setup.inactive = true;
  ge::gen3::space_unlink(p.r().space, p.r().game.ents[size_t(slot)]);
  it = p.thing("dead");
  CHECK(it->state == State::done && it->health == 0);
}

TEST(a_giant_just_put_down_is_worth_a_save_however_hurt_he_is) {
  Passage p(kStays, kZombie);
  p.pass(500);
  p.stand({60, 0, 24.125f});
  std::vector<uint8_t> file;
  CHECK(p.tester.save(file));
  p.pass(50);
  const int32_t slot = p.r().campaign.casts[0].slot;
  const auto falls = [&](int32_t most) {
    int32_t(&his)[16] = p.r().game.clients[size_t(slot)].stats;
    his[gc::kRtcwStatHealth] = his[gc::kRtcwStatMaxHealth] = most;
    p.tester.look(p.view);
    p.me().stats[gc::kRtcwStatHealth] = 20;
    his[gc::kRtcwStatHealth] = 0;
    p.tester.look(p.view);
    return p.tester.save(file);
  };
  CHECK(!falls(180));
  CHECK(falls(1300));
}

// A guard told to shoot at one of the cast, whose death ends the mission or does not.
TEST(once_one_who_must_live_is_shot_at_he_does_not_save) {
  const auto saves = [](std::string_view when_dead) {
    const std::string script = R"(player
{
	trigger lost
	{
		missionfailed
	}
}
dead
{
	spawn
	{
		wait 100
		wait 60000
		fireattarget friend
	}
}
friend
{
	death
	{
)" + std::string(when_dead) + R"(
	}
}
)";
    const std::string both =
        std::string(kZombie) +
        R"({ "classname" "ai_warzombie" "ainame" "friend" "origin" "900 0 24" "angle" "180"} )";
    Course p(still(false), kMoving, both, script);
    p.pass(500);
    std::vector<uint8_t> file;
    return p.tester.save(file);
  };
  CHECK(saves("trigger player nothing"));
  CHECK(!saves("trigger player lost"));
}

TEST(a_kill_is_a_step) {
  Passage p(kStays, kZombie);
  p.me().stats[gc::kRtcwStatHealth] = 1000;
  arm(p);
  p.pass(500);
  CHECK(p.plays("slay dead", 60'000));
}

TEST(a_trigger_that_goes_off_but_once_is_a_step_done) {
  Passage p(kStays,
            R"({ "classname" "ai_trigger" "model" "*8" "ainame" "player" "target" "here"})");
  CHECK(p.plays("touch here", 20'000));
  CHECK(p.me().origin[1] > 11);  // up to it, by the wall
  p.tester.play({}, 50);         // it goes off as he is in it
  CHECK(p.thing("here") != nullptr && p.thing("here")->state == State::done);
}

TEST(a_place_to_keep_to_is_done_once_he_has_stood_there_long_enough) {
  Passage p;
  CHECK(!p.plays("stand 120 0 24 stay 3", 3000));
  CHECK(p.goes_on(3000));
}
