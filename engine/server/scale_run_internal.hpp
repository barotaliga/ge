// `--scale`'s own state, for the files it is defined in: a game with its range of ports and the
// servers on them, and the process that keeps them all.
//
// ge:summary The --scale process's state: games, ports, children; shared by scale_run*.cpp
// ge:keywords server scaling supervisor internal Scaler Game Child
// ge:skill net
// ge:test tests/server_scale_run_test.cpp
#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "console/commands_file.hpp"
#include "console/console.hpp"
#include "server/keeper.hpp"
#include "server/main_internal.hpp"
#include "server/router_ports.hpp"
#include "server/scale_beside.hpp"
#include "server/scale_config.hpp"
#include "server/scale_front.hpp"
#include "server/scale_measure.hpp"
#include "server/scale_policy.hpp"
#include "server/terminal.hpp"

namespace ge::server::scale_detail {

namespace fs = std::filesystem;
namespace cn = ge::console;
using main_detail::say;

inline constexpr int64_t kSecond = 1'000'000;
inline constexpr int64_t kMeasureUs = 2 * kSecond;
inline constexpr int64_t kStateUs = 5 * kSecond;
inline constexpr int64_t kLearnUs =
    5 * kSecond;  // up so long, a server knows all of its own answers
inline constexpr int64_t kRouterUs = 8 * kSecond;  // the router given so long to close the ports
inline constexpr int64_t kEndUs = 20 * kSecond;    // asked to end and still there: made to

inline int64_t now_us() {
  return std::chrono::duration_cast<std::chrono::microseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

// One server behind a port.
struct Child {
  ScaleServer s;
  long pid = 0;
  std::string log, map;
  int seated = 0, watchers = 0;
  int64_t started_us = 0, ready_us = 0, closing_us = 0, asked_us = 0;
  double own_cpu = 0, own_mb = 0;  // without its TV
  double cpu_s = -1;               // its processor time at the last measure
  int code = -1;                   // what it ended with
  int64_t measured_us = 0;
  bool played = false;  // people have been on it
  bool woken = false;   // started for somebody who waits
  int viewers = 0;      // its TV's place on it, which is nobody's
  uint16_t feed = 0;    // the port its TV reads it on, when the game has one for that
  Beside tv;
};

struct Game {
  ScaleGameSettings set;
  std::vector<std::unique_ptr<Front>> fronts;  // its ports, slot 1's first
  std::vector<Child> children;
  ScaleCost cost;
  bool learned_busy = false, learned_memory = false;
  int fails = 0;  // starts in a row that came to nothing
  int64_t not_before_us = 0;
  bool leaving = false;  // off the list, or its port changed: ends as it empties
  std::string why, trouble;
  Beside forward, proxy;
  int empty = 0;  // the slot of the empty one on show
  bool sleeps() const { return set.talk != nullptr && set.keep_warm == 0; }
  Front& front(int slot) { return *fronts[static_cast<size_t>(slot) - 1]; }
  const Front& front(int slot) const { return *fronts[static_cast<size_t>(slot) - 1]; }
  int port(int slot) const { return set.port + slot - 1; }
  Child* child(int slot) {
    for (Child& c : children)
      if (c.s.slot == slot) return &c;
    return nullptr;
  }
  size_t waiting() const {
    size_t n = 0;
    for (const auto& f : fronts) n += f->sleep.waiting.size();
    return n;
  }
};

// A file's change, seen by its time and size.
struct Seen {
  fs::file_time_type time;
  uintmax_t size = 0;
  bool there = false;
  bool operator==(const Seen&) const = default;
};
Seen look(const std::string& path);

inline std::string text_of(const char* format, double v) {
  char b[48];
  std::snprintf(b, sizeof b, format, v);
  return b;
}

struct Scaler {
  const ServerGame& game;
  std::vector<std::string> args;  // every server's
  std::string cfg, folder, program, commands;
  ScaleSettings set;
  ScaleLimits limits;
  ScaleMemory memory;
  MachineSize machine;
  std::vector<std::unique_ptr<Game>> games;
  Keeper keeper;
  Seen seen;
  RouterPorts router;
  bool drain = false, ending = false;
  int64_t ending_us = 0;
  BesideHost beside;
  // The hub gives way to the servers, so what processor it takes (its maps' pictures, drawn once)
  // is never held against a start.
  Beside hub, demo_tv;
  double own_cpu = 0, own_cpu_s = -1;
  int64_t own_us = 0;
  cn::Console con{true};
  cn::CommandsFile typed;
  TermEdit edit;
  main_detail::TerminalLines* terminal = nullptr;
  bool edit_on = false;

  explicit Scaler(const ServerGame& g) : game(g) {
    hub.name = "hub";
    hub.gives_way = true;
    demo_tv.name = "recordings TV";
  }

  std::string name(const Game& g, int slot) const { return g.set.id + "#" + std::to_string(slot); }
  size_t running() const {
    size_t n = 0;
    for (const auto& g : games) n += g->children.size();
    return n;
  }
  int places() const {
    int n = 0;
    for (const auto& g : games)
      for (const Child& c : g->children) n += c.s.ready ? c.s.seats : std::max(1, g->cost.seats);
    return n;
  }
  double cores() const {
    double v = own_cpu + demo_tv.cpu;
    for (const auto& g : games) {
      v += g->forward.cpu + g->proxy.cpu;
      for (const Child& c : g->children) v += c.s.cpu;
    }
    return v;
  }
  double megabytes() const {
    double v = hub.memory_mb + demo_tv.memory_mb;
    for (const auto& g : games) {
      v += g->forward.memory_mb + g->proxy.memory_mb;
      for (const Child& c : g->children) v += c.s.memory_mb;
    }
    return v;
  }
  std::string used() const {
    return std::to_string(running()) + " of " + std::to_string(limits.most) + " servers, " +
           std::to_string(places()) +
           (limits.most_players > 0 ? " of " + std::to_string(limits.most_players) : "") +
           " player places, " + text_of("%.2f", cores()) + " of " + text_of("%.2f", limits.cpu) +
           " cores, " + text_of("%.0f", megabytes()) + " of " + text_of("%.0f", limits.memory_mb) +
           " MB";
  }

  bool open_port(Game& g, int slot, std::string& error);
  bool open_game(const ScaleGameSettings& s, std::string& error);
  bool sync_games(std::string& error);
  void reload();
  void start(Game& g, int slot);
  void hear(Game& g, int64_t at);
  void reap(Game& g, int64_t at);
  void run_beside(Game& g, int64_t at);
  void run_hub(int64_t at);
  void measure(int64_t at);
  int learn(Game& g) const;
  void show(Game& g, int empty, const std::string& refused, int64_t at);
  void plan(int64_t at);
  void run_router(int64_t at);
  void tell(const std::string& whom, const std::string& line);
  void end(const std::string& why);
  std::string status() const;
  void write_state() const;
  void add_commands();
  void read_lines();
  int loop();
};

}  // namespace ge::server::scale_detail
