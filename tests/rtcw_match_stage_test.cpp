// A multiplayer match of Return to Castle Wolfenstein before it is fought
// (rtcw_match_stage.hpp).
//
// ge:summary Test: Return to Castle Wolfenstein's warmup, waiting for players, restarts, sides
// ge:keywords test rtcw match warmup countdown waiting start_match swap_teams reset_match
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_match_stage.hpp"

#include <string>
#include <string_view>

#include "check.hpp"
#include "gen3/text.hpp"
#include "rtcw_match_field.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_round.hpp"

namespace {

using rtcw_test::RtcwMatchField;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;
using Stage = sv::RtcwStage;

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
)";

struct Match : RtcwMatchField {
  explicit Match(const std::function<void(sv::RtcwRulesSettings&)>& setup)
      : RtcwMatchField(kMap, "r", "b", setup) {}
  Stage stage() const { return rules->rounds.stage; }
  std::string gamestate() const { return ge::gen3::info_get(rules->texts[36], "gamestate"); }
  void hurt(int slot) {
    sv::rtcw_harm(*rules, {.target = slot, .damage = 30, .cause = gc::kRtcwMpDeathFalling});
  }
  int32_t health(int slot) { return player(slot).stats[gc::kRtcwStatHealth]; }
};

void warms_up(sv::RtcwRulesSettings& set) { set.warmup_s = 10; }
void keeps_sides(sv::RtcwRulesSettings& set) {
  set.warmup_s = 10;
  set.hold_sides = true;
}

}  // namespace

TEST(a_match_counts_down_before_it_is_fought) {
  Match m(warms_up);
  m.frames(50);
  CHECK(m.stage() == Stage::kCounting);
  CHECK(m.gamestate() == "1");
  CHECK(m.rules->texts[5] == std::to_string(m.now + 11000));
  const int32_t health = m.health(1);
  m.hurt(1);
  CHECK(m.health(1) == health);
  sv::rtcw_match_score(*m.rules, 1, 5);
  CHECK(m.score(1) == 0);
  m.types(1, {"kill"});
  CHECK(m.health(1) == health);
  m.frames(10900);
  CHECK(!m.rules->match.round.over);
  m.frames(200);
  CHECK(m.rules->match.round.over);
  m.restart(kMap);
  CHECK(m.stage() == Stage::kFight);
  CHECK(m.gamestate() == "0");
  CHECK(m.rules->texts[5].empty());
  CHECK(m.rules->seats[0].team == sv::kRtcwTeamAxis);
  m.player(1).powerups[gc::kRtcwPowerInvulnerable] = 0;
  m.hurt(1);
  CHECK(m.health(1) < health);
}

TEST(a_short_warmup_is_seven_seconds) {
  Match m([](sv::RtcwRulesSettings& set) { set.warmup_s = 0; });
  m.frames(50);
  CHECK(m.rules->match.count_ends_ms == m.now + 7000);
}

TEST(a_match_without_a_warmup_is_fought_at_once) {
  Match m([](sv::RtcwRulesSettings&) {});
  CHECK(m.stage() == Stage::kFight);
  CHECK(sv::rtcw_match_fought(*m.rules));
}

TEST(where_sides_are_kept_a_match_waits_until_it_is_started) {
  Match m(keeps_sides);
  m.frames(200);
  CHECK(m.stage() == Stage::kWaiting);
  CHECK(!m.rules->match.round.over);
  CHECK(sv::rtcw_match_ordered(*m.rules, {"map_restart"}));  // it does not start this way
  CHECK(!m.rules->match.round.over);
  CHECK(sv::rtcw_match_ordered(*m.rules, {"start_match"}));
  CHECK(m.rules->match.round.over);
  m.restart(kMap);
  CHECK(m.stage() == Stage::kWarmup);
  m.frames(11200);
  m.restart(kMap);
  CHECK(m.stage() == Stage::kFight);
  m.types(0, {"team", "b", "0", "0"});
  CHECK(m.rules->seats[0].team == sv::kRtcwTeamAxis);
  CHECK(m.told(0, "You cannot switch during a match"));
  CHECK(!m.rules->match.round.over);
  m.types(0, {"team", "s"});  // one is left: nobody to fight
  m.frames(50);
  CHECK(m.rules->match.round.over);
  m.restart(kMap);
  CHECK(m.stage() == Stage::kWaiting);
}

TEST(enough_players_start_a_waiting_match) {
  Match m([](sv::RtcwRulesSettings& set) {
    keeps_sides(set);
    set.least_players = 2;
  });
  m.frames(50);
  CHECK(m.rules->match.round.over);
  m.restart(kMap);
  CHECK(m.stage() == Stage::kWarmup);
}

TEST(the_sides_change_places_for_the_second_round_of_a_stopwatch) {
  Match m([](sv::RtcwRulesSettings& set) { set.game_type = gc::kRtcwGameStopwatch; });
  sv::rtcw_match_end_round(*m.rules);
  m.restart(kMap);
  CHECK(m.rules->seats[0].team == sv::kRtcwTeamAllies);
  CHECK(m.rules->seats[1].team == sv::kRtcwTeamAxis);
  sv::rtcw_match_end_round(*m.rules);
  m.restart(kMap);  // a new pair of rounds begins with the sides as they are
  CHECK(m.rules->seats[0].team == sv::kRtcwTeamAllies);
}

TEST(an_order_swaps_the_sides) {
  Match m(warms_up);
  m.frames(50);
  CHECK(sv::rtcw_match_ordered(*m.rules, {"swap_teams"}));
  m.restart(kMap);
  CHECK(m.stage() == Stage::kWarmup);
  CHECK(m.rules->seats[0].team == sv::kRtcwTeamAllies);
  CHECK(!sv::rtcw_match_ordered(*m.rules, {"status"}));
}

TEST(nobody_joins_the_side_that_has_more) {
  Match m([](sv::RtcwRulesSettings& set) { set.even_sides = true; });
  m.types(0, {"team", "b", "0", "0"});
  CHECK(m.rules->seats[0].team == sv::kRtcwTeamAxis);
  CHECK(m.told(0, "The Allies have too many players."));
}

TEST(what_a_leaver_carried_stays) {
  Match m([](sv::RtcwRulesSettings&) {});
  m.player(1).powerups[gc::kRtcwMpPowerRedflag] = 1 << 30;
  const size_t before = m.rules->items.all.size();
  sv::rtcw_rules_gone(*m.rules, 1);
  CHECK(m.rules->items.all.size() == before + 1);
}
