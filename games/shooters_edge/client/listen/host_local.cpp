// The window's own in-process server, defined (host_local.hpp).
//
// ge:summary The window's own in-process server, defined: start, frame, stop
// ge:keywords local_start local_frame local_stop hosted-run in-window
// ge:skill net
#include "shooters_edge/client/listen/host_local.hpp"

#include <algorithm>
#include <chrono>
#include <functional>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace shooters_edge::client {

namespace gs = ge::server;

LocalServer& local_server() {
  static LocalServer one;
  return one;
}

bool local_running(const LocalServer& s) { return s.run.running(); }

bool local_is(const LocalServer& s, const std::string& address) {
  if (!local_running(s) || s.port <= 0) return false;
  const std::string port = ":" + std::to_string(s.port);
  return address == "127.0.0.1" + port || address == "localhost" + port;
}

void local_stop(LocalServer& s) {
  if (s.run.running()) s.run.close();
  s.port = 0;
  s.loopback = false;
}

bool local_start(LocalServer& s, const gs::SpawnAsk& ask, const gs::ServerGame& game,
                 std::string& error) {
  local_stop(s);
  gs::SpawnAsk own = ask;
  // Nothing of a process of its own: no program, no record or commands file, no log of its own
  // (its lines are the window's), no status lines; its cfg lines run as the command line's last.
  own.program.clear();
  own.state.clear();
  own.logs.clear();
  const std::string cfg = std::move(own.cfg);
  own.cfg.clear();
  std::vector<std::string> args = gs::spawn_argv(own);
  args.erase(args.begin());  // the program's name
  // No status lines: the window shows its own.
  for (std::string& a : args)
    if (a.starts_with("--status=")) a = "--status=0";
  // A server in a player's own window holds nobody to one command a second, as the originals'
  // listen servers do not; first of its settings, so the player's own line for it wins.
  const std::string_view kNoHold[] = {"+set", "sv_floodprotect", "0"};
  args.insert(std::find_if(args.begin(), args.end(),
                           [](const std::string& a) { return a.starts_with("+"); }),
              std::begin(kNoHold), std::end(kNoHold));
  for (size_t at = 0; at < cfg.size();) {
    const size_t end = std::min(cfg.find('\n', at), cfg.size());
    const std::string line = cfg.substr(at, end - at);
    at = end + 1;
    // `set <name> "<value>"`: the same set on the command line.
    if (!line.starts_with("set ")) continue;
    const size_t space = line.find(' ', 4);
    if (space == std::string::npos) continue;
    std::string value = line.substr(space + 1);
    if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
      value = value.substr(1, value.size() - 2);
    args.insert(args.end(), {"+set", line.substr(4, space - 4), value});
  }
  LocalServer* self = &s;
  const auto lines = [self](std::string_view line, bool is_error) {
    self->lines.emplace_back(std::string(line), is_error);
  };
  if (!s.run.open(args, game, lines, error)) return false;
  s.port = ask.port;
  s.starts++;
  return true;
}

void local_frame(LocalServer& s, ge::console::Console& con, int64_t ahead_ns) {
  const auto now = std::chrono::steady_clock::now() +
                   std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                       std::chrono::nanoseconds(ahead_ns));
  if (s.run.running() && !s.run.step(now)) {
    const int code = s.run.close();
    s.lines.emplace_back(code == 0 ? "Your game's server has ended."
                                   : "Your game's server stopped on an error (above).",
                         code != 0);
    s.port = 0;
    s.loopback = false;
  }
  for (const auto& [line, is_error] : s.lines) {
    // What players say and what everyone is told, which a server's own console shows: the window
    // hears what is said to it itself, and the other side's team chat is not the host's to read.
    // The mark sets a speaker's name off, and ends a line told to everyone (server::kToldMark).
    if (line.find('\x19') != std::string::npos) continue;
    std::string_view shown = line;
    while (!shown.empty() && (shown.back() == '\n' || shown.back() == '\r')) shown.remove_suffix(1);
    con.print(shown);
  }
  s.lines.clear();
}

void add_local_admin(ge::console::Console& con, LocalServer& s,
                     const std::function<std::string()>& joined) {
  using Con = ge::console::Console;
  using Args = ge::console::Args;
  struct Word {
    const char* name;
    const char* help;  // for a window whose games add no such word of their own
  };
  static constexpr Word kWords[] = {
      {"status", "status: Lists every player in the match you host."},
      {"users", "users: Lists the players in the match you host."},
      {"kick", "kick <name>: Removes a player from the match you host."},
      {"clientkick", "clientkick <slot>: Removes the player in that slot of the match you host."},
      {"sv", "sv <line>: Sends a line to the server's console."},
  };
  for (const Word& w : kWords) {
    const std::string name = w.name;
    Con::Command before;
    if (const auto it = con.commands().find(name); it != con.commands().end()) before = it->second;
    con.add_command(
        name, before.help.empty() ? w.help : before.help,
        [&s, joined, name, was = before.fn](Con& c, const Args& a) {
          if (local_is(s, joined())) {
            const std::string rest = a.rest(0);
            std::string line = name == "users" ? "status" : name;
            if (name == "sv")
              line = rest;
            else if (!rest.empty() && name != "users")
              line += " " + rest;
            if (!line.empty()) s.run.console(line);  // answered by the window's next frame
            return;
          }
          if (was)
            was(c, a);
          else
            c.print(name + ": you are not hosting a match.");
        },
        before.flags);
    con.set_command_values(name, before.values);
    con.set_command_related(name, before.related);
  }
}

}  // namespace shooters_edge::client
