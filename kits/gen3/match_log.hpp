// THE MATCH LOG ON DISK: what the rules log (every start, join, kill, item, chat line and score
// with the match clock) added to the end of a file as the match goes, so a file kept across
// matches holds them one after another. A file that cannot be opened is said once and asked for
// again only under another name.
//
// ge:summary A served match's log written to a file as it grows, and its two settings
// ge:keywords match-log g_log g_logsync games.log log-file keep_match_log bind_match_log
// ge:skill gen3 net console
// ge:test tests/gen3_match_log_test.cpp
#pragma once

#include <cstddef>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#include "console/cvar.hpp"

namespace ge::gen3 {

struct MatchLog {
  std::string name;    // g_log: the file, "" none
  bool sync = false;   // g_logsync: each line on the disk as it is written
  std::string folder;  // where it is written
  std::string open;    // the path `file` is open on
  std::ofstream file;
  const void* of = nullptr;  // the match `at` counts in
  size_t at = 0;             // how much of its log is written
};

// `g_log` (starting as `file_name`) and `g_logsync` on `cvars`, bound to `log`.
void bind_match_log(ge::console::Cvars& cvars, MatchLog& log, std::string_view file_name);

// Whatever `text`, the whole log of the match known by the address `match`, holds past what was
// written before.
void keep_match_log(MatchLog& log, const void* match, std::string_view text,
                    std::vector<std::string>& said);

}  // namespace ge::gen3
