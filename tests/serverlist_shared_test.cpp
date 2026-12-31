// engine/serverlist/browser_shared.cpp: JOIN A GAME asks the masters of the servers folder beside
// its own settings, and a list the player wrote in a setting moves into the folder at the next
// open; a default stays a default.
//
// ge:summary Test: JOIN A GAME's shared masters asked, and the player's own lists moved there
// ge:keywords test server-browser shared-servers servers-folder sb_masters moved
// ge:skill net testing
#include <filesystem>
#include <fstream>
#include <string>

#include "console/console.hpp"
#include "net/shared_servers.hpp"
#include "serverlist_net.hpp"
#include "temp_dir.hpp"

using namespace browser_net;
namespace fs = std::filesystem;

namespace {

fs::path scratch(const char* name) {
  const fs::path dir = fs::temp_directory_path() / "ge_serverlist_shared_test" / name;
  ge::test::clear_dir(dir);
  return dir;
}

}  // namespace

TEST(the_folders_master_is_asked) {
  Net net;
  net.host("!one|dm3|2");
  const fs::path data = scratch("asked");
  net::SharedServer s;
  s.address = net::to_string(net::sim_address(2, 27000));
  s.game = "arena";
  std::string error;
  CHECK_MSG(net::write_shared_server(net::shared_servers_folder(data.string()), s, error), error);
  ServerBrowser page;
  BrowserGame g = net.game(page);
  g.masters.clear();
  g.folder = data.string();
  g.id = "duel";  // another game's page leaves it alone
  CHECK(page.open(g) && !page.asks_masters());
  g.id = "arena";
  CHECK(page.open(g) && page.asks_masters());
}

TEST(a_list_the_player_wrote_moves_to_the_folder_once) {
  Net net;
  const fs::path data = scratch("moved");
  console::Console con;
  ServerBrowser page;
  page.attach(con);
  con.execute("sb_masters \"10.0.0.1:27000 10.0.0.2\"");
  con.execute("sb_hubmasters 10.0.0.3");
  con.execute("sb_rendezvous 10.0.0.4");
  BrowserGame g = net.game(page);
  g.folder = data.string();
  g.id = "arena";
  CHECK(page.open(g));
  CHECK(con.cvars().find("sb_masters")->value.empty());
  CHECK(con.cvars().find("sb_hubmasters")->value.empty());
  CHECK(con.cvars().find("sb_rendezvous")->value == "10.0.0.4");  // a join reads it there
  const net::SharedServers all = net::read_shared_servers(data / "servers");
  CHECK(all.all.size() == 3 && all.problems.empty());
  int community = 0;
  for (const net::SharedServer& s : all.all) {
    CHECK(!s.announce);
    community += s.community ? 1 : 0;
    if (s.address.starts_with("10.0.0.2")) CHECK(s.address == "10.0.0.2:27000");
  }
  CHECK(community == 1);
  CHECK(page.open(g) && net::read_shared_servers(data / "servers").all.size() == 3);
}

TEST(a_default_is_not_moved) {
  Net net;
  const fs::path data = scratch("default");
  console::Console con;
  ServerBrowser page;
  page.attach(con);
  con.cvars().begin_defaults();
  con.cvars().set("sb_masters", "10.0.0.1:27000", console::Source::local);
  con.cvars().keep_defaults();
  BrowserGame g = net.game(page);
  g.folder = data.string();
  g.id = "arena";
  CHECK(page.open(g));
  CHECK(con.cvars().find("sb_masters")->value == "10.0.0.1:27000");
  CHECK(!fs::exists(data / "servers" / "masters"));
}

TEST(the_masters_a_game_ships_are_asked_on_a_fresh_install) {
  Net net;
  const std::string master = net::to_string(net::sim_address(2, 27000));
  const net::ShippedServer ships[] = {{"ours", master.c_str(), "arena"},
                                      {"dead", "no-such-master.invalid:27000", "arena"}};
  const fs::path data = scratch("ships");
  ServerBrowser page;
  BrowserGame g = net.game(page);
  g.masters.clear();
  g.shipped = ships;
  g.id = "duel";
  CHECK(page.open(g) && !page.asks_masters());
  g.id = "arena";
  CHECK(page.open(g) && page.asks_masters());  // with no data folder
  g.folder = data.string();
  CHECK(page.open(g) && page.asks_masters());
  CHECK(!fs::exists(data / "servers" / "masters"));
  net::SharedServer off;
  off.address = master;
  off.game = "arena";
  off.ask = false;
  std::string error;
  CHECK_MSG(net::write_shared_server(data / "servers", off, error), error);
  CHECK(page.open(g) && !page.asks_masters());
}
