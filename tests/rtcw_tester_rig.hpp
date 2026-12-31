// A floor made of boxes with the tester of Return to Castle Wolfenstein's campaign
// (games/rtcw/server/rtcw_tester.hpp) in it, played by the steps a test gives: what the tests of
// him share.
//
// ge:summary A level of boxes and entities played by Return to Castle Wolfenstein's tester
// ge:keywords rtcw tester rig level-of-boxes solo_player steps test
// ge:skill shooter bots testing
// ge:test tests/rtcw_tester_test.cpp
#pragma once

#include <algorithm>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_tester.hpp"

namespace rtcw_test {

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;
using sv::sb::WayGait;
using sv::sh::Vec3f;

struct Box {
  float x0, x1, y0, y1, z0, z1;
  int32_t contents = gc::kRtcwSolid;
  int32_t flags = 0;
};

inline br::WorldBrush brush(const Box& b) {
  const float lo[3] = {b.x0, b.y0, b.z0}, hi[3] = {b.x1, b.y1, b.z1};
  br::WorldBrush made = br::box_brush(lo, hi, b.contents);
  for (br::WorldSide& side : made.sides) side.flags = b.flags;
  return made;
}

// Walls 128 apart along +x to `far`, from `low` up.
inline std::vector<Box> between_walls(float far, float low, std::initializer_list<Box> more) {
  std::vector<Box> all = {{-116, far, -80, -64, low, 500},
                          {-116, far, 64, 80, low, 500},
                          {-116, -100, -64, 64, low, 500},
                          {far, far + 16, -80, 80, low, 500}};
  all.insert(all.end(), more);
  return all;
}

// The floor of a map file, which stays where it is while the rules move.
struct Ground {
  br::Map map;
  std::unique_ptr<br::BrushTracer> tracer;
};

// The world of `still`, a brush model for each of `moving` ("*1" the first), the entities of
// `things` and the cast's script, begun with the player at 0 0 24.
inline std::unique_ptr<sv::RtcwGameRules> level_of(Ground& ground, std::span<const Box> still,
                                                   std::span<const Box> moving,
                                                   std::string_view things,
                                                   std::string_view cast_script = "") {
  br::BrushWorld world;
  world.models.resize(1);
  for (const Box& b : still) world.models[0].push_back(brush(b));
  for (const Box& b : moving) world.models.push_back({brush(b)});
  std::string text = R"({ "classname" "worldspawn"}
{ "classname" "info_player_start" "origin" "0 0 24"} )";
  text += things;
  std::string why;
  std::vector<uint8_t> bytes;
  CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
  CHECK_MSG(br::read_bsp(bytes, &ground.map, &why), why);
  ground.tracer = std::make_unique<br::BrushTracer>(ground.map);
  auto r = std::make_unique<sv::RtcwGameRules>();
  r->set.max_clients = 2;
  r->set.map_name = "course";
  r->set.cast_script = cast_script;
  CHECK_MSG(sv::rtcw_rules_start(*r, text, sv::rtcw_brush_collide(*ground.tracer), 1000, 5),
            r->fault);
  CHECK(sv::rtcw_rules_connect(*r, 0, "\\name\\BJ\\cg_autoactivate\\1", true).empty());
  sv::rtcw_rules_begin(*r, 0);
  r->campaign.gathering = false;
  r->game.clients[0].origin[2] = 24.125f;
  sv::rtcw_rules_frame(*r, 1050);
  return r;
}

class Course {
 public:
  Course(std::span<const Box> still, std::span<const Box> moving, std::string_view things,
         std::string_view cast_script = "")
      : tester(level_of(ground_, still, moving, things, cast_script), nullptr) {
    tester.look(view);
    known_ = std::make_unique<sv::sb::SoloGround>(view.body);
  }

  // Whether the steps are played through within `ms`, he alive.
  bool plays(std::string_view steps, int32_t ms) {
    std::string why;
    plan_ = {};
    CHECK_MSG(sv::sb::solo_plan(steps, &plan_, &why), why);
    player = sv::sb::SoloPlayer(sv::rtcw_tester_habits());
    player.begin(&plan_);
    return goes_on(ms);
  }
  // The same steps, `ms` longer.
  bool goes_on(int32_t ms) {
    constexpr int kStep = sv::kRtcwTesterStepMs;
    for (int32_t t = 0; t < ms && !through(); t += kStep) {
      tester.look(view);
      tester.play(player.turn(view, *known_, float(kStep) * 0.001f), kStep);
    }
    return through() && health() > 0;
  }
  sv::sb::Way way(Vec3f to) {
    tester.look(view);
    const Vec3f wide{8, 8, 8};
    return known_->search.find(view.way, view.me.at, sv::sb::way_to_box(to - wide, to + wide),
                               view.me.health);
  }
  bool gets_to(Vec3f to, WayGait by) { return goes(way(to), by); }
  static bool goes(const sv::sb::Way& way, WayGait gait) {
    return std::ranges::find(way.steps, gait, &sv::sb::WayPace::gait) != way.steps.end();
  }
  // The first thing told of that is called `name` or sets off `name`.
  const sv::sb::SoloThing* thing(std::string_view name) {
    tester.look(view);
    for (const sv::sb::SoloThing& t : view.things)
      if (t.name == name || t.target == name) return &t;
    return nullptr;
  }
  sv::RtcwGameRules& r() { return tester.rules(); }
  gc::RtcwPlayerState& me() { return r().game.clients[0]; }
  int32_t health() { return me().stats[gc::kRtcwStatHealth]; }
  // The player at `at`.
  void stand(Vec3f at) {
    for (int i = 0; i < 3; ++i) me().origin[i] = at[i];
    r().game.ents[0].r.origin = at;
    ge::gen3::space_link(r().space, r().game.ents[0]);
  }
  void pass(int32_t ms) {
    for (int32_t t = 0; t < ms; t += 50) sv::rtcw_rules_frame(r(), r().game.level_time + 50);
  }

 private:
  // A plan ends with the way out, which a course has none of.
  [[nodiscard]] bool through() const { return player.step() + 1 >= plan_.steps.size(); }

  Ground ground_;  // before the tester, who plays on it

 public:
  sv::RtcwTester tester;
  sv::sb::SoloPlayer player;
  sv::sb::SoloView view;

 private:
  sv::sb::SoloPlan plan_;
  std::unique_ptr<sv::sb::SoloGround> known_;
};

}  // namespace rtcw_test
