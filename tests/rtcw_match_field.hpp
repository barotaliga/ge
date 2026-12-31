// Two players on a wide floor in a multiplayer match of Return to Castle Wolfenstein, for the tests
// of what a match does. The map's brush model 1 is a box 200 units ahead of the middle, and a roof
// covers the far end.
//
// ge:summary Test helper: Return to Castle Wolfenstein's match on a floor, two players, its words
// ge:keywords test fixture rtcw match field two-players brush-floor heard-lines
// ge:skill shooter testing
#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_classes.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_bodies.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_arms.hpp"

namespace rtcw_test {

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

struct RtcwMatchField {
  br::Map map;
  std::unique_ptr<br::BrushTracer> tracer;
  std::unique_ptr<sv::RtcwGameRules> rules = std::make_unique<sv::RtcwGameRules>();
  std::vector<sv::RtcwClientText> heard;
  int32_t now = 1000;

  struct Block {
    sh::Vec3f lo, hi;
  };

  // `setup` changes the settings the level starts with; `blocks` stand on the floor besides.
  RtcwMatchField(std::string_view entities, std::string_view first, std::string_view second,
                 const std::function<void(sv::RtcwRulesSettings&)>& setup = {},
                 const std::vector<Block>& blocks = {}) {
    br::BrushWorld world;
    world.models.resize(2);
    const auto box = [&](size_t model, sh::Vec3f lo, sh::Vec3f hi) {
      const float a[3] = {lo.x, lo.y, lo.z}, b[3] = {hi.x, hi.y, hi.z};
      world.models[model].push_back(br::box_brush(a, b));
    };
    box(0, {-3000, -3000, -64}, {3000, 3000, 0});
    box(0, {1500, -3000, 500}, {3000, 3000, 520});
    for (const Block& b : blocks) box(0, b.lo, b.hi);
    box(1, {150, -100, 0}, {250, 100, 100});
    std::string fault;
    CHECK_MSG(br::parse_entities(entities, &world.entities, &fault), fault);
    world.entities.erase(world.entities.begin());  // the world itself is written on its own
    std::vector<uint8_t> file;
    CHECK_MSG(br::write_brush_world(world, &file, &fault, br::Family::v46), fault);
    CHECK_MSG(br::read_bsp(file, &map, &fault), fault);
    tracer = std::make_unique<br::BrushTracer>(map);
    rules->set.release = gc::RtcwRelease::kMulti;
    rules->set.game_type = gc::kRtcwGameObjective;
    rules->set.max_clients = 2;
    if (setup) setup(rules->set);
    CHECK(sv::rtcw_rules_start(*rules, entities, sv::rtcw_brush_collide(*tracer), now, 3));
    join(0, "Otto", first);
    join(1, "Karl", second);
  }

  void join(int slot, const std::string& name, std::string_view side) {
    CHECK(sv::rtcw_rules_connect(*rules, slot, "\\name\\" + name, true).empty());
    sv::rtcw_rules_begin(*rules, slot);
    sv::rtcw_rules_typed(*rules, slot, {"team", side, "0", "0", "0", "0", "0"});
    player(slot).powerups[gc::kRtcwPowerInvulnerable] = 0;
    player(slot).view_height = int32_t(player(slot).stand_view_height);  // as its first move sets
    sv::rtcw_show_player(*rules, slot, true);
  }
  // The level started again in place, as the server does when the rules ask for it.
  void restart(std::string_view entities) {
    CHECK(sv::rtcw_rules_start(*rules, entities, sv::rtcw_brush_collide(*tracer), now, 4));
    for (int slot = 0; slot < 2; ++slot) {
      CHECK(sv::rtcw_rules_connect(*rules, slot, rules->seats[size_t(slot)].info, false).empty());
      sv::rtcw_rules_begin(*rules, slot);
    }
  }
  void types(int slot, const std::vector<std::string_view>& words) {
    rules->out.clear();
    sv::rtcw_rules_typed(*rules, slot, words);
    keep();
  }
  gc::RtcwPlayerState& player(int slot) { return rules->game.clients[size_t(slot)]; }
  int32_t score(int slot) { return player(slot).persistant[sv::kRtcwKeptScore]; }
  void stand(int slot, float x, float y, float z = 24) {
    float(&o)[3] = player(slot).origin;
    o[0] = x;
    o[1] = y;
    o[2] = z;
    sv::rtcw_show_player(*rules, slot, true);
  }
  void fire(int slot, int32_t weapon, float pitch, float yaw = 0) {
    player(slot).weapon = weapon;
    player(slot).view_angles[0] = pitch;
    player(slot).view_angles[1] = yaw;
    sv::rtcw_match_fire(*rules, slot);
    keep();
  }
  void keep() { heard.insert(heard.end(), rules->out.begin(), rules->out.end()); }
  void frames(int32_t ms) {
    for (const int32_t until = now + ms; now < until;) {
      rules->out.clear();
      sv::rtcw_rules_frame(*rules, now += 50);
      keep();
    }
  }
  bool told(int client, std::string_view words) const {
    for (const sv::RtcwClientText& t : heard)
      if (t.client == client && t.text.find(words) != std::string::npos) return true;
    return false;
  }
};

}  // namespace rtcw_test
