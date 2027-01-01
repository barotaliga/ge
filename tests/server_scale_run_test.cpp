// server/scale_run.hpp, as the program it is: the sample game's server started with --scale writes
// scaling.cfg, answers on the game's one port, opens a second server when the first is full, seats
// the next player there through the same port, and takes every server with it when it ends.
//
// ge:summary Test: --scale run as a process: the cfg written, a second server, one port, the end
// ge:keywords test server scaling scale_main gesample child-process one-port-per-game state-file
// ge:skill net testing
#include "server/scale_run.hpp"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <thread>

#include "check.hpp"
#include "net/address.hpp"
#include "net/node.hpp"
#include "net/transport.hpp"
#include "server/process.hpp"
#include "server/sample.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
namespace gs = ge::server;
namespace gn = ge::net;

namespace {

std::string read(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  std::ostringstream s;
  s << in.rdbuf();
  return s.str();
}

int64_t clock_us() {
  return std::chrono::duration_cast<std::chrono::microseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

// A player as the sample game's port sees one.
struct Player {
  gn::Transport t;
  gn::Node node;
  Player(uint16_t port, uint64_t seed) {
    gn::Address any;
    gn::parse_address("127.0.0.1:0", any);
    gn::open_udp_transport(t, any, nullptr);
    gn::NodeConfig c;
    c.protocol = gs::sample_game().protocol;
    c.seed = seed;
    gn::node_init(node, c, t);
    gn::node_connect(node, gn::loopback_v4(port), clock_us());
  }
  ~Player() { gn::close_transport(t); }
  void step() {
    gn::node_update(node, clock_us());
    gn::node_flush(node, clock_us());
  }
};

}  // namespace

TEST(scale_run_one_port_a_second_server_and_the_end) {
  const fs::path dir = fs::path(gs::self_dir(nullptr)).parent_path();
  const std::string program = gs::program_path(dir.string(), "gesample");
  if (!fs::exists(program)) {
    std::printf("skipped: no gesample beside the tests (make build makes it)\n");
    return;
  }
  constexpr uint16_t kPort = 27671;
  const fs::path home = fs::temp_directory_path() / "ge_scale_run_test";
  ge::test::clear_dir(home);
  fs::create_directories(home);
  const fs::path cfg = home / "scaling.cfg", state = home / "scaling-state.json",
                 typed = home / "typed.txt";
  std::ofstream(cfg) << "scale_max_servers 2\nscope base {\n  scale_port " << kPort
                     << "\n  scale_args \"+set sv_maxclients 1\"\n}\n";
  std::ofstream(typed) << "";
  const std::string log = (home / "log.txt").string();
  long pid = 0;
  std::string error;
  CHECK_MSG(gs::spawn_detached({program, "--scale=" + cfg.string(), "--root=" + home.string(),
                                "--commands=" + typed.string()},
                               home.string(), log, pid, error),
            error);
  Player one(kPort, 11), two(kPort, 22);
  const auto until = [&](const std::function<bool()>& done, bool second) {
    for (const int64_t end = clock_us() + 20'000'000; clock_us() < end;) {
      one.step();
      if (second) two.step();
      if (done()) return true;
      if (pid > 0 && !gs::process_alive(pid)) return false;
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
  };
  CHECK_MSG(until([&] { return gn::node_connected_count(one.node) == 1; }, false), read(log));
  CHECK_MSG(until([&] { return read(log).find("base#2 is up") != std::string::npos; }, false),
            read(log));
  gn::node_connect(two.node, gn::loopback_v4(kPort), clock_us());
  CHECK_MSG(until([&] { return gn::node_connected_count(two.node) == 1; }, true), read(log));
  CHECK_MSG(until(
                [&] {
                  const std::string s = read(state);
                  return s.find("\"slot\":1") != std::string::npos &&
                         s.find("limit of 2 servers") != std::string::npos;
                },
                true),
            read(state));
  CHECK(gn::node_connected_count(one.node) == 1);
  std::ofstream(typed, std::ios::app) << "quit\n";
  CHECK_MSG(until([&] { return !gs::process_alive(pid); }, true), read(log));
  CHECK_MSG(read(log).find("every server has ended") != std::string::npos, read(log));
  CHECK(!fs::exists(state));
  ge::test::clear_dir(home);
}
