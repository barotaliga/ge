// Quake III Arena's SERVER INFO read from the joined server's info (q3_server_sheet.hpp).
//
// ge:summary The joined Quake III Arena server's info read into SERVER INFO's sheet
// ge:keywords q3_remote_server_info q3_sheet_from_info server-info
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_remote_test.cpp
#include "shooters_edge/games/q3/net/q3_server_sheet.hpp"

#include <string_view>

#include "shooters_edge/classic/protocol/info.hpp"
#include "shooters_edge/classic/server_sheet.hpp"
#include "shooters_edge/games/q3/net/q3_remote.hpp"

namespace shooters_edge::net {

namespace gs = ge::server;

std::string q3_remote_server_info(const Remote& r) {
  const Q3Join* join = q3_remote(r).join.get();
  if (join == nullptr || join->end.stage < Q3ClientStage::primed) return {};
  const std::vector<std::string>& strings = join->end.stream.game.strings;
  return strings.empty() ? std::string() : strings.front();  // config string 0
}

void q3_sheet_from_info(gs::SettingsSheet& sheet, const std::string& info) {
  sheet.rows.clear();
  sheet.whole = true;
  sheet.revision++;
  // A row of the match's: its key in the info, the name a change sets, and what a player reads.
  struct Own {
    std::string_view key, name, words, values, help;
    gs::SheetHow how;
  };
  static constexpr Own kOwn[] = {
      {"mapname", "map", "Map", "TEXT: the map's name", "The map being played.",
       gs::SheetHow::admin},
      {"g_gametype", "g_gametype", "Game type",
       "0: free for all; 1: tournament; 2: single player; 3: team deathmatch; "
       "4: capture the flag",
       "The kind of match; a new one starts with the next map.", gs::SheetHow::admin},
      {"fraglimit", "fraglimit", "Frag limit", "0: no limit; 1..N: that many frags", "",
       gs::SheetHow::admin},
      {"timelimit", "timelimit", "Time limit", "0: no limit; 1..N: that many minutes", "",
       gs::SheetHow::admin},
      {"capturelimit", "capturelimit", "Capture limit", "0: no limit; 1..N: that many captures", "",
       gs::SheetHow::admin},
      {"sv_maxclients", "sv_maxclients", "Players", "1..N: that many players", "",
       gs::SheetHow::fixed},
      {"sv_hostname", "sv_hostname", "Name", "TEXT: the server's name", "", gs::SheetHow::admin},
  };
  std::vector<std::pair<std::string, std::string>> pairs;
  if (!ge::classic::protocol::info_pairs(info, pairs)) pairs.clear();
  const auto get = [&pairs](std::string_view key) {
    for (const auto& [k, v] : pairs)
      if (k == key) return v;
    return std::string();
  };
  for (const Own& o : kOwn) {
    gs::SheetRow row;
    row.name = std::string(o.name);
    row.words = std::string(o.words);
    row.value = get(o.key);
    if (row.value.empty() && o.key.ends_with("limit")) row.value = "0";
    row.values = std::string(o.values);
    row.help = std::string(o.help);
    row.how = o.how;
    row.line = std::string(o.name) + " %v";
    gs::sheet_put(sheet, std::move(row));
  }
  // The info's own keys of the rows above are shown by their rows; the rest by their keys.
  std::string rest;
  for (const auto& [k, v] : pairs) {
    bool own = false;
    for (const Own& o : kOwn) own = own || k == o.key;
    if (!own) rest.append("\\").append(k).append("\\").append(v);
  }
  ge::classic::info_sheet_rest(sheet, rest, "Server");
}

}  // namespace shooters_edge::net
