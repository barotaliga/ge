// The rules' own settings on a server's console (rules_settings.hpp).
//
// ge:summary The rules' own settings declared to the server core: which, and in what words
// ge:keywords rules-settings game-rule server-console
// ge:skill console shooter
// ge:test tests/shooters_edge_rules_settings_test.cpp
#include "shooters_edge/net/rules_settings.hpp"

#include <algorithm>
#include <deque>
#include <set>
#include <string>
#include <utility>

#include "console/cvar.hpp"
#include "console/manual.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/server/rules_manual.hpp"

namespace shooters_edge::net {

std::vector<ge::server::GameRule> rules_own_settings(std::string_view game,
                                                     const ge::server::ServerGame& listed) {
  static std::deque<std::string> texts;  // a deque: what it holds never moves
  const auto keep = [](std::string text) { return texts.emplace_back(std::move(text)).c_str(); };

  ge::server::ServerConfig config;
  ge::console::Cvars had;
  ge::server::add_server_cvars(had, config, listed);
  std::vector<ge::console::ManualEntry> bound;
  server::rules_manual(game, bound);
  if (const NetModule* m = net_module(game); m != nullptr && m->server_manual != nullptr)
    for (ge::console::ManualEntry& e : m->server_manual("")) bound.push_back(std::move(e));

  std::vector<ge::server::GameRule> out;
  std::set<std::string> taken;
  for (ge::console::ManualEntry& e : bound) {
    const bool only_rules = e.flags.find('R') != std::string::npos;
    if (only_rules || had.find(e.name) != nullptr || !taken.insert(e.name).second) continue;
    const std::string unset = e.fallback.empty() ? "empty: the rules' own default"
                                                 : "empty: the rules' own default, " + e.fallback;
    ge::server::GameRule r{};
    r.name = keep(std::move(e.name));
    r.help = keep(std::move(e.help));
    // Words with no value before them ("seconds; 200 by default") say what a number means; the
    // default is said above. A text setting takes words.
    if (!e.values.empty() && e.values.find(':') == std::string::npos) {
      std::string means = e.values;
      const std::string said = e.fallback + " by default";
      if (const size_t at = means.rfind(said); at != std::string::npos) means.erase(at);
      while (!means.empty() && (means.back() == ' ' || means.back() == ';')) means.pop_back();
      std::replace(means.begin(), means.end(), ';', ',');
      e.values = (e.type == "text" ? "TEXT: " : "N: ") +
                 (means.empty() ? std::string("that much") : means);
    }
    // What empty means is said once: by the rule itself, where it says so.
    const bool own_empty = e.fallback.empty() && e.values.starts_with("empty:");
    r.values = keep(own_empty ? e.values : e.values.empty() ? unset : unset + "; " + e.values);
    r.info = false;  // what a browser reads of them, the rules publish themselves
    if (!e.related.empty()) r.related = keep(std::move(e.related));
    out.push_back(r);
  }
  return out;
}

}  // namespace shooters_edge::net
