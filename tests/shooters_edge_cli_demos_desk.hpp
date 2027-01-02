// What the tests of secli's demo commands stand on: a hub on the loopback, and a player's folders
// with the CLI run over them.
//
// ge:summary Test helpers: a stand-in hub and a desk to run secli's demo commands on
// ge:keywords test-helper secli demos stand-in-hub file-server desk
// ge:skill agent-interface testing
#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <thread>
#include <vector>

#include "check.hpp"
#include "cli/game/gamecli.hpp"
#include "core/json_read.hpp"
#include "net/file_server.hpp"
#include "shooters_edge/cli/no_boxes.hpp"
#include "shooters_edge/cli/spec.hpp"
#include "temp_dir.hpp"

namespace shooters_edge::test {

namespace fs = std::filesystem;
namespace gc = ge::gamecli;
namespace gn = ge::net;

// A hub on this machine: paths to bytes.
struct Site {
  gn::FileServer server;
  std::map<std::string, std::string> files;
  std::atomic<int> asked{0};
  std::atomic<bool> over{false};
  std::thread hand;
  bool open() {
    std::string why;
    if (!gn::file_server_open(
            server, gn::loopback_v4(0), {},
            [this](const std::string& path, std::vector<uint8_t>& out) {
              asked++;
              const auto f = files.find(path);
              if (f == files.end()) return false;
              out.assign(f->second.begin(), f->second.end());
              return true;
            },
            why)) {
      ge::test::skip("no loopback TCP socket here: " + why);
      return false;
    }
    hand = std::thread([this] {
      for (double now_s = 0; !over; now_s += 0.001) {
        gn::file_server_step(server, now_s);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
      }
    });
    return true;
  }
  std::string address() const {
    return "hub:127.0.0.1:" + std::to_string(server.listener.local.port);
  }
  ~Site() {
    over = true;
    if (hand.joinable()) hand.join();
    gn::file_server_close(server);
  }
};

struct Desk {
  fs::path root;
  std::string out;
  ge::core::FlatJson j;
  explicit Desk(const std::string& name) : root(fs::temp_directory_path() / name) {
    shooters_edge::cli::no_program_boxes();  // as `secli` itself does: some start no program
    ge::test::clear_dir(root);
    fs::create_directories(root / "q1" / "id1" / "maps");
    fs::create_directories(root / "bin");
    std::ofstream(root / "q1" / "id1" / "maps" / "dm3.bsp") << "a map";
  }
  ~Desk() { ge::test::clear_dir(root); }

  int run(std::vector<std::string> args) {
    const std::string home = (root / "home").string();
#ifdef _WIN32
    _putenv_s("APPDATA", home.c_str());
#else
    setenv("HOME", home.c_str(), 1);
    setenv("XDG_DATA_HOME", home.c_str(), 1);
#endif
    for (const std::string& a :
         {"--fs_basedir_q1=" + (root / "q1").string(), "--state=" + (root / "state").string(),
          "--logs=" + (root / "logs").string(), std::string("--json")})
      args.push_back(a);
    const int rc = gc::run(shooters_edge::cli::spec(), args, out, (root / "bin").string());
    std::string error;
    j.clear();
    if (!ge::core::read_flat(out, j, error, true)) ge::test::fail(__FILE__, __LINE__, error + out);
    return rc;
  }
  std::string text(const std::string& at) { return j["result." + at].text; }
  double number(const std::string& at) { return j["result." + at].number; }
};

}  // namespace shooters_edge::test
