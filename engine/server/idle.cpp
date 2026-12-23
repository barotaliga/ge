// The idle rule (idle.hpp states it): the value read, the verdict, the words.
//
// ge:summary sv_idlekick_time defined: its value read, warned and over, what each player is told
// ge:keywords sv_idlekick_time parse_idle_rule idle_check idle_words idle_notice
// ge:skill net
// ge:test tests/server_idle_test.cpp
#include "server/idle.hpp"

#include "server/rule_text.hpp"

namespace ge::server {

bool parse_idle_rule(std::string_view text, IdleRule& out, std::string& error) {
  constexpr int kDay = 86400;
  if (text.empty()) return true;
  const auto words = rule_words(text);
  int limit = 0, warn = 0;
  const bool ok = !words.empty() && words.size() <= 3 && rule_number(words[0], kDay, limit) &&
                  (words.size() < 2 || (rule_number(words[1], kDay, warn) && warn <= limit)) &&
                  (words.size() < 3 || words[2] == "watch");
  if (!ok) {
    error = "sv_idlekick_time \"" + std::string(text) +
            "\" is not \"N [W] [watch]\" (N seconds idle, a warning W seconds before, at most N, "
            "and watch to move him to the spectators), for example \"300 30\" "
            "(--explain=sv_idlekick_time shows where it was set)";
    return false;
  }
  out = {static_cast<double>(limit), static_cast<double>(warn), words.size() == 3};
  return true;
}

IdleVerdict idle_check(IdleWatch& w, double now, const IdleRule& rule, bool spectator) {
  if (rule.limit_s <= 0 || (rule.watch && spectator)) return IdleVerdict::none;
  const double idle = now - w.active_at;
  if (idle > rule.limit_s) return IdleVerdict::over;
  if (rule.warn_s <= 0 || w.warned || idle <= rule.limit_s - rule.warn_s) return IdleVerdict::none;
  w.warned = true;
  return IdleVerdict::warn;
}

std::string idle_words(IdleVerdict verdict, const IdleRule& rule) {
  if (verdict == IdleVerdict::none) return {};
  if (verdict == IdleVerdict::over)
    return rule.watch ? "You were moved to the spectators for idling.\n"
                      : "You were dropped for idling.\n";
  const int left = static_cast<int>(rule.warn_s);
  return std::string("You will be ") + (rule.watch ? "moved to the spectators" : "dropped") +
         " for idling in " + std::to_string(left) + (left == 1 ? " second.\n" : " seconds.\n");
}

std::string idle_notice(std::string_view name, const IdleRule& rule) {
  return std::string(name) +
         (rule.watch ? " was moved to the spectators for idling.\n" : " was dropped for idling.\n");
}

}  // namespace ge::server
