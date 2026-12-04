// A CONSOLE LINE RUN AS THE GAME'S SERVERS RUN ONE. A line holds several commands between
// semicolons (a quoted run is never cut), and the word `vstr` runs a setting's text in its
// place, so a server's config can keep whole lines in settings of its own and chain them: the
// usual map rotation is `set d1 "map q3dm1 ; set nextmap vstr d2"`, `set d2 "map q3dm2 ; set
// nextmap vstr d1"` and `vstr d1`, where each map's line names the next one for the match's end.
//
// `q3_run_line` walks that: each simple command goes to `run` in the order a console would reach
// it, and a `vstr` is replaced there and then by its setting's commands (read when it is reached,
// so a command before it on the line may have set it). A chain that names itself would never
// end: after `kQ3MostCommands` the rest is dropped and the call says so.
//
// ge:summary A Quake III Arena server's console line run: commands between semicolons, vstr
// ge:keywords q3 vstr nextmap rotation map-rotation console-line semicolon q3_run_line
// ge:keywords q3_split_commands server-config set-chain
// ge:skill shooter console
// ge:test tests/shooters_edge_q3_lines_test.cpp
#pragma once

#include <cstddef>
#include <deque>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/q3/server/q3_text.hpp"

namespace shooters_edge::server {

inline constexpr int kQ3MostCommands = 64;

// The commands of `line` in order, each without the blanks round it; empty ones are left out.
inline std::vector<std::string> q3_split_commands(std::string_view line) {
  std::vector<std::string> out;
  std::string one;
  bool quoted = false;
  const auto close = [&] {
    const size_t first = one.find_first_not_of(" \t\r");
    if (first != std::string::npos)
      out.push_back(one.substr(first, one.find_last_not_of(" \t\r") - first + 1));
    one.clear();
  };
  for (const char c : line) {
    if (c == '"') quoted = !quoted;
    if (c == '\n' || (c == ';' && !quoted))
      close();
    else
      one += c;
  }
  close();
  return out;
}

// `line` run: `run(command)` for each simple command, `value_of(name)` (a setting's text, empty
// for none) for each `vstr name`. False when the commands never ended and the rest was dropped.
template <class ValueOf, class Run>
bool q3_run_line(std::string_view line, ValueOf&& value_of, Run&& run) {
  std::deque<std::string> todo;
  for (std::string& c : q3_split_commands(line)) todo.push_back(std::move(c));
  for (int ran = 0; !todo.empty(); ++ran) {
    if (ran == kQ3MostCommands) return false;
    const std::string command = std::move(todo.front());
    todo.pop_front();
    const std::vector<std::string_view> words = q3_split_words(command);
    const bool chained = words.size() > 1 && q3_same_text(words[0], "vstr");
    if (!chained) {
      run(std::string_view(command));
      continue;
    }
    std::vector<std::string> more = q3_split_commands(value_of(words[1]));
    for (size_t i = more.size(); i-- > 0;) todo.push_front(std::move(more[i]));
  }
  return true;
}

}  // namespace shooters_edge::server
