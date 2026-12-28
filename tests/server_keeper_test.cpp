// engine/server/keeper.hpp: helpers end with the program that started them, also when it is
// killed; one that was dropped is left alone; and a helper does not hold the program's sockets.
//
// ge:summary Test: helper programs end with a killed parent and never hold its ports
// ge:keywords test server process keeper orphan killed parent inherit socket close-on-exec
// ge:skill net testing
#include "server/keeper.hpp"

#include "check.hpp"

#ifndef _WIN32
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

#include "net/address.hpp"
#include "net/tcp_socket.hpp"
#include "net/udp_socket.hpp"
#include "server/process.hpp"

using namespace ge::server;

namespace {

// A helper that writes "up" to its log once it listens and "asked" when it is asked to stop. Its
// log is read, not its process id: an ended orphan keeps its id until the system collects it.
struct Helper {
  std::string log;
  long pid = 0;
};

std::string base() {
  static const std::string at =
      (std::filesystem::temp_directory_path() / ("ge_keeper_" + std::to_string(::getpid())))
          .string();
  return at;
}

Helper helper(const std::string& name) {
  Helper h;
  h.log = base() + "_" + name + ".log";
  std::string error;
  spawn_detached(
      {"/bin/sh", "-c", "trap 'echo asked; exit 0' TERM; echo up; while :; do sleep 0.05; done"},
      "", h.log, h.pid, error);
  return h;
}

bool says(const std::string& log, const std::string& word) {
  std::ifstream f(log);
  std::string line;
  while (std::getline(f, line)) {
    if (line == word) return true;
  }
  return false;
}

bool comes(const std::string& log, const std::string& word) {
  for (int i = 0; i < 200; i++) {
    if (says(log, word)) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(25));
  }
  return false;
}

void remove_log(const Helper& h) {
  std::error_code ec;
  std::filesystem::remove(h.log, ec);
}

}  // namespace

TEST(server_keeper_a_killed_programs_helpers_end_and_a_dropped_one_is_left) {
  base();  // named before the fork, so both sides mean the same files
  // The program: two helpers, one dropped, then killed where it stands once told to.
  const std::string logs[2] = {base() + "_kept.log", base() + "_dropped.log"};
  int told[2];
  CHECK(::pipe(told) == 0);
  const pid_t parent = ::fork();
  if (parent == 0) {
    Keeper k;
    std::string error;
    long pids[2] = {0, 0};
    if (keeper_open(k, error)) {
      for (int i = 0; i < 2; i++) {
        const Helper h = helper(i == 0 ? "kept" : "dropped");
        pids[i] = h.pid;
        keeper_add(k, h.pid);
        comes(h.log, "up");
      }
      keeper_drop(k, pids[1]);
    }
    (void)!::write(told[1], pids, sizeof pids);
    ::raise(SIGKILL);
  }
  long pids[2] = {0, 0};
  CHECK(::read(told[0], pids, sizeof pids) == static_cast<ssize_t>(sizeof pids));
  int status = 0;
  ::waitpid(parent, &status, 0);
  ::close(told[0]);
  ::close(told[1]);
  const Helper kept{logs[0], pids[0]}, dropped{logs[1], pids[1]};
  CHECK(kept.pid > 0 && dropped.pid > 0);
  if (kept.pid <= 0 || dropped.pid <= 0) return;
  CHECK(comes(kept.log, "asked"));
  CHECK(!says(dropped.log, "asked") && process_alive(dropped.pid));
  ::kill(static_cast<pid_t>(dropped.pid), SIGTERM);
  remove_log(kept);
  remove_log(dropped);
}

TEST(server_keeper_closed_stops_what_it_has) {
  Keeper k;
  std::string error;
  CHECK(keeper_open(k, error));
  const Helper h = helper("closed");
  keeper_add(k, h.pid);
  CHECK(comes(h.log, "up"));
  keeper_close(k);
  CHECK(comes(h.log, "asked"));
  CHECK(k.handle == -1);
  CHECK(!process_alive(h.pid));
  remove_log(h);
}

TEST(server_keeper_a_helper_does_not_hold_our_ports) {
  using namespace ge::net;
  Address any;
  CHECK(parse_address("127.0.0.1:0", any));
  UdpSocket udp, udp_again;
  TcpListener tcp, tcp_again;
  CHECK(udp_open(udp, any, nullptr) && tcp_listen(tcp, any, nullptr));
  const Address udp_at = udp.local, tcp_at = tcp.local;
  const Helper h = helper("ports");
  CHECK(comes(h.log, "up"));  // until it runs its own program it is a copy of this one, ports too
  udp_close(udp);
  tcp_close_listener(tcp);
  CHECK(udp_open(udp_again, udp_at, nullptr));
  CHECK(tcp_listen(tcp_again, tcp_at, nullptr));
  udp_close(udp_again);
  tcp_close_listener(tcp_again);
  std::string error;
  process_stop(h.pid, 1000, error);
  remove_log(h);
}

#else

TEST(server_keeper_opens_and_closes) {
  ge::server::Keeper k;
  std::string error;
  CHECK(ge::server::keeper_open(k, error));
  ge::server::keeper_close(k);
  CHECK(k.handle == -1);
}

#endif
