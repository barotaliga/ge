// Tests: the ground round a match's objective
// (games/shooters_edge/games/rtcw/client/rtcw_grounds.hpp). Its brush is found in a map among the
// others, touched by the player's box and not only their middle, and read about by the living and
// by whoever watches; the playback says its name.
//
// ge:summary Tests of Return to Castle Wolfenstein's "You are near ..." beside an objective
// ge:keywords rtcw objective-ground near-objective trigger-touch match-hud playback
// ge:skill shooter testing
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "rtcw_tape.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_grounds.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"

namespace {

namespace br = ge::bsp;
namespace cl = shooters_edge::client;
namespace gc = ge::classic;
using cl::kRtcwTextGrounds;

// Part 1 a door and part 2 the ground, both solid, cubes of 100 about 0; the ground's edge towards
// +x +y cut off.
br::Map two_parts() {
  br::Map map;
  map.models.resize(3);
  for (size_t m = 1; m < 3; ++m) {
    map.models[m].first_brush = uint32_t(map.brushes.size());
    map.models[m].brush_count = 1;
    const auto first = uint32_t(map.brush_sides.size());
    const auto side = [&](float x, float y, float z, float d) {
      map.brush_sides.push_back({.plane = uint32_t(map.planes.size())});
      map.planes.push_back({.n = {x, y, z}, .d = d});
    };
    for (const float way : {-1.0f, 1.0f}) {
      side(way, 0, 0, 100);
      side(0, way, 0, 100);
      side(0, 0, way, 100);
    }
    if (m == 2) side(.6f, .8f, 0, 100);
    map.brushes.push_back(
        {.first_side = first, .sides = uint32_t(map.brush_sides.size()) - first, .contents = 1});
  }
  map.entities.push_back({.pairs = {{"classname", "func_door"}, {"model", "*1"}}});
  map.entities.push_back({.pairs = {{"classname", "trigger_objective_info"}, {"model", "*2"}}});
  return map;
}

gc::RtcwEntityState ground() {
  gc::RtcwEntityState e;
  e.number = 90;
  e.type = cl::kRtcwTypeGround;
  e.model = 2;
  e.solid = 0xffffff;
  e.team = 3;
  return e;
}

gc::RtcwPlayerState standing(float x, float y) {
  gc::RtcwPlayerState ps;
  ps.origin[0] = x;
  ps.origin[1] = y;
  ps.stats[gc::kRtcwStatHealth] = 80;
  const float lo[3] = {-18, -18, -24}, hi[3] = {18, 18, 48};
  for (size_t k = 0; k < 3; ++k) ps.mins[k] = lo[k], ps.maxs[k] = hi[k];
  return ps;
}

// What the player reads about, by its name; empty: nothing.
std::string near(const std::vector<cl::RtcwGroundBrush>& all,
                 const std::vector<gc::RtcwEntityState>& told, const gc::RtcwPlayerState& ps) {
  std::vector<std::string> texts(size_t{kRtcwTextGrounds} + 4);
  texts.back() = "the Sea Wall";
  cl::RtcwGroundsTold grounds;
  grounds.take(all, told, texts);
  return std::string(grounds.near(ps).name);
}

}  // namespace

TEST(the_ground_is_the_brush_its_entity_names) {
  const std::vector<cl::RtcwGroundBrush> all = cl::rtcw_map_grounds(two_parts());
  CHECK(all.size() == 1 && all[0].model == 2 && all[0].area.sides.size() == 1);
  CHECK(all[0].area.mins.x == -100 && all[0].area.maxs.z == 100);
}

TEST(a_box_that_touches_it_is_near_and_one_past_an_edge_is_not) {
  const std::vector<cl::RtcwGroundBrush> all = cl::rtcw_map_grounds(two_parts());
  const std::vector<gc::RtcwEntityState> told = {ground()};
  CHECK(near(all, told, standing(0, 0)) == "the Sea Wall");
  CHECK(near(all, told, standing(-117, 0)) == "the Sea Wall");
  CHECK(near(all, told, standing(-119, 0)) == "");
  CHECK(near(all, told, standing(95, 95)) == "");  // the corner cut off
  CHECK(near(all, {}, standing(0, 0)) == "");
}

TEST(a_ground_told_anew_takes_its_new_name_and_one_no_longer_told_goes) {
  const std::vector<cl::RtcwGroundBrush> all = cl::rtcw_map_grounds(two_parts());
  std::vector<gc::RtcwEntityState> told = {ground()};
  std::vector<std::string> texts(size_t{kRtcwTextGrounds} + 4, "the Gate");
  cl::RtcwGroundsTold grounds;
  grounds.take(all, told, texts);
  grounds.take(all, told, texts);
  CHECK(grounds.near(standing(0, 0)).in && grounds.near(standing(0, 0)).name == "the Gate");
  texts.back() = "the Radar";
  grounds.take(all, told, texts);
  CHECK(grounds.near(standing(0, 0)).name == "the Radar");
  told.clear();
  grounds.take(all, told, texts);
  CHECK(!grounds.near(standing(0, 0)).in);
}

TEST(the_dead_read_nothing_and_those_who_watch_do) {
  const std::vector<cl::RtcwGroundBrush> all = cl::rtcw_map_grounds(two_parts());
  const std::vector<gc::RtcwEntityState> told = {ground()};
  gc::RtcwPlayerState ps = standing(0, 0);
  ps.move_type = gc::kRtcwMoveSpectator;
  CHECK(near(all, told, ps) == "the Sea Wall");
  ps.move_type = gc::kRtcwMoveIntermission;
  CHECK(near(all, told, ps) == "");
  ps.move_flags = gc::kRtcwFlagLimbo;
  CHECK(near(all, told, ps) == "the Sea Wall");
  ps.stats[gc::kRtcwStatHealth] = 0;
  CHECK(near(all, told, ps) == "");
}

TEST(a_match_says_which_objective_is_near) {
  auto map = std::make_shared<cl::RtcwPlayMap>();
  map->grounds = cl::rtcw_map_grounds(two_parts());
  cl::rtcw_play_map(map);
  rtcw_tape::Tape<shooters_edge::net::RtcwMpRecords> t(60);
  t.game.strings[size_t{kRtcwTextGrounds} + 3] = "the Sea Wall";
  t.now.player = standing(500, 0);
  t.now.entities = {ground()};
  t.begin();
  t.tick();
  t.now.player.origin[0] = 50;
  t.tick();
  t.now.player.origin[0] = 500;
  t.tick();
  rtcw_tape::Watch w(std::move(t.file));
  CHECK(w.next().hud.objective.empty());
  const cl::RtcwDemoView& near = w.next();
  CHECK(near.hud.objective == "You are near the Sea Wall\n");
  CHECK(near.hud.objective_since == near.time_ms);
  const cl::RtcwDemoView& gone = w.next();
  CHECK(gone.hud.objective_since < gone.time_ms);
  cl::rtcw_play_map(nullptr);
}
