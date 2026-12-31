// The checkpoint flags of a multiplayer match of Return to Castle Wolfenstein, and the fields an
// objective is carried into (rtcw_match_flags.hpp).
//
// ge:summary Test: Return to Castle Wolfenstein's checkpoint flags taken, single-sided and counted
// ge:keywords test rtcw match checkpoint flag capture reinforcement-flag trigger_flagonly
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_match_flags.hpp"

#include <string>
#include <string_view>

#include "check.hpp"
#include "rtcw_match_field.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"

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
"classname" "team_WOLF_checkpoint"
"scriptname" "middle"
"origin" "0 400 0"
}
{
"classname" "team_WOLF_checkpoint"
"scriptname" "bunker"
"spawnflags" "9"
"target" "forward"
"origin" "0 -400 0"
}
{
"classname" "team_CTF_bluespawn"
"targetname" "forward"
"origin" "0 -600 24"
}
{
"classname" "trigger_flagonly"
"model" "*1"
"scriptname" "radio"
"spawnflags" "1"
"score" "12"
}
)";

constexpr std::string_view kScript = R"(
middle
{
  trigger axis_capture
  {
    wm_announce "Axis have it"
  }
  trigger allied_capture
  {
    wm_announce "Allies have it"
  }
}
radio
{
  death
  {
    wm_announce "Sent!"
  }
}
)";

struct Poles : RtcwMatchField {
  explicit Poles(int32_t game_type = gc::kRtcwGameCheckpoint)
      : RtcwMatchField(kMap, "r", "b", [&](sv::RtcwRulesSettings& set) {
          set.entity_script = kScript;
          set.game_type = game_type;
        }) {}
  sv::RtcwFlag& flag(size_t n) { return rules->match.flags[n]; }
  int32_t frame(size_t n) { return rules->game.ents[size_t(flag(n).entity)].s.frame; }
  void take(size_t n, int slot) { sv::rtcw_flag_touched(*rules, flag(n).entity, slot); }
  const sv::RtcwSpot& forward() const {
    for (const sv::RtcwSpot& s : rules->spots)
      if (s.name == "forward") return s;
    return rules->spots.front();
  }
};

}  // namespace

TEST(a_flag_goes_from_side_to_side) {
  Poles m;
  CHECK(m.frame(0) == 0);
  m.take(0, 0);
  CHECK(m.frame(0) == 1);
  CHECK(m.score(0) == 3);
  m.take(0, 1);  // it still rises
  CHECK(m.flag(0).side == sv::kRtcwTeamAxis);
  m.frames(1000);
  CHECK(m.frame(0) == 3);
  CHECK(m.told(-1, "Axis have it"));
  m.take(0, 1);
  CHECK(m.frame(0) == 5);
  CHECK(m.score(1) == 5);
  m.frames(1000);
  CHECK(m.frame(0) == 4);
  CHECK(m.told(-1, "Allies have it"));
}

TEST(a_flag_of_one_side_is_only_pulled_down_by_the_other) {
  Poles m;
  m.take(1, 0);  // the Axis cannot fly it
  CHECK(m.frame(1) == 0);
  CHECK(m.flag(1).settles_ms == 0);
  m.take(1, 1);
  CHECK(m.frame(1) == 2);
  CHECK((m.forward().spawnflags & 2) != 0);
  m.frames(1000);
  CHECK(m.frame(1) == 4);
  m.take(1, 0);
  CHECK(m.frame(1) == 8);
  CHECK((m.forward().spawnflags & 2) == 0);
  m.frames(1000);
  CHECK(m.frame(1) == 0);
}

TEST(a_player_walks_into_a_flag_to_take_it) {
  Poles m;
  m.stand(0, 0, 340);
  gc::RtcwCommand cmd;
  cmd.weapon = static_cast<uint8_t>(m.player(0).weapon);
  cmd.angles[1] = 16384;  // towards the pole
  cmd.forward_move = 127;
  for (int i = 0; i < 20; ++i) {
    cmd.server_time = m.now + 50;
    sv::rtcw_rules_move(*m.rules, 0, cmd);
    m.frames(50);
  }
  CHECK(m.flag(0).side == sv::kRtcwTeamAxis);
}

TEST(a_flag_held_with_the_use_key_goes_over_press_by_press) {
  Poles m;
  m.flag(0).spawnflags = 2;
  m.take(0, 0);  // walking into it does nothing
  CHECK(m.flag(0).side == 0);
  const auto press = [&](int slot) {
    CHECK(sv::rtcw_flag_used(*m.rules, m.flag(0).entity, slot));
    m.keep();
    m.rules->out.clear();
  };
  press(0);  // nobody's: at once
  CHECK(m.flag(0).side == sv::kRtcwTeamAxis);
  m.frames(1050);
  press(1);
  CHECK(m.told(1, "Flag will be held in 5 seconds!"));
  press(1);  // twice in one frame counts once
  CHECK(m.flag(0).presses == 1);
  m.frames(2050);
  CHECK(m.flag(0).presses == 0);  // let go for too long
  for (int n = 0; n < 10; ++n) {
    press(1);
    m.frames(50);
  }
  CHECK(m.told(1, "Flag will be held in 1 seconds!"));
  CHECK(m.flag(0).side == sv::kRtcwTeamAxis);
  press(1);
  CHECK(m.flag(0).side == sv::kRtcwTeamAllies);
}

TEST(held_flags_count_in_capture_and_hold) {
  Poles m(gc::kRtcwGameCaptureHold);
  m.take(0, 1);
  m.take(1, 1);
  m.frames(11200);
  CHECK(m.rules->match.round.held[0] == 0);
  CHECK(m.rules->match.round.held[1] == 2);
}

TEST(a_kill_near_a_flag_of_ones_own_is_worth_more) {
  Poles m;
  m.take(0, 0);
  m.stand(1, 0, 300);
  const int32_t before = m.score(0);
  sv::rtcw_harm(*m.rules,
                {.target = 1, .attacker = 0, .damage = 300, .cause = gc::kRtcwMpDeathFalling});
  CHECK(m.score(0) == before + 1 + 3);
}

TEST(a_kill_by_the_objective_is_worth_more_and_of_its_carrier_most) {
  constexpr std::string_view kKept = R"({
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
"classname" "team_CTF_redflag"
"origin" "0 -400 20"
}
)";
  const auto kill = [&](bool carries) {
    RtcwMatchField m(kKept, "r", "b");
    m.frames(500);
    m.stand(1, 0, -300);
    if (carries) m.player(1).powerups[gc::kRtcwMpPowerRedflag] = 1 << 30;
    sv::rtcw_harm(*m.rules,
                  {.target = 1, .attacker = 0, .damage = 300, .cause = gc::kRtcwMpDeathFalling});
    return m.score(0);
  };
  CHECK(kill(false) == 1 + 5);
  CHECK(kill(true) == 1 + 10);
}

TEST(a_field_takes_the_objective_once) {
  Poles m;
  m.stand(1, 200, 0);
  sv::rtcw_switches_touched(*m.rules, 1);
  CHECK(m.score(1) == 0);
  m.player(1).powerups[gc::kRtcwMpPowerRedflag] = 1 << 30;
  sv::rtcw_switches_touched(*m.rules, 1);
  sv::rtcw_switches_touched(*m.rules, 1);
  CHECK(m.score(1) == 12);
  m.frames(50);
  CHECK(m.told(-1, "Sent!"));
}
