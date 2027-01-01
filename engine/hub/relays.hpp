// THE HUB'S OWN RELAYS (docs/hub.md § Watching another relay's broadcast): a match the hub lists
// by the game's own status protocol (browse.hpp) may be broadcast by a relay that speaks the
// game's own stream protocol, which no page can read. When a visitor asks to watch it, the hub
// starts its own TV node on that relay as a process beside it (`HubSpec::relay_program` with
// `HubSpec::relay_args`): the node takes the relay's stream, carries it on the engine's TV wire
// with its browser stream, and says in its record (`source`) which server's match it is, so the
// poller lays the broadcast on that server's card (poller_attach_broadcasts) and the Watch page
// plays it in the page like any other.
//
// THE POOL: at most `most` relays run at once, each on two ports of its own from `first_port`
// (the node's, then its browser stream's), the next pair where another program has one of them. A
// relay is pinned on the poller (poller_pin), so it is asked for its record with no master between.
// It is stopped, and its ports freed, once it has had no viewer and no page asking for it for
// `idle_us`, once its process ends, or when it has not answered `start_us` after it was started
// (the error stays on the server's row until the next ask, so the page says why).
//
//   relays_want(r, p, server, now)   the server's relay started, or the one running; why not
//   relays_update(r, p, now)         idle, dead and silent relays stopped; viewers keep them
//   relays_stop_all(r, p)            every relay stopped (the hub's end; a hub that is killed
//                                    leaves that to its keeper, server/keeper.hpp)
//   relay_answer(r, p, spec, target, now, out)   `/relay/<server>`: wait, then on to its Watch
//
// THE NODE'S OWN WORDS: a TV node writes what happens to it a line at a time into its log
// (`relay-<port>.log`: let in, turned away, the match lost). Each new line is said in the hub's log
// with the server's address before it, a line that repeats the last one left out; a node that
// ends by itself is said with its exit code and its last line.
//
// The process calls are the caller's (`spawn`, `alive`, `stop`), so a test runs the pool with no
// process at all.
//
// ge:summary The hub's own relays: a TV node started on another relay's broadcast when asked
// ge:keywords hub relays relay qtv watch browse foreign-stream tv-node spawn idle stop pool
// ge:keywords relays_want relays_update relay_answer relay-page hub_relays hub_relay_port
// ge:keywords hub_relay_idle relay-log said log-tail exit-code
// ge:skill net
// ge:test tests/hub_relays_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "hub/api.hpp"
#include "hub/poller.hpp"
#include "net/address.hpp"
#include "net/server_list.hpp"
#include "server/keeper.hpp"

namespace ge::hub {

class Stills;    // stills.hpp
struct HubSpec;  // spec.hpp

// What a game's relay arguments are made from: the server whose match it is, the relay and its
// stream (as the server's reply names them), the ports the hub gives the TV node, and the hub's
// master ("" none) the node may also report to.
//
// With `direct` no relay carries the match: the TV node joins the server itself as a spectator and
// broadcasts what it sees (offered where `HubSpec::watch_server` says the game can). A game that
// cannot gives no arguments.
struct RelayAsk {
  net::Address server;
  net::ServerRelay relay;
  bool direct = false;
  int port = 0;      // the TV node's own (its record answers here)
  int web_port = 0;  // its browser stream's (TCP)
  std::string master;
  std::string game;  // the match's game, as `HubSpec::game_of` says it ("": the hub plays one)
};

struct RelayConfig {
  int most = 0;  // relays at once (0: none: the cards offer no Watch for another relay's stream)
  int first_port = 27970;
  int64_t idle_us = 120'000'000;  // no viewer and no ask this long: stopped
  int64_t yield_us = 20'000'000;  // no viewer and no ask this long: given up when the pool is full
  int64_t start_us = 30'000'000;  // no record this long after the start: stopped, said why
  std::string program;            // the TV node's program, its full path
  std::string logs;               // the folder its log is written in ("": beside the hub)
  std::string bind;    // where the TV nodes listen, handed on as `--bind=` ("": anywhere)
  std::string master;  // handed to the game's arguments (RelayAsk::master)
};

// A log another program writes, read as it grows.
struct LogTail {
  std::string path;
  uint64_t at = 0;   // read so far
  std::string part;  // a line not ended yet
  std::string last;  // the last whole line
  int64_t next_us = 0;
};
// The tail begun at the end of what `path` holds now (a node before this one wrote it).
LogTail log_tail(std::string path);
// The whole lines written since the last call, one that repeats the line before it left out;
// `ended`: nothing more will come, so a line without its end counts.
std::vector<std::string> log_lines(LogTail& t, bool ended = false);

struct RelayRun {
  net::Address server;  // whose match
  std::string id;       // the stream at the relay ("" the node watches the server itself)
  net::Address node;    // the TV node the hub started (127.0.0.1:<port>)
  int port = 0, web_port = 0;
  long pid = 0;
  int64_t started_us = 0, wanted_us = 0;
  bool answered = false;  // its record has come
  LogTail log;
};

struct RelayStats {
  uint64_t started = 0, stopped_idle = 0, ended = 0, silent = 0, refused = 0;
};

struct Relays {
  RelayConfig config;
  std::vector<RelayRun> runs;
  // The last reason a server's relay could not run (by the server's address), for its page.
  std::vector<std::pair<net::Address, std::string>> failed;
  RelayStats stats;
  // What happened since the caller last took them, one line each for the hub's log: a TV node
  // started (the server, the relay, its port and pid), one that could not start, one stopped and
  // why. The caller prints and clears them.
  std::vector<std::string> said;
  // The game's arguments for one relay (HubSpec::relay_args), argv[0] not among them.
  std::function<std::vector<std::string>(const RelayAsk&)> args;
  // Whether the game's TV node can watch a server itself (HubSpec::watch_server; unset: none).
  std::function<bool(const net::Status&)> watch;
  // Which of the hub's games a server plays (HubSpec::game_of; unset: the hub plays one).
  std::function<std::string(const net::Status&)> game_of;
  // The process calls: started detached with its output in `log` (true with the pid, false with
  // why), still running (`code`: how it ended, when it has; -1 unknown), stopped.
  std::function<bool(const std::vector<std::string>& argv, const std::string& log, long& pid,
                     std::string& error)>
      spawn;
  std::function<bool(long pid, int& code)> alive;
  std::function<void(long pid)> stop;
  // Whether nobody on this computer has `port`, the node's (UDP), nor the one after it (TCP).
  std::function<bool(int port)> free;
  // Ends the nodes when the hub ends, killed or not (relays_init opens it with the engine's own
  // process calls).
  server::Keeper keeper;
};

// The pool set from the config and the game's spec; its process calls are the engine's
// (server/process.hpp) unless the caller set them already.
void relays_init(Relays& r, const RelayConfig& config, const HubSpec& spec);
// Whether `server`'s match can be carried: the pool is on, and the node names a relay or the game
// can watch the server itself.
bool relays_offered(const Relays& r, const HubNode& server);
// The relay for `server`'s first named stream: the one running (its ask renewed), or one started
// now; null with `error` (the pool full, nothing to carry, the start refused). A server that names
// no relay is watched by the TV node itself where the game can (`RelayAsk::direct`). A full pool
// gives up the run nobody has watched for the longest time, when that is `yield_us` or more.
const RelayRun* relays_want(Relays& r, Poller& p, const HubNode& server, int64_t now_us,
                            std::string& error);
// The run carrying `server`'s match, or null.
const RelayRun* relays_find(const Relays& r, const net::Address& server);
// One turn: runs whose node answered noted, viewers renew a run, idle, ended and silent runs
// stopped and unpinned.
void relays_update(Relays& r, Poller& p, int64_t now_us);
void relays_stop_all(Relays& r, Poller& p);

// `/relay/{server}`: the server's relay wanted (started on the first ask), and the loading screen
// (waiting.hpp) that waits for its broadcast and then goes on to its Watch page; when it cannot
// run, the same screen with the reason and the ways into the game. Any listed server has a page,
// on a hub that starts no relays too. In the look of the game played (`stills`). False for any
// other path.
bool relay_answer(Relays& r, Poller& p, const HubSpec& spec, std::string_view target,
                  int64_t now_us, Answer& out, const Stills* stills = nullptr);

}  // namespace ge::hub
