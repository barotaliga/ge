// Moving brushes as seen and heard (rtcw/server/rtcw_game_movers.hpp): the model in a brush's
// place, its light and size, and what doors say as they open, shut and are found locked.
//
// ge:summary Tests: Return to Castle Wolfenstein's movers' looks and the noises its doors make
// ge:keywords test rtcw mover crushed model2 modelscale door-sound locked quiet kicked
// ge:skill shooter testing
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "brush/map.hpp"
#include "brush/read.hpp"
#include "brush/trace.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_movers.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"

namespace br = ge::brush;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;

namespace {

// A floor with the player at its start, and the things named, numbered from 1 as given; a thing
// with a model has the box of that number.
class Yard {
 public:
  explicit Yard(const std::vector<std::string>& things, const std::string& script = {},
                bool match = false) {
    br::BrushWorld world;
    world.models.resize(3);
    const float floor[2][3] = {{-2000, -2000, -32}, {2000, 2000, 0}};
    const float box[2][3] = {{-32, -8, -8}, {32, 8, 8}};
    world.models[0].push_back(br::box_brush(floor[0], floor[1]));
    world.models[1].push_back(br::box_brush(box[0], box[1]));
    const float deck[2][3] = {{-120, -80, -8}, {120, 80, 8}};
    world.models[2].push_back(br::box_brush(deck[0], deck[1]));
    std::string text =
        R"({"classname" "worldspawn"} {"classname" "info_player_start" "origin" "0 0 24"})";
    for (const std::string& thing : things) text += "{" + thing + "}";
    std::string why;
    std::vector<uint8_t> bytes;
    CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
    CHECK_MSG(br::read_bsp(bytes, &map_, &why), why);
    tracer_ = std::make_unique<br::BrushTracer>(map_);
    r->set.max_clients = 2;
    if (match) {
      r->set.release = ge::classic::RtcwRelease::kMulti;
      r->set.game_type = ge::classic::kRtcwGameObjective;
    }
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
  // The player lives a while, his keys up.
  void stand(int32_t ms) {
    for (const int32_t end = now_ + ms; now_ < end;) {
      pass(50);
      gc::RtcwCommand cmd;
      cmd.server_time = now_;
      sv::rtcw_rules_move(*r, 0, cmd);
    }
  }
  static int32_t number(int n) { return sv::kRtcwSpFirstEntity + n; }
  sv::RtcwEnt& thing(int n) { return r->game.ents[size_t(number(n))]; }
  // What thing `n` says now, by the files' names, first to last.
  std::string says(int n) {
    std::string out;
    const auto& s = thing(n).s;
    for (int32_t at = std::max(s.event_sequence - 4, 0); at < s.event_sequence; ++at)
      out += name_of(s.event_parms[size_t(at & 3)]) + " ";
    return out;
  }
  std::string name_of(int32_t sound) const {
    return sound == 0 ? "none" : r->texts[size_t(sv::kRtcwSpTextSounds) + size_t(sound)];
  }
  void open(int n, sv::RtcwDoorManner manner) { r->breaks.doors.push_back({number(n), 0, manner}); }
  void use(int n) { sv::rtcw_use_entity(*r, number(n), -1); }

  std::unique_ptr<sv::RtcwGameRules> r = std::make_unique<sv::RtcwGameRules>();

 private:
  br::Map map_;
  std::unique_ptr<br::BrushTracer> tracer_;
  int32_t now_ = 1000;
};

}  // namespace

TEST(a_mover_shows_the_model_the_light_and_the_size_its_map_gives_it) {
  Yard y({R"("classname" "script_mover" "scriptname" "truck" "model" "*1" "origin" "0 300 60"
             "model2" "models/truck.md3" "modelscale" "1.5" "light" "40" "color" "1 0.5 0")",
          R"("classname" "func_static" "model" "*1" "origin" "0 600 60")"});
  const auto& s = y.thing(1).s;
  CHECK(y.r->texts[size_t(sv::kRtcwSpTextModels + s.model2)] == "models/truck.md3");
  CHECK(s.density == sv::kRtcwMoverScaled && s.angles2[0] == 1.5f && s.angles2[2] == 1.5f);
  CHECK(s.constant_light == (255 | 127 << 8 | 10 << 24));
  CHECK(y.thing(2).s.model2 == 0 && y.thing(2).s.density == 0 && y.thing(2).s.constant_light == 0);
}

TEST(a_match_names_the_files_its_clients_play) {
  Yard y({R"("classname" "func_door" "model" "*1" "origin" "0 300 60" "type" "3" "angle" "0")",
          R"("classname" "trigger_hurt" "model" "*1" "origin" "0 600 60")",
          R"("classname" "trigger_hurt" "model" "*1" "origin" "0 800 60"
             "sound" "sound/multiplayer/hurt_barbwire.wav")"},
         {}, true);
  for (const char* file :
       {"sound/movers/doors/door3_open.wav", "sound/movers/doors/door3_endcq.wav",
        "sound/world/electro.wav", "sound/multiplayer/hurt_barbwire.wav"})
    CHECK_MSG(std::ranges::find(y.r->texts, file) != y.r->texts.end(), file);
  CHECK(std::ranges::find(y.r->texts, "door3_open") == y.r->texts.end());
}

TEST(a_door_says_when_it_sets_out_and_comes_to_its_end) {
  Yard y({R"("classname" "func_door" "model" "*1" "origin" "0 300 60" "type" "3" "angle" "0"
             "wait" "1" "speed" "100")",
          R"("classname" "func_door" "model" "*1" "origin" "0 600 60" "angle" "0")"});
  y.pass(4000);
  y.open(1, sv::RtcwDoorManner::kPlain);
  y.open(2, sv::RtcwDoorManner::kPlain);
  y.pass(100);
  CHECK(y.says(1) == "door3_open ");
  CHECK(y.name_of(y.thing(1).s.loop_sound) == "door3_loopo");
  y.pass(600);
  CHECK(y.says(1) == "door3_open door3_endo " && y.thing(1).s.loop_sound == 0);
  y.pass(1000);
  CHECK(y.name_of(y.thing(1).s.loop_sound) == "door3_loopc");
  y.pass(600);
  CHECK(y.says(1).ends_with("door3_close door3_endc ") && y.thing(1).s.loop_sound == 0);
  CHECK(y.says(2).empty());  // no type, no noise
  y.pass(1500);
  CHECK(y.says(1).empty());
}

TEST(a_swinging_door_is_quiet_when_used_softly_and_loud_when_kicked) {
  using Manner = sv::RtcwDoorManner;
  for (const auto& [manner, said] :
       {std::pair{Manner::kSoft, "door1_openq door1_endoq door1_closeq door1_endcq "},
        std::pair{Manner::kKicked, "door1_kicked door1_kickedend door1_close door1_endc "}}) {
    Yard y({R"("classname" "func_door_rotating" "model" "*1" "origin" "0 300 60" "type" "1"
               "speed" "200" "wait" "0.1")"});
    y.pass(4000);
    y.open(1, manner);
    y.pass(1000);
    CHECK_MSG(y.says(1) == said, y.says(1));
  }
}

TEST(a_door_that_starts_open_says_the_other_ways_words) {
  Yard y({R"("classname" "func_door" "model" "*1" "origin" "0 300 60" "type" "2" "angle" "0"
             "spawnflags" "1" "speed" "100")"});
  y.pass(4000);
  y.open(1, sv::RtcwDoorManner::kPlain);
  y.pass(100);
  CHECK(y.says(1) == "door2_close ");
}

TEST(a_locked_door_rattles_and_a_button_clicks) {
  Yard y({R"("classname" "func_door" "model" "*1" "origin" "0 300 60" "type" "2" "key" "-1")",
          R"("classname" "func_button" "model" "*1" "origin" "0 600 60" "angle" "0")"});
  y.open(1, sv::RtcwDoorManner::kPlain);
  y.pass(50);
  CHECK(y.says(1) == "door2_locked ");
  y.pass(4000);
  y.open(2, sv::RtcwDoorManner::kPlain);
  y.pass(50);
  CHECK(y.says(2) == "sound/movers/switches/butn2.wav ");
}

TEST(no_door_is_heard_opening_in_the_first_four_seconds) {
  Yard y({R"("classname" "func_door" "model" "*1" "origin" "0 300 60" "type" "2" "angle" "0")"});
  y.open(1, sv::RtcwDoorManner::kPlain);
  y.pass(50);
  CHECK(y.says(1).empty() && y.thing(1).s.loop_sound == 0);
}

TEST(what_a_script_leaves_to_say_reaches_the_clients_once) {
  Yard y({R"("classname" "script_mover" "scriptname" "truck" "model" "*1" "origin" "0 300 60")"});
  auto& scene = y.r->campaign.scene;
  const int32_t truck = y.number(1);
  scene.loops.push_back({truck, "sound/vehicles/idle.wav"});
  scene.words.emplace_back("mu_stop 500");
  scene.music = {"sound/music/a", "sound/music/b"};
  scene.stats = true;
  y.r->game.anims.sounds.push_back({truck, "sound/vehicles/horn.wav"});
  y.r->out.clear();
  y.pass(50);
  CHECK(y.name_of(y.thing(1).s.loop_sound) == "sound/vehicles/idle.wav");
  CHECK(y.says(1) == "sound/vehicles/horn.wav ");
  CHECK(y.r->out.size() == 1 && y.r->out[0].client == -1 && y.r->out[0].text == "mu_stop 500");
  CHECK(y.r->texts[size_t(sv::kRtcwSpTextNextTrack)] == "sound/music/b");
  CHECK(!scene.stats && scene.loops.empty() && scene.music.empty());
  scene.loops.push_back({truck, ""});
  y.pass(1500);
  CHECK(y.thing(1).s.loop_sound == 0 && y.says(1).empty() && y.r->out.size() == 1);
}

// A door over (`x`, 0) that comes down to the floor, with `more` of its own.
std::string falling_door(int x, const std::string& more) {
  return R"("classname" "func_door" "model" "*1" "angle" "-2" "lip" "-100" "speed" "400" "origin" ")" +
         std::to_string(x) + " 0 130\" " + more;
}

TEST(a_door_that_comes_down_on_the_player_hurts_and_turns_back) {
  const auto health = [](Yard& y) {
    return y.r->game.clients[0].stats[ge::classic::kRtcwStatHealth];
  };
  Yard y({falling_door(0, "")}), hard({falling_door(0, R"("dmg" "999")")}),
      soft({falling_door(0, R"("dmg" "0")")});
  const int32_t whole = health(y);
  for (Yard* one : {&y, &hard, &soft}) {
    one->pass(4000);
    one->open(1, sv::RtcwDoorManner::kPlain);
    one->pass(250);
  }
  CHECK_MSG(health(y) < whole && health(y) > whole - 10, std::to_string(health(y)));
  CHECK(y.r->door_parts.parts[0].state == sv::RtcwDoorState::kShutting);
  CHECK(health(hard) <= 0 && health(soft) == whole);
}

TEST(a_scripted_mover_stops_for_no_one) {
  Yard y({R"("classname" "script_mover" "scriptname" "lift" "model" "*1" "origin" "0 0 130"
             "spawnflags" "2")"});
  auto& path = y.thing(1).s.pos;
  path.kind = ge::classic::kRtcwTrLinear;
  path.time = y.r->game.level_time;
  path.delta[2] = -400;
  y.pass(500);
  CHECK(y.r->game.clients[0].stats[ge::classic::kRtcwStatHealth] <= 0);
}

// Each frame the script sets its mover at its path's place: by then it has carried its rider there.
TEST(a_scripted_mover_carries_who_stands_on_it) {
  Yard y({R"("classname" "script_mover" "scriptname" "lift" "model" "*1" "origin" "0 0 0")",
          R"("classname" "info_notnull" "targetname" "top" "origin" "0 100 100")"},
         "lift\n{\n spawn\n {\n  wait 500\n  gotomarker top 100 accel wait\n }\n}\n");
  gc::RtcwPlayerState& ps = y.r->game.clients[0];
  const float(&at)[3] = ps.origin;
  ps.origin[2] = 32.125f;
  ps.ground_entity = Yard::number(1);
  y.pass(300);
  CHECK(y.thing(1).r.origin.z == 0 && at[1] == 0);
  y.pass(5000);
  CHECK(y.thing(1).r.origin.z == 100 && y.thing(1).r.origin.y == 100);
  CHECK(std::fabs(at[1] - 100) < 0.1f && std::fabs(at[2] - 132.125f) < 0.25f);
}

TEST(an_item_under_a_door_is_gone) {
  Yard y({falling_door(300, ""), R"("classname" "item_health" "origin" "300 0 20")"});
  y.pass(4000);
  CHECK(y.r->items.all[0].there);
  y.open(1, sv::RtcwDoorManner::kPlain);
  y.pass(500);
  CHECK(!y.r->items.all[0].there);
}

// A car whose deck tilts to one side and to the other, half a second in.
const std::string kCar =
    R"("classname" "script_mover" "scriptname" "car" "model" "*2" "origin" "0 0 130"
       "spawnflags" "2")";
const std::string kTilts =
    "car\n{\n  spawn\n  {\n    wait 500\n    faceangles 0 0 12 1000 wait\n"
    "    faceangles 0 0 -12 1000 wait\n  }\n}\n";

TEST(a_floor_that_tilts_under_a_rider_carries_him) {
  // A body's foot is round: the rising side of the floor does not dig into it.
  Yard y({kCar}, kTilts);
  auto& body = y.r->game.clients[0];
  body.origin[1] = 40;
  body.origin[2] = 130 + 8 + 24 + 0.125f;
  float most = 0, least = 0;
  for (int i = 0; i < 60; ++i) {
    y.stand(50);
    most = std::max(most, y.thing(1).r.angles.z);
    least = std::min(least, y.thing(1).r.angles.z);
  }
  CHECK_MSG(most > 11.9f && least < -11.9f, std::to_string(most) + " " + std::to_string(least));
  CHECK_MSG(body.origin[2] > 140, std::to_string(body.origin[2]));
}

TEST(a_levels_scripts_go_on_while_it_is_saved_or_left) {
  Yard y({kCar}, kTilts);
  y.r->campaign.mission.leaving = sv::RtcwLeaving::kSave;
  y.r->campaign.mission.leave_at = y.r->game.level_time + 60000;
  y.pass(1200);
  CHECK_MSG(y.thing(1).r.angles.z > 5, std::to_string(y.thing(1).r.angles.z));
}
