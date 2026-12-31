// The server a recording was made on, for its metadata (demo_metadata.hpp): its name, its program
// and the settings that anyone may read. A server's settings also hold what its owner wrote for
// the players who were there (an address, a way to reach them, a password); none of that is
// written.
//
// ge:summary A recording's server for its metadata: name, program, the settings fit to publish
// ge:keywords demo-metadata server settings serverinfo private admin password address hostname
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_metadata_test.cpp
#include <algorithm>

#include "shooters_edge/client/demos/demo_metadata.hpp"

namespace shooters_edge::client {

namespace {

bool may_be_read(std::string_view key, std::string_view value) {
  static constexpr std::string_view kPrivate[] = {"admin", "pass", "mail",  "url", "addr",
                                                  "rcon",  "icq",  "phone", "irc", "contact"};
  std::string low(key);
  for (char& c : low)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
  if (low == "ip" || low == "*ip" || low == "port") return false;
  for (const std::string_view p : kPrivate)
    if (low.find(p) != std::string::npos) return false;
  return value.find('@') == value.npos && value.find("://") == value.npos &&
         std::ranges::count(value, '.') < 3;
}

}  // namespace

void add_demo_server(DemoWords& words, std::string_view raw_name, std::string_view program,
                     std::span<const std::pair<std::string, std::string>> settings,
                     std::span<const std::string_view> elsewhere, md::Demo& out) {
  md::Server v;
  std::string name = words.plain(raw_name);
  while (!name.empty() && name.back() == ' ') name.pop_back();
  if (!name.empty()) {
    if (raw_name != name) v.raw_name = md::raw_text(raw_name);
    v.name = std::move(name);
  }
  if (!program.empty()) v.program = std::string(program);
  for (const auto& [key, value] : settings)
    if (!value.empty() && std::ranges::find(elsewhere, key) == elsewhere.end() &&
        may_be_read(key, value))
      v.settings.emplace_back(words.plain(key), words.plain(value));
  if (v.name || v.program || !v.settings.empty()) out.server = std::move(v);
}

}  // namespace shooters_edge::client
