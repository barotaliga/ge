// engine/serverlist/browser_quick.cpp: which server quick join takes and what it says; the list
// asked for first when it never was; the routes' key and the words for a way through a hop.
//
// ge:summary Tests JOIN A GAME's quick join, the quickjoin command, and the routes' key and words
// ge:keywords test server-browser quick-join quickjoin best-server routes-key route-words
// ge:skill net testing
#include "serverlist_net.hpp"

using namespace browser_net;
using serverlist::BrowserResult;

namespace {

struct Quick {
  Net net;
  console::Console con;
  ServerBrowser page;
  std::vector<std::string> said;
  std::string joined;
  Quick() {
    page.attach(con);
    con.add_command("connect", "", [this](console::Console&, const console::Args& a) {
      joined = a.size() > 1 ? a[1] : "";
    });
  }
  void open(const BrowserGame& g) {
    page.open(g);
    net.run(page, 1.5);
  }
  BrowserResult press(bool BrowserInput::*key) { return page.input(pressed(key)); }
  // The name of the server the last connect went to.
  std::string where() {
    con.run();
    for (const net::ServerEntry& e : page.list().entries)
      if (net::to_string(e.address) == joined) return e.info.name;
    return {};
  }
};

}  // namespace

TEST(people_come_before_an_empty_server_and_what_he_lacks_is_passed_over) {
  Quick q;
  q.net.host("empty|dm2|0");
  q.net.host("full|dm2|8");
  q.net.host("nomap|dm9|3|a,b,c");
  q.net.host("people|dm2|2|a,b");
  BrowserGame g = q.net.game(q.page);
  g.has_map = [](const std::string& map) { return map != "dm9"; };
  q.open(g);
  CHECK(q.press(&BrowserInput::quick) == BrowserResult::join);
  CHECK(q.where() == "people");
  CHECK(q.page.note().starts_with("Joining people: 2 playing, "));
  // The search narrows it, and a letter is the key.
  q.page.set_search("full");
  BrowserInput letter;
  letter.typed = "j";
  CHECK(q.page.input(letter) == BrowserResult::none);
  CHECK(q.page.note() == "No server to join: 1 full.");
  q.page.set_search("nobody of that name");
  q.press(&BrowserInput::quick);
  CHECK(q.page.note() == "No server passes your search and filters.");
}

TEST(a_friends_server_wins_a_near_tie) {
  Quick q;
  q.net.host("one|dm2|1|a");
  q.net.host("two|dm2|1|zed");
  q.net.host("three|dm2|1|b");
  q.open(q.net.game(q.page));
  q.page.toggle_friend("zed");
  q.press(&BrowserInput::quick);
  CHECK(q.where() == "two");
  q.page.toggle_friend("zed");
  q.page.toggle_favourite(q.page.rows()[2]);
  const std::string third =
      q.page.list().entries[static_cast<size_t>(q.page.rows()[0])].info.name;  // now the first
  q.press(&BrowserInput::quick);
  CHECK(q.where() == third);
}

TEST(quickjoin_asks_for_the_list_first) {
  Quick q;
  q.net.host("alone|dm2|1|a");
  q.con.append("quickjoin");
  q.con.run();
  CHECK(!q.page.quick_joining());  // nobody said which game
  CHECK(q.page.note() == "There is no list of servers to join from.");
  q.page.offer([&] { return q.net.game(q.page); });
  q.con.append("quickjoin");
  q.con.run();
  CHECK(q.page.quick_joining());
  q.net.run(q.page, 2.5);
  CHECK(!q.page.quick_joining());
  CHECK(q.where() == "alone");
  CHECK(q.page.input({}) == BrowserResult::join);  // the page is done, once
  CHECK(q.page.input({}) == BrowserResult::none);
  // Two minutes on, it asks again before it joins; a key ends the wait.
  q.net.run(q.page, 121, 0.05);
  q.net.forget_asked();
  q.press(&BrowserInput::quick);
  CHECK(q.page.quick_joining());
  q.press(&BrowserInput::down);
  CHECK(!q.page.quick_joining());
}

TEST(the_routes_key_finds_a_way_and_the_words_say_it) {
  Quick q;
  q.net.host("far|dm2|1|a");
  q.net.host("hop|dm3|0");
  net::sim_set_path(q.net.sim, 1, 10, {.latency_ms = 60});
  BrowserGame g = q.net.game(q.page);
  q.open(g);
  q.press(&BrowserInput::routes);
  CHECK(q.page.note() == "This game knows no other way to a server.");

  net::Transport ways;
  net::open_sim_transport(ways, q.net.sim, net::sim_address(3, 27002));
  g.forwarder_net = &ways;
  g.routes.is_forwarder = [](const net::ServerInfo& s) { return s.name == "hop"; };
  g.routes.ask = ask;
  // Whatever the hop says, it has 1 ms to the far server.
  g.routes.read = [](const uint8_t*, size_t, forward::Reach& out) {
    out = {{net::sim_address(10, 27500), 1}};
    return true;
  };
  q.open(g);
  const auto index_of = [&](std::string_view name) {
    for (const int i : q.page.rows())
      if (q.page.list().entries[static_cast<size_t>(i)].info.name == name) return i;
    return -1;
  };
  q.press(&BrowserInput::routes);
  CHECK(q.con.cvars().find("sb_findroutes")->value == "1");
  q.net.run(q.page, 1.5);
  CHECK(q.page.note() == "One server is nearer by another way.");
  const std::string words = q.page.route_words(index_of("far"));
  CHECK(words.find(" through hop, ") != std::string::npos && words.ends_with(" straight"));
  CHECK(q.page.route_words(index_of("hop")).empty());
  q.press(&BrowserInput::routes);
  CHECK(q.page.route_words(index_of("far")).empty());
  net::close_transport(ways);
}

TEST(watching_goes_through_the_games_own_observe) {
  Quick q;
  q.net.host("one|dm2|1|a");
  q.con.cvars().add({"spectator", "0"});
  std::string watched;
  BrowserGame g = q.net.game(q.page);
  g.watch = nullptr;
  q.open(g);
  // No observe: the setting, then the connect; W says the game can't.
  CHECK(!q.page.can_watch());
  CHECK(q.press(&BrowserInput::watch) == BrowserResult::none);
  CHECK(q.page.note() == "This game can't watch a match.");
  q.con.execute("observebr one:27500");
  q.con.run();
  CHECK(q.joined == "one:27500" && q.con.cvars().find("spectator")->value == "1");
  // With it: that command alone.
  q.con.cvars().set("spectator", "0", console::Source::code);
  q.joined.clear();
  q.con.add_command("observe", "", [&](console::Console&, const console::Args& a) {
    watched = a.size() > 1 ? a[1] : "";
  });
  q.con.execute("observebr one:27500");
  q.con.run();
  CHECK(watched == "one:27500" && q.joined.empty());
  CHECK(q.con.cvars().find("spectator")->value == "0");
  watched.clear();
  CHECK(q.page.can_watch());
  CHECK(q.press(&BrowserInput::watch) == BrowserResult::join);
  q.con.run();
  CHECK(watched == net::to_string(q.page.list().entries[0].address) && q.joined.empty());
  // A game that knows this one can't be watched says so.
  g.watch = [](const net::ServerInfo&, const net::Address&) { return std::string(); };
  q.open(g);
  CHECK(q.press(&BrowserInput::watch) == BrowserResult::none);
  CHECK(q.page.note() == "This server can't be watched.");
}
