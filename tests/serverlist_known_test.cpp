// engine/serverlist/browser_known.cpp: a page opened again shows what it knew at once and asks only
// what has aged, masters and web lists by their own ages, a silent server hourly; the search over
// the list; and the servers on the screen asked first. All on the simulated network and a clock of
// the test's.
//
// ge:summary Tests the server browser's kept servers, gentle asking and search on a simulated net
// ge:keywords test server-browser server-index stale gentle asked-again search set_search ask-first
// ge:skill net testing
#include <algorithm>
#include <filesystem>
#include <string>

#include "serverlist_net.hpp"

using namespace browser_net;

TEST(a_page_opened_again_shows_what_it_knew_before_a_word_from_the_network) {
  TempFolder dir;
  Net net;
  net.host("alpha|dm2|1");
  net.host("beta|dm3|0");
  {
    ServerBrowser first;
    BrowserGame g = net.game(first);
    g.folder = dir.at.string();
    g.id = "tested";
    CHECK(first.open(g));
    CHECK(first.rows().empty());
    net.run(first, 2);
    CHECK((names(first) == Names{"alpha", "beta"}));
    CHECK(!first.stale(0) && !first.stale(1));
  }
  CHECK(std::filesystem::exists(dir.at / "servers" / "tested.servers"));
  net.forget_asked();
  net.start_s += 3600;
  net.hosts[1]->says.clear();  // gone since
  ServerBrowser again;
  again.frame(2);  // the network's time goes on
  BrowserGame g = net.game(again);
  g.folder = dir.at.string();
  g.id = "tested";
  CHECK(again.open(g));
  CHECK((names(again) == Names{"alpha", "beta"}));
  CHECK(again.stale(0) && again.stale(1));
  net.run(again, 0.1);
  CHECK(net.master_asked == 1);
  net.run(again, 5);
  CHECK((names(again) == Names{"alpha"}));  // the silent one goes, as sb_hidedead says
  CHECK(!again.stale(again.rows()[0]));
}

TEST(a_reopen_asks_nothing_that_is_fresh) {
  Net net;
  net.host("alpha|dm2|1");
  console::Console con;
  ServerBrowser page;
  page.attach(con);
  con.cvars().set("sb_liveupdate", "0", console::Source::local);  // the selected one's own pace
  const BrowserGame g = net.game(page);
  page.open(g);
  net.run(page, 1.5);
  net.forget_asked();
  page.open(g);  // under thirty seconds later
  CHECK((names(page) == Names{"alpha"}));
  CHECK(!page.stale(page.rows()[0]) && !page.refreshing());
  net.run(page, 1);
  CHECK(net.asked() == 0 && net.master_asked == 0);
  net.start_s += 60;
  page.open(g);  // the server has aged, its master not
  CHECK(page.stale(page.rows()[0]));
  net.run(page, 1);
  CHECK(net.asked() == 1 && net.master_asked == 0);
  net.start_s += 31;
  page.input(pressed(&BrowserInput::refresh));  // pressed for: the master too
  net.run(page, 1);
  CHECK(net.asked() == 2 && net.master_asked == 1);
  CHECK(page.asks_masters());
}

TEST(a_server_long_silent_is_asked_once_an_hour) {
  Net net;
  net.host("alpha|dm2|1");
  net.host("");
  ServerBrowser page;
  const BrowserGame g = net.game(page);
  for (int n = 0; n < serverlist::kSilentAfter; n++) {
    page.open(g);
    net.run(page, 5);
    net.start_s += 60;
  }
  net.forget_asked();
  page.open(g);
  net.run(page, 5);
  CHECK(net.hosts[0]->asked >= 1);
  CHECK(net.hosts[1]->asked == 0);
  net.start_s += 3600;
  page.open(g);
  net.run(page, 5);
  CHECK(net.hosts[1]->asked == 3);  // its three tries
}

TEST(the_ones_with_people_are_asked_before_the_empty_ones) {
  Net net;
  for (int n = 0; n < 40; n++) net.host("s" + std::to_string(n) + "|dm2|" + (n >= 36 ? "3" : "0"));
  ServerBrowser page;
  const BrowserGame g = net.game(page);
  page.open(g);
  net.run(page, 3);
  CHECK(page.rows().size() == 40);
  net.forget_asked();
  net.start_s += 60;
  page.open(g);
  net.run(page, 3);
  CHECK(net.order.size() == 40);
  // 24 rows of the screen first, then those with somebody on.
  for (int n = 36; n < 40; n++) {
    const auto at = std::find(net.order.begin(), net.order.end(), n) - net.order.begin();
    CHECK(at < 30);
  }
}

TEST(the_typed_words_narrow_the_list) {
  Net net;
  net.host("alpha|dm2|1");
  net.host("beta|dm3|0");
  ServerBrowser page;
  BrowserGame g = net.game(page);
  g.words.map_title = [](std::string_view map) {
    return std::string(map == "dm3" ? "The Abandoned Base" : "");
  };
  page.open(g);
  net.run(page, 1.5);
  page.set_search("abandoned");
  CHECK((names(page) == Names{"beta"}));
  CHECK(page.match(page.rows()[0]).in(serverlist::kServerMapTitle));
  CHECK(page.hidden() == 1);
  CHECK(page.filter_label() == "SEARCH abandoned");
  page.set_search("players:>0");
  CHECK((names(page) == Names{"alpha"}));
  page.set_search("timelimit:20 dm");
  CHECK(page.rows().size() == 2);
  page.set_search("fraglimits:20");
  CHECK(page.rows().empty());
  CHECK(page.note() == "No server sends \"fraglimits\".");
  page.set_search("is:recent");
  CHECK(page.rows().empty());
  page.set_search("");
  CHECK(page.rows().size() == 2 && page.note().empty());
  page.input(pressed(&BrowserInput::join));
  page.set_search("is:recent");
  CHECK(page.rows().size() == 1);
}

TEST(one_opens_own_words_show_only_what_they_name) {
  Net net;
  net.host("alpha|dm2|1");
  net.host("beta|dm3|0");
  ServerBrowser page;
  const BrowserGame g = net.game(page);
  page.open(g);
  net.run(page, 1.5);
  page.use_sources({"quake2://" + net::to_string(net::sim_address(11, 27500))});
  page.open(g);
  CHECK((names(page) == Names{"beta"}));
  net.run(page, 1.5);
  CHECK((names(page) == Names{"beta"}));
}

TEST(what_an_open_s_own_words_find_does_not_stay_on_the_player_s_page) {
  Net net;
  net.host("alpha|dm2|1");
  net.host("beta|dm3|0");
  ServerBrowser page;
  BrowserGame g = net.game(page);
  g.masters.clear();
  page.use_sources({"quake2://" + net::to_string(net::sim_address(11, 27500))});
  page.open(g);
  net.run(page, 1.5);
  CHECK((names(page) == Names{"beta"}));
  page.open(g);
  net.run(page, 1.5);
  CHECK(names(page).empty());
}
