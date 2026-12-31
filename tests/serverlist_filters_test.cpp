// engine/serverlist/browser_filters.cpp: the saved searches on, off, together and written to their
// settings, and the filter rows stepped both ways, the standing ones and a game's own.
//
// ge:summary Tests the server browser's saved searches and its filters as rows to step
// ge:keywords test server-browser saved-filter sb_filter1 sb_filters filter-rows step
// ge:skill net testing
#include "serverlist_net.hpp"

using namespace browser_net;

namespace {

struct Seated {
  Net net;
  console::Console con;
  ServerBrowser page;
  Seated() {
    page.attach(con);
    net.host("alpha|dm2|1");
    net.host("beta|dm3|0");
    net.host("gamma|dm3|2|*one,*two");
  }
  void open() {
    page.open(net.game(page));
    net.run(page, 1.5);
  }
  std::string cvar(const char* name) { return con.cvars().find(name)->value; }
  serverlist::FilterRow row(const char* name) {
    for (const serverlist::FilterRow& r : page.filter_rows())
      if (r.name == name) return r;
    return {};
  }
  void step(const char* name, int way) {
    const auto rows = page.filter_rows();
    for (size_t i = 0; i < rows.size(); i++)
      if (rows[i].name == name) return page.step_filter(static_cast<int>(i), way);
    CHECK_MSG(false, name);
  }
};

}  // namespace

TEST(saved_searches_are_on_together_and_kept_in_their_settings) {
  Seated s;
  s.open();
  CHECK(s.page.saved_filters()[0].name == "PLAYERS" && !s.page.saved_filters()[0].on);
  BrowserInput one;
  one.saved = 0;
  s.page.input(one);  // people, so not the one with two bots
  CHECK((names(s.page) == Names{"alpha"}));
  CHECK(s.page.filter_label() == "PLAYERS");
  CHECK(s.cvar("sb_filters") == "1");
  s.page.toggle_saved(0);
  CHECK(s.page.rows().size() == 3 && s.cvar("sb_filters").empty());

  s.page.save_filter(2, "DM3 = \"BOTS\"", "map:dm3 \"gam\"");
  CHECK(s.cvar("sb_filter3") == "DM3  BOTS=map:dm3 ''gam''");  // a cfg's line can hold it
  CHECK(s.page.saved_filters()[2].words == "map:dm3 \"gam\"");
  s.page.toggle_saved(2);
  CHECK((names(s.page) == Names{"gamma"}));
  s.page.toggle_saved(0);
  CHECK(s.page.rows().empty() && s.cvar("sb_filters") == "13");
  s.page.save_filter(2, "", "");
  CHECK((names(s.page) == Names{"alpha"}));
  CHECK(!s.page.saved_filters()[2].on);
  s.page.toggle_saved(5);  // nothing saved there
  s.page.toggle_saved(12);
  CHECK((names(s.page) == Names{"alpha"}));
}

TEST(every_filter_is_a_row_that_steps_both_ways) {
  Seated s;
  s.open();
  CHECK(s.row("ONLY BOTS").value == "SHOWN");
  s.step("ONLY BOTS", 1);
  CHECK((names(s.page) == Names{"alpha", "beta"}));
  CHECK(s.row("ONLY BOTS").on);
  s.step("ONLY BOTS", -1);
  s.step("EMPTY SERVERS", 1);
  CHECK((names(s.page) == Names{"alpha"}));
  s.step("EMPTY SERVERS", 1);
  CHECK(s.row("EMPTY SERVERS").value == "ONLY THEM");
  CHECK((names(s.page) == Names{"beta", "gamma"}));
  s.step("EMPTY SERVERS", 1);
  CHECK(s.page.rows().size() == 3);
  s.step("MODE", 1);
  CHECK(s.row("MODE").value == "DUEL" && s.page.rows().size() == 2);
  s.step("MODE", 1);
  CHECK(s.row("MODE").value == "FFA" && s.page.rows().size() == 1);
  s.step("MODE", 1);
  CHECK(!s.row("MODE").on);
  s.step("PING", -1);
  CHECK(s.row("PING").value == "UNDER 250");
  s.step("PING", 1);
  CHECK(s.row("PING").value == "ANY");
  s.step("MOD", 1);  // none names a folder
  CHECK(!s.row("MOD").on);
}

TEST(a_games_own_filter_steps_back_as_well) {
  Seated s;
  BrowserGame g = s.net.game(s.page);
  g.filters = {{"TIME", "", "timelimit", {{1, "20 minutes", "20", true}, {2, "not 20", "20"}}}};
  s.page.open(g);
  s.net.run(s.page, 1.5);
  s.step("TIME", -1);
  CHECK(s.row("TIME").value == "NOT 20" && s.page.rows().empty());
  s.step("TIME", -1);
  CHECK(s.row("TIME").value == "20 MINUTES" && s.page.rows().size() == 3);
  s.step("TIME", -1);
  CHECK(!s.row("TIME").on);
}
