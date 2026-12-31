// A demo's highlights (demo_highlights.hpp).
//
// ge:summary A demo's highlights by the shooter's rules, finished for one player; its names
// ge:keywords highlights demo_highlights player_name names
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_highlights_test.cpp
#include "shooters_edge/client/demos/demo_highlights.hpp"

#include <utility>

namespace shooters_edge::client {

namespace gr = ge::replay;

std::string shown_name(std::string_view name) {
  std::string out;
  for (size_t i = 0; i < name.size(); ++i) {
    if (name[i] == '^' && i + 1 < name.size()) {  // a colour mark (two carets: one shown)
      if (name[++i] == '^') out += '^';
      continue;
    }
    const char a = static_cast<char>(static_cast<unsigned char>(name[i]) & 0x7f);  // coloured half
    if (a >= 32 && a < 127) out += a;
  }
  return out;
}

std::string player_name(const std::array<std::string, 32>& names, int slot) {
  std::string out;
  if (slot >= 0 && slot < 32) out = shown_name(names[static_cast<size_t>(slot)]);
  return out.empty() ? "player " + std::to_string(slot) : out;
}

const std::vector<gr::HighlightKind>& demo_kinds() { return ge::shooter::match_kinds(); }

gr::Highlights demo_highlights(const DemoScan& scan, int subject, int most) {
  // Built in the capture, not const: a closure holding a const copy copies it when it moves.
  auto who = [n = scan.names](int slot) { return player_name(n, slot); };
  const std::vector<ge::shooter::MatchRule> rules = ge::shooter::match_rules(who);
  const std::vector<ge::shooter::MatchKill> kills(scan.kills.begin(), scan.kills.end());
  std::vector<gr::Highlight> found = gr::run_highlight_rules<ge::shooter::MatchKill>(kills, rules);
  gr::HighlightPolicy policy;
  policy.subject = subject;
  policy.most = most;
  return gr::finish_highlights(std::move(found), demo_kinds(), scan.length_s, policy);
}

}  // namespace shooters_edge::client
