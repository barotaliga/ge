// ge:summary Tests of Return to Castle Wolfenstein's servers as the engine's server list reads them
// ge:keywords rtcw server-list getstatus getservers master rtcw_query match-kind shipped-masters
// ge:skill net testing
#include "shooters_edge/games/rtcw/net/rtcw_list.hpp"

#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_masters.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_server_game.hpp"
#include "shooters_edge/net/net_module.hpp"

namespace gn = ge::net;
using shooters_edge::net::rtcw_query;

namespace {

const std::string kMark(4, '\xff');

std::string asked(size_t (*ask)(uint8_t*, size_t)) {
  uint8_t out[64];
  return {reinterpret_cast<const char*>(out), ask(out, sizeof out)};
}

const uint8_t* bytes(const std::string& s) { return reinterpret_cast<const uint8_t*>(s.data()); }

}  // namespace

TEST(a_server_and_a_master_are_asked_in_the_games_words) {
  CHECK(asked(rtcw_query().status) == kMark + "getstatus");
  CHECK(asked(rtcw_query().master) == kMark + "getservers 60 empty full");
  uint8_t small[4];
  CHECK(rtcw_query().status(small, sizeof small) == 0);
}

TEST(a_servers_status_reads_as_a_row_of_the_list) {
  const std::string answer =
      kMark +
      "statusResponse\n\\sv_hostname\\The Beach\\mapname\\mp_beach\\g_gametype\\6"
      "\\sv_maxclients\\20\\g_needpass\\1\\gamename\\main\n"
      "12 40 \"Emil\"\n-1 0 \"Calvin\"\n";
  gn::ServerInfo info;
  CHECK(rtcw_query().read_status(bytes(answer), answer.size(), info));
  CHECK(info.name == "The Beach" && info.map == "mp_beach" && info.mode == "stopwatch");
  CHECK(info.max_players == 20 && info.players == 2 && info.locked && info.game.empty());
  CHECK(info.keys.size() == 6 && info.keys[1].first == "mapname" && info.keys[5].second == "main");
  CHECK(info.roster[0].name == "Emil" && info.roster[0].frags == 12 &&
        info.roster[0].ping_ms == 40);
  const std::string other = kMark + "print\nno\n";
  CHECK(!rtcw_query().read_status(bytes(other), other.size(), info));
  CHECK(!rtcw_query().read_status(bytes(answer) + 4, answer.size() - 4, info));
}

// The tournament filter reads `tourney`, which a server's full answer leaves out.
TEST(a_servers_short_info_is_asked_for_its_tournament) {
  CHECK(asked(rtcw_query().more) == kMark + "getinfo");
  const std::string answer = kMark + "infoResponse\n\\hostname\\Cup Finals\\tourney\\1";
  gn::ServerKeys keys;
  CHECK(rtcw_query().read_more(bytes(answer), answer.size(), keys));
  CHECK(keys.size() == 2 && keys[1].first == "tourney" && keys[1].second == "1");
}

TEST(a_masters_list_gives_its_whole_addresses_only) {
  const std::string one("\\\x0a\x01\x02\x03\x6d\x38", 7);  // 10.1.2.3, port 27960
  std::vector<gn::Address> out;
  std::string answer = kMark + "getserversResponse" + one + one + "\\EOT";
  CHECK(rtcw_query().read_master(bytes(answer), answer.size(), out));
  CHECK(out.size() == 2 && gn::to_string(out[0]) == "10.1.2.3:27960");
  out.clear();
  answer = kMark + "getserversResponse" + one + one.substr(0, 5);
  CHECK(rtcw_query().read_master(bytes(answer), answer.size(), out) && out.size() == 1);
  answer = kMark + "statusResponse";
  CHECK(!rtcw_query().read_master(bytes(answer), answer.size(), out));
}

TEST(a_servers_protocol_says_whose_it_is) {
  using shooters_edge::net::Plays;
  const auto plays = [](const char* protocol) {
    gn::ServerInfo info;
    info.keys = {{"protocol", protocol}};
    return shooters_edge::net::rtcw_plays(info);
  };
  CHECK(plays("60") == Plays::yes && plays("57") == Plays::yes && plays("49") == Plays::yes);
  CHECK(plays("68") == Plays::no && plays("48") == Plays::no);
  CHECK(shooters_edge::net::rtcw_plays({}) == Plays::maybe);
}

// A fresh install asks the masters the module ships, and its server reads the shared folder.
TEST(the_game_ships_its_masters_and_its_server_reads_the_shared_folder) {
  const shooters_edge::net::NetModule* m = shooters_edge::net::net_module("rtcw");
  CHECK(m != nullptr);
  if (m == nullptr) return;
  CHECK(m->asks.shipped.size() == std::size(ge::classic::kRtcwMasters) && m->tv_own_masters);
  for (const gn::ShippedServer& s : m->asks.shipped) {
    CHECK_MSG(std::string_view(s.game) == "rtcw", s.name);
    gn::Address numeric;  // a name, so a move of the master's host is followed
    CHECK_MSG(!gn::parse_address(s.address, numeric), s.address);
  }
  const ge::server::ServerGame& game = shooters_edge::net::rtcw_server_game();
  CHECK(std::string_view(game.shared_game) == "rtcw" && game.data_folder != nullptr);
  CHECK(game.data_folder().empty());  // a test tells no folder, so no master hears of it
}
