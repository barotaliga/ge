// A served match's log on disk (match_log.hpp).
//
// ge:summary The match log's file opened, added to as the log grows, and its settings
// ge:keywords match-log g_log g_logsync log-file append
// ge:skill gen3 net console
// ge:test tests/gen3_match_log_test.cpp
#include "gen3/match_log.hpp"

namespace ge::gen3 {

namespace con = ge::console;

void bind_match_log(con::Cvars& cvars, MatchLog& log, std::string_view file_name) {
  const std::string file(file_name);
  const std::string values = file + " by default; empty: no file";
  cvars.bind({.name = "g_log",
              .fallback = file,
              .flags = con::kServer,
              .help = "The file the match log is added to, in the game's base folder: every "
                      "start, join, kill, item, chat line and score with the match clock.",
              .kind = con::CvarKind::text,
              .values = values,
              .related = "g_logsync"},
             &log.name);
  cvars.bind({.name = "g_logsync",
              .fallback = "0",
              .flags = con::kServer,
              .help = "Whether each line of the match log reaches the disk as it is written.",
              .values = "0: when the system writes it (the default); 1: at once",
              .related = "g_log"},
             &log.sync);
}

void keep_match_log(MatchLog& log, const void* match, std::string_view text,
                    std::vector<std::string>& said) {
  if (log.of != match || text.size() < log.at) {
    log.of = match;
    log.at = 0;
  }
  const std::string path = log.name.empty() ? std::string() : log.folder + "/" + log.name;
  if (path != log.open) {
    if (log.file.is_open()) log.file.close();
    log.file.clear();
    log.open = path;
    if (!path.empty()) {
      log.file.open(path, std::ios::app | std::ios::binary);
      if (!log.file) said.push_back("The match log " + path + " could not be opened.");
    }
  }
  const std::string_view fresh = text.substr(log.at);
  log.at = text.size();
  if (fresh.empty() || !log.file.is_open()) return;
  log.file.write(fresh.data(), std::streamsize(fresh.size()));
  if (log.sync) log.file.flush();
}

}  // namespace ge::gen3
