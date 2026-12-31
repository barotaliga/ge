// engine/serverlist/browser_people.cpp: favourites, friends and the last joined first in the list
// and kept in their settings, a full server waited for with nothing else asked, and what is known
// of a server before a join.
//
// ge:summary Tests the server browser's favourites, friends, recent, waiting for a slot, facts
// ge:keywords test server-browser favourite friends recent server-group wait-for-a-slot facts watch
// ge:skill net testing
#include "serverlist_net.hpp"

using namespace browser_net;
using serverlist::BrowserResult;
using serverlist::ServerGroup;

namespace {

struct Seated {
  Net net;
  console::Console con;
  ServerBrowser page;
  Seated() {
    page.attach(con);
    con.cvars().set("sb_sortservers", "1", console::Source::local);  // by name
    con.cvars().set("sb_liveupdate", "0", console::Source::local);
    net.host("alpha|dm2|1|Nabbe");
    net.host("beta|dm3|0");
    net.host("gamma|dm3|2|K\xc3\xa5re,Ylva");
    net.host("omega|dm2|8|a,b,c,d,e,f,g,h");
  }
  void open() {
    page.open(net.game(page));
    net.run(page, 1.5);
  }
  std::string cvar(const char* name) { return con.cvars().find(name)->value; }
  std::string order() const {
    std::string out;
    for (const int i : page.rows())
      out += page.list().entries[static_cast<size_t>(i)].info.name.substr(0, 1);
    return out;
  }
  int at(const char* name) const {
    for (const int i : page.rows())
      if (page.list().entries[static_cast<size_t>(i)].info.name == name) return i;
    return -1;
  }
  void pick(const char* name) {
    BrowserInput up = pressed(&BrowserInput::up), down = pressed(&BrowserInput::down);
    for (int n = 0; n < 9; n++) page.input(up);
    for (int n = 0; n < 9 && page.rows()[static_cast<size_t>(page.selected())] != at(name); n++)
      page.input(down);
  }
};

}  // namespace

TEST(favourites_friends_and_the_last_joined_stand_first) {
  Seated s;
  s.open();
  CHECK(s.order() == "abgo");
  s.page.toggle_friend("KARE");  // capitals and accents do not matter
  CHECK(s.cvar("sb_friends") == "KARE");
  CHECK(s.order() == "gabo" && s.page.group(s.at("gamma")) == ServerGroup::friends);
  CHECK((s.page.friends_on(s.at("gamma")) == std::vector<int>{0}));
  s.pick("omega");
  s.page.input(pressed(&BrowserInput::favourite));
  CHECK(s.order() == "ogab" && s.page.is_favourite(s.at("omega")));
  CHECK(s.cvar("sb_servers") == net::to_string(net::sim_address(13, 27500)));
  s.pick("beta");
  s.page.input(pressed(&BrowserInput::join));
  s.open();
  CHECK(s.order() == "ogba" && s.page.group(s.at("beta")) == ServerGroup::recent);
  s.page.set_search("is:favourite");
  CHECK(s.order() == "o");
  s.page.set_search("friend:");
  CHECK(s.order() == "g");
  s.page.set_search("");
  s.page.toggle_favourite(s.at("omega"));
  s.page.toggle_friend("k\xc3\xa5re");
  CHECK(s.cvar("sb_servers").empty() && s.cvar("sb_friends").empty());
  CHECK(s.order() == "bago");
}

TEST(a_full_server_is_waited_for_until_a_place_is_free) {
  Seated s;
  net::Transport mine;
  net::open_sim_transport(mine, s.net.sim, net::sim_address(1, 27002));
  BrowserGame g = s.net.game(s.page);
  g.wait_net = &mine;
  s.page.open(g);
  s.net.run(s.page, 1.5);
  s.pick("alpha");
  s.page.input(pressed(&BrowserInput::wait));
  CHECK(!s.page.waiting());  // there is a place
  s.pick("omega");
  s.page.input(pressed(&BrowserInput::wait));
  CHECK(s.page.waiting().value_or(serverlist::WaitingFor{}).name == "omega");
  s.net.forget_asked();
  s.net.run(s.page, 60, 0.05);
  CHECK(s.net.asked() == 12 && s.net.hosts[3]->asked == 12);  // it alone, every 5 s
  const auto now = s.page.waiting().value_or(serverlist::WaitingFor{});
  CHECK(now.seconds == 60 && now.people == 8);
  CHECK(!s.page.take_opened());
  s.net.hosts[3]->says = "omega|dm2|7";
  s.net.run(s.page, 6, 0.05);
  CHECK(!s.page.waiting());
  const auto opened = s.page.take_opened();
  CHECK(opened && *opened == net::sim_address(13, 27500));
  CHECK(!s.page.take_opened());

  s.net.hosts[3]->says = "omega|dm2|8";
  s.page.wait_for(s.at("omega"));
  s.net.forget_asked();
  s.net.run(s.page, 31 * 60, 0.25);
  CHECK(!s.page.waiting() && !s.page.take_opened());
  CHECK(s.net.asked() > 200 && s.net.asked() < 220);  // 60 in five minutes, then half as often
  net::close_transport(mine);
}

TEST(what_a_join_takes_is_said_before_it) {
  Seated s;
  BrowserGame g = s.net.game(s.page);
  g.has_map = [](const std::string& map) { return map == "dm2"; };
  g.needs = [](const net::ServerInfo& i) {
    return i.name == "beta" ? std::vector<std::string>{"PASSWORD"} : std::vector<std::string>{};
  };
  std::string watched;
  s.con.add_command("seewatch", "", [&](console::Console&, const console::Args& a) {
    watched = a.size() > 1 ? a[1] : "";
  });
  g.watch = [](const net::ServerInfo& i, const net::Address&) {
    return i.name == "gamma" ? std::string("seewatch gamma") : std::string();
  };
  s.page.open(g);
  s.net.run(s.page, 1.5);
  const serverlist::ServerFacts beta = s.page.facts(s.at("beta"));
  CHECK(beta.map_missing && beta.needs.size() == 1 && !beta.watchable && !beta.locked);
  CHECK(!s.page.facts(s.at("alpha")).map_missing);
  CHECK(s.page.record(s.at("gamma")).players.size() == 2);
  s.page.set_search("is:downloads");
  CHECK(s.order() == "bg");
  s.page.set_search("is:watchable");
  CHECK(s.order() == "g");
  CHECK(s.page.input(pressed(&BrowserInput::watch)) == BrowserResult::join);
  s.con.run();
  CHECK(watched == "gamma");
  s.page.set_search("");
  s.pick("alpha");
  CHECK(s.page.input(pressed(&BrowserInput::watch)) == BrowserResult::none);
}
