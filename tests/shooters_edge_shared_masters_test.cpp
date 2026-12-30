// The masters the game's programs share (net/shared_masters.hpp): every built game ships its own,
// a program that told no data folder asks and tells none, and a file in the folder switches one
// off, adds one, or asks to be told of a server.
//
// ge:summary The shared masters in the classic games: shipped rows, the folder, asked and announced
// ge:keywords shared-masters shipped_masters asked_masters announce_masters program_masters
// ge:skill net shooter
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/menu/servers_page.hpp"
#include "shooters_edge/net/game_browse.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/shared_masters.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
namespace gn = ge::net;
namespace sn = shooters_edge::net;

namespace {

bool holds(const std::vector<std::string>& list, const std::string& word) {
  return std::find(list.begin(), list.end(), word) != list.end();
}

void put(const fs::path& at, const std::string& text) {
  fs::create_directories(at.parent_path());
  std::ofstream(at) << text;
}

}  // namespace

TEST(each_game_ships_masters_and_the_folder_has_the_last_word) {
  // Every classic game ships masters, each under its own id with a port, no address twice.
  std::vector<std::string> seen;
  for (const gn::ShippedServer& s : sn::shipped_masters()) {
    CHECK_MSG(sn::net_module(s.game) != nullptr, s.name);
    CHECK_MSG(std::string(s.address).find(':') != std::string::npos, s.address);
    CHECK_MSG(!holds(seen, s.address), s.address);
    seen.emplace_back(s.address);
  }
  for (const char* id : {"q1", "q2", "q3"})
    if (const sn::NetModule* m = sn::net_module(id); m != nullptr)
      CHECK_MSG(m->asks.shipped.size() >= 2, id);

  // Nothing told: no master is asked or told, whatever the setting says.
  const sn::NetModule* home = sn::home_net_module();
  if (home == nullptr || home->asks.shipped.empty()) return;
  const std::string id = home->id;
  const std::string first = home->asks.shipped[0].address, second = home->asks.shipped[1].address;
  CHECK(sn::asked_masters(id, "").empty());
  CHECK(sn::announce_masters(id, "shared").empty());
  {
    shooters_edge::menu::ServersPage page;
    sn::browse_for(page, id);
    CHECK(page.game.shipped.empty() && page.game.folder.empty());
  }

  const fs::path data = fs::temp_directory_path() / "se_shared_masters_test";
  ge::test::clear_dir(data);
  put(data / "servers/masters/off.cfg", "address " + first + "\ngame " + id + "\nask 0\n");
  put(data / "servers/masters/mine.cfg", "address 10.0.0.9:27000\ngame " + id + "\nannounce 1\n");
  put(data / "servers/masters/other.cfg", "address 10.0.0.8:27000\ngame other\nannounce 1\n");
  put(data / "servers/masters/ours.cfg", "address 10.0.0.7:27900\ntype community\nannounce 1\n");
  sn::set_shared_data(data.string());
  {
    shooters_edge::menu::ServersPage page;
    sn::browse_for(page, id);
    CHECK(page.game.folder == data.string());
    CHECK(page.game.shipped.size() == sn::shipped_masters().size());
  }
  const std::vector<std::string> asked = sn::asked_masters(id, "10.0.0.1:27000,shared");
  CHECK(!asked.empty() && asked[0] == "10.0.0.1:27000");
  CHECK(holds(asked, "10.0.0.9:27000") && holds(asked, second));
  CHECK(!holds(asked, first) && !holds(asked, "10.0.0.8:27000") && !holds(asked, "shared"));

  // Told of a server: only the game's own file that says so, and none once sv_master names others.
  CHECK(sn::announce_masters(id, "shared") == std::vector<std::string>{"10.0.0.9:27000"});
  CHECK(sn::announce_masters(id, "").empty());

  // The programs' --master: the engine's masters, or a game's own.
  const fs::path folder = gn::shared_servers_folder(data.string());
  std::vector<gn::Address> at;
  std::vector<std::string> said;
  std::string error;
  CHECK(sn::program_masters(nullptr, "shared", folder, at, said, error));
  CHECK(at.size() == 1 && gn::to_string(at[0]) == "10.0.0.7:27900");
  CHECK(sn::program_masters(home, "shared 10.0.0.2:5", folder, at, said, error));
  CHECK(at.size() == 2 && gn::to_string(at[0]) == "10.0.0.9:27000" &&
        gn::to_string(at[1]) == "10.0.0.2:5");
  CHECK(sn::program_masters(nullptr, "", folder, at, said, error) && at.empty() && said.empty());
  CHECK(sn::servers_trace(folder).size() == 5);
  fs::remove_all(data);
}
