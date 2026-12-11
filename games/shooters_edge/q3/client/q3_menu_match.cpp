// A match a mod's own menus start, on the game's server (q3_menu_match.hpp): the map line turned
// into the server started with the rules, the server's words after it sent to its console.
//
// ge:summary A mod's own menus' match started on the game's server: map, rules and bots handed over
// ge:keywords q3 hosted-menus start-server hostdedicated hostline addbot
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_menu_match_test.cpp
#include "shooters_edge/q3/client/q3_menu_match.hpp"

#include <algorithm>
#include <array>

#include "shooters_edge/q3/server/q3_text.hpp"

namespace shooters_edge::client {

namespace {

constexpr std::array<std::string_view, 3> kRulePrefixes = {"g_", "bot_", "sv_"};
constexpr std::array<std::string_view, 3> kLimits = {"fraglimit", "timelimit", "capturelimit"};
constexpr std::array<std::string_view, 2> kMapWords = {"map", "devmap"};
constexpr std::array<std::string_view, 3> kServerWords = {"addbot", "kick", "clientkick"};

std::string_view trimmed(std::string_view s) {
  while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r'))
    s.remove_prefix(1);
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r'))
    s.remove_suffix(1);
  return s;
}

std::string_view first_word(std::string_view command) {
  return command.substr(0, command.find_first_of(" \t"));
}

template <size_t N>
bool one_of(std::string_view word, const std::array<std::string_view, N>& words) {
  for (const std::string_view w : words)
    if (server::q3_same_text(word, w)) return true;
  return false;
}

bool starts_with_any(std::string_view name, std::string_view prefix) {
  return name.size() > prefix.size() && server::q3_same_text(name.substr(0, prefix.size()), prefix);
}

}  // namespace

bool q3_menu_rule_name(std::string_view name) {
  for (const std::string_view p : kRulePrefixes)
    if (starts_with_any(name, p)) return true;
  return one_of(name, kLimits);
}

std::string q3_menu_match_text(std::string_view text,
                               const std::vector<std::pair<std::string, std::string>>& rules) {
  std::vector<std::string_view> commands;
  bool map_started = false;
  for (size_t at = 0; at <= text.size();) {
    const size_t end = std::min(text.find_first_of(";\n", at), text.size());
    const std::string_view c = trimmed(text.substr(at, end - at));
    if (!c.empty()) {
      commands.push_back(c);
      map_started = map_started || one_of(first_word(c), kMapWords);
    }
    at = end + 1;
  }
  if (!map_started) return std::string(text);
  std::string out;
  bool after_map = false;
  for (const std::string_view c : commands) {
    const std::string_view word = first_word(c);
    if (server::q3_same_text(word, "wait")) continue;
    if (one_of(word, kMapWords)) {
      const std::string_view map = trimmed(c.substr(word.size()));
      out.append("hostdedicated ").append(map.substr(0, map.find_first_of(" \t")));
      for (const auto& [name, value] : rules)
        out.append(" ").append(name).append(" \"").append(value).append("\"");
      out.append("\n");
      after_map = true;
    } else if (after_map && one_of(word, kServerWords)) {
      out.append("hostline ").append(c).append("\n");
    } else {
      out.append(c).append("\n");
    }
  }
  return out;
}

}  // namespace shooters_edge::client
