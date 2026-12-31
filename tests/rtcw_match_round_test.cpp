// How a multiplayer round of Return to Castle Wolfenstein ends (rtcw_match_round.hpp).
//
// ge:summary Test: Return to Castle Wolfenstein's round end by the clock and by lives, the scores
// ge:keywords test rtcw match round timelimit intermission stopwatch scoreboard team-eliminated
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_match_round.hpp"

#include <string>
#include <string_view>

#include "check.hpp"
#include "rtcw_match_field.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_script.hpp"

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
"classname" "info_player_intermission"
"origin" "0 0 200"
}
{
"classname" "info_player_intermission"
"spawnflags" "1"
"origin" "100 0 200"
}
)";

constexpr std::string_view kHeld = R"(
game_manager
{
  spawn
  {
    wm_set_round_timelimit 1
    wm_set_defending_team 0
    wm_setwinner 0
  }
  trigger timelimit_hit
  {
    wm_announce "Too late."
  }
}
)";

struct Round : RtcwMatchField {
  explicit Round(int32_t game_type = gc::kRtcwGameObjective, int32_t lives = 0,
                 std::string_view script = kHeld)
      : RtcwMatchField(kMap, "r", "b", [&](sv::RtcwRulesSettings& set) {
          set.entity_script = script;
          set.game_type = game_type;
          set.most_lives = lives;
        }) {}
  const sv::RtcwRound& round() const { return rules->match.round; }
};

}  // namespace

TEST(the_clock_ends_the_round_and_shows_the_winner) {
  Round m;
  m.frames(59900);
  CHECK(!m.round().ended);
  m.frames(150);
  CHECK(m.round().ended);
  CHECK(m.told(-1, "Too late."));
  CHECK(m.told(-1, "Timelimit hit."));
  CHECK(m.rules->texts[14] == "1");
  m.frames(50);
  CHECK(sv::rtcw_match_at_end(*m.rules));
  CHECK(m.player(1).move_type == gc::kRtcwMoveIntermission);
  CHECK(m.player(1).origin[0] == 100);  // the Axis' camera
  CHECK(m.told(1, "scores 2 "));
  m.frames(9900);
  CHECK(!m.round().over);
  m.frames(150);
  CHECK(m.round().over);
}

TEST(a_map_with_no_winner_plays_on) {
  Round m(gc::kRtcwGameObjective, 0,
          "game_manager { spawn { wm_set_round_timelimit 1 wm_setwinner -1 } }");
  sv::rtcw_match_set_winner(*m.rules, -1);
  m.frames(62000);
  CHECK(!m.round().ended);
}

TEST(nothing_hurts_once_the_round_is_settled) {
  Round m;
  sv::rtcw_match_end_round(*m.rules);
  const int32_t health = m.player(1).stats[gc::kRtcwStatHealth];
  sv::rtcw_harm(*m.rules, {.target = 1, .damage = 50, .cause = gc::kRtcwMpDeathFalling});
  CHECK(m.player(1).stats[gc::kRtcwStatHealth] == health);
}

TEST(a_side_with_no_lives_left_loses) {
  Round m(gc::kRtcwGameObjective, 1);
  m.frames(200);
  CHECK(!m.round().ended);
  sv::rtcw_match_give_up(*m.rules, 0);
  if (!sv::rtcw_match_in_limbo(*m.rules, 0)) sv::rtcw_match_to_limbo(*m.rules, 0, true);
  m.frames(100);
  CHECK(m.round().ended);
  CHECK(sv::rtcw_match_winner(*m.rules) == 1);
}

TEST(the_second_round_of_a_stopwatch_is_as_long_as_the_first_took) {
  Round m(gc::kRtcwGameStopwatch);
  m.frames(30000);
  sv::rtcw_match_set_winner(*m.rules, 1);
  sv::rtcw_match_end_round(*m.rules);
  CHECK(m.rules->rounds.second);
  CHECK(m.rules->rounds.next_limit == 0.5);
  CHECK(sv::rtcw_rules_start(*m.rules, kMap, sv::rtcw_brush_collide(*m.tracer), m.now, 4));
  CHECK(m.round().limit_minutes == 0.5);
  sv::rtcw_match_end_round(*m.rules);
  CHECK(!m.rules->rounds.second);
  CHECK(m.rules->rounds.next_limit == 0);
}

TEST(the_next_round_keeps_what_each_player_chose) {
  Round m;
  m.rules->match.players[1].next_class = 2;
  CHECK(sv::rtcw_rules_start(*m.rules, kMap, sv::rtcw_brush_collide(*m.tracer), m.now, 4));
  CHECK(m.rules->match.players[1].next_class == 2);
  CHECK(m.rules->seats[1].team == sv::kRtcwTeamAllies);
}

TEST(the_scoreboard_names_a_class_to_its_own_side_alone) {
  Round m;
  m.rules->match.players[1].play_as = 2;
  m.rules->seats[1].ping = 40;
  sv::rtcw_match_score(*m.rules, 1, 7);
  sv::rtcw_rules_typed(*m.rules, 0, {"score"});
  sv::rtcw_rules_typed(*m.rules, 1, {"score"});
  m.keep();
  CHECK(m.told(0, "scores 2 0 7 1 7 40 0 0 0 0 -1 0 0 "));
  CHECK(m.told(1, "scores 2 0 7 1 7 40 0 0 0 2 -1 0 0 "));
}
