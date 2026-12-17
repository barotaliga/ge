// The window's bots as sebot child processes (bot_children.hpp).
//
// ge:summary The window's bots as sebot child processes: started, ended, stopped with the window
// ge:keywords addbot removebot sebot child-process spawn_detached process_stop
// ge:skill bots net
// ge:test tests/shooters_edge_bot_children_test.cpp
#include "shooters_edge/client/bot_children.hpp"

#include <filesystem>
#include <system_error>

#include "server/process.hpp"

#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

namespace shooters_edge::client {

namespace gs = ge::server;

namespace {

long own_pid() {
#ifdef _WIN32
  return static_cast<long>(_getpid());
#else
  return static_cast<long>(getpid());
#endif
}

bool is_skill(const std::string& w) {
  return w == "novice" || w == "average" || w == "expert" || w == "perfect";
}

std::string logs_folder(const BotChildren& b) {
  if (!b.logs.empty()) return b.logs;
  std::error_code ec;
  return std::filesystem::temp_directory_path(ec).string();
}

}  // namespace

std::string sebot_program(const BotChildren& b) {
  return b.program.empty() ? gs::program_path(gs::self_dir(nullptr), "sebot") : b.program;
}

bool sebot_installed(const BotChildren& b) {
  std::error_code ec;
  return std::filesystem::is_regular_file(sebot_program(b), ec);
}

std::vector<std::string> bot_child_args(const BotChildren& b, const BotPlace& place,
                                        const std::string& skill, const std::string& team,
                                        long parent) {
  std::vector<std::string> argv = {sebot_program(b),
                                   "connect",
                                   place.server,
                                   "--game=" + place.game,
                                   "--count=1",
                                   "--skills=" + skill,
                                   "--team=" + team,
                                   "--seed=" + std::to_string(1 + b.started),
                                   "--qport=" + std::to_string(2100 + b.started),
                                   "--report=0",
                                   "--parent=" + std::to_string(parent)};
  if (!b.basedir.empty()) argv.push_back("--basedir=" + b.basedir);
  return argv;
}

bool bot_children_word(BotChildren& b, const BotPlace& place, const std::string& line,
                       std::string& said) {
  said.clear();
  const size_t space = line.find(' ');
  const std::string word = line.substr(0, space);
  if ((word != "addbot" && word != "removebot") || place.server.empty()) return false;
  for (size_t k = b.pids.size(); k-- > 0;)  // the ones that ended on their own are gone
    if (!gs::process_alive(b.pids[k])) b.pids.erase(b.pids.begin() + static_cast<long>(k));
  if (word == "removebot") {
    if (b.pids.empty()) {
      said = "There are no bots of yours to remove.";
      return true;
    }
    std::string why;
    if (!gs::process_stop(b.pids.back(), 2000, why)) said = "The bot did not leave: " + why;
    b.pids.pop_back();
    return true;
  }
  if (!sebot_installed(b)) {
    said = "Bots are a program of their own, sebot, and it is not installed beside the game.";
    return true;
  }
  std::string skill = "average", team = "bots";
  for (size_t at = space; at != std::string::npos && at < line.size();) {
    const size_t from = line.find_first_not_of(' ', at);
    if (from == std::string::npos) break;
    const size_t end = line.find(' ', from);
    const std::string w = line.substr(from, end == std::string::npos ? end : end - from);
    (is_skill(w) ? skill : team) = w;
    at = end;
  }
  const std::string log =
      (std::filesystem::path(logs_folder(b)) / ("sebot-" + std::to_string(b.started) + ".log"))
          .string();
  long pid = 0;
  std::string why;
  if (!gs::spawn_detached(bot_child_args(b, place, skill, team, own_pid()), "", log, pid, why)) {
    said = "The bot could not start: " + why;
    return true;
  }
  b.pids.push_back(pid);
  b.started++;
  said = "A bot (" + skill + ") is joining the game.";
  return true;
}

bool bot_children_stop(BotChildren& b) {
  bool any = false;
  for (const long pid : b.pids) {
    std::string why;  // one that will not stop ends with the window anyway (--parent)
    any = gs::process_stop(pid, 1000, why) || any;
  }
  b.pids.clear();
  return any;
}

}  // namespace shooters_edge::client
