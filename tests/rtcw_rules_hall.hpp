// A small single player level under its rules, its player and the things given to it, for the tests
// of what stands on a map.
//
// ge:summary Test fixture: Return to Castle Wolfenstein's rules over a floor with things on it
// ge:keywords rtcw rules fixture hall single-player entity
// ge:skill shooter testing
#pragma once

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
#include "shooters_edge/games/rtcw/server/rtcw_campaign_wake.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace rtcw_hall {

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;

struct Thing {
  std::string keys;
  bool solid = false;  // it has brushes: a box 100 units ahead of the player, or about it
  bool about = false;
  float ahead = 60;
};

// A floor with the player on it looking along +x, and the things given, thing n (from 1) being
// entity `kRtcwSpFirstEntity + n`.
class Hall {
 public:
  explicit Hall(const std::vector<Thing>& things, std::string_view cast_script = "") {
    br::BrushWorld world;
    world.models.resize(1);
    const float floor[2][3] = {{-400, -400, -32}, {900, 400, 0}};
    world.models[0].push_back(br::box_brush(floor[0], floor[1]));
    std::string text =
        R"({ "classname" "worldspawn"} { "classname" "info_player_start" "origin" "0 0 24"})";
    for (const Thing& t : things) {
      text += " { " + t.keys;
      if (t.solid) {
        text += " \"model\" \"*" + std::to_string(world.models.size()) + "\"";
        const float lo[3] = {t.about ? -50.0f : t.ahead, -40, 1};
        const float hi[3] = {t.about ? 50.0f : t.ahead + 10, 40, 100};
        world.models.push_back({br::box_brush(lo, hi)});
      }
      text += "}";
    }
    std::string why;
    std::vector<uint8_t> bytes;
    CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
    CHECK_MSG(br::read_bsp(bytes, &map_, &why), why);
    tracer_ = std::make_unique<br::BrushTracer>(map_);
    r->set.max_clients = 2;
    r->set.map_name = "hall";
    r->set.cast_script = cast_script;
    text_ = std::move(text);
    start(*r);
    CHECK(sv::rtcw_rules_connect(*r, 0, "\\name\\BJ", true).empty());
    sv::rtcw_rules_begin(*r, 0);
    r->campaign.gathering = false;  // under way: `anew` has it begin
    r->game.clients[0].origin[2] = 24.125f;
  }

  // The level started anew under `rules`, with nobody in it.
  void start(sv::RtcwGameRules& rules) const {
    const bool started =
        sv::rtcw_rules_start(rules, text_, sv::rtcw_brush_collide(*tracer_), 1000, 5);
    CHECK_MSG(started, rules.fault);
  }
  // The level started again under the same settings, its player in and nothing begun yet.
  void anew() {
    start(*r);
    now_ = 1000;
    CHECK(sv::rtcw_rules_connect(*r, 0, "\\name\\BJ", true).empty());
    sv::rtcw_rules_begin(*r, 0);
    r->game.clients[0].origin[2] = 24.125f;
  }
  void pass(int32_t ms) {
    for (const int32_t end = now_ + ms; now_ < end;) sv::rtcw_rules_frame(*r, now_ += 50);
  }
  // The player lives a while, standing still and looking along `yaw`, its buttons as given.
  void stand(int32_t ms, int32_t buttons = 0) {
    for (const int32_t end = now_ + ms; now_ < end;) {
      sv::rtcw_rules_frame(*r, now_ += 50);
      gc::RtcwCommand cmd;
      cmd.server_time = now_;
      cmd.buttons = uint8_t(buttons);
      cmd.angles[1] = (gc::rtcw_angle_to_short(yaw) - r->game.clients[0].delta_angles[1]) & 65535;
      sv::rtcw_rules_move(*r, 0, cmd);
    }
  }
  void press() {
    stand(50, gc::kRtcwButtonActivate);
    stand(50);
  }
  // The slot of the character `name` once it has joined.
  int32_t joined(std::string_view name) {
    pass(1000);
    const int32_t slot = sv::rtcw_campaign_slot_named(r->campaign, name);
    CHECK(slot > 0);
    return slot;
  }
  void use(std::string_view name, int32_t user = 0) { sv::rtcw_use_named(*r, name, -1, user); }
  sv::RtcwEnt& ent(int n) {
    const int32_t at = sv::kRtcwSpFirstEntity + n;
    return r->game.ents[size_t(at)];
  }
  bool there(int n) { return ent(n).r.linked; }
  int32_t& keys() { return r->game.clients[0].stats[gc::kRtcwStatKeys]; }
  int told(int32_t event) const {
    return int(std::count_if(r->told.begin(), r->told.end(), [&](const sv::RtcwTold& t) {
      return t.heard && r->game.ents[size_t(t.entity)].s.type == sv::kRtcwTypeEvents + event;
    }));
  }

  float yaw = 0;
  std::unique_ptr<sv::RtcwGameRules> r = std::make_unique<sv::RtcwGameRules>();

 private:
  br::Map map_;
  std::string text_;
  std::unique_ptr<br::BrushTracer> tracer_;
  int32_t now_ = 1000;
};

}  // namespace rtcw_hall
