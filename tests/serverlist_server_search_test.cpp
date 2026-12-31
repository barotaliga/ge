// engine/serverlist/server_search.hpp: which servers a player's words find, and where.
//
// ge:summary Test: the server search: places, figures, marks, friends, settings, half-typed words
// ge:keywords test server-search player map mod ping settings friend marks
// ge:skill testing net
#include "serverlist/server_search.hpp"

#include <string>
#include <vector>

#include "check.hpp"

namespace {

using namespace ge;
using namespace ge::serverlist;

net::ServerPlayer player(std::string name, std::string team = "", bool bot = false,
                         bool watches = false) {
  net::ServerPlayer p;
  p.name = std::move(name);
  p.team = std::move(team);
  p.bot = bot;
  p.spectator = watches;
  return p;
}

// a: a match of two teams; b: bots alone, locked; c: empty; d: full, in warmup.
struct Shelf {
  std::vector<ServerCard> cards;
  std::vector<uint32_t> marks = {kMarkFavourite | kMarkWatchable, kMarkRecent, 0, kMarkDownloads};
  std::vector<std::string> friends = {"bjorn"};

  Shelf() {
    std::vector<net::ServerInfo> all(4);
    all[0].name = "^1Red House";
    all[0].map = "dm3";
    all[0].mode = "4on4";
    all[0].game = "ktx";
    all[0].players = 2;
    all[0].max_players = 8;
    all[0].spectators = 1;
    all[0].time_left_s = 241;
    all[0].roster = {player("^2Åsa", "red"), player("carl", "Blue"),
                     player("dora", "", false, true)};
    all[0].keys = {{"timelimit", "20"}, {"*version", "Server 1.2"}, {"fraglimit", "0"}};
    all[1].name = "bot house";
    all[1].map = "keep";
    all[1].mode = "ffa";
    all[1].players = 2;
    all[1].max_players = 2;
    all[1].locked = true;
    all[1].roster = {player("carlbot", "", true), player("evebot", "", true)};
    all[2].name = "quiet";
    all[2].map = "dm3";
    all[2].max_players = 4;
    all[2].keys = {{"timelimit", "120"}};
    all[3].name = "duels";
    all[3].map = "yard";
    all[3].state = "Standby";
    all[3].country = "SE";
    all[3].players = all[3].max_players = 2;
    all[3].roster = {player("björn"), player("dm3fan")};
    const int pings[] = {30, 45, -1, 120};
    ServerWords how;
    how.plain = [](std::string_view s) {
      return std::string(s.substr(s.starts_with('^') ? 2 : 0));
    };
    how.map_title = [](std::string_view m) { return m == "dm3" ? "The Bad Place" : ""; };
    for (size_t i = 0; i < all.size(); i++) {
      net::Address at;
      net::parse_address("10.0.0." + std::to_string(i + 1) + ":27500", at);
      cards.push_back(read_server_card(all[i], at, pings[i], how));
    }
  }
  ServerMatch match(std::string_view words, size_t i) const {
    return match_server(read_server_question(words), cards[i], marks[i], friends);
  }
  std::string found(std::string_view words) const {
    std::string out;
    for (size_t i = 0; i < cards.size(); i++)
      if (match(words, i).found) out += static_cast<char>('a' + i);
    return out;
  }
};

TEST(words_and_their_places) {
  const Shelf s;
  CHECK(s.found("") == "abcd");
  CHECK(s.found("DM3") == "acd" && s.found("map:dm3") == "ac" && s.found("player:dm3") == "d");
  CHECK(s.found("\"bad place\"") == "ac" && s.found("asa ktx") == "a");
  CHECK(s.found("mod:ktx") == "a" && s.found("mode:ffa") == "b" && s.found("team:blue") == "a");
  CHECK(s.found("name:house -carlbot") == "a" && s.found("country:se") == "d");
  CHECK(s.found("10.0.0.2") == "b" && s.found("10.0.0.2:27500") == "b");
  CHECK(s.found("map: player: - is: is:fa ping:< timelimit: fraglimit:>") == "abcd");
}

TEST(figures) {
  const Shelf s;
  CHECK(s.found("ping:<45") == "a" && s.found("ping:<=45") == "ab" && s.found("ping:>45") == "d");
  CHECK(s.found("players:>0") == "ad");  // people: bots are none
  CHECK(s.found("bots:0") == "acd" && s.found("bots:2") == "b");
  CHECK(s.found("free:>=4") == "ac" && s.found("free:0") == "d");
  CHECK(s.found("watchers:>0") == "a" && s.found("left:<6") == "a" && s.found("left:<5").empty());
  CHECK(s.found("-players:>0") == "bc");
}

TEST(marks_and_friends) {
  const Shelf s;
  CHECK(s.found("is:favourite") == "a" && s.found("is:recent") == "b" &&
        s.found("is:empty") == "bc");
  CHECK(s.found("is:full") == "d" && s.found("is:locked") == "b" && s.found("is:warmup") == "d");
  CHECK(s.found("is:playing") == "a" && s.found("is:watchable") == "a" &&
        s.found("is:bots") == "b");
  CHECK(s.found("is:downloads") == "d" && s.found("-is:empty") == "ad");
  CHECK(s.found("friend:") == "d" && s.found("friend:bjo") == "d" &&
        s.found("friend:carl").empty());
  CHECK(friend_on(s.cards[3], s.friends) == 0 && friend_on(s.cards[0], s.friends) == -1);
}

TEST(settings_the_servers_send) {
  const Shelf s;
  CHECK(s.found("timelimit:20") == "a" && s.found("timelimit:>20") == "c");
  CHECK(s.found("*version:server") == "a" && s.found("version:\"server 1\"") == "a");
  CHECK(s.found("nosuch:1").empty());
  std::vector<const ServerCard*> all;
  all.reserve(s.cards.size());
  for (const ServerCard& c : s.cards) all.push_back(&c);
  CHECK((unknown_settings(read_server_question("nosuch:1 timelimit:2 nosuch:2"), all) ==
         std::vector<std::string>{"nosuch"}));
}

TEST(a_match_says_where) {
  const Shelf s;
  const ServerMatch m = s.match("dm3 player:carl ping:<40", 0);
  CHECK(m.found && m.player == 1 && m.in(kServerMap) && m.in(kServerPlayers));
  CHECK(m.in(kServerFigure) && !m.in(kServerName));
  CHECK(s.match("dora", 0).player == 2);
}

}  // namespace
