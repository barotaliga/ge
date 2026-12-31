// The models that dress a level of Return to Castle Wolfenstein's campaign: what they show the
// clients, how they break, fall and leak.
//
// ge:summary Tests: Return to Castle Wolfenstein's decorations, statues, placed models and leaks
// ge:keywords rtcw props_decoration props_statue misc_gamemodel func_leaky decoration topple leak
// ge:skill shooter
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
#include "shooters_edge/games/rtcw/server/rtcw_game_dressing.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;

namespace {

constexpr int32_t kMover = 4;

// A bare floor and a cask 60 units ahead (model "*1"), the player at its middle, and one thing
// (entity `kThing`) with a crown it may name.
constexpr int32_t kThing = sv::kRtcwSpFirstEntity + 1, kNamed = kThing + 1;

struct Room {
  br::Map map;
  std::unique_ptr<br::BrushTracer> tracer;
  std::unique_ptr<sv::RtcwGameRules> r = std::make_unique<sv::RtcwGameRules>();
  int32_t now = 1000;

  explicit Room(const std::string& thing) {
    const float ground[2][3] = {{-512, -512, -16}, {512, 512, 0}};
    const float cask[2][3] = {{60, -30, 1}, {80, 30, 90}};
    br::BrushWorld world;
    world.models = {{br::box_brush(ground[0], ground[1])}, {br::box_brush(cask[0], cask[1])}};
    std::vector<uint8_t> file;
    std::string why;
    CHECK_MSG(br::write_brush_world(world, &file, &why, br::Family::v46), why);
    CHECK_MSG(br::read_bsp(file, &map, &why), why);
    tracer = std::make_unique<br::BrushTracer>(map);
    const std::string blocks =
        R"({ "classname" "worldspawn"} { "classname" "info_player_start" "origin" "0 0 24"} { )" +
        thing + R"(} { "classname" "corona" "targetname" "named" "origin" "0 300 50"})";
    r->set.max_clients = 1;
    CHECK_MSG(sv::rtcw_rules_start(*r, blocks, sv::rtcw_brush_collide(*tracer), now, 9), r->fault);
    CHECK(sv::rtcw_rules_connect(*r, 0, "\\name\\BJ", true).empty());
    sv::rtcw_rules_begin(*r, 0);
    r->campaign.gathering = false;
    r->game.clients[0].origin[2] = 24.125f;
  }

  // `frames` of 50 ms, the player walking ahead at `speed`.
  void go(int32_t frames, int8_t speed = 0) {
    for (int32_t f = 0; f < frames; ++f) {
      now += 50;
      gc::RtcwCommand cmd;
      cmd.server_time = now;
      cmd.forward_move = speed;
      if (speed != 0) sv::rtcw_rules_move(*r, 0, cmd);
      sv::rtcw_rules_frame(*r, now);
    }
  }
  bool hit(int32_t damage) {
    return sv::rtcw_break_harm(*r, kThing, 0, damage, gc::kRtcwDeathLuger);
  }
  void name_it() { sv::rtcw_use_entity(*r, kThing, 0); }
  const sv::RtcwEnt& thing() const { return r->game.ents[size_t(kThing)]; }
  bool lit() const { return r->game.ents[size_t(kNamed)].r.linked; }
  // The last thing told of `event`, null when none was.
  const sv::RtcwEnt* told(int32_t event) const {
    const sv::RtcwEnt* last = nullptr;
    for (const sv::RtcwTold& t : r->told) {
      const sv::RtcwEnt& e = r->game.ents[size_t(t.entity)];
      if (t.heard && e.s.type == sv::kRtcwTypeEvents + event) last = &e;
    }
    return last;
  }
  int32_t health() const { return r->game.clients[0].stats[gc::kRtcwStatHealth]; }
};

}  // namespace

TEST(a_flag_waves_from_the_start_and_round_again) {
  Room room(R"("classname" "props_decoration" "origin" "200 0 40" "spawnflags" "100" "frames" "5"
               "startonframe" "3" "loop" "2" "model2" "models/flag.md3" "noise" "flap.wav")");
  CHECK(room.thing().r.linked && room.thing().r.contents == 0);
  CHECK(room.thing().s.model != 0 && room.thing().s.loop_sound != 0);
  CHECK(room.thing().s.frame == 3);
  room.go(2);
  CHECK(room.thing().s.frame == 5);
  room.go(1);
  CHECK(room.thing().s.frame == 2);
  CHECK(!sv::rtcw_dressing_frail(*room.r, kThing));
}

TEST(a_radio_breaks_into_metal_uses_what_it_names_and_is_gone) {
  Room room(R"("classname" "props_decoration" "origin" "200 0 0" "spawnflags" "2" "health" "20"
               "type" "metal" "count" "7" "wide" "32" "high" "24" "target" "named")");
  CHECK(room.thing().s.type == kMover && room.thing().r.contents == gc::kRtcwSolid);
  CHECK(room.thing().r.maxs.x == 16 && room.thing().r.maxs.z == 24);
  CHECK(sv::rtcw_break_frail(*room.r, kThing) && room.lit());
  CHECK(room.hit(15));
  CHECK(room.thing().r.linked && room.told(sv::kRtcwSpEventShards) == nullptr);
  CHECK(room.hit(15));
  CHECK(!room.thing().r.linked && !room.lit());
  const sv::RtcwEnt* pieces = room.told(sv::kRtcwSpEventShards);
  CHECK(pieces != nullptr && pieces->s.density == int32_t(sv::RtcwStuff::kMetal) &&
        pieces->s.frame == 7);
  CHECK(!room.hit(15));
}

TEST(a_decoration_named_is_shown_hidden_and_shown) {
  Room room(R"("classname" "props_decoration" "origin" "200 0 0" "spawnflags" "1" "health" "20"
               "targetname" "box")");
  CHECK(!room.thing().r.linked);
  room.name_it();
  CHECK(room.thing().r.linked);
  room.name_it();
  CHECK(!room.thing().r.linked);
}

TEST(a_decoration_that_moves_when_broken_stops_at_its_last_frame) {
  Room room(R"("classname" "props_decoration" "origin" "200 0 0" "spawnflags" "4" "health" "5"
               "frames" "3")");
  room.go(4);
  CHECK(room.thing().s.frame == 0);
  room.hit(9);
  room.go(9);
  CHECK(room.thing().s.frame == 3 && room.thing().r.linked && room.thing().r.contents == 0);
}

TEST(a_suit_of_armour_walked_into_comes_down_on_who_stands_before_it) {
  Room room(R"("classname" "props_statue" "origin" "50 0 0" "angle" "180" "spawnflags" "5"
               "frames" "39" "delay" "0.5" "dmg" "2" "high" "115" "wide" "32" "health" "15"
               "noise" "armour.wav")");
  room.go(8, 127);
  CHECK(room.thing().r.contents == 0 && room.r->dressings.broken == 1);
  auto& ps = room.r->game.clients[0];
  ps.origin[0] = 0;  // back in front of it, standing
  for (float& v : ps.velocity) v = 0;
  const int32_t before = room.health();
  room.go(5);
  CHECK(room.health() == before);  // still well above
  room.go(12);
  CHECK_MSG(room.health() < before, std::to_string(room.health()));
  CHECK(ps.velocity[0] < 0);
  room.go(40);
  CHECK(room.thing().s.frame == 39 && room.thing().r.linked);
}

TEST(a_marker_stands_on_the_floor_unless_it_hangs) {
  Room room(R"("classname" "ai_marker" "targetname" "post" "origin" "200 0 70")");
  CHECK(std::fabs(room.thing().r.origin.z - 24.125f) < 0.01f);
  CHECK(room.r->game.sp[size_t(kThing)].origin[2] == room.thing().r.origin.z);
  Room high(R"("classname" "ai_marker" "targetname" "post" "origin" "200 0 70" "spawnflags" "1")");
  CHECK(high.thing().r.origin.z == 70);
}

TEST(a_tree_stands_at_its_own_size_with_its_trunk_in_the_way) {
  Room room(R"("classname" "misc_gamemodel" "origin" "100 0 0" "model" "models/tree.md3"
               "modelscale" "1.5" "trunk" "24" "spawnflags" "1")");
  CHECK(room.thing().s.type == sv::kRtcwTypePlacedModel && room.thing().s.model != 0);
  CHECK(room.thing().s.angles2[0] == 1.5f && room.thing().s.angles2[2] == 1.5f);
  CHECK(room.thing().s.apos.kind == 1 && room.thing().r.maxs.z == 256);
  room.go(30, 127);
  const float reached = room.r->game.clients[0].origin[0];
  CHECK_MSG(reached > 40 && reached < 100 - 12, std::to_string(reached));
}

TEST(a_cask_leaks_where_a_round_meets_it_so_many_times) {
  Room room(R"("classname" "func_leaky" "model" "*1" "type" "4" "leakcount" "1" "leaktime" "3")");
  sv::RtcwTrace met;
  met.entity = kThing;
  met.end = {60.0f, 2.5f, 40.0f};
  met.normal = {-1, 0, 0};
  sv::rtcw_dressing_shot(*room.r, met);
  const sv::RtcwEnt* leak = room.told(sv::kRtcwSpEventLeak);
  CHECK(leak != nullptr && leak->s.team == 4 && leak->s.time == 3000 && leak->s.density == 30);
  CHECK(leak->s.origin[1] == 2.5f && leak->s.origin2[0] == -1);
  room.go(30);
  sv::rtcw_dressing_shot(*room.r, met);
  CHECK(room.told(sv::kRtcwSpEventLeak) == nullptr);
}

TEST(an_effect_spot_belongs_to_the_character_of_its_name_once_it_is_in) {
  Room room(R"("classname" "ai_effect" "ainame" "player" "origin" "10 20 30")");
  CHECK(!room.thing().r.linked);
  room.go(1);
  CHECK(room.thing().r.linked && room.thing().s.type == sv::kRtcwTypeCastEffect);
  CHECK((room.thing().r.sv_flags & sv::kRtcwSvBroadcast) != 0);
  CHECK(room.r->dressings.spots.empty());
}

TEST(a_marker_for_characters_stands_on_the_floor_unless_it_hangs) {
  const std::string marker = R"("classname" "ai_marker" "targetname" "spot" "origin" "200 0 90")";
  const Room stands(marker), hangs(marker + R"( "spawnflags" "1")");
  CHECK_MSG(std::fabs(stands.thing().r.origin.z - 24) < 0.5f,
            std::to_string(stands.thing().r.origin.z));
  CHECK(hangs.thing().r.origin.z == 90);
}
