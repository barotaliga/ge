// The match log's lines, as a statistics tool reads them, and a server's settings for the file.
//
// ge:summary Test: the match log's lines and clock, and sv_matchlog read
// ge:keywords test match-log log-line kill-line sv_matchlog sv_matchlog_sync
// ge:skill classic testing
#include "shooters_edge/classic/match_log.hpp"

#include "check.hpp"

namespace gc = ge::classic;

TEST(a_line_starts_with_the_matchs_clock) {
  std::string text;
  gc::log_line(text, 0, gc::log_begins("\\mapname\\one"));
  gc::log_line(text, 187999, gc::log_enters(2));
  gc::log_line(text, int64_t{60000} * 1234, gc::log_ends());
  CHECK_MSG(
      text == "  0:00 InitGame: \\mapname\\one\n  3:07 ClientBegin: 2\n1234:00 ShutdownGame:\n",
      text);
}

TEST(a_log_that_is_off_keeps_nothing) {
  gc::MatchLogText log;
  gc::log_line(log, 0, "Warmup:");
  CHECK(log.text.empty());
  log.on = true;
  gc::log_line(log, 0, gc::log_warmup());
  CHECK(log.text == "  0:00 Warmup:\n");
}

TEST(each_thing_has_its_line) {
  CHECK(gc::log_kill({1, 2, 10, "Anna", "Bo", "MOD_RAILGUN"}) ==
        "Kill: 1 2 10: Anna killed Bo by MOD_RAILGUN");
  CHECK(gc::log_kill({.victim = 2, .means = 16, .victim_name = "Bo", .means_name = "lava"}) ==
        "Kill: 1022 2 16: <world> killed Bo by lava");
  CHECK(gc::log_item(3, "weapon_railgun") == "Item: 3 weapon_railgun");
  CHECK(gc::log_known(3, "n\\Cy") == "ClientUserinfoChanged: 3 n\\Cy");
  CHECK(gc::log_comes(3) == "ClientConnect: 3" && gc::log_leaves(3) == "ClientDisconnect: 3");
  CHECK(gc::log_say("Cy", "hi all") == "say: Cy: hi all");
  CHECK(gc::log_say_side("Cy", "hi") == "sayteam: Cy: hi");
  CHECK(gc::log_say_to("tell", "Cy", "Bo", "psst") == "tell: Cy to Bo: psst");
  CHECK(gc::log_over("Fraglimit hit.") == "Exit: Fraglimit hit.");
  CHECK(gc::log_score(12, 40, 1, "Bo") == "score: 12  ping: 40  client: 1 Bo");
  CHECK(gc::log_side_scores(3, 4) == "red:3  blue:4");
}

TEST(a_server_names_the_file_and_is_told_what_is_wrong) {
  ge::server::ServerConfig c;
  ge::gen3::MatchLog log;
  std::string error;
  CHECK(gc::match_log_settings(c, log, error) && log.name.empty() && !log.sync);
  c.rules["sv_matchlog"] = "matches.log";
  c.rules["sv_matchlog_sync"] = "1";
  CHECK(gc::match_log_settings(c, log, error) && log.name == "matches.log" && log.sync);
  for (const char* bad : {"../x.log", "a/b.log", ".hidden", "c:x"}) {
    c.rules["sv_matchlog"] = bad;
    error.clear();
    CHECK(!gc::match_log_settings(c, log, error) && error.starts_with("sv_matchlog \""));
  }
  CHECK(log.name == "matches.log");
}
