// The playing caps (play_caps.hpp states the rule).
//
// ge:summary sv_playcaps defined: the value read, a side asked for, the refusal in words
// ge:keywords sv_playcaps parse_cap_rule caps_refuse caps_words
// ge:skill net
// ge:test tests/server_order_test.cpp
#include "server/play_caps.hpp"

#include "server/rule_text.hpp"

namespace ge::server {

bool parse_cap_rule(std::string_view text, CapRule& out, std::string& error) {
  if (text.empty()) return true;
  const auto words = rule_words(text);
  int n[3] = {};
  bool ok = !words.empty() && words.size() <= 3;
  for (size_t i = 0; ok && i < words.size(); i++) ok = rule_number(words[i], 999, n[i]);
  if (!ok) {
    error = "sv_playcaps \"" + std::string(text) +
            "\" is not \"P S L\" (players at most, on a side at most, the most a side may be "
            "ahead; 0 for no cap), for example \"16 8 1\" (--explain=sv_playcaps shows where it "
            "was set)";
    return false;
  }
  out = {n[0], n[1], n[2]};
  return true;
}

CapWhy caps_refuse(const CapRule& rule, std::span<const int> on, int side, int from) {
  if (side < 0 || side >= static_cast<int>(on.size()) || side == from) return CapWhy::none;
  int playing = 0, fewest = -1;
  for (int i = 0; i < static_cast<int>(on.size()); i++) {
    const int n = on[static_cast<size_t>(i)] - (i == from ? 1 : 0);
    playing += n;
    if (i != side && (fewest < 0 || n < fewest)) fewest = n;
  }
  const int then = on[static_cast<size_t>(side)] + 1;
  if (rule.players > 0 && playing >= rule.players) return CapWhy::full;
  if (rule.side > 0 && then > rule.side) return CapWhy::side_full;
  if (rule.lead > 0 && fewest >= 0 && then - fewest > rule.lead) return CapWhy::side_ahead;
  return CapWhy::none;
}

std::string caps_words(CapWhy why, std::string_view side) {
  const std::string who = side.empty() ? std::string("That side") : std::string(side);
  switch (why) {
    case CapWhy::full:
      return "The match is full. You can watch until someone leaves.\n";
    case CapWhy::side_full:
      return who + " is full.\n";
    case CapWhy::side_ahead:
      return who + " has too many players. Join the other side.\n";
    case CapWhy::none:
      break;
  }
  return {};
}

}  // namespace ge::server
