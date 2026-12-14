// A HOSTED RUN: a game's dedicated server run inside another program (a game's window hosting its
// own local match, its client joining on 127.0.0.1), stepped from that program's frame instead of
// `server_main`'s own loop. It is the same run, one path: `server_main` opens the same settings
// and console (the layers, the command line, the features) and runs the same frames; a hosted run
// only leaves out what belongs to a process of its own:
// - OPEN from the same arguments `server_main` takes (without the program's name: `--root`,
//   `--port`, `--map`, `--name`, `--password`, `--bots`, `--mod`, `+set` and `+exec` lines) and the
//   game's ServerGame: the layers read, the socket and the server opened, the features attached.
//   `--replay`, `--explain`, `--manual` and `--ports` are a process's own and refused.
// - STEP: `step(now)` from the host's frame runs every frame due by `now` (the wall clock at the
//   game's speed, a stall past the catch-up clamp skipped, pace.hpp), each one as the dedicated
//   loop runs it: the created settings synced, the commands file, the map's commands, the
//   recordings, status lines, the mod switch and match restarts. It never sleeps, never reads the
//   terminal or stdin and installs no signal handler. False once the run has ended (`quit`, a
//   fatal error, `--for` run out): `code()` then says how.
// - CONSOLE: `console(line)` runs a line on the server's console, as typed at its terminal.
// - LINES: every line the server prints (its console, the game's, its errors) goes to the
//   `lines` callback the host gave, never to stdout or stderr; `error` marks what the process
//   would have written to stderr.
// - CLOSE: `close()` (or the destructor) ends the run as the dedicated server ends: the recordings
//   and the input log written, the sockets closed.
// At most one hosted run is open per process (a second `open` is refused), beside the game's own
// client. Its steps, console lines and close run on one thread: the server's console log and
// packet log are that thread's.
//
// ge:summary A game's dedicated server run hosted in another program: open, step, console, close
// ge:keywords hosted-run hosted-server listen-server local-game in-process step server-in-window
// ge:keywords server_main one-path printed-lines host-frame loopback
// ge:skill net
// ge:test tests/server_hosted_test.cpp
#pragma once

#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "server/server.hpp"

namespace ge::server {

class HostedRun {
 public:
  using Lines = std::function<void(std::string_view line, bool error)>;

  HostedRun();
  ~HostedRun();
  HostedRun(const HostedRun&) = delete;
  HostedRun& operator=(const HostedRun&) = delete;

  // The run opened for `game` (which must outlive it) from `args`; false with `error` (the flag,
  // cfg line or socket that refused, and what to do), the lines it printed already handed to
  // `lines`. Refused while another hosted run is open in the process, or this one is.
  bool open(const std::vector<std::string>& args, const ServerGame& game, Lines lines,
            std::string& error);
  // The frames due by `now`; false once the run has ended (also before `open`).
  bool step(std::chrono::steady_clock::time_point now);
  // A line run on the server's console; false when no run is open.
  bool console(const std::string& line);
  // The run ended and everything closed; the exit code `server_main` would have returned. Does
  // nothing more when already closed.
  int close();

  bool running() const;
  // The exit code once ended: 0 ended well, 1 a refusal or fatal error; -1 while running.
  int code() const;
  // The server, while open (null otherwise): its port, map, clients, for the host to read.
  const Server* server() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace ge::server
