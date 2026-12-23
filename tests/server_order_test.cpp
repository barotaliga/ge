// engine/server's rules that keep order (docs/servers.md § Keeping order): sv_talkdebt's debt that
// falls by the second, sv_lives's counts kept when a player leaves, sv_playcaps's three numbers, and
// all of them with the idle as features on the core's session over a simulated network.
//
// ge:summary Test: talk debt, lives kept over a leave, playing caps, and the order features' trial
// ge:keywords test sv_talkdebt sv_lives sv_playcaps talk_say lives_enter caps_refuse order_trial
// ge:skill net testing
#include "check.hpp"
#include "net/address.hpp"
#include "server/lives.hpp"
#include "server/order_trial.hpp"
#include "server/play_caps.hpp"
#include "server/talk_debt.hpp"

using namespace ge::server;
namespace gn = ge::net;

namespace {

gn::Address at(const char* text) {
  gn::Address a;
  CHECK_MSG(gn::parse_address(text, a), text);
  return a;
}

}  // namespace

TEST(a_line_past_the_debt_waits_for_it_to_fall) {
  TalkRule rule;
  std::string error;
  CHECK(parse_talk_rule("3", rule, error));
  TalkDebt d;
  for (int i = 0; i < 3; i++) CHECK(talk_say(d, rule, TalkKind::all, 10));
  CHECK(!talk_say(d, rule, TalkKind::all, 10));
  CHECK(talk_refusal(d, rule, TalkKind::all, 10) == "You are talking too much. Wait 1 second.\n");
  CHECK(talk_refusal(d, rule, TalkKind::callout, 10) ==
        "You are talking too much. Wait 2 seconds.\n");
  CHECK(!talk_say(d, rule, TalkKind::callout, 11));  // the refused one cost nothing
  CHECK(talk_say(d, rule, TalkKind::all, 11));
  CHECK(talk_say(d, rule, TalkKind::callout, 20));  // long paid
}

TEST(no_debt_rule_and_a_line_dearer_than_the_limit) {
  TalkDebt d;
  for (int i = 0; i < 100; i++) CHECK(talk_say(d, {}, TalkKind::all, 0));
  TalkRule rule;
  rule.limit_s = 1;
  CHECK(talk_say(d, rule, TalkKind::callout, 5));  // nothing owed
  CHECK(!talk_say(d, rule, TalkKind::callout, 6));
  CHECK(talk_say(d, rule, TalkKind::callout, 7));
  std::string error;
  CHECK(!parse_talk_rule("fast", rule, error) && !error.empty() && rule.limit_s == 1);
}

TEST(lives_are_kept_for_who_leaves_and_comes_back) {
  LivesBook b;
  LivesRule rule;
  std::string error;
  CHECK(parse_lives_rule("2", rule, error) && !rule.side);
  lives_round(b, rule, 2);
  const std::string ann = lives_key("", at("198.51.100.7:1000"));
  CHECK(ann == lives_key("", at("198.51.100.7:2000")));
  CHECK(ann != lives_key("ann", at("198.51.100.7:1000")));
  int a = lives_enter(b, ann);
  CHECK(lives_spend(b, a, 0) && lives_left(b, a, 0) == 1);
  // Her brother behind the same router has his own.
  const int brother = lives_enter(b, ann);
  CHECK(brother != a && lives_left(b, brother, 1) == 2);
  lives_leave(b, a);
  lives_leave(b, brother);
  a = lives_enter(b, ann);  // the emptiest first: nothing gained by leaving
  CHECK(lives_left(b, a, 0) == 1);
  CHECK(lives_spend(b, a, 0) && !lives_spend(b, a, 0));
  lives_round(b, rule, 2);
  CHECK(lives_left(b, a, 0) == 2);
}

TEST(a_side_draws_on_one_number) {
  LivesBook b;
  LivesRule rule;
  std::string error;
  CHECK(parse_lives_rule("3 side", rule, error) && rule.side);
  lives_round(b, rule, 2);
  const int a = lives_enter(b, "a"), c = lives_enter(b, "c");
  CHECK(lives_spend(b, a, 0) && lives_spend(b, c, 0));
  lives_leave(b, a);
  CHECK(lives_left(b, c, 0) == 1 && lives_left(b, c, 1) == 3);
  CHECK(lives_spend(b, c, 0) && !lives_spend(b, c, 0) && lives_spend(b, c, 1));
  CHECK(!parse_lives_rule("3 team", rule, error));
  LivesBook endless;
  CHECK(lives_left(endless, -1, 0) == kLivesEndless && lives_spend(endless, -1, 0));
}

TEST(the_caps_shut_a_full_match_a_full_side_and_a_side_ahead) {
  CapRule rule;
  std::string error;
  CHECK(parse_cap_rule("6 4 1", rule, error));
  CHECK(!parse_cap_rule("6 four", rule, error));
  const int even[] = {2, 2}, ahead[] = {3, 2}, full[] = {3, 3}, lone[] = {5, 0};
  CHECK(caps_refuse(rule, even, 0, -1) == CapWhy::none);
  CHECK(caps_refuse(rule, ahead, 0, -1) == CapWhy::side_ahead);
  CHECK(caps_refuse(rule, ahead, 1, -1) == CapWhy::none);
  CHECK(caps_refuse(rule, full, 0, -1) == CapWhy::full);
  CHECK(caps_refuse(rule, full, 0, 0) == CapWhy::none);         // where he is
  CHECK(caps_refuse(rule, full, 0, 1) == CapWhy::side_ahead);   // 4 against 2
  CHECK(caps_refuse(rule, lone, 0, -1) == CapWhy::side_full);
  CHECK(caps_refuse(rule, lone, 1, 0) == CapWhy::none);
  CHECK(caps_refuse({}, lone, 0, -1) == CapWhy::none);
  const int one[] = {6};
  CHECK(caps_refuse(rule, one, 0, -1) == CapWhy::full);
  CHECK(caps_words(CapWhy::side_full, "Red") == "Red is full.\n");
}

TEST(the_features_keep_order_over_any_network) {
  for (const char* preset : {"lan", "bad"}) {
    OrderTrialConfig c;
    CHECK(gn::conditions_preset(preset, c.link));
    const OrderTrial t = run_order_trial(c);
    std::string all;
    for (const AdminLine& l : t.lines) all += l.player + (l.sent ? " > " : ": ") + l.text + "\n";
    CHECK_MSG(t.ok, std::string(preset) + " " + t.error + "\n" + all);
    CHECK(run_order_trial(c).digest == t.digest);
  }
}
