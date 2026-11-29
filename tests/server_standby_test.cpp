// engine/server/standby: the players' words that step a match's settings before it starts. The
// time steps (0, 1, 3, 5, then fives, held under the cap), the frag steps, the refusal of a match
// with no limit, overtime and its length round their values, silence and prewar (an admin's), and
// every word waiting while the match is on.
//
// ge:summary Test: the standby words: timeup and fragsup steps, overtime, silence, prewar
// ge:keywords test standby standby_command timeup fragsup overtime silence prewar
// ge:skill net testing
#include <cmath>
#include <map>
#include <string>

#include "check.hpp"
#include "server/standby.hpp"

using namespace ge::server;

namespace {

// A game's settings, with each change made as the game would.
struct Rig {
  std::map<std::string, double, std::less<>> values = {
      {"timelimit", 20},          {"fraglimit", 0},   {"sv_timelimit_max", 0}, {"sv_overtime", 0},
      {"sv_overtime_minutes", 3}, {"sv_spectalk", 1}, {"sv_prewar", 1}};
  StandbyAnswer last;
  StandbyRead read() {
    return {this, [](void* ctx, std::string_view name) {
              const auto& v = static_cast<Rig*>(ctx)->values;
              const auto it = v.find(name);
              return it == v.end() ? std::nan("") : it->second;
            }};
  }
  bool say(const char* line, bool admin = false, bool in_match = false) {
    const bool ours = standby_command(line, {admin, in_match}, read(), last);
    for (const StandbyChange& c : last.changes) values[c.name] = std::stod(c.value);
    return ours;
  }
};

}  // namespace

TEST(the_time_steps_through_one_three_and_five_then_fives) {
  CHECK(standby_time_step(0, true, 30) == 1);
  CHECK(standby_time_step(1, true, 30) == 3);
  CHECK(standby_time_step(3, true, 30) == 5);
  CHECK(standby_time_step(5, true, 30) == 10);
  CHECK(standby_time_step(30, true, 30) == 30);  // held at the cap
  CHECK(standby_time_step(10, false, 30) == 5);
  CHECK(standby_time_step(7, false, 30) == 5);
  CHECK(standby_time_step(5, false, 30) == 3);
  CHECK(standby_time_step(1, false, 30) == 0);
  CHECK(standby_time_step(45, true, 30) == 30);
}

TEST(timeup_sets_the_time_limit_and_tells_everyone) {
  Rig r;
  CHECK(r.say("timeup") && r.values["timelimit"] == 25);
  CHECK_MSG(r.last.everyone == "Match length set to 25 minutes.", r.last.everyone);
  CHECK(r.say("timeup1") && r.values["timelimit"] == 26);
  CHECK(r.say("time10") && r.values["timelimit"] == 10);
  r.say("time30");
  CHECK(r.say("timeup") && r.last.changes.empty());  // at the cap: unchanged, the caller told
  CHECK_MSG(r.last.caller == "The time limit is still 30 minutes.", r.last.caller);
  r.values["sv_timelimit_max"] = 60;  // a cap of the owner's
  CHECK(r.say("timeup") && r.values["timelimit"] == 35);
}

TEST(a_match_keeps_a_time_limit_or_a_frag_limit) {
  Rig r;
  r.values["timelimit"] = 1;
  CHECK(r.say("timedown") && r.values["timelimit"] == 1 && !r.last.caller.empty());
  CHECK(r.say("fragsup") && r.values["fraglimit"] == 10);
  CHECK(r.say("timedown") && r.values["timelimit"] == 0);
  CHECK(r.say("fragsdown") && r.values["fraglimit"] == 1);  // held at 1
  CHECK(r.say("fragsdown") && r.values["fraglimit"] == 1 && !r.last.caller.empty());
  r.values["timelimit"] = 10;
  CHECK(r.say("fragsdown") && r.values["fraglimit"] == 0);  // down from 1: no frag limit
  CHECK_MSG(r.last.everyone == "Frag limit off.", r.last.everyone);
  r.values["fraglimit"] = 95;
  CHECK(r.say("fragsup") && r.values["fraglimit"] == 100);
}

TEST(overtime_and_its_length_go_round) {
  Rig r;
  CHECK(r.say("overtime") && r.values["sv_overtime"] == 1);
  CHECK_MSG(r.last.everyone == "Overtime: extra time, 3 minutes at a time.", r.last.everyone);
  for (int i = 0; i < 3; i++) r.say("overtime");
  CHECK(r.values["sv_overtime"] == 4 && r.last.everyone == "Overtime: golden frag.");
  CHECK(r.say("overtime") && r.values["sv_overtime"] == 0 && r.last.everyone == "Overtime: off.");
  r.values["sv_overtime_minutes"] = 10;
  CHECK(r.say("overtimeup") && r.values["sv_overtime_minutes"] == 1);
  CHECK(r.last.everyone == "Overtime length set to 1 minute.");
}

TEST(silence_and_prewar_turn_over_and_prewar_is_an_admins) {
  Rig r;
  CHECK(r.say("silence") && r.values["sv_spectalk"] == 0);
  CHECK(r.last.everyone == "Players won't hear the spectators during the match.");
  CHECK(r.say("prewar") && r.values["sv_prewar"] == 1 && !r.last.caller.empty());  // a player
  CHECK(r.say("prewar", true) && r.values["sv_prewar"] == 2);
  CHECK(r.say("prewar", true) && r.values["sv_prewar"] == 0);
  CHECK(r.last.everyone == "Nobody may fire before the match.");
}

TEST(the_words_wait_for_the_match_but_an_admins_silence) {
  Rig r;
  CHECK(r.say("timeup", false, true) && r.values["timelimit"] == 20);
  CHECK_MSG(r.last.caller == "The match is on: timeup waits until it is over.", r.last.caller);
  CHECK(r.say("silence", false, true) && r.values["sv_spectalk"] == 1);
  CHECK(r.say("silence", true, true) && r.values["sv_spectalk"] == 0);
  CHECK(r.last.everyone == "Players can no longer hear the spectators.");
  CHECK(!r.say("ready") && !r.say("timelimit 5") && !r.say("overtimes"));
  r.values.erase("sv_spectalk");  // a game with no such setting: the word says so
  CHECK(r.say("silence") && r.last.changes.empty());
  CHECK_MSG(r.last.caller == "This server has no sv_spectalk to change.", r.last.caller);
}
