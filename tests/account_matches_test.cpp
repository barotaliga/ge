// The matches a master keeps (engine/account/matches.hpp): a report from a trusted server adds to
// its logged-in players' totals once however often it is sent; one from a server the owner has not
// listed is kept and counted for nobody; guests and bots add to nothing; the log reads back to the
// same totals; a player a trusted server flagged is banned.
//
// ge:summary Tests a master's match reports: trusted totals, reports sent again, the log
// ge:keywords match-report totals trusted-servers reports-log
// ge:skill net
#include <sstream>
#include <string>

#include "account/matches.hpp"
#include "check.hpp"

namespace ga = ge::account;
namespace gn = ge::net;

namespace {

gn::Key key(uint8_t b) {
  gn::Key k{};
  k.fill(b);
  return k;
}

gn::MatchReport duel(uint64_t id) {
  gn::MatchReport r;
  r.id = id;
  r.game = "id1";
  r.mode = "1on1";
  r.map = "arena";
  r.columns = {"rl_hits"};
  gn::ReportPlayer ann;
  ann.columns = {5};
  ann.name = "Ann";
  ann.account = 7;
  ann.score = ann.frags = 12;
  ann.deaths = 4;
  ann.seconds = 600;
  gn::ReportPlayer guest;
  guest.name = "visitor";
  guest.score = guest.frags = 4;
  guest.deaths = 12;
  guest.suicides = 1;
  guest.columns = {2};
  gn::ReportPlayer bot;
  bot.name = "bot1";
  bot.bot = true;
  bot.columns = {9};
  r.players = {ann, guest, bot};
  return r;
}

}  // namespace

TEST(matches_a_trusted_server_s_report_counts_once) {
  ga::Matches m;
  ga::matches_trust(m, key(1));
  CHECK(ga::matches_add(m, key(1), duel(1)) == ga::Taken::counted);
  CHECK(ga::matches_add(m, key(1), duel(1)) == ga::Taken::again);
  CHECK(ga::matches_add(m, key(1), duel(2)) == ga::Taken::counted);
  const ga::Totals t = ga::totals_sum(m, 7, {});
  CHECK(t.matches == 2 && t.wins == 2 && t.frags == 24 && t.deaths == 8 && t.seconds == 1200);
  CHECK(t.columns.at("rl_hits") == 10);
  CHECK(ga::totals_sum(m, 0, {}).matches == 0);  // a guest has no totals
  CHECK(m.kept.size() == 2 && m.again == 1);
}

TEST(matches_an_unlisted_server_s_report_is_kept_and_counts_for_nobody) {
  ga::Matches m;
  ga::matches_trust(m, key(1));
  CHECK(ga::matches_add(m, key(2), duel(1)) == ga::Taken::shown);
  CHECK(ga::totals_sum(m, 7, {}).matches == 0);
  CHECK(m.kept.size() == 1 && !m.kept.back().counted);
  // The same id from another server is another match.
  CHECK(ga::matches_add(m, key(1), duel(1)) == ga::Taken::counted);
}

TEST(matches_totals_by_map_and_mode_and_without_some_modes) {
  ga::Matches m;
  ga::matches_trust(m, key(1));
  gn::MatchReport a = duel(1), b = duel(2), c = duel(3);
  b.map = "dm3";
  c.map = "dm3";
  c.mode = "ffa";
  for (const gn::MatchReport& r : {a, b, c}) ga::matches_add(m, key(1), r);
  CHECK(ga::totals_sum(m, 7, {}).matches == 3);
  CHECK(ga::totals_sum(m, 7, {.map = "dm3"}).matches == 2);
  CHECK(ga::totals_sum(m, 7, {.modes = {"1on1"}}).matches == 2);
  CHECK(ga::totals_sum(m, 7, {.map = "dm3", .without = {"ffa"}}).matches == 1);
  CHECK(ga::totals_sum(m, 7, {.game = "other"}).matches == 0);
  CHECK(ga::totals_sum(m, 7, {.without = {"ffa"}}).columns.at("rl_hits") == 10);
}

TEST(matches_totals_at_a_good_ping_only) {
  ga::Matches m;
  ga::matches_trust(m, key(1));
  gn::MatchReport lan = duel(1), far = duel(2);
  lan.players[0].ping_avg = 12;
  far.players[0].ping_avg = 140;
  ga::matches_add(m, key(1), lan);
  ga::matches_add(m, key(1), far);
  CHECK(ga::ping_band(0) == 0 && ga::ping_band(40) == 1 && ga::ping_band(500) == 4);
  CHECK(ga::totals_sum(m, 7, {}).matches == 2);
  CHECK(ga::totals_sum(m, 7, {.ping_under = 40}).matches == 1);
  CHECK(ga::totals_sum(m, 7, {.ping_under = 200}).matches == 2);
}

TEST(matches_a_team_match_wins_for_the_best_team_and_the_log_reads_back) {
  ga::Matches m;
  ga::matches_trust(m, key(3));
  gn::MatchReport r = duel(9);
  r.mode = "2on2";
  r.teams = {{"red", 5, 4}, {"blue", 16, 13}};
  r.players[0].team = "red";
  r.players[1].team = "blue";
  ga::matches_add(m, key(3), r);
  ga::matches_add(m, key(4), duel(1));
  const ga::Totals t = ga::totals_sum(m, 7, {.modes = {"2on2"}});
  CHECK(t.wins == 0 && t.matches == 1);
  ga::Matches back;
  ga::matches_trust(back, key(3));
  std::istringstream lines(m.log);
  std::string line, error;
  int n = 0;
  while (std::getline(lines, line)) {
    CHECK_MSG(ga::matches_line(back, line, error), error);
    n++;
  }
  CHECK(n == 2);
  CHECK(back.totals == m.totals);
  CHECK(back.kept.size() == 2 && back.log.empty());
  CHECK(!ga::matches_line(back, "report zz 00", error));
}

TEST(matches_a_max_column_keeps_its_largest_a_min_one_its_least_and_the_rest_sum) {
  ga::Matches m;
  ga::matches_trust(m, key(1));
  gn::MatchReport a = duel(1), b = duel(2);
  gn::MatchReport c = duel(3);
  a.columns = {"rl_hits", "streak_max", "aim_spread_min"};
  b.columns = a.columns;
  c.columns = a.columns;
  a.players[0].columns = {5, 7, -1};  // a `_min` column's negative value: too few to say
  b.players[0].columns = {3, 4, 640};
  c.players[0].columns = {1, 2, 710};
  b.map = "dm3";
  ga::matches_add(m, key(1), a);
  ga::matches_add(m, key(1), b);
  ga::matches_add(m, key(1), c);
  const ga::Totals t = ga::totals_sum(m, 7, {});
  CHECK(t.columns.at("rl_hits") == 9);
  CHECK(t.columns.at("streak_max") == 7);
  CHECK_MSG(t.columns.at("aim_spread_min") == 640, std::to_string(t.columns.at("aim_spread_min")));
  // Only unknown values: it stays unknown.
  ga::Matches n;
  ga::matches_trust(n, key(1));
  ga::matches_add(n, key(1), a);
  CHECK(ga::totals_sum(n, 7, {}).columns.at("aim_spread_min") == -1);
}

TEST(matches_a_demo_links_to_the_match_it_closes_with) {
  ga::Matches m;
  gn::MatchReport r = duel(5);
  r.server = "Old Fort";
  r.start_s = 1794500000;
  ga::matches_add(m, key(1), r);
  const std::string sha(64, 'c');
  CHECK(!ga::matches_link_demo(m, 5, 1794500001, "Old Fort", sha));  // another start
  CHECK(!ga::matches_link_demo(m, 5, 1794500000, "New Fort", sha));  // another server
  CHECK(!ga::matches_link_demo(m, 5, 1794500000, "Old Fort", ""));   // no demo's name
  CHECK(ga::matches_link_demo(m, 5, 1794500000, "Old Fort", sha));
  CHECK(m.kept.back().report.demo_sha256 == sha);
}

TEST(matches_a_flagged_player_is_banned_and_the_match_rated_on_no_ladder) {
  ga::Matches m;
  ga::matches_trust(m, key(1));
  gn::MatchReport r = duel(3);
  r.start_s = 1794500000;
  r.duration_ms = 600000;
  r.players[0].flagged = "flood x3; out";
  ga::matches_add(m, key(1), r);
  const ga::Ban* b = ga::matches_ban(m, 7, r.start_s + 700);
  CHECK(b != nullptr && b->why == "flood x3; out" && b->report == 3);
  if (b == nullptr) return;
  CHECK(b->until_s == r.start_s + 600 + ga::kBanDays * 24 * 3600);
  CHECK(ga::matches_ban(m, 7, b->until_s) == nullptr);  // over when it ends
  CHECK(ga::matches_ban(m, 8, r.start_s) == nullptr);
  // The log reads back to the same ban.
  ga::Matches back;
  ga::matches_trust(back, key(1));
  std::string error;
  CHECK_MSG(ga::matches_line(back, m.log.substr(0, m.log.size() - 1), error), error);
  const ga::Ban* again = ga::matches_ban(back, 7, r.start_s + 700);
  CHECK(again != nullptr && again->until_s == b->until_s);
}

TEST(matches_rivals_sum_by_account_or_name_and_name_the_most_damaged) {
  ga::Matches m;
  ga::matches_trust(m, key(1));
  gn::MatchReport r = duel(1);
  gn::ReportPlayer bob = r.players[0];
  bob.name = "Bob";
  bob.account = 8;
  r.players.push_back(bob);
  r.players[0].rivals = {{1, 300, 40}, {2, 10, 90}, {3, 120, 150}};
  CHECK(ga::matches_add(m, key(1), r) == ga::Taken::counted);
  r.id = 2;
  r.players[3].name = "Bobby";  // the same account under another name
  CHECK(ga::matches_add(m, key(1), r) == ga::Taken::counted);
  const ga::Totals t = ga::totals_sum(m, 7, {});
  CHECK(t.rivals.size() == 3);
  const ga::RivalTotals& b = t.rivals.at({8, ""});
  CHECK(b.given == 240 && b.taken == 300);
  CHECK(t.rivals.at({0, "visitor"}).given == 600 && t.rivals.at({0, "bot1"}).taken == 180);
  ga::RivalKey who;
  int64_t n = 0;
  CHECK(ga::totals_most_damaged(t, who, n) && who.name == "visitor" && n == 600);
  CHECK(ga::totals_most_damaged_by(t, who, n) && who.account == 8 && n == 300);
  CHECK(!ga::totals_most_damaged(ga::Totals{}, who, n));
  // The log reads back to the same rivals.
  ga::Matches again;
  ga::matches_trust(again, key(1));
  std::istringstream log(m.log);
  std::string line, error;
  while (std::getline(log, line)) CHECK_MSG(ga::matches_line(again, line, error), error);
  CHECK(ga::totals_sum(again, 7, {}).rivals == t.rivals);
  // A guest's or a bot's rivals add to nothing.
  CHECK(ga::totals_sum(m, 0, {}).rivals.empty());
}

TEST(matches_pairs_keep_every_player_s_damage_across_games) {
  ga::Matches m;
  ga::matches_trust(m, key(1));
  gn::MatchReport a = duel(1);
  a.players[0].rivals = {{1, 100, 60}, {2, 30, 5}};
  a.players[1].rivals = {{0, 60, 100}};
  a.players[2].rivals = {{0, 5, 30}};
  ga::matches_add(m, key(1), a);
  gn::MatchReport b = duel(2);
  b.game = "q2";
  b.players[0].name = "Annie";  // the same account
  b.players[0].rivals = {{1, 40, 10}};
  b.players[1].rivals = {{0, 10, 40}};
  ga::matches_add(m, key(1), b);
  ga::matches_add(m, key(2), duel(3));  // an unlisted server's counts for nobody
  const ga::DamagePairs all = ga::pairs_sum(m, {}, 0);
  const ga::RivalKey ann{7, ""}, guest{0, "visitor"}, bot{0, "bot1"};
  CHECK(all.at({ann, guest}) == 140 && all.at({guest, ann}) == 70 && all.at({bot, ann}) == 5);
  CHECK(ga::pairs_sum(m, {.game = "q2"}, 0).at({ann, guest}) == 40);
  const auto each = ga::damage_by_player(all);
  CHECK(each.at(ann).given == 170 && each.at(ann).taken == 75);
  CHECK(each.at(ann).most == guest && each.at(ann).most_n == 140);
  CHECK(each.at(guest).most_by == ann && each.at(bot).given == 5);
  // Read back from the log, the same pairs.
  ga::Matches again;
  ga::matches_trust(again, key(1));
  std::istringstream log(m.log);
  std::string line, error;
  while (std::getline(log, line)) CHECK_MSG(ga::matches_line(again, line, error), error);
  CHECK(again.pairs == m.pairs);
}
