// server/scale_run.hpp, as the program it is: the sample game's server started with --scale writes
// scaling.cfg, shows the first port of its range with no server running, starts one there for the
// first player and shows the next port, starts a second for whoever joins that, tells the third
// there is no room, and takes every server with it when it ends.
//
// ge:summary Test: --scale run as a process: asleep, a server a port, one empty port shown, the end
// ge:keywords test server scaling scale_main gesample child-process port-range state-file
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
#include "net/session.hpp"
#include "net/status.hpp"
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
  gn::SessionClient session;
  gn::Reason refused = gn::Reason::none;
  explicit Player(uint64_t seed) {
    gn::Address any;
    gn::parse_address("127.0.0.1:0", any);
    gn::open_udp_transport(t, any, nullptr);
    gn::NodeConfig c;
    c.protocol = gs::sample_game().protocol;
    c.channels.count = 1;
    c.channels.delivery[0] = gn::Delivery::reliable;
    c.seed = seed;
    gn::node_init(node, c, t);
    gn::session_client_init(session, node, 0);
  }
  void join(uint16_t port) {
    gn::session_client_join(session, gn::loopback_v4(port), "player", 0, clock_us());
  }
  bool seated() const { return session.state == gn::ClientState::seated; }
  ~Player() { gn::close_transport(t); }
  void step() {
    gn::node_update(node, clock_us());
    for (const gn::Event& e : node.events)
      if (e.type == gn::EventType::connect_failed) refused = e.reason;
    gn::session_client_update(session, clock_us());
    gn::node_flush(node, clock_us());
  }
};

}  // namespace

TEST(scale_run_a_range_of_ports_from_sleep_to_the_end) {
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
  std::ofstream(cfg) << "scale_max_players 2\nscope base {\n  scale_port \"" << kPort << "-"
                     << kPort + 2 << "\"\n  scale_args \"+set sv_maxclients 1\"\n}\n";
  std::ofstream(typed) << "";
  const std::string log = (home / "log.txt").string();
  long pid = 0;
  std::string error;
  CHECK_MSG(gs::spawn_detached({program, "--scale=" + cfg.string(), "--root=" + home.string(),
                                "--commands=" + typed.string()},
                               home.string(), log, pid, error),
            error);
  Player one(11), two(22), three(33);
  const auto until = [&](const std::function<bool()>& done, bool second) {
    for (const int64_t end = clock_us() + 20'000'000; clock_us() < end;) {
      one.step();
      if (second) two.step();
      if (second) three.step();
      if (done()) return true;
      if (pid > 0 && !gs::process_alive(pid)) return false;
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
  };
  // Nothing runs: the port answers in a server's words, learned from one that has ended again.
  CHECK_MSG(until([&] { return read(log).find("its port answers") != std::string::npos; }, false),
            read(log));
  CHECK_MSG(until([&] { return read(log).find("base#1 has ended") != std::string::npos; }, false),
            read(log));
  // A browser's question gets the engine's own record, as from a server that runs; `name` is the
  // server's, "" when the port says nothing for a second.
  const auto shown = [&](uint16_t port) {
    gn::Transport hub;
    gn::Address any;
    gn::parse_address("127.0.0.1:0", any);
    gn::open_udp_transport(hub, any, nullptr);
    uint64_t cookie = 0;
    gn::Status told;
    bool have = false;
    const int64_t end = clock_us() + 1'000'000;
    int64_t asked = 0;
    until(
        [&] {
          uint8_t b[gn::kMaxDatagram];
          gn::Address from;
          for (int n; (n = gn::transport_receive(hub, b, sizeof b, from, clock_us())) >= 0;)
            have = gn::status_read_reply(b, static_cast<size_t>(n), 9, cookie, told) ==
                       gn::StatusReply::status ||
                   have;
          if (clock_us() - asked > 200'000) {
            asked = clock_us();
            const size_t n = gn::status_ask(gs::sample_game().protocol, 9, cookie, b);
            gn::transport_send(hub, gn::loopback_v4(port), b, n, asked);
          }
          return have || clock_us() > end;
        },
        true);
    gn::close_transport(hub);
    return have ? told.name : std::string();
  };
  const std::string name = shown(kPort);
  CHECK_MSG(!name.empty(), read(log));
  CHECK(shown(kPort + 1).empty());
  // The first player's join starts the first one, and the next port is shown, by its own name.
  one.join(kPort);
  CHECK_MSG(until([&] { return one.seated(); }, false), read(log));
  CHECK_MSG(until([&] { return read(state).find("\"people\":1") != std::string::npos; }, false),
            read(state));
  CHECK(shown(kPort) == name);
  const std::string next = shown(kPort + 1);
  CHECK_MSG(next == name + " #2", next);
  CHECK(shown(kPort + 2).empty());
  CHECK(read(log).find("base#2 starts") == std::string::npos);
  // A second player there starts the second; the third has his address and finds no place left.
  two.join(kPort + 1);
  CHECK_MSG(until([&] { return two.seated(); }, true), read(log));
  CHECK(read(log).find("base#2 starts") != std::string::npos);
  three.join(kPort + 2);
  CHECK_MSG(until([&] { return three.refused != gn::Reason::none; }, true), read(log));
  CHECK_MSG(three.refused == gn::Reason::denied_no_room, gn::reason_name(three.refused));
  CHECK(one.seated());
  std::ofstream(typed, std::ios::app) << "quit\n";
  CHECK_MSG(until([&] { return !gs::process_alive(pid); }, true), read(log));
  CHECK_MSG(read(log).find("every server has ended") != std::string::npos, read(log));
  CHECK(!fs::exists(state));
  ge::test::clear_dir(home);
}
