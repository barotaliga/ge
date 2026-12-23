// The fittings of Return to Castle Wolfenstein's campaign: lights and what their clients are told
// of them, alarm boxes with their lights, coils, jets of flame, dust, snow and the sky's scene.
//
// ge:summary Tests: Return to Castle Wolfenstein's lights, alarms, coils and snow
// ge:keywords rtcw corona dlight alarm_box shooter_tesla props_flamethrower skyportal test
// ge:skill shooter
#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "brush/map.hpp"
#include "brush/read.hpp"
#include "brush/trace.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"

namespace br = ge::brush;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;

namespace {

// A floor with the player on it looking along +x, and the blocks given, block n (from 1) being
// entity `kRtcwSpFirstEntity + n`; one that asks for "*1" is a box 60 units ahead.
class Hall {
 public:
  explicit Hall(const std::vector<std::string>& things) {
    br::BrushWorld world;
    const float floor[2][3] = {{-400, -400, -32}, {900, 400, 0}};
    const float box[2][3] = {{60, -20, 1}, {70, 20, 100}};
    world.models = {{br::box_brush(floor[0], floor[1])}, {br::box_brush(box[0], box[1])}};
    std::string text =
        R"({ "classname" "worldspawn"} { "classname" "info_player_start" "origin" "0 0 24"})";
    for (const std::string& t : things) text += " { " + t + "}";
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
  }

  void pass(int32_t ms) {
    for (const int32_t end = now_ + ms; now_ < end;) sv::rtcw_rules_frame(*r, now_ += 50);
  }
  void press() {
    for (const int32_t buttons : {gc::kRtcwButtonActivate, 0}) {
      pass(50);
      gc::RtcwCommand cmd;
      cmd.server_time = now_;
      cmd.buttons = uint8_t(buttons);
      sv::rtcw_rules_move(*r, 0, cmd);
    }
  }
  void use(std::string_view name) { sv::rtcw_use_named(*r, name, -1, 0); }
  sv::RtcwEnt& ent(int n) {
    const int32_t at = sv::kRtcwSpFirstEntity + n;
    return r->game.ents[size_t(at)];
  }
  bool there(int n) { return ent(n).r.linked; }
  const std::string& text(int32_t n) { return r->texts[size_t(n)]; }
  int32_t told(int32_t event) {
    return int32_t(std::count_if(r->told.begin(), r->told.end(), [&](const sv::RtcwTold& t) {
      const sv::RtcwEnt& e = r->game.ents[size_t(t.entity)];
      return t.heard && e.s.type == sv::kRtcwTypeEvents + event;
    }));
  }

  std::unique_ptr<sv::RtcwGameRules> r = std::make_unique<sv::RtcwGameRules>();

 private:
  br::Map map_;
  std::unique_ptr<br::BrushTracer> tracer_;
  int32_t now_ = 1000;
};

const std::string kSwitchable = R"("targetname" "it" )";

}  // namespace

TEST(a_glow_holds_its_colour_and_size_and_comes_and_goes) {
  Hall h({kSwitchable + R"("classname" "corona" "_color" "1 0.5 0" "scale" "2")",
          R"("classname" "corona" "spawnflags" "1")"});
  CHECK(h.ent(1).s.type == sv::kRtcwTypeGlow);
  CHECK(h.ent(1).s.light_intensity == (255 | 127 << 8));
  CHECK(h.ent(1).s.density == 510);
  CHECK(h.there(1) && !h.there(2));
  CHECK(h.ent(2).s.light_intensity == 0xffffff);
  h.use("it");
  CHECK(!h.there(1));
  h.use("it");
  CHECK(h.there(1));
}

TEST(a_light_tells_its_levels_and_may_run_only_once) {
  Hall h({R"("classname" "dlight" "style" "4" "offset" "3" "atten" "2")",
          kSwitchable + R"("classname" "dlight" "stylestring" "mza" "spawnflags" "6")"});
  // Level `a` (dark) at letter 1 of "ma".
  CHECK(uint32_t(h.ent(1).s.constant_light) == 0xffffffu);
  CHECK(h.there(1) && !h.there(2));
  h.pass(100);
  CHECK(h.text(sv::kRtcwSpTextLights + 1) == "65 ma 1 0 2");
  CHECK(h.text(sv::kRtcwSpTextLights + 2) == "66 mza 0 0 0");
  // `m`: 12 letters up, 500 of a thousand, a quarter of it in the top byte.
  CHECK(uint32_t(h.ent(2).s.constant_light) >> 24 == 125u);
  h.use("it");
  CHECK(h.there(2));
  h.pass(150);
  CHECK(h.there(2));
  h.pass(50);
  CHECK(!h.there(2));
}

TEST(an_alarm_box_runs_its_lights_and_dies_of_a_shot) {
  const std::string box = R"("classname" "alarm_box" "model" "*1" "team" "a" )";
  Hall h({box + R"("target" "lamp" "noise" "siren.wav" "targetdeath" "it")",
          box + R"("target" "far" "origin" "500 0 0")",
          R"("classname" "dlight" "targetname" "lamp")",
          R"("classname" "dlight" "targetname" "far")", kSwitchable + R"("classname" "corona")"});
  h.pass(100);
  CHECK(!h.there(3) && !h.there(4));  // off: its lights are put out
  h.press();
  CHECK(h.ent(1).s.frame == 1);
  CHECK(h.ent(2).s.frame == 1);
  CHECK(h.there(3) && h.there(4));
  CHECK((h.ent(3).r.sv_flags & sv::kRtcwSvBroadcast) != 0);

  const int32_t at = sv::kRtcwSpFirstEntity + 1;
  CHECK(sv::rtcw_break_harm(*h.r, at, 0, 6, gc::kRtcwDeathKnife));
  CHECK(h.ent(1).s.frame == 1);
  CHECK(sv::rtcw_break_harm(*h.r, at, 0, 6, gc::kRtcwDeathKnife));
  CHECK(h.ent(1).s.frame == 2);
  CHECK(h.ent(2).s.frame == 0);
  CHECK(!h.there(3) && !h.there(4) && !h.there(5));
  h.press();
  CHECK(h.ent(1).s.frame == 2);  // wrecked for good
  CHECK(!sv::rtcw_break_harm(*h.r, at, 0, 6, gc::kRtcwDeathKnife));
}

TEST(a_coil_reaches_to_what_it_names_when_it_is_on) {
  Hall h({kSwitchable + R"("classname" "shooter_tesla" "target" "end" "sticktime" "0.25")",
          R"("classname" "shooter_tesla" "target" "end" "spawnflags" "3" "count" "5")",
          R"("classname" "info_notnull" "targetname" "end" "origin" "10 20 30")"});
  h.pass(100);
  CHECK(!h.there(1) && h.there(2));
  CHECK(h.ent(1).s.density == 2);
  CHECK(h.ent(1).s.time2 == 250);
  CHECK(h.ent(2).s.density == 5);
  CHECK(h.ent(2).s.time == 500);
  CHECK(h.ent(2).s.light_intensity == (51 | 153 << 8 | 255 << 16));
  h.use("it");
  CHECK(h.there(1));
  CHECK(h.ent(1).s.origin2[1] == 20.0f);
}

TEST(a_jet_burns_from_one_use_to_the_next) {
  Hall h({kSwitchable + R"("classname" "props_flamethrower" "target" "end")",
          R"("classname" "info_notnull" "targetname" "end" "origin" "0 50 0")"});
  const auto burns = [&] { return (h.ent(1).s.flags & sv::kRtcwFlagFiring) != 0; };
  h.pass(100);
  CHECK(h.there(1) && !burns());
  CHECK(h.ent(1).s.apos.base[1] == 90.0f);
  h.use("it");
  h.pass(100);
  CHECK(burns());
  h.pass(3000);
  CHECK(burns());
  h.use("it");
  CHECK(!burns());
  h.pass(200);
  CHECK(!burns());
}

TEST(the_sky_scene_snow_and_dust_are_told) {
  Hall h({R"("classname" "props_skyportal" "origin" "1 2 3" "fogcolor" "0 .5 1" "fogfar" "900")",
          R"("classname" "misc_snow64" "origin" "200 0 90" "health" "7")",
          kSwitchable + R"("classname" "props_dust" "spawnflags" "1" "origin" "5 6 7")"});
  CHECK(h.text(sv::kRtcwSpTextSkyScene) == "1.00 2.00 3.00 90.0 2 0.00 0.50 1.00 0 900");
  h.pass(100);
  const std::string& snow = h.text(sv::kRtcwSpTextParticles + 1);
  CHECK_MSG(snow.starts_with("2 200.00 0.00 90.00 200.00 0.00 0."), snow);
  CHECK_MSG(snow.ends_with(" 7 0 66"), snow);
  h.pass(300);
  CHECK(h.told(sv::kRtcwSpEventSnowOff) == 0);
  h.use("it");
  CHECK(h.told(sv::kRtcwSpEventDust) == 1);
}

TEST(a_stand_in_names_what_it_shows) {
  Hall h({R"("classname" "misc_vis_dummy" "target" "it")", kSwitchable + R"("classname" "corona")",
          R"("classname" "misc_vis_dummy")",
          R"("classname" "misc_vis_dummy_multiple" "targetname" "v")"});
  h.pass(1000);
  CHECK(h.ent(1).s.other_entity == sv::kRtcwSpFirstEntity + 2);
  CHECK((h.ent(1).r.sv_flags & sv::kRtcwSvVisDummy) != 0);
  // The second, naming nothing, never was.
  CHECK((h.ent(3).r.sv_flags & sv::kRtcwSvVisDummyMultiple) != 0);
}
