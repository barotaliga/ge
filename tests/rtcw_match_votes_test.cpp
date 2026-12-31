// Votes and complaints in a multiplayer match of Return to Castle Wolfenstein
// (rtcw_match_votes.hpp).
//
// ge:summary Test: Return to Castle Wolfenstein's votes called, passed, failed, and complaints
// ge:keywords test rtcw match vote callvote kick complaint teamkill
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_match_votes.hpp"

#include <string>
#include <string_view>

#include "check.hpp"
#include "rtcw_match_field.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"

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
)";
constexpr int32_t kVoted = 0x20000;

struct Match : RtcwMatchField {
  explicit Match(std::string_view second = "b",
                 const std::function<void(sv::RtcwRulesSettings&)>& setup = {})
      : RtcwMatchField(kMap, "r", second, setup) {}
};

}  // namespace

TEST(a_vote_most_agree_on_is_carried_out) {
  Match m;
  m.types(0, {"callvote", "map", "mp_beach"});
  CHECK(m.told(-1, "Otto [lon]called a vote."));
  CHECK(m.rules->texts[8] == std::to_string(m.now));
  CHECK(m.rules->texts[9] == "map mp_beach; set nextmap \"map_restart 0\"");
  CHECK(m.rules->texts[10] == "1" && m.rules->texts[11] == "0");
  m.frames(100);
  CHECK((m.player(0).entity_flags & kVoted) != 0);
  CHECK((m.player(1).entity_flags & kVoted) == 0);
  CHECK(!m.rules->texts[8].empty());  // one of two is no majority
  m.types(1, {"vote", "yes"});
  CHECK(m.rules->texts[10] == "2");
  m.types(1, {"vote", "yes"});
  CHECK(m.told(1, "Vote already cast."));
  m.frames(50);
  CHECK(m.told(-1, "Vote passed."));
  CHECK(m.rules->texts[8].empty());
  m.frames(3000);
  CHECK(m.rules->console.empty());
  m.frames(50);
  CHECK(m.rules->console.size() == 1 && m.rules->console[0] == "map mp_beach");
}

TEST(a_vote_half_are_against_fails) {
  Match m;
  m.types(0, {"callvote", "map_restart"});
  m.types(1, {"vote", "no"});
  m.frames(50);
  CHECK(m.told(-1, "Vote failed."));
  m.frames(4000);
  CHECK(!m.rules->match.round.over);
}

TEST(a_vote_nobody_answers_runs_out) {
  Match m;
  m.types(0, {"callvote", "map_restart"});
  m.frames(29900);
  CHECK(!m.told(-1, "Vote failed."));
  m.frames(150);
  CHECK(m.told(-1, "Vote failed."));
}

TEST(a_restart_voted_for_is_the_matchs_own) {
  Match m;
  m.types(0, {"callvote", "map_restart"});
  m.types(1, {"vote", "y"});
  m.frames(3200);
  CHECK(m.rules->match.round.over);
  CHECK(m.rules->console.empty());
}

TEST(what_may_be_voted_on_is_the_servers_to_say) {
  Match m("b", [](sv::RtcwRulesSettings& set) { set.votes_allowed = 1; });
  m.types(0, {"callvote", "map", "mp_beach"});
  CHECK(m.told(0, "Voting for map disabled on this server"));
  m.types(0, {"callvote", "quit"});
  CHECK(m.told(0, "Invalid vote string."));
  CHECK(m.told(0, "Vote commands are:"));
  m.types(0, {"callvote", "map_restart", "1;quit"});
  m.types(1, {"vote", "yes"});
  CHECK(m.told(1, "No vote in progress."));
}

TEST(a_player_is_voted_out_by_name_and_a_type_by_number) {
  Match m;
  m.rules->seats[1].name = "^1Ka^7rl";
  m.types(0, {"callvote", "kick", "hans"});
  CHECK(m.told(0, "Client not on server."));
  m.types(0, {"callvote", "kick", "karl"});
  CHECK(m.rules->match.vote.line == "clientkick \"1\"");
  m.types(1, {"vote", "no"});
  m.frames(50);
  m.types(0, {"callvote", "g_gametype", "4"});
  CHECK(m.told(0, "Invalid gametype."));
  m.types(0, {"callvote", "g_gametype", "6"});
  CHECK(m.rules->texts[9] == "g_gametype Wolf Stopwatch");
}

TEST(a_watcher_calls_no_vote) {
  Match m("s");
  m.types(1, {"callvote", "map_restart"});
  CHECK(m.told(1, "Not allowed to call a vote as spectator."));
}

TEST(a_teammate_complained_of_often_enough_is_removed) {
  Match m("r", [](sv::RtcwRulesSettings& set) { set.most_complaints = 2; });
  const auto kill = [&] {
    m.player(1).powerups[gc::kRtcwPowerInvulnerable] = 0;
    sv::rtcw_harm(*m.rules,
                  {.target = 1, .attacker = 0, .damage = 500, .cause = gc::kRtcwMpDeathFalling});
  };
  kill();
  m.keep();
  CHECK(m.told(1, "complaint 0"));
  m.types(1, {"vote", "yes"});
  CHECK(m.told(1, "complaint -1"));
  CHECK(m.told(0, "Complaint filed against you. [lof](1 [lon]until kicked[lof])"));
  m.types(1, {"vote", "yes"});  // once each
  CHECK(m.rules->match.players[0].complaints == 1);
  sv::rtcw_match_may_complain(*m.rules, 1, 0);
  m.types(1, {"vote", "no"});
  CHECK(m.told(1, "complaint -2"));
  sv::rtcw_match_may_complain(*m.rules, 1, 0);
  m.types(1, {"vote", "yes"});
  CHECK(m.rules->drops.size() == 1 && m.rules->drops[0].client == 0);
}
