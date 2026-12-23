// Settings moved while a server runs (live_settings.hpp).
//
// ge:summary The settings that wait for a server's next start, and a running match's rules merged
// ge:keywords live-settings next-start rules_with_votes
// ge:skill net console
// ge:test tests/shooters_edge_live_settings_test.cpp
#include "shooters_edge/net/live_settings.hpp"

#include <string_view>

#include "server/web_files.hpp"
#include "shooters_edge/net/map_repo_host.hpp"

namespace shooters_edge::net {

namespace {

std::string value_of(const std::map<std::string, std::string>& rules, std::string_view name) {
  const auto it = rules.find(std::string(name));
  return it == rules.end() ? std::string() : it->second;
}

}  // namespace

std::vector<std::string> settings_for_the_next_start(const ge::server::ServerConfig& was,
                                                     const ge::server::ServerConfig& now) {
  std::vector<std::string_view> names = {"sv_protocol",    "sv_mvd",        "sv_mvd_maxclients",
                                         "sv_mvd_bufsize", "tv_streamport", "cr_bots"};
  for (const ge::server::GameRule& r : ge::server::kWebFilesRules) names.emplace_back(r.name);
  for (const ge::server::GameRule& r : kMapRepoRules) names.emplace_back(r.name);
  std::vector<std::string> out;
  for (const std::string_view name : names)
    if (value_of(was.rules, name) != value_of(now.rules, name))
      out.push_back(std::string(name) + " takes effect when the server starts again.");
  return out;
}

std::map<std::string, std::string> rules_with_votes(
    const std::map<std::string, std::string>& running,
    const std::map<std::string, std::string>& told, const std::map<std::string, std::string>& now) {
  std::map<std::string, std::string> out = now;
  for (const auto& [name, value] : running)
    if (value != value_of(told, name) && value_of(now, name) == value_of(told, name))
      out[name] = value;
  return out;
}

}  // namespace shooters_edge::net
