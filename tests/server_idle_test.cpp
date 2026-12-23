// engine/server/idle: sv_idlekick_time: a change of buttons or move, or a chat line, is activity;
// the same keys held or nothing pressed is idle; warned once, then over past the limit, never at 0;
// moved to the spectators where the rule says so.
//
// ge:summary Test: sv_idlekick_time's activity and limit
// ge:keywords test sv_idlekick_time idle idle_move idle_chat idle_check
// ge:skill net testing
#include "check.hpp"
#include "server/idle.hpp"

using namespace ge::server;

TEST(only_a_change_of_keys_or_a_chat_line_is_activity) {
  IdleWatch w;
  idle_start(w, 10);
  idle_move(w, 20, 0, 0, 0, 0);  // nothing pressed
  CHECK(w.active_at == 10);
  idle_move(w, 30, 1, 400, 0, 0);  // fire and run
  CHECK(w.active_at == 30);
  idle_move(w, 40, 1, 350, 0, 0);  // the same keys held
  CHECK(w.active_at == 30);
  idle_move(w, 45, 1, 400, 0, 0);
  CHECK(w.active_at == 30);
  idle_chat(w, 50);
  CHECK(w.active_at == 50);
  CHECK(idle_check(w, 60, {10}, false) == IdleVerdict::none);
  CHECK(idle_check(w, 60.5, {10}, false) == IdleVerdict::over);
  CHECK(idle_check(w, 1000, {}, false) == IdleVerdict::none);  // off
}

TEST(a_warning_comes_once_an_idle_spell) {
  const IdleRule rule{10, 4};
  IdleWatch w;
  idle_start(w, 0);
  CHECK(idle_check(w, 6, rule, false) == IdleVerdict::none);
  CHECK(idle_check(w, 6.5, rule, false) == IdleVerdict::warn);
  CHECK(idle_check(w, 7, rule, false) == IdleVerdict::none);
  idle_chat(w, 8);
  CHECK(idle_check(w, 14.5, rule, false) == IdleVerdict::warn);
  CHECK(idle_check(w, 18.5, rule, false) == IdleVerdict::over);
  CHECK(idle_words(IdleVerdict::warn, rule) == "You will be dropped for idling in 4 seconds.\n");
  CHECK(idle_words(IdleVerdict::over, rule) == "You were dropped for idling.\n");
  CHECK(idle_notice("Ann", rule) == "Ann was dropped for idling.\n");
}

TEST(made_a_watcher_he_is_never_idle_again) {
  IdleRule rule;
  std::string error;
  CHECK(parse_idle_rule("10 0 watch", rule, error));
  IdleWatch w;
  idle_start(w, 0);
  CHECK(idle_check(w, 11, rule, false) == IdleVerdict::over);
  CHECK(idle_check(w, 11, rule, true) == IdleVerdict::none);
  CHECK(idle_notice("Ann", rule) == "Ann was moved to the spectators for idling.\n");
}

TEST(the_value_reads_whole_or_not_at_all) {
  IdleRule rule{5};
  std::string error;
  CHECK(parse_idle_rule("", rule, error) && rule.limit_s == 5);
  CHECK(parse_idle_rule("300", rule, error) && rule.limit_s == 300 && rule.warn_s == 0);
  for (const char* bad : {"x", "-1", "10 11", "10 5 stay", "10 5 watch 1", "1.5"}) {
    error.clear();
    CHECK_MSG(!parse_idle_rule(bad, rule, error) && !error.empty(), bad);
  }
  CHECK(rule.limit_s == 300);
}
