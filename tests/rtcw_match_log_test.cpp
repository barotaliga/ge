// A multiplayer match's log and its map script's steps (rtcw_match_log.hpp), and how the others'
// movement is told (rtcw_game_bodies.hpp).
//
// ge:summary Tests of Return to Castle Wolfenstein's match log, script steps and smooth movement
// ge:keywords test rtcw match log kill-line score exit script-steps smooth-others
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_match_log.hpp"

#include <string>
#include <string_view>

#include "check.hpp"
#include "rtcw_match_field.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_round.hpp"

namespace {

using rtcw_test::RtcwMatchField;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;

constexpr std::string_view kMap = R"({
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
"classname" "script_multiplayer"
"scriptname" "game_manager"
}
)";

constexpr std::string_view kScript = R"(
game_manager
{
  spawn
  {
    wait 200
    wm_announce "Go"
  }
}
)";

struct Logged : RtcwMatchField {
  explicit Logged(bool logs = true, bool steps = false)
      : RtcwMatchField(kMap, "r", "b", [&](sv::RtcwRulesSettings& set) {
          set.entity_script = kScript;
          set.keeps_log = logs;
          set.tells_scripts = steps;
        }) {}
  bool logged(std::string_view line) const {
    return rules->match.log.find(line) != std::string::npos;
  }
};

}  // namespace

TEST(the_log_tells_who_came_and_who_killed_whom) {
  Logged m;
  CHECK(m.logged("  0:01 ClientConnect: 0\n"));
  CHECK(m.logged("ClientBegin: 1\n"));
  CHECK(m.logged("ClientUserinfoChanged: 0 n\\Otto\\t\\1"));
  m.now = 61000;
  m.frames(50);
  sv::rtcw_harm(*m.rules,
                {.target = 1, .attacker = 0, .damage = 300, .cause = gc::kRtcwMpDeathVenom});
  CHECK(m.logged("  1:01 Kill: 0 1 32: Otto killed Karl by MOD_VENOM\n"));
  sv::rtcw_harm(*m.rules,
                {.target = 0, .attacker = -1, .damage = 300, .cause = gc::kRtcwMpDeathFalling});
  CHECK(m.logged("Kill: 1023 0 55: <world> killed Otto by MOD_FALLING\n") ||
        m.logged("Kill: 1022 0 55: <world> killed Otto by MOD_FALLING\n"));
}

TEST(the_log_holds_what_was_said_and_how_it_ended) {
  Logged m;
  m.types(0, {"say", "hello", "there"});
  m.types(0, {"say_team", "to", "me"});
  CHECK(m.logged("say: Otto: hello there\n"));
  CHECK(m.logged("sayteam: Otto: to me\n"));
  m.player(0).persistant[sv::kRtcwKeptScore] = 7;
  m.rules->rounds.stage = sv::RtcwStage::kFight;
  sv::rtcw_match_end_round(*m.rules, "Timelimit hit.");
  CHECK(m.logged("Exit: Timelimit hit.\n"));
  CHECK(m.logged("red:"));
  CHECK(m.logged("score: 7  ping: 0  client: 0 Otto\n"));
}

TEST(nothing_is_logged_that_nobody_keeps) {
  Logged m(false);
  sv::rtcw_match_die(*m.rules, {.target = 1, .attacker = 0, .cause = gc::kRtcwMpDeathVenom});
  CHECK(m.rules->match.log.empty());
}

TEST(each_step_of_a_script_is_printed_once_when_asked_for) {
  Logged m(false, true);
  m.frames(500);
  const std::string& said = m.rules->printed;
  const size_t at = said.find("(game_manager) GScript command: wm_announce Go");
  CHECK(at != std::string::npos);
  CHECK(said.find("wm_announce", at + 50) == std::string::npos);
  Logged quiet;
  quiet.frames(500);
  CHECK(quiet.rules->printed.find("GScript") == std::string::npos);
}

TEST(the_others_are_told_with_their_way_ahead) {
  Logged m;
  m.player(0).velocity[0] = 200;
  m.player(0).command_time = 940;
  sv::rtcw_show_player(*m.rules, 0, true);
  const gc::RtcwTrajectory& way = m.rules->game.ents[0].s.pos;
  CHECK(way.kind == gc::kRtcwTrLinearStop);
  CHECK(way.time == 940);
  CHECK(way.duration == 50);
  CHECK(way.delta[0] == 200);
  m.rules->set.smooth_others = false;
  sv::rtcw_show_player(*m.rules, 0, true);
  CHECK(m.rules->game.ents[0].s.pos.kind == gc::kRtcwTrInterpolate);
}
