// Quake II's status query and master list read for JOIN A GAME
// (games/shooters_edge/games/q2/net/q2_browse.hpp): the queries' bytes, a status reply's info and
// players, the mode from coop, deathmatch and dmflags, a master's six-byte list, and what is not
// a reply refused.
//
// ge:summary Tests Quake II's status and master replies read into the server list's words
// ge:keywords q2 status-query status-reply master-reply q2_query test
// ge:skill net testing
#include "shooters_edge/games/q2/net/q2_browse.hpp"

#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "net/address.hpp"
#include "net/server_list.hpp"

namespace gn = ge::net;
namespace sn = shooters_edge::net;

namespace {

std::vector<uint8_t> bytes(const std::string& s) { return {s.begin(), s.end()}; }

bool read(const std::string& text, gn::ServerInfo& out) {
  const std::vector<uint8_t> b = bytes(text);
  return sn::q2_read_status(b.data(), b.size(), out);
}

const std::string kHead("\xff\xff\xff\xffprint\n", 10);

}  // namespace

TEST(the_queries_are_quake_ii_s_bytes) {
  uint8_t out[32];
  const size_t n = sn::q2_status_query(out, sizeof out);
  CHECK(std::string(reinterpret_cast<const char*>(out), n) ==
        std::string("\xff\xff\xff\xffstatus\n", 11));
  const size_t m = sn::q2_master_query(out, sizeof out);
  CHECK(m == 7 &&
        std::string(reinterpret_cast<const char*>(out), m) == std::string("query\n\0", 7));
  CHECK(sn::q2_status_query(out, 4) == 4);  // cut at the room there is
}

TEST(a_status_reply_reads_its_info_and_its_players) {
  gn::ServerInfo info;
  CHECK(read(kHead + "\\hostname\\Base Camp\\mapname\\q2dm1\\maxclients\\8\\deathmatch\\1"
                     "\\dmflags\\0\\gamedir\\ctf\\needpass\\1\n"
                     "12 48 \"Some Player\"\n"
                     "-1 999 \"lagged\"\n",
             info));
  CHECK(info.name == "Base Camp");
  CHECK(info.map == "q2dm1");
  CHECK(info.max_players == 8);
  CHECK(info.mode == "ffa");
  CHECK(info.game == "ctf");
  CHECK(info.locked);
  CHECK_MSG(info.players == 2, std::to_string(info.players));
  CHECK(info.roster.size() == 2);
  CHECK(!info.roster[0].bot && !info.roster[1].bot);
  if (info.roster.size() == 2) {
    CHECK(info.roster[0].name == "Some Player" && info.roster[0].frags == 12 &&
          info.roster[0].ping_ms == 48);
    CHECK(info.roster[1].name == "lagged" && info.roster[1].frags == -1);
  }
  CHECK(info.keys.size() == 7);
}

TEST(the_mode_reads_coop_teams_and_the_single_game) {
  const auto mode = [](const std::string& keys) {
    gn::ServerInfo info;
    return read(kHead + keys + "\n", info) ? info.mode : std::string("unread");
  };
  CHECK(mode("\\coop\\1\\deathmatch\\0") == "coop");
  CHECK(mode("\\deathmatch\\1\\dmflags\\64") == "team");   // teams by skin
  CHECK(mode("\\deathmatch\\1\\dmflags\\128") == "team");  // teams by model
  CHECK(mode("\\deathmatch\\1\\dmflags\\16") == "ffa");
  CHECK(mode("\\deathmatch\\1\\maxclients\\2") == "duel");
  CHECK(mode("\\deathmatch\\0") == "single");
  gn::ServerInfo base;
  CHECK(read(kHead + "\\gamedir\\baseq2\n", base) && base.game.empty());  // the base game
}

TEST(what_is_not_a_status_reply_is_refused) {
  gn::ServerInfo info;
  CHECK(!read(std::string("\xff\xff\xff\xffinfo\n", 9), info));
  CHECK(!read(kHead + "a line with no info\n", info));
  CHECK(!read("", info));
  const std::string qw("\xff\xff\xff\xffn\\hostname\\qw\n");  // QuakeWorld's reply
  CHECK(!read(qw, info));
}

TEST(a_master_lists_each_server_in_six_bytes) {
  std::vector<uint8_t> b = bytes(std::string("\xff\xff\xff\xffservers ", 12));
  for (const int x : {192, 0, 2, 7, 0x6d, 0x06})
    b.push_back(static_cast<uint8_t>(x));                                         // 192.0.2.7:27910
  for (const int x : {192, 0, 2, 8, 0, 0}) b.push_back(static_cast<uint8_t>(x));  // port 0: skipped
  for (const int x : {198, 51, 100, 1, 0x6d, 0x07}) b.push_back(static_cast<uint8_t>(x));
  b.push_back(1);  // a stray byte: not a whole entry
  std::vector<gn::Address> out;
  CHECK(sn::q2_read_master(b.data(), b.size(), out));
  CHECK_MSG(out.size() == 2, std::to_string(out.size()));
  if (out.size() == 2) {
    CHECK(gn::to_string(out[0]) == "192.0.2.7:27910");
    CHECK(gn::to_string(out[1]) == "198.51.100.1:27911");
  }
  const std::vector<uint8_t> qw = bytes(std::string("\xff\xff\xff\xff\x64\n", 6));
  CHECK(!sn::q2_read_master(qw.data(), qw.size(), out));
}

TEST(q2_query_is_quake_ii_s_with_its_listing) {
  const gn::ServerQuery q = sn::q2_query();
  CHECK(q.status == sn::q2_status_query && q.read_status == sn::q2_read_status);
  CHECK(q.master == sn::q2_master_query && q.read_master == sn::q2_read_master);
  CHECK(q.listing != 0 && q.protocol != 0);
}
