// `secli servers find`, `filters` and `join` in the words of each classic game: a stand-in server
// of Quake, Quake II and Quake III Arena on the loopback, each game's files a folder with one map.
// A server found says whether the player has its map and what a join takes, as JOIN A GAME does; a
// password given is sent and never shown; a game whose files are not here is no game to join.
//
// ge:summary Test: secli finds and joins a server of each classic game, as JOIN A GAME shows it
// ge:keywords test secli servers-find servers-join servers-filters browser_game has_map ruleset
// ge:keywords password not-added quake2 quake3
// ge:skill agent-interface net testing
#include <array>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "check.hpp"
#include "cli/game/gamecli.hpp"
#include "core/json_read.hpp"
#include "net/address.hpp"
#include "net/udp_socket.hpp"
#include "shooters_edge/cli/spec.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
namespace gc = ge::gamecli;
namespace gn = ge::net;

namespace {

struct Game {
  const char* word;    // `--game=`'s
  const char* id;      // fs_basegame's
  const char* folder;  // its base game's
  const char* map;     // on the stand-in, and in the player's files
  const char* answer;  // the stand-in's, after the four 0xff bytes
};

const std::array<Game, 3> kGames = {{
    {"quake", "q1", "id1", "dm3",
     "n\\hostname\\Friday\\map\\dm3\\maxclients\\8\\needpass\\1\\ruleset\\smackdown\n"
     "3 12 5 40 \"Ann\" \"base\" 4 4 \"red\"\n"},
    {"quake2", "q2", "baseq2", "q2dm1",
     "print\n\\hostname\\Friday\\mapname\\q2dm1\\maxclients\\8\\needpass\\1\\ruleset\\smackdown\n"
     "5 40 \"Ann\"\n"},
    {"quake3", "q3", "baseq3", "q3dm6",
     "statusResponse\n\\sv_hostname\\^^22Fri^7day\\mapname\\q3dm6\\sv_maxclients\\8\\g_needpass\\1"
     "\\ruleset\\smackdown\n5 40 \"Ann\"\n"},
}};

// A server on the loopback that gives every question the game's status answer.
struct StandIn {
  gn::UdpSocket sock;
  std::atomic<bool> stop{false};
  std::thread thread;

  bool open(const Game& game) {
    std::string error;
    if (!gn::udp_open(sock, gn::loopback_v4(0), &error)) return false;
    thread = std::thread([this, said = "\xff\xff\xff\xff" + std::string(game.answer)] {
      std::array<uint8_t, 1500> packet{};
      while (!stop) {
        gn::Address from;
        if (gn::udp_receive(sock, packet.data(), packet.size(), from) > 4)
          gn::udp_send(sock, from, reinterpret_cast<const uint8_t*>(said.data()), said.size());
        else
          std::this_thread::sleep_for(std::chrono::milliseconds(1));
      }
    });
    return true;
  }
  std::string address() const { return "127.0.0.1:" + std::to_string(sock.local.port); }
  ~StandIn() {
    stop = true;
    if (thread.joinable()) thread.join();
  }
};

fs::path install_of(const fs::path& root, const Game& g) { return root / g.id; }

// The CLI on `root`'s own folders, with the installs made there.
int run(std::vector<std::string> args, std::string& out, const fs::path& root) {
  static const gc::Spec spec = [] {
    gc::Spec s = shooters_edge::cli::spec();
    s.masters.shipped = {};  // no test asks the internet's
    return s;
  }();
  const std::string home = (root / "home").string();
#ifdef _WIN32
  _putenv_s("APPDATA", home.c_str());
#else
  setenv("HOME", home.c_str(), 1);
  setenv("XDG_DATA_HOME", home.c_str(), 1);
#endif
  args.push_back("--state=" + (root / "state").string());
  args.push_back("--logs=" + (root / "logs").string());
  for (const Game& g : kGames)
    if (fs::exists(install_of(root, g)))
      args.push_back("--fs_basedir_" + std::string(g.id) + "=" + install_of(root, g).string());
  return gc::run(spec, args, out, (root / "bin").string());
}

ge::core::FlatJson parse(const std::string& out) {
  ge::core::FlatJson j;
  std::string error;
  if (!ge::core::read_flat(out, j, error, true)) ge::test::fail(__FILE__, __LINE__, error + out);
  return j;
}

fs::path fresh(const char* name) {
  const fs::path p = fs::temp_directory_path() / name;
  std::error_code ec;
  fs::remove_all(p, ec);
  fs::create_directories(p, ec);
  return p;
}

void add_install(const fs::path& root, const Game& g, bool map) {
  const fs::path maps = install_of(root, g) / g.folder / "maps";
  fs::create_directories(maps);
  if (map) std::ofstream(maps / (std::string(g.map) + ".bsp")) << "a map";
}

}  // namespace

TEST(a_server_of_each_game_is_found_and_joined_as_its_page_shows_it) {
  const fs::path root = fresh("ge_secli_servers_find");
  for (const Game& g : kGames) {
    StandIn server;
    if (!server.open(g)) {
      ge::test::skip("no loopback socket here");
      return;
    }
    add_install(root, g, false);
    const std::string game = "--game=" + std::string(g.word);
    std::string out;
    CHECK_MSG(run({"servers", "find", "--server=" + server.address(), game, "--lan=0", "--json"},
                  out, root) == 0,
              out);
    ge::core::FlatJson j = parse(out);
    CHECK_MSG(j["result.servers.0.name"].text == "Friday", out);
    CHECK_MSG(j["result.servers.0.map"].text == g.map, out);
    CHECK_MSG(out.find("ruleset smackdown") != std::string::npos, out);
    CHECK_MSG(out.find("\"map_missing\":true") != std::string::npos, out);
    add_install(root, g, true);
    CHECK(run({"servers", "find", "--server=" + server.address(), game, "--lan=0", "--json"}, out,
              root) == 0);
    CHECK_MSG(out.find("\"map_missing\":false") != std::string::npos, out);

    // Locked: refused without the password; with it, the window's words carry it, never shown.
    CHECK(run({"servers", "join", server.address(), game, "--dry-run"}, out, root) == 1);
    CHECK_MSG(run({"servers", "join", server.address(), game, "--dry-run", "--anyway",
                   "--password=s3cret"},
                  out, root) == 0,
              out);
    CHECK_MSG(out.find("+set password ***") != std::string::npos, out);
    CHECK_MSG(out.find("s3cret") == std::string::npos, out);
    CHECK_MSG(out.find("+connect " + server.address()) != std::string::npos, out);
    CHECK_MSG(out.find("fs_basegame " + std::string(g.id)) != std::string::npos, out);
  }
  ge::test::clear_dir(root);
}

TEST(a_game_without_its_files_is_left_out_and_not_joined) {
  const fs::path root = fresh("ge_secli_servers_not_added");
  add_install(root, kGames[0], true);
  std::string out;
  CHECK_MSG(run({"servers", "join", "127.0.0.1:9", "--game=quake3", "--dry-run", "--anyway"}, out,
                root) != 0,
            out);
  CHECK_MSG(out.find("is not added") != std::string::npos, out);
  CHECK_MSG(run({"servers", "filters", "--game=all", "--json"}, out, root) == 0, out);
  for (const Game& g : kGames)
    CHECK_MSG(out.find("\"game\":\"" + std::string(g.word) + "\"") != std::string::npos, out);
  ge::test::clear_dir(root);
}
