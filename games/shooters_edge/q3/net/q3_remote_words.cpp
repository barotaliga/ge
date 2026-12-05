// The joined window's console words about its connection (q3_remote_words.hpp).
//
// ge:summary Quake III Arena's joined window: the lines of configstrings, clientinfo and packs
// ge:keywords q3 remote console words configstrings clientinfo fs_referencedlist lines
// ge:skill net shooter
#include "shooters_edge/q3/net/q3_remote_words.hpp"

#include "shooters_edge/q3/net/q3_remote.hpp"

namespace shooters_edge::net {
namespace {

const char* const kNowhere = "Not connected to a Quake III Arena server.";

const Q3ClientEnd* joined(const Remote& r) {
  const Q3Join* join = q3_remote(r).join.get();
  return join != nullptr && join->end.stage != Q3ClientStage::idle ? &join->end : nullptr;
}

// `\key\value\key\value` a pair a line, the keys in a column.
void pairs(std::vector<std::string>& lines, std::string_view info) {
  size_t at = info.starts_with('\\') ? 1 : 0;
  while (at < info.size()) {
    const size_t mid = std::min(info.find('\\', at), info.size());
    const size_t stop = mid < info.size() ? std::min(info.find('\\', mid + 1), info.size()) : mid;
    std::string key(info.substr(at, mid - at));
    key.resize(std::max<size_t>(key.size(), 20), ' ');
    lines.push_back("  " + key + " " +
                    std::string(mid < info.size() ? info.substr(mid + 1, stop - mid - 1) : ""));
    at = stop + 1;
  }
}

void print(ge::console::Console& c, const std::vector<std::string>& lines) {
  for (const std::string& line : lines) c.print(line);
}

}  // namespace

std::vector<std::string> q3_remote_strings(const Remote& r) {
  const Q3ClientEnd* end = joined(r);
  if (end == nullptr || end->stage < Q3ClientStage::primed) return {kNowhere};
  std::vector<std::string> lines;
  const std::vector<std::string>& strings = end->stream.game.strings;
  for (size_t i = 0; i < strings.size(); i++)
    if (!strings[i].empty()) lines.push_back(std::to_string(i) + ": " + strings[i]);
  lines.push_back(std::to_string(lines.size()) + " config strings set");
  return lines;
}

std::vector<std::string> q3_remote_client_info(const Remote& r) {
  const Q3ClientEnd* end = joined(r);
  if (end == nullptr) return {kNowhere};
  std::vector<std::string> lines = {
      std::string("state: ") + q3_client_stage_name(end->stage),
      "server: " + ge::net::to_string(end->server),
      "your info:",
  };
  pairs(lines, end->config.info);
  return lines;
}

std::vector<std::string> q3_remote_packs_read(const Remote& r) {
  const Q3ClientEnd* end = joined(r);
  if (end == nullptr) return {kNowhere};
  std::string names;
  for (const Q3Pack& pack : end->config.packs.packs)
    if (pack.wanted) names += (names.empty() ? "" : " ") + pack.name;
  return {names.empty() ? std::string("No pack has been read from.") : names};
}

void add_q3_remote_words(ge::console::Console& con, Remote& r) {
  using ge::console::Args;
  using ge::console::Console;
  con.add_command("configstrings",
                  "configstrings: Lists what the Quake III Arena server joined has set, numbered.",
                  [&r](Console& c, const Args&) { print(c, q3_remote_strings(r)); });
  con.add_command("clientinfo",
                  "clientinfo: Says how far the join to a Quake III Arena server has come, the "
                  "server and your own info.",
                  [&r](Console& c, const Args&) { print(c, q3_remote_client_info(r)); });
  con.add_command("fs_referencedlist",
                  "fs_referencedlist: Names the packs the Quake III Arena level joined is "
                  "played out of.",
                  [&r](Console& c, const Args&) { print(c, q3_remote_packs_read(r)); });
  con.set_command_related("configstrings", "clientinfo");
  con.set_command_related("clientinfo", "userinfo configstrings");
  con.set_command_related("fs_referencedlist", "cl_allowdownload");
}

}  // namespace shooters_edge::net
