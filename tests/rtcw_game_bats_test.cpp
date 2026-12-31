// Bats along a path and the gates that send spirits (games/rtcw/server/rtcw_game_bats.hpp).
//
// ge:summary Tests: Return to Castle Wolfenstein's bats about their leader, and the spirits' gates
// ge:keywords test rtcw func_bats bat path_corner spirit heinrich
// ge:skill shooter testing
#include <algorithm>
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
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

namespace {

// A floor with the player at its start, and the things named, numbered from 1 as given; a thing
// with a model has the box of that number.
class Yard {
 public:
  explicit Yard(const std::vector<std::string>& things, const std::string& script = {}) {
    br::BrushWorld world;
    world.models.resize(2);
    const float floor[2][3] = {{-2000, -2000, -32}, {2000, 2000, 0}};
    const float box[2][3] = {{-32, -8, -8}, {32, 8, 8}};
    world.models[0].push_back(br::box_brush(floor[0], floor[1]));
    world.models[1].push_back(br::box_brush(box[0], box[1]));
    std::string text =
        R"({ "classname" "worldspawn"} { "classname" "info_player_start" "origin" "0 0 24"})";
    for (const std::string& thing : things) text += " { " + thing + "}";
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
  static int32_t number(int n) { return sv::kRtcwSpFirstEntity + n; }
  sv::RtcwEnt& thing(int n) { return r->game.ents[size_t(number(n))]; }
  void use(int n) { sv::rtcw_use_entity(*r, number(n), -1); }

  std::unique_ptr<sv::RtcwGameRules> r = std::make_unique<sv::RtcwGameRules>();

 private:
  br::Map map_;
  std::unique_ptr<br::BrushTracer> tracer_;
  int32_t now_ = 1000;
};

std::vector<const sv::RtcwEnt*> bats(const Yard& y) {
  std::vector<const sv::RtcwEnt*> out;
  for (const sv::RtcwEnt& e : y.r->game.ents)
    if (e.r.linked && e.s.type == sv::kRtcwTypeBat) out.push_back(&e);
  return out;
}

std::string corner(const std::string& name, const std::string& next, const std::string& at) {
  return R"("classname" "path_corner" "speed" "200" "targetname" ")" + name + R"(" "target" ")" +
         next + R"(" "origin" ")" + at + "\"";
}

}  // namespace

TEST(bats_follow_a_path_round_and_use_what_its_corners_name) {
  Yard y({R"("classname" "func_bats" "target" "a" "count" "3" "targetname" "swarm")",
          corner("a", "b", "0 0 200"), corner("b", "c", "400 0 200"),
          corner("c", "a", "400 400 200"),
          R"("classname" "func_static" "model" "*1" "origin" "0 900 60" "targetname" "c")"});
  y.pass(200);
  CHECK(bats(y).empty());
  y.use(1);
  CHECK(bats(y).size() == 3);
  CHECK(!y.thing(5).r.linked);  // the leader sets out from b, which names it
  for (const sv::RtcwEnt* bat : bats(y)) CHECK(sh::length(bat->r.origin) < 240);
  y.pass(1900);
  // They trail the leader, which is nearly at c.
  for (const sv::RtcwEnt* bat : bats(y)) CHECK(bat->r.origin.x > 150 && bat->r.origin.y > 20);
  y.pass(8000);
  CHECK(bats(y).size() == 3);  // round and round
  y.use(1);
  y.pass(50);
  CHECK(bats(y).empty());
  y.use(1);
  y.pass(50);
  CHECK(bats(y).empty());
}

TEST(bats_go_as_the_leader_turns_for_a_corner_that_leads_nowhere) {
  Yard y({R"("classname" "func_bats" "target" "a" "count" "2")", corner("a", "b", "0 0 200"),
          corner("b", "c", "200 0 200"), corner("c", "d", "200 200 200"),
          R"("classname" "path_corner" "targetname" "d" "origin" "0 200 200")"});
  y.pass(200);
  y.use(1);
  y.pass(900);
  CHECK(bats(y).size() == 2);
  y.pass(200);
  CHECK(bats(y).empty());
}

TEST(a_gate_sends_no_spirit_until_heinrich_fights) {
  Yard y({R"("classname" "func_bats" "spawnflags" "4" "target" "middle" "radius" "300" "wait" "1"
             "delay" "2" "origin" "-1500 0 100")",
          R"("classname" "info_notnull" "targetname" "middle" "origin" "1000 0 24")"});
  CHECK(y.thing(1).s.type == sv::kRtcwTypeSpiritGate && y.thing(1).s.time == 2000);
  const auto sent = [&] {
    const auto& told = y.thing(1).s.events;
    return std::find(std::begin(told), std::end(told), sv::kRtcwSpEventSpirit) != std::end(told);
  };
  y.pass(8000);
  CHECK(!sent());
  // Heinrich up and fighting.
  constexpr int32_t kHim = 5;
  sv::RtcwCampaignCast him;
  him.slot = kHim;
  him.name = "heinrich";
  y.r->campaign.casts.push_back(him);
  y.r->game.clients[kHim].stats[gc::kRtcwStatHealth] = 500;
  y.r->game.clients[kHim].ai_state = gc::kRtcwCombat;
  const auto gates = [&](int32_t ms) {
    bool any = false;
    for (int32_t gone = 0; gone < ms; gone += 50) {
      y.r->game.level_time += 50;
      sv::rtcw_swarms_frame(*y.r);
      any |= sent();
    }
    return any;
  };
  CHECK(!gates(8000));
  y.r->campaign.heinrich.spirits_loose = true;
  CHECK(gates(9000));
  // Inside the ring he is left alone.
  y.r->game.clients[0].origin[0] = 900;
  gates(5000);
  CHECK(!gates(8000));
}
