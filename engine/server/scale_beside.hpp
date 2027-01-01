// THE PROGRAMS BESIDE THE SERVERS of `--scale` (docs/servers.md § Servers that start as they are
// needed): a TV for a server with people on it, and for a game a forwarder and a proxy's far end.
// A game says how each is started (ScaleEntry::tv and the rest), scaling.cfg gives it a port, and
// this keeps it running: started when it is wanted, again after a wait when it fell over, and
// again at once when its words change.
//
// Nothing here waits for a program to end: the process that calls it carries players' packets.
//
// ge:summary The TV, forwarder and proxy --scale runs beside its servers: words, start, stop
// ge:keywords server scaling beside tv forwarder proxy setv sefwd seproxy child-process template
// ge:skill net
// ge:test tests/server_scale_beside_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "server/keeper.hpp"

namespace ge::server {

// `words` ("setv --watch={server} --web={web}") with each `{name}` filled in from `with`. A word
// whose name is not there or comes to nothing is left out whole: an option nobody asked for.
std::vector<std::string> beside_words(const std::string& words,
                                      const std::vector<std::pair<std::string, std::string>>& with);

struct Beside {
  std::string name;                // "q2 TV 1", as the log says it
  std::vector<std::string> words;  // what it runs on
  bool gives_way = false;          // the machine's other programs go first
  std::string log, trouble;
  long pid = 0;  // 0: not running
  bool stopping = false;
  int fails = 0;
  int64_t started_us = 0, stopping_us = 0, not_before_us = 0;
  double cpu = 0, cpu_s = -1, memory_mb = 0;
  int64_t measured_us = 0;
};

// What the one that keeps them knows.
struct BesideHost {
  std::string folder;  // where the programs are
  std::string logs;    // where their logs go
  Keeper* keeper = nullptr;
};

// `b` brought to `words` (none: it is not to run), a few times a second. `said` gets a line for
// the log when something happened.
void beside_step(Beside& b, const BesideHost& host, const std::vector<std::string>& words,
                 int64_t now_us, std::vector<std::string>& said);
bool beside_up(const Beside& b);

}  // namespace ge::server
