// Quake's way with the words a player types for its server (net/join_quirks.hpp's `lobby_word`,
// `rules_word`; net/remote_words.cpp sends the rest): `team` kept as the player's user info on a
// classic QuakeWorld server, and only the words a classic server takes sent on.
//
// ge:summary Quake's typed words for its server: team as user info, only its server's own words
// ge:keywords remote_lobby remote_rules_word team setinfo lobby-words kill pause serverinfo
// ge:skill net shooter
// ge:test tests/shooters_edge_remote_test.cpp tests/shooters_edge_lobby_test.cpp
#include <string>

#include "console/console.hpp"
#include "shooters_edge/games/q1/net/q1_join.hpp"
#include "shooters_edge/net/remote.hpp"

namespace shooters_edge::net {

bool q1_lobby_word(Remote& r, const std::string& line) {
  // On a classic QuakeWorld server `team` is the player's team in his user info, as Quake's
  // client has it: `team blue` sets it (the server tells everyone), `team` alone says it. Our own
  // server takes the lobby's word itself, and keeps the user info's meaning where no lobby runs.
  const bool classic =
      q1_joined(r) && q1_nq(r) == nullptr && !q1_join(r).end.ext.has(ExtFamily::ge, kGeSettings);
  const size_t gap = line.find_first_of(" \t");
  if (classic && line.substr(0, gap) == "team") {
    ClientConfig& c = q1_join(r).end.cfg;
    std::string name = gap == std::string::npos ? "" : line.substr(gap);
    name.erase(0, name.find_first_not_of(" \t\""));
    name.erase(std::min(name.size(), name.find_first_of('"')));
    while (!name.empty() && (name.back() == ' ' || name.back() == '\t')) name.pop_back();
    if (gap == std::string::npos || name.empty()) {
      if (r.ignore.con != nullptr) r.ignore.con->print("\"team\" is \"" + c.team + "\"");
      return true;
    }
    c.team = name;
    client_command(q1_join(r).end, "setinfo team \"" + c.team + "\"");
    return true;
  }
  return false;
}

int q1_rules_word(Remote& r, const std::string& line) {
  if (NqClientEnd* nq = q1_nq(r)) {  // a server of protocol 15: the words it takes from a player
    if (!nq_server_word(line.substr(0, line.find_first_of(" \t")))) return 0;
    nq_command(*nq, line);
    return 1;
  }
  if (q1_joined(r)) {  // Quake's client sends on only its server's own words, never any unknown one
    const std::string word = line.substr(0, line.find_first_of(" \t"));
    // Our own server's match words (it agreed the ge set's settings bit): its stats.
    const bool ours = q1_join(r).end.ext.has(ExtFamily::ge, kGeSettings);
    const bool stats_word = word == "stats" || word == "teamstats" || word == "laststats";
    if (word != "kill" && word != "pause" && word != "serverinfo" && !(ours && stats_word))
      return 0;
  }
  return -1;  // sent as it is
}

}  // namespace shooters_edge::net
