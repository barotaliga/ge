// What a multiplayer map's script says of a match of Return to Castle Wolfenstein
// (rtcw_match_script.hpp).
//
// ge:summary Test: Return to Castle Wolfenstein's match by map script, its texts, waves and things
// ge:keywords test rtcw match map-script game_manager objective-status wave winner remove
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_match_script.hpp"

#include <string>
#include <string_view>

#include "check.hpp"
#include "gen3/text.hpp"
#include "rtcw_match_field.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_breaks.hpp"

namespace {

using rtcw_test::RtcwMatchField;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;

constexpr std::string_view kMap = R"({
"classname" "worldspawn"
}
{
"classname" "script_multiplayer"
"scriptname" "game_manager"
}
{
"classname" "team_CTF_redplayer"
"origin" "0 0 24"
}
{
"classname" "team_CTF_blueplayer"
"origin" "-500 0 24"
}
{
"classname" "team_CTF_blueplayer"
"scriptname" "other_mode"
"origin" "-900 0 24"
}
{
"classname" "team_WOLF_checkpoint"
"scriptname" "other_mode"
"origin" "300 300 0"
}
{
"classname" "func_explosive"
"model" "*1"
"targetname" "bridge"
"scriptname" "bridge"
}
)";

constexpr std::string_view kScript = R"(
game_manager
{
  spawn
  {
    wm_mapdescription "Hold the bridge."
    wm_axis_respawntime 40
    wm_allied_respawntime 20
    wm_set_round_timelimit 8
    wm_number_of_objectives 2
    wm_objective_axis_desc 1 "Primary Objective:**Hold it."
    wm_objective_short_allied_desc 1 "Take the bridge"
    wm_objective_image 1 "gfx/bridge.tga"
    wm_set_objective_status 1 0
    wm_set_objective_status 9 0
    wm_set_defending_team 0
    wm_setwinner 0
  }
  trigger axis_object_stolen
  {
    wm_set_objective_status 1 1
    wm_announce "It is gone!"
    trigger game_manager checkgame
  }
  trigger checkgame
  {
    wm_setwinner 1
    wm_endround
  }
}
bridge
{
  death
  {
    trigger game_manager checkgame
  }
}
other_mode
{
  spawn
  {
    remove
  }
}
)";

struct Match : RtcwMatchField {
  explicit Match(const std::function<void(sv::RtcwRulesSettings&)>& more = {})
      : RtcwMatchField(kMap, "r", "b", [&](sv::RtcwRulesSettings& set) {
          set.entity_script = kScript;
          if (more) more(set);
        }) {}
  std::string text(int32_t n, std::string_view key) const {
    return ge::gen3::info_get(rules->texts[size_t(n)], key);
  }
};

}  // namespace

TEST(the_script_tells_the_players_what_the_map_is_about) {
  struct Told {
    int32_t text;
    const char* key;
    const char* value;
  };
  constexpr Told kAll[] = {{15, "numobjectives", "2"},
                           {15, "defender", "0"},
                           {18, "axis_desc", "Primary Objective:**Hold it."},
                           {18, "short_allied_desc", "Take the bridge"},
                           {18, "image", "gfx/bridge.tga"},
                           {24, "status", "0"}};
  const Match m;
  for (const Told& t : kAll) CHECK_MSG(m.text(t.text, t.key) == t.value, std::string(t.key));
  CHECK(m.rules->texts[17] == "Hold the bridge." && sv::rtcw_match_winner(*m.rules) == 0);
}

TEST(an_order_that_makes_no_sense_is_left_out_and_said) {
  const Match m;
  CHECK(m.rules->printed.find("an objective's number must be 1 to 6") != std::string::npos);
}

TEST(the_waves_and_the_clock_are_the_maps_unless_the_server_has_its_own) {
  const Match m;
  CHECK(m.rules->match.wave_ms[0] == 40000);
  CHECK(m.rules->match.wave_ms[1] == 20000);
  CHECK(m.rules->match.round.limit_minutes == 8);
  const Match own([](sv::RtcwRulesSettings& set) {
    set.own_wave_s = {5, 0};
    set.own_time_limit = 3;
  });
  CHECK(own.rules->match.wave_ms[0] == 5000);
  CHECK(own.rules->match.wave_ms[1] == 20000);
  CHECK(own.rules->match.round.limit_minutes == 3);
}

TEST(what_happens_to_the_objective_is_told_and_answered) {
  Match m;
  m.rules->match.calls.push_back({"game_manager", "axis_object_stolen"});
  m.frames(50);
  CHECK(m.text(24, "status") == "1");
  CHECK(m.told(-1, "cp \"It is gone!\" 2"));
  CHECK(sv::rtcw_match_winner(*m.rules) == 1);
  CHECK(m.rules->match.round.ended);
}

TEST(an_objective_blown_by_its_ground_counts_for_the_side_that_blew_it) {
  Match m;
  sv::rtcw_use_named(*m.rules, "bridge", -1, 1);  // the ground dynamite went off on names it
  m.frames(50);
  CHECK(sv::rtcw_match_winner(*m.rules) == 1);
  CHECK(m.rules->match.round.ended);
}

TEST(a_removed_thing_is_no_part_of_the_match) {
  const Match m;
  CHECK(m.rules->match.flags.empty());
  int spots = 0;
  for (const sv::RtcwSpot& s : m.rules->spots) spots += s.class_name == "team_CTF_blueplayer";
  CHECK(spots == 1);
}

TEST(the_checkpoint_modes_have_a_script_of_their_own) {
  CHECK(sv::rtcw_match_script_file("mp_sub", gc::kRtcwGameObjective) == "maps/mp_sub.script");
  CHECK(sv::rtcw_match_script_file("mp_sub", gc::kRtcwGameStopwatch) == "maps/mp_sub.script");
  CHECK(sv::rtcw_match_script_file("mp_sub", gc::kRtcwGameCheckpoint) == "maps/mp_sub_cp.script");
}

// A lift, a crate that is hung on it, and what a script does with them in a match.
constexpr std::string_view kWorks = R"({
"classname" "worldspawn"
}
{
"classname" "team_CTF_redplayer"
"origin" "0 0 24"
}
{
"classname" "team_CTF_blueplayer"
"origin" "-500 0 24"
}
{
"classname" "path_corner"
"targetname" "top"
"origin" "0 0 300"
}
{
"classname" "script_mover"
"model" "*1"
"scriptname" "lift"
"spawnflags" "2"
"health" "100"
}
)";

// The script has to outlive the match, and to be there before the match begins.
struct WorksScript {
  std::string text;
};

struct Works : WorksScript, RtcwMatchField {
  explicit Works(const std::string& at_start)
      : WorksScript{"lift\n{\nspawn\n{\n" + at_start +
                    "}\nactivate player\n{\nwm_announce \"Used\"\n}\n"
                    "pain 60\n{\nwm_announce \"Hurt\"\n}\n}\n"},
        RtcwMatchField(kWorks, "r", "b",
                       [&](sv::RtcwRulesSettings& set) { set.entity_script = text; }) {}
  int32_t number() {
    for (const sv::RtcwSpEntity& e : rules->level.entities)
      if (e.spawn == sv::kRtcwSpawnScriptMover) return e.number;
    return 0;
  }
  sv::RtcwEnt& lift() { return rules->game.ents[size_t(number())]; }
};

TEST(a_maps_script_moves_turns_and_stops_its_things_in_a_match) {
  Works up("gotomarker top 200\n");
  up.frames(3000);
  CHECK(up.lift().r.origin.z > 250);
  Works halted("gotomarker top 100\nwait 400\nhalt\n");
  halted.frames(3000);
  CHECK(halted.lift().s.pos.duration == 0);
  CHECK(halted.lift().r.origin.z < 250);
  Works turned("faceangles 0 90 0 400\n");
  turned.frames(1000);
  CHECK(turned.lift().r.angles.y == 90);
  Works loud("playsound sound/hum.wav looping\n");
  loud.frames(200);
  CHECK(loud.lift().s.loop_sound != 0);
  Works quiet("playsound sound/hum.wav looping\nwait 200\nstopsound\n");
  quiet.frames(600);
  CHECK(quiet.lift().s.loop_sound == 0);
}

TEST(a_maps_script_hears_its_thing_used_and_hurt_in_a_match) {
  Works m("wait 50\n");
  m.frames(200);
  m.stand(0, 100, 0);
  gc::RtcwCommand cmd;
  cmd.weapon = static_cast<uint8_t>(m.player(0).weapon);
  cmd.server_time = m.now + 50;
  cmd.buttons = gc::kRtcwButtonActivate;
  sv::rtcw_rules_move(*m.rules, 0, cmd);
  m.frames(100);
  CHECK(m.told(-1, "Used"));
  sv::rtcw_break_harm(*m.rules, m.number(), 0, 30, gc::kRtcwDeathGrenadeSplash);
  m.frames(100);
  CHECK(!m.told(-1, "Hurt"));  // seventy left: not yet as low as the script asks
  sv::rtcw_break_harm(*m.rules, m.number(), 0, 30, gc::kRtcwDeathGrenadeSplash);
  m.frames(100);
  CHECK(m.told(-1, "Hurt"));
}

TEST(a_blast_takes_all_its_harm_from_a_thing_in_a_match) {
  Works m("wait 50\n");
  m.frames(200);
  m.rules->game.skill = 1;  // the campaign would let the player's own blast do three quarters
  sv::rtcw_break_harm(*m.rules, m.number(), 0, 41, gc::kRtcwDeathGrenadeSplash);
  m.frames(100);
  CHECK(m.told(-1, "Hurt"));
}
