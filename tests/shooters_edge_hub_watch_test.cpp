// What the hub starts setv with to show a match in the page: a relay's stream by its address or its
// host's name, a server with no relay joined directly, and which servers that can be done for.
//
// ge:summary The hub's Watch: setv's arguments through a relay and direct, the servers it can join
// ge:keywords hub watch relay_args hub_watches direct relay-host locked
// ge:skill net testing
#include <algorithm>
#include <string>
#include <vector>

#include "check.hpp"
#include "net/address.hpp"
#include "shooters_edge/hub/installs.hpp"
#include "shooters_edge/hub/watch.hpp"
#include "shooters_edge/net/net_module.hpp"

namespace gn = ge::net;
namespace sh = shooters_edge::hub;

namespace {

bool has(const std::vector<std::string>& args, const std::string& word) {
  return std::find(args.begin(), args.end(), word) != args.end();
}

ge::hub::RelayAsk ask() {
  ge::hub::RelayAsk a;
  CHECK(gn::parse_address("192.0.2.7:27500", a.server));
  a.port = 29000;
  a.web_port = 29001;
  a.master = "127.0.0.1:27000";
  return a;
}

}  // namespace

TEST(a_relays_stream_is_taken_as_the_servers_match) {
  ge::hub::RelayAsk a = ask();
  a.relay.id = "4";
  a.relay.host = "tv.example.org:28000";
  std::vector<std::string> args = sh::relay_args(a);
  CHECK(has(args, "--server=tv.example.org:28000") && has(args, "--stream=4"));
  CHECK(has(args, "--match-of=192.0.2.7:27500") && has(args, "--delay=0"));
  CHECK(has(args, "--port=29000") && has(args, "--web=29001"));
  CHECK(has(args, "--master=127.0.0.1:27000") && has(args, "--name=relay"));
  a.relay.host.clear();
  a.relay.title = "Cup TV";
  CHECK(gn::parse_address("192.0.2.9:28000", a.relay.at));
  args = sh::relay_args(a);
  CHECK(has(args, "--server=192.0.2.9:28000") && has(args, "--name=Cup TV"));
}

TEST(a_server_without_a_relay_is_joined_behind_our_own_delay) {
  ge::hub::RelayAsk a = ask();
  a.direct = true;
  const std::vector<std::string> args = sh::relay_args(a);
  const shooters_edge::net::NetModule* home = shooters_edge::net::home_net_module();
  if (home == nullptr || !home->tv_watch_web) {
    CHECK(args.empty());  // this build's TV cannot show a watched server to a page
    return;
  }
  CHECK(args.size() > 2 && args[0] == "+set" && args[1] == "fs_basegame" && args[2] == home->id);
  CHECK(has(args, "--watch=192.0.2.7:27500") && has(args, "--web=29001"));
  sh::hub_opened(home->id, "/games/mine");  // the files the hub draws from, shown to the server
  CHECK(has(sh::relay_args(a), "--content=/games/mine"));
  sh::hub_opened(home->id, "");
  for (const std::string& w : args)  // the live match's delay is setv's own to choose
    CHECK(w.find("--delay") == std::string::npos && w.find("--server") == std::string::npos);
  // The server asks for its map: the watcher is told where the hub keeps maps.
  sh::WatchMapPlaces maps;
  sh::watch_map_places(maps, "another", "https://maps.example.org/", "/other/maps");
  CHECK(maps.folders.empty() && maps.sources.empty());
  sh::watch_map_places(maps, home->id, "https://maps.example.org/", "/packs/fetched");
  const std::vector<std::string> with = sh::relay_args(a, maps);
  CHECK(has(with, "--maps=/packs/fetched") && has(with, "--maps=/packs"));
  CHECK(has(with, "--map-sources=https://maps.example.org/"));
}

// The TV node is the match's own game's, whichever game this build starts with.
TEST(each_game_is_watched_by_its_own_tv) {
  int watched = 0;
  for (const shooters_edge::net::NetModule* m : shooters_edge::net::net_modules()) {
    ge::hub::RelayAsk a = ask();
    a.direct = true;
    a.game = m->id;
    const std::vector<std::string> args = sh::relay_args(a);
    gn::Status s;
    s.keys = {{"*game", m->id}};
    CHECK(sh::hub_watches(s) == m->tv_watch_web);
    CHECK_MSG(args.empty() == !m->tv_watch_web, m->id);
    if (args.empty()) continue;
    watched++;
    CHECK_MSG(args[2] == m->id && has(args, "--watch=192.0.2.7:27500"), args[2]);
    // The home game's map folders are told to its own watcher alone.
    const sh::WatchMapPlaces maps{{"/packs/fetched"}, "https://maps.example.org/"};
    CHECK_MSG(has(sh::relay_args(a, maps), "--maps=/packs/fetched") ==
                  (m == shooters_edge::net::home_net_module()),
              m->id);
  }
  CHECK(watched > 0);
  ge::hub::RelayAsk a = ask();
  a.game = "nosuchgame";
  CHECK(sh::relay_args(a).empty());
}

TEST(only_an_open_server_is_watched) {
  const shooters_edge::net::NetModule* home = shooters_edge::net::home_net_module();
  gn::Status s;
  CHECK(!sh::hub_watches(s));  // it names no game
  if (home == nullptr) return;
  s.keys = {{"*game", home->id}};
  CHECK(sh::hub_watches(s) == home->tv_watch_web);
  s.locked = true;
  CHECK(!sh::hub_watches(s));
  s.locked = false;
  s.keys = {{"*game", "nosuchgame"}};
  CHECK(!sh::hub_watches(s));
}
