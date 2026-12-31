// What breaks in Return to Castle Wolfenstein's campaign: panes in a row before the player, broken
// by rounds, rockets, a touch, each other's blasts and by name.
//
// ge:summary Tests: Return to Castle Wolfenstein's breakable brushes
// ge:keywords rtcw barred route breakable func_explosive glass crate target door blast test
// ge:skill shooter
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "rtcw_campaign_rooms.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;

namespace {

using Weapon = int32_t;

// A lane along +x with the player at its start and panes across it, 100 units apart from x 100;
// pane n (from 1) is brush model n, spawned with the keys given for it.
class Lane {
 public:
  explicit Lane(const std::vector<std::string>& panes) {
    br::BrushWorld world;
    world.models.resize(panes.size() + 1);
    const float floor[2][3] = {{-200, -200, -32}, {900, 200, 0}};
    world.models[0].push_back(br::box_brush(floor[0], floor[1]));
    std::string text =
        R"({ "classname" "worldspawn"} { "classname" "info_player_start" "origin" "0 0 24"})";
    for (size_t n = 1; n <= panes.size(); ++n) {
      const float x = 100 * float(n);
      const float lo[3] = {x, -64, 1}, hi[3] = {x + 8, 64, 100};
      world.models[n].push_back(br::box_brush(lo, hi));
      text += " { \"model\" \"*" + std::to_string(n) + "\" " + panes[n - 1] + "}";
    }
    std::string why;
    std::vector<uint8_t> bytes;
    CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
    CHECK_MSG(br::read_bsp(bytes, &map_, &why), why);
    tracer_ = std::make_unique<br::BrushTracer>(map_);
    r->set.max_clients = 2;
    CHECK_MSG(sv::rtcw_rules_start(*r, text, sv::rtcw_brush_collide(*tracer_), now_, 5), r->fault);
    CHECK(sv::rtcw_rules_connect(*r, 0, "\\name\\BJ", true).empty());
    sv::rtcw_rules_begin(*r, 0);
    r->campaign.gathering = false;  // the level is under way
    r->game.clients[0].origin[2] = 24.125f;
    pass(50);
  }

  void pass(int32_t ms) {
    for (const int32_t end = now_ + ms; now_ < end;) sv::rtcw_rules_frame(*r, now_ += 50);
  }
  void fire(Weapon weapon, int times = 1) {
    gc::RtcwPlayerState& ps = r->game.clients[0];
    ps.weapon = weapon;
    for (; times > 0; --times) {
      ps.aim_spread = 0;
      const int32_t before = ps.event_sequence;
      gc::rtcw_add_event(ps, gc::kRtcwSpEventFire);
      sv::rtcw_fire_events(*r, 0, before);
    }
  }
  sv::RtcwEnt& pane(int n) {
    const int32_t number = sv::kRtcwSpFirstEntity + n;
    return r->game.ents[size_t(number)];
  }
  bool broken(int n) { return pane(n).s.frame == 1; }

  std::unique_ptr<sv::RtcwGameRules> r = std::make_unique<sv::RtcwGameRules>();

 private:
  br::Map map_;
  std::unique_ptr<br::BrushTracer> tracer_;
  int32_t now_ = 1000;
};

const std::string kPane = R"("classname" "func_explosive" )";

}  // namespace

TEST(a_pane_is_set_up_with_its_stuff_and_the_sound_of_it) {
  struct Made {
    const char* keys;
    std::string_view sound;
    int32_t stuff;
  };
  for (const Made& m : {Made{"", "sound/world/boardbreak.wav", 0},
                        Made{R"("type" "glass")", "sound/world/glassbreak.wav", 1},
                        Made{R"("type" "rock" "noise" "a.wav")", "a.wav", 5},
                        Made{R"("type" "brick" "noise" "NoSound")", "", 4}}) {
    Lane t({kPane + m.keys});
    CHECK(t.pane(1).s.type == sv::kRtcwTypeBreakable && t.pane(1).r.linked);
    const int32_t n = t.pane(1).s.light_intensity;
    CHECK_MSG(t.r->texts[size_t(sv::kRtcwSpTextSounds + n)] == m.sound, m.keys);
    CHECK(t.r->breaks.all.at(0).stuff == m.stuff);
  }
}

// Its angle says where its pieces fly: the pane itself stands as it was built, in a box no wider.
TEST(a_pane_with_an_angle_stands_unturned) {
  Lane plain({kPane}), angled({kPane + R"("angle" "360")"});
  const sv::RtcwEnt &a = plain.pane(1), &b = angled.pane(1);
  CHECK((b.r.angles == decltype(b.r.angles){}));
  CHECK(b.s.angles[1] == 360);
  CHECK(a.r.absmin == b.r.absmin && a.r.absmax == b.r.absmax);
}

// A rifle round through a frail pane meets the next as hard as if it had flown free.
TEST(a_round_goes_on_through_what_it_breaks) {
  Lane free({"\"classname\" \"func_none\"", kPane}),
      t({kPane + R"("health" "20" "mass" "50")", kPane});
  for (Lane* lane : {&free, &t}) lane->fire(gc::kRtcwWeaponMauser);
  CHECK(t.r->breaks.all.back().health == free.r->breaks.all.back().health);
  CHECK(t.broken(1) && !t.broken(2));
  const sv::RtcwEnt& gone = t.pane(1);
  CHECK(gone.s.density == 50 && gone.s.events[0] == sv::kRtcwSpEventBreak);
  t.pass(50);
  CHECK(gone.r.linked);
  t.pass(50);
  CHECK(!gone.r.linked);
}

TEST(what_a_blow_can_break_goes_by_its_kind_and_the_brush) {
  struct Blow {
    const char* keys;
    int32_t cause;
    bool breaks;
  };
  constexpr const char* kOnlyBlasts = R"("spawnflags" "32")";
  constexpr const char* kOnlyDynamite = R"("spawnflags" "64")";
  for (const Blow& b :
       {Blow{"", gc::kRtcwDeathKnife, true}, Blow{R"("health" "0")", gc::kRtcwDeathDynamite, false},
        Blow{kOnlyBlasts, gc::kRtcwDeathMauser, false},
        Blow{kOnlyBlasts, gc::kRtcwDeathRocketSplash, true},
        Blow{kOnlyDynamite, gc::kRtcwDeathRocketSplash, false},
        Blow{kOnlyDynamite, gc::kRtcwDeathDynamiteSplash, true}}) {
    Lane t({kPane + b.keys});
    CHECK(sv::rtcw_break_harm(*t.r, sv::kRtcwSpFirstEntity + 1, 0, 400, b.cause));
    CHECK_MSG(t.broken(1) == b.breaks, std::string(b.keys) + " by " + std::to_string(b.cause));
  }
}

TEST(a_rocket_bursts_at_what_it_breaks_which_still_shields_the_next) {
  Lane t({kPane + R"("health" "800")", kPane + R"("health" "10")"});
  t.fire(gc::kRtcwWeaponPanzerfaust);
  t.pass(300);
  CHECK(t.broken(1) && t.r->missiles.at(0).burst_at >= 0);
  CHECK(t.r->breaks.all[1].state == sv::RtcwBreakState::kWhole);
}

TEST(a_grenade_bounces_off_a_strong_pane) {
  Lane t({kPane});
  t.r->game.clients[0].grenade_time_left = 3000;
  t.fire(gc::kRtcwWeaponGrenadeLauncher);
  t.pass(600);
  CHECK(!t.broken(1));
  CHECK(t.r->missiles.size() == 1 && t.r->missiles[0].burst_at < 0);
  CHECK(t.r->game.ents[size_t(t.r->missiles[0].entity)].r.origin.x < 100);
}

TEST(one_that_gives_way_breaks_at_a_touch_and_stays_as_long_as_it_is_told) {
  Lane t({kPane + R"("spawnflags" "2" "wait" "1")", kPane + R"("wait" "-1")"});
  sv::rtcw_break_touch(*t.r, sv::kRtcwSpFirstEntity + 2, 0);
  CHECK(!t.broken(2));
  sv::rtcw_break_touch(*t.r, sv::kRtcwSpFirstEntity + 1, 0);
  CHECK(t.broken(1));
  t.pass(1050);
  CHECK(t.pane(1).r.linked);
  t.pass(50);
  CHECK(!t.pane(1).r.linked);
  sv::rtcw_break_harm(*t.r, sv::kRtcwSpFirstEntity + 2, 0, 400, gc::kRtcwDeathMauser);
  t.pass(5000);
  CHECK(t.broken(2) && t.pane(2).r.linked);
}

// The fourth names the unseen second (which appears) and the third (a door, which only it opens);
// the first breaks for the second's name, and its own charge takes the player's health.
TEST(what_breaks_uses_what_it_names) {
  Lane t({kPane + R"("targetname" "last" "dmg" "100")",
          kPane + R"("targetname" "next" "spawnflags" "1" "target" "last")",
          R"("classname" "func_door" "targetname" "next" "angle" "90")",
          kPane + R"("target" "next")"});
  const auto shoot = [&](int n) {
    sv::rtcw_break_harm(*t.r, sv::kRtcwSpFirstEntity + n, 0, 400, gc::kRtcwDeathMauser);
  };
  const auto shut = [&] { return t.pane(3).s.pos.kind == gc::kRtcwTrStationary; };
  CHECK(!t.pane(2).r.linked);
  shoot(4);
  CHECK(shut() && t.pane(2).r.linked && !t.broken(2));
  t.pass(50);
  CHECK(!shut());
  shoot(2);
  CHECK(t.broken(1));
  // The box round the player starts 18 units nearer, but a body's distance is to its middle.
  const int32_t health = t.r->game.clients[0].stats[gc::kRtcwStatHealth];
  CHECK_MSG(health < 90 && health > 0, "the player has " + std::to_string(health));
}

// One used to pieces, as dynamite does to an objective's: a match's map script hears it fell.
TEST(a_match_script_hears_of_what_is_used_to_pieces) {
  for (const gc::RtcwRelease release : {gc::RtcwRelease::kSingle, gc::RtcwRelease::kMulti}) {
    Lane t({kPane + R"("targetname" "radar" "scriptname" "radar")"});
    t.r->set.release = release;
    if (release == gc::RtcwRelease::kMulti) t.r->game.game_type = gc::kRtcwGameObjective;
    sv::rtcw_use_named(*t.r, "radar", -1, 0);
    CHECK(t.broken(1));
    CHECK(t.r->campaign.things.size() == size_t(release == gc::RtcwRelease::kMulti ? 1 : 0));
  }
}

// What only touches is no wall: the player's own triggers, the characters' and a scripted brush.
TEST(brushes_that_only_touch_stop_nobody_and_some_wait_to_be_used) {
  struct Made {
    const char* keys;
    int32_t contents;
    bool there;
  };
  constexpr int32_t kAll = -1;
  for (const Made& m :
       {Made{R"("classname" "ai_trigger" "ainame" "player" "target" "x")", gc::kRtcwTrigger, true},
        Made{R"("classname" "ai_trigger" "ainame" "player" "target" "x" "spawnflags" "1")",
             gc::kRtcwTrigger, false},
        Made{R"("classname" "func_invisible_user")", gc::kRtcwTrigger, true},
        Made{R"("classname" "script_mover" "scriptname" "a")", 0, true},
        Made{R"("classname" "script_mover" "scriptname" "a" "spawnflags" "3")", gc::kRtcwSolid,
             false},
        Made{R"("classname" "func_static")", kAll, true}}) {
    Lane t({m.keys});
    CHECK_MSG(t.pane(1).r.contents == m.contents, m.keys);
    CHECK_MSG(t.pane(1).r.linked == m.there, m.keys);
    sv::rtcw_use_entity(*t.r, sv::kRtcwSpFirstEntity + 1, 0);
    // A static brush used is there no more; what waited is there from now on.
    CHECK_MSG(t.pane(1).r.linked == (m.contents != kAll), m.keys);
  }
}

// The lane's bot map has rooms 256 wide, the first about the player: a pane in the first two, a
// locked and a plain door in the third and fourth.
TEST(characters_plan_no_way_through_what_stands) {
  const auto door = [](const char* keys) {
    return R"("classname" "func_door" )" + std::string(keys);
  };
  Lane t({kPane + R"("health" "20")", kPane + R"("spawnflags" "16")", "\"classname\" \"func_none\"",
          "\"classname\" \"func_none\"", door(R"("key" "-1")"), "\"classname\" \"func_none\"",
          "\"classname\" \"func_none\"", door("")});
  sv::RtcwBotWorld& w = t.r->campaign.worlds[0];
  w.aas = std::make_unique<ge::gen3::Aas>(rtcw_rooms::rooms());
  w.lib = std::make_unique<ge::gen3::BotLib>(ge::gen3::bot_lib(*w.aas, ge::gen3::bot_settings()));
  const auto shut = [&](size_t area) { return bool(w.lib->routes.disabled[area]); };
  t.r->campaign.barred.clear();
  t.pass(50);
  CHECK(shut(1) && !shut(2) && shut(3) && !shut(4));
  t.fire(gc::kRtcwWeaponMauser);
  t.pass(50);
  CHECK(!shut(1) && shut(3));
  for (sv::RtcwDoorPart& d : t.r->door_parts.parts) d.key = sv::kRtcwDoorKeyNone;
  t.pass(50);
  CHECK(!shut(3) && t.r->campaign.barred.empty());
}
