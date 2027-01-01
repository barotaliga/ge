// The sides' settings for the player's CLI (side_settings.hpp).
//
// A rule the made rules do not have (the protocol's, a match mod's) has its default in its words.
//
// ge:summary Each rule's default looked up in the rules made with no map; the hops' flags by side
// ge:keywords told_server_game side_programs rule-defaults rules_manual
// ge:skill agent-interface console
// ge:test tests/shooters_edge_settings_report_test.cpp
#include "shooters_edge/cli/side_settings.hpp"

#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include "console/manual.hpp"
#include "shooters_edge/net/hops_flags.hpp"
#include "shooters_edge/server/rules_manual.hpp"

namespace shooters_edge::cli {

namespace gc = ge::gamecli;
namespace gs = ge::server;

namespace {

// The default a row's own words name: "0: off; 1: on (the default)" is 1, "N: that pull (800 the
// default)" is 800, "empty: the rules' own default, 8" is 8. "" when they name none.
std::string default_in_words(std::string_view values) {
  while (!values.empty()) {
    const size_t end = std::min(values.find("; "), values.size());
    const std::string_view clause = values.substr(0, end);
    values.remove_prefix(std::min(end + 2, values.size()));
    constexpr std::string_view kOwn = "own default, ", kNumber = " the default)";
    if (const size_t at = clause.find(kOwn); at != std::string_view::npos) {
      const std::string_view rest = clause.substr(at + kOwn.size());
      return std::string(rest.substr(0, rest.find_first_of(" ,(")));
    }
    if (const size_t at = clause.find(kNumber); at != std::string_view::npos) {
      const size_t open = clause.rfind('(', at);
      if (open == std::string_view::npos) continue;
      const std::string_view word = clause.substr(open + 1, at - open - 1);
      return word.find(' ') == std::string_view::npos ? std::string(word) : std::string();
    }
    if (clause.find("(the default") != std::string_view::npos) {
      const std::string_view key = clause.substr(0, clause.find(':'));
      const bool one =
          !key.empty() && key != "empty" && key.find_first_of("\" .") == std::string_view::npos;
      return one && key[0] >= '0' && key[0] <= '9' ? std::string(key) : std::string();
    }
  }
  return {};
}

struct Told {
  gs::ServerGame game;
  std::vector<gs::GameRule> rules;
  std::map<std::string, std::string> fallbacks;  // what the rows' `fallback` points into
};

std::unique_ptr<Told> tell(const net::NetModule& m) {
  auto out = std::make_unique<Told>();
  out->game = m.server_game();
  std::vector<ge::console::ManualEntry> known;
  server::rules_manual(m.served_id != nullptr ? m.served_id : m.id, known);
  if (m.server_manual != nullptr)
    for (ge::console::ManualEntry& e : m.server_manual("")) known.push_back(std::move(e));
  for (const ge::console::ManualEntry& e : known)
    if (e.kind == ge::console::ManualKind::setting) out->fallbacks.try_emplace(e.name, e.fallback);
  out->rules.assign(out->game.rules, out->game.rules + out->game.rule_count);
  for (gs::GameRule& r : out->rules)
    if (r.fallback == nullptr)
      r.fallback =
          out->fallbacks.try_emplace(r.name, r.values != nullptr ? default_in_words(r.values) : "")
              .first->second.c_str();
  out->game.rules = out->rules.data();
  return out;
}

}  // namespace

const gs::ServerGame& told_server_game(const net::NetModule& m) {
  static std::map<std::string, std::unique_ptr<Told>> told;
  std::unique_ptr<Told>& at = told[m.id];
  if (at == nullptr) at = tell(m);
  return at->game;
}

std::vector<gc::SideProgram> side_programs() {
  std::vector<gc::SideProgram> out = {
      {gc::Side::tv, {}}, {gc::Side::proxy, {}}, {gc::Side::forward, {}}};
  for (const net::HopFlag& f : net::kHopFlags)
    for (gc::SideProgram& p : out) {
      const uint8_t bit = p.side == gc::Side::tv      ? net::kOnTv
                          : p.side == gc::Side::proxy ? net::kOnProxy
                                                      : net::kOnForward;
      if ((f.on & bit) != 0) p.flags.push_back({f.name, f.value, f.help});
    }
  return out;
}

}  // namespace shooters_edge::cli
