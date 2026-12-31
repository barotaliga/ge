// Moving parts a shot uses or hurts (games/rtcw/server/rtcw_game_targets.hpp), in a row before the
// player: a button, a still brush, and scripted movers whose scripts hear what befell them.
//
// ge:summary Tests: Return to Castle Wolfenstein's shootable buttons, still brushes and movers
// ge:keywords test rtcw func_button func_static script_mover health shootable pain death
// ge:skill shooter testing
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;

namespace {

using Weapon = int32_t;

// A lane along +x with the player at its start and panes across it, 100 units apart from x 100;
// pane n (from 1) is brush model n, spawned with the keys given for it.
class Hall {
 public:
  explicit Hall(const std::vector<std::string>& panes, const std::string& script = {}) {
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
    r->set.entity_script = script;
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

  std::unique_ptr<sv::RtcwGameRules> r = std::make_unique<sv::RtcwGameRules>();

 private:
  br::Map map_;
  std::unique_ptr<br::BrushTracer> tracer_;
  int32_t now_ = 1000;
};

}  // namespace

TEST(a_shot_uses_a_button_that_has_health_and_no_other) {
  for (const bool health : {true, false}) {
    Hall t({std::string(R"("classname" "func_button" "angle" "0" "target" "hidden" )") +
                (health ? R"("health" "5")" : ""),
            R"("classname" "func_static" "targetname" "hidden")"});
    CHECK(sv::rtcw_is_target(*t.r, sv::kRtcwSpFirstEntity + 1) == health);
    CHECK(t.pane(2).r.linked);
    t.fire(gc::kRtcwWeaponMp40);
    t.pass(4000);
    CHECK(t.pane(2).r.linked == !health);
  }
}

TEST(a_shot_puts_a_still_brush_with_health_out_of_sight) {
  Hall t({R"("classname" "func_static" "health" "1")"});
  t.fire(gc::kRtcwWeaponMp40);
  CHECK(!t.pane(1).r.linked);
}

TEST(a_scripted_mover_tells_its_script_and_goes) {
  Hall t({R"("classname" "script_mover" "scriptname" "gate" "spawnflags" "2" "health" "50")",
          R"("classname" "func_static" "targetname" "first")",
          R"("classname" "func_static" "targetname" "last")"},
         "gate\n{\nspawn\n{\n}\npain\n{\nalertentity first\n}\ndeath\n{\nalertentity last\n}\n}\n");
  t.fire(gc::kRtcwWeaponMp40);
  t.pass(100);
  CHECK(t.pane(1).r.linked && t.r->targets.at(0).health < 50);
  CHECK(!t.pane(2).r.linked && t.pane(3).r.linked);
  t.fire(gc::kRtcwWeaponMp40, 9);
  t.pass(100);
  CHECK(!t.pane(1).r.linked && t.r->targets.empty());
  CHECK(!t.pane(3).r.linked);
}

TEST(a_mover_for_blasts_alone_shrugs_a_round_off) {
  Hall t({R"("classname" "script_mover" "scriptname" "gate" "spawnflags" "6" "health" "5")"});
  t.fire(gc::kRtcwWeaponMauser);
  CHECK(t.r->targets.at(0).health == 5);
  sv::rtcw_target_harm(*t.r, sv::kRtcwSpFirstEntity + 1, 0, 80, gc::kRtcwDeathGrenadeSplash);
  CHECK(t.r->targets.empty() && !t.pane(1).r.linked);
}
