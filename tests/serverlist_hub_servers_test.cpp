// engine/serverlist/hub_servers.hpp and browser_hubs.cpp: a hub's own JSON read back as servers,
// and a page that asks a hub on this machine once a minute, shows what it says before any server
// answered and keeps a server's own answer over it.
//
// ge:summary Tests the server browser's hubs: the JSON read back, the page that asks one
// ge:keywords test server-browser hub-source sb_hubs read_hub_servers relays streams
// ge:skill net testing
#include "serverlist/hub_servers.hpp"

#include <chrono>
#include <thread>

#include "net/tcp_socket.hpp"
#include "serverlist_net.hpp"

using namespace browser_net;

namespace {

// As a hub answers (hub/api.cpp), for the simulated server 10.
std::string listing(const std::string& game, int age_s) {
  return R"({"game":"Arena","count":2,"servers":[{"address":")" +
         net::to_string(net::sim_address(10, 27500)) +
         R"(","kind":"game","answered":true,"age_s":)" + std::to_string(age_s) + R"(,"game":")" +
         game +
         R"(","name":"by hub","map":"dm6","mode":"4on4","phase":"playing","time_left_s":90,)"
         R"("humans":1,"bots":1,"spectators":1,"max_players":8,"locked":true,"players":[)"
         R"({"name":"zed","team":"red","frags":12,"ping_ms":25,"minutes":4,"bot":false,"spectator":false,"colour":"#ff0000"},)"
         R"({"name":"tin","team":"blue","frags":3,"ping_ms":0,"bot":true,"spectator":false},)"
         R"({"name":"eve","frags":0,"spectator":true}],)"
         R"("teams":[{"name":"red","frags":12,"colour":"#d8402f"},{"name":"blue","frags":3}],)"
         R"("streams":[{"node":"127.0.0.1:27800","stream":3,"delay_s":5,"viewers":2,"locked":false}],)"
         R"("relays":[{"at":"127.0.0.1:30000","id":"7","title":"Cup","viewers":9}],)"
         R"("keys":{"timelimit":"20","a.b":"c"}},{"address":"127.0.0.1:1","answered":false}]})";
}

// One loopback web server that gives every caller `body`.
struct Web {
  net::TcpListener listener;
  std::string body;
  int asked = 0;
  std::vector<net::TcpStream> open;
  std::vector<std::string> heard;
  Web() {
    std::string why;
    CHECK(net::tcp_listen(listener, net::ipv4(127, 0, 0, 1, 0), &why));
  }
  std::string url() const {
    return "http://127.0.0.1:" + std::to_string(listener.local.port) + "/";
  }
  void step() {
    for (net::TcpStream in; net::tcp_accept(listener, in); in = {}) {
      open.push_back(in);
      heard.emplace_back();
    }
    for (size_t i = 0; i < open.size(); i++) {
      net::TcpStream& t = open[i];
      if (t.handle == -1) continue;
      net::tcp_pump(t);
      std::vector<uint8_t> got;
      net::tcp_take_bytes(t, got);
      heard[i].append(got.begin(), got.end());
      if (heard[i].find("\r\n\r\n") == std::string::npos) continue;
      asked++;
      const std::string r =
          "HTTP/1.1 200 OK\r\nContent-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
      net::tcp_send_bytes(t, reinterpret_cast<const uint8_t*>(r.data()), r.size());
      for (int k = 0; k < 100000 && !t.out.empty(); k++) net::tcp_pump(t);
      net::tcp_close(t);
    }
  }
};

struct Seated {
  Net net;
  Web hub;
  console::Console con;
  ServerBrowser page;
  BrowserGame game;
  Seated(const char* of, int age_s) {
    page.attach(con);
    hub.body = listing(of, age_s);
    con.cvars().set("sb_hubs", hub.url(), console::Source::local);
    game = net.game(page);
    game.hub_game = "q1";
    game.watch = [](const net::ServerInfo& s, const net::Address&) {
      return s.relays.empty() ? std::string() : "watch " + s.relays[0].id;
    };
  }
  ~Seated() { net::tcp_close_listener(hub.listener); }
  // The socket is real, so the page's short steps wait for it a little.
  void run_until_shown(bool answered) {
    for (int n = 0; n < 2000; n++) {
      hub.step();
      net.run(page, 0.001, 0.001);
      if (!page.rows().empty() &&
          page.list().entries[static_cast<size_t>(page.rows()[0])].answered == answered)
        return;
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
  }
};

}  // namespace

TEST(a_hubs_servers_are_read_whole) {
  std::vector<serverlist::HubServer> all;
  CHECK(serverlist::read_hub_servers(listing("q1", 40), all));
  CHECK(all.size() == 1);  // the one that never answered the hub is nothing to show
  const serverlist::HubServer& s = all.at(0);
  CHECK(s.address == net::sim_address(10, 27500) && s.game == "q1" && s.age_s == 40);
  CHECK(s.info.name == "by hub" && s.info.map == "dm6" && s.info.mode == "4on4");
  CHECK(s.info.players == 2 && s.info.bots == 1 && net::people(s.info) == 1);
  CHECK(s.info.locked && s.info.time_left_s == 90 && s.info.max_players == 8);
  CHECK(s.info.roster.at(0).frags == 12 && s.info.roster.at(0).ping_ms == 25);
  CHECK(s.info.roster.at(1).bot && s.info.roster.at(2).spectator);
  CHECK(s.info.team_scores.at(0).score == 12 && s.info.team_scores.at(0).colour == 0xd8402f);
  CHECK(s.info.relays.at(0).id == "7" && s.streams.at(0).stream == 3);
  CHECK(s.info.keys.size() == 2 && s.info.keys.at(0).first == "a.b");
  CHECK(!serverlist::read_hub_servers("<html>", all) && all.empty());
  CHECK(!serverlist::read_hub_servers("{\"error\":\"no\"}", all));
}

TEST(a_page_shows_what_a_hub_says_until_the_server_answers) {
  Seated s("q1", 5);
  s.net.host("");  // the server itself says nothing yet
  s.page.open(s.game);
  s.run_until_shown(false);
  CHECK((names(s.page) == Names{"by hub"}));
  const int at = s.page.rows().at(0);
  CHECK(s.page.stale(at) && s.page.record(at).streams.size() == 1);
  CHECK(s.page.facts(at).watchable);
  CHECK(s.page.still_url(at) == s.hub.url() + "still/q1/dm6.jpg");
  CHECK(s.hub.heard.at(0).starts_with("GET /v1/servers?has_players=1 "));

  s.net.hosts[0]->says = "by itself|dm2|1|zed";
  s.run_until_shown(true);
  CHECK((names(s.page) == Names{"by itself"}));
  CHECK(s.page.facts(s.page.rows().at(0)).watchable);  // the hub's relay stays with it

  // Once a minute, however often it is refreshed or opened.
  s.page.refresh();
  s.page.open(s.game);
  for (int n = 0; n < 50; n++) {
    s.hub.step();
    s.net.run(s.page, 1, 0.1);
  }
  CHECK(s.hub.asked == 1);
  CHECK((names(s.page) == Names{"by itself"}));
  for (int n = 0; n < 200 && s.hub.asked < 2; n++) {
    s.hub.step();
    s.net.run(s.page, 0.1, 0.1);
  }
  CHECK(s.hub.asked == 2);
}

TEST(another_games_servers_are_left_out) {
  Seated s("q2", 5);
  s.page.open(s.game);
  for (int n = 0; n < 200; n++) {
    s.hub.step();
    s.net.run(s.page, 0.001, 0.001);
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  CHECK(s.hub.asked == 1 && s.page.known().servers().empty());
}
