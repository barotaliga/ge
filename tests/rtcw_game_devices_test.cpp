// Things a map sets going (games/rtcw/server/rtcw_game_devices.hpp): turning brushes, a rocket
// launcher in the wall, and what hangs on a scripted mover.
//
// ge:summary Tests: Return to Castle Wolfenstein's turning brushes, wall rockets, emitters, trails
// ge:keywords test rtcw func_rotating shooter_rocket misc_tagemitter misc_firetrails
// ge:skill shooter testing
#include <algorithm>
#include <cmath>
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

}  // namespace

TEST(a_turning_brush_spins_from_the_start_or_once_used) {
  Yard y({R"("classname" "func_rotating" "model" "*1" "origin" "0 300 100" "spawnflags" "1"
             "speed" "200")",
          R"("classname" "func_rotating" "model" "*1" "origin" "0 600 100" "spawnflags" "6")"});
  const float before = y.thing(1).r.angles.y;
  y.pass(500);
  CHECK(std::fabs(y.thing(1).r.angles.y - before - 100) < 0.1f);
  CHECK(!y.thing(2).r.linked);  // hidden until it is used
  y.use(2);
  CHECK(y.thing(2).r.linked);
  const float rolled = y.thing(2).r.angles.z;
  y.pass(100);
  y.pass(500);
  CHECK(y.thing(2).r.angles.z > rolled + 49 && y.thing(2).r.angles.y == 0);
}

TEST(a_launcher_in_the_wall_sends_a_rocket_at_what_it_names) {
  Yard y({R"("classname" "shooter_rocket" "origin" "400 0 60" "target" "mark" "random" "0.01")",
          R"("classname" "info_notnull" "origin" "400 900 0" "targetname" "mark")"});
  y.pass(600);
  y.use(1);
  CHECK(y.r->missiles.size() == 1);
  const sv::RtcwMissileInAir m = y.r->missiles.at(0);
  const auto& rocket = y.r->game.ents[size_t(m.entity)].s;
  CHECK(m.shooter == Yard::number(1) && m.load.speed == 1300);
  CHECK(rocket.pos.delta[1] > 1290 && std::fabs(rocket.pos.delta[0]) < 5);
  CHECK(y.thing(1).s.events[0] == gc::kRtcwSpEventFire);
  y.pass(2000);
  CHECK(y.r->missiles.empty() || y.r->missiles.at(0).burst_at >= 0);
}

TEST(a_mortar_lobs_its_round_to_peak_at_what_it_names) {
  Yard y({R"("classname" "shooter_mortar" "origin" "400 0 60" "target" "mark" "random" "0.01"
             "spawnflags" "3")",
          R"("classname" "info_notnull" "origin" "700 100 460" "targetname" "mark")",
          R"("classname" "shooter_mortar" "origin" "400 0 60" "target" "level")",
          R"("classname" "info_notnull" "origin" "700 100 60" "targetname" "level")"});
  y.pass(600);
  y.use(1);
  y.use(3);  // no way up to its mark: nothing
  CHECK(y.r->missiles.size() == 1);
  const sv::RtcwMissileInAir m = y.r->missiles.at(0);
  const auto& path = y.r->game.ents[size_t(m.entity)].s.pos;
  CHECK(path.kind == gc::kRtcwTrGravity && m.shooter == Yard::number(1));
  // 400 up under a pull of 800 is a second's flight.
  CHECK(std::fabs(path.delta[0] - 300) <= 1 && std::fabs(path.delta[1] - 100) <= 1);
  CHECK(std::fabs(path.delta[2] - 800) <= 1);
  CHECK(y.thing(1).s.events[0] == gc::kRtcwSpEventFire);
  const auto shows = [](const sv::RtcwEnt& e) {
    return e.r.linked && e.s.density == 3 && e.s.type > sv::kRtcwSpEventMortar;
  };
  CHECK(std::count_if(y.r->game.ents.begin(), y.r->game.ents.end(), shows) == 1);
}

TEST(an_emitter_rides_the_mover_it_names_and_a_use_turns_it_on) {
  Yard y({R"("classname" "script_mover" "scriptname" "tank" "targetname" "tank" "model" "*1"
             "origin" "100 200 60")",
          R"("classname" "misc_tagemitter" "target" "tank" "targetname" "smoke" "tag" "tag_a")"});
  y.pass(200);
  const std::string pair =
      std::to_string(Yard::number(2)) + " " + std::to_string(Yard::number(1)) + " tag_a";
  CHECK(y.r->texts[size_t(sv::kRtcwSpTextAttached + 1)] == pair);
  CHECK(!y.thing(2).r.linked && (y.thing(2).s.flags & sv::kRtcwFlagAttached) != 0);
  sv::rtcw_use_named(*y.r, "smoke", -1, -1);
  CHECK(y.thing(2).r.linked && y.thing(2).s.type == sv::kRtcwTypeEmitter);
  y.thing(1).s.pos.base[0] = 500;
  y.pass(50);
  CHECK(y.thing(2).r.origin.x == 500);
  sv::rtcw_use_named(*y.r, "smoke", -1, -1);
  CHECK(y.thing(2).s.type == 0);
}

TEST(a_plane_s_two_trails_burn_until_a_use_puts_both_out) {
  Yard y({R"("classname" "script_mover" "scriptname" "plane" "targetname" "plane" "model" "*1"
             "origin" "100 200 60")",
          R"("classname" "misc_firetrails" "target" "plane" "targetname" "trails")"});
  y.pass(200);
  const auto burning = [&] {
    return std::count_if(y.r->game.ents.begin(), y.r->game.ents.end(), [](const sv::RtcwEnt& e) {
      return e.r.linked && e.s.type == sv::kRtcwTypeFireTrail && e.s.model > 0;
    });
  };
  CHECK(burning() == 2);
  CHECK(y.r->texts[size_t(sv::kRtcwSpTextAttached + 2)].ends_with("tag_engine2"));
  sv::rtcw_use_named(*y.r, "trails", -1, -1);
  CHECK(burning() == 0);
  sv::rtcw_use_named(*y.r, "trails", -1, -1);
  CHECK(burning() == 2);
}

TEST(a_level_script_hangs_a_part_on_a_thing_that_carries_it_along) {
  Yard y({R"("classname" "script_mover" "scriptname" "truck" "targetname" "truck" "model" "*1"
             "origin" "100 200 60")",
          R"("classname" "script_mover" "scriptname" "wheel" "targetname" "wheel" "model" "*1"
             "origin" "0 -500 60" "angles" "0 45 0")"},
         "truck\n{\n}\nwheel\n{\nspawn\n{\nattachtotag truck tag_w1\n}\n}\n");
  y.pass(200);
  const std::string pair =
      std::to_string(Yard::number(2)) + " " + std::to_string(Yard::number(1)) + " tag_w";
  CHECK(y.r->texts[size_t(sv::kRtcwSpTextAttached + 1)] == pair + "1");
  sv::RtcwEnt& wheel = y.thing(2);
  CHECK((wheel.s.flags & sv::kRtcwFlagAttached) != 0 && wheel.r.angles.y == 0);
  CHECK(wheel.r.origin.x == 100 && wheel.r.origin.y == 200 && wheel.r.linked);
  y.thing(1).s.pos.base[0] = 500;
  y.pass(50);
  CHECK(wheel.r.origin.x == 500);
  // Hung elsewhere it leaves the first place.
  sv::rtcw_hang(*y.r, Yard::number(2), Yard::number(1), "tag_w2");
  CHECK(y.r->hung.size() == 1);
}
