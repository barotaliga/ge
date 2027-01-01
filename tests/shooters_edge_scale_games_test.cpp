// What `sesv --scale` serves (games/shooters_edge/net/scale_games.hpp): every game with a row
// listens at its own port and has words strangers ask it with, and Quake III's packed connect is
// opened and closed again without a byte of the player's settings changing.
//
// ge:summary Test: the games served as people come: ports, what they are asked, the packed join
// ge:keywords test scale sleep scale_games recode packed-connect
// ge:skill net testing
#include <set>
#include <string>

#include "check.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/scale_games.hpp"

namespace sn = shooters_edge::net;

TEST(every_row_has_its_port_and_its_words) {
  const ge::server::ServerGame empty;
  const ge::server::ServerGame& g = sn::scaled_server_game(empty);
  CHECK(g.scale_hub != nullptr);
  CHECK(g.scale_demo_tv != nullptr);
  std::set<int> ports;
  std::set<std::string> ids;
  for (int i = 0; i < g.scale_count; i++) {
    const ge::server::ScaleEntry& e = g.scale_games[i];
    CHECK(ports.insert(e.port).second);
    CHECK(ids.insert(e.id).second);
    CHECK(e.sleep != nullptr && !e.sleep->asks.empty() && !e.sleep->challenges.empty());
    if (e.sleep == nullptr) continue;
    CHECK(e.sleep->join.ends_with("connect "));
    for (const ge::server::SleepAsk& a : e.sleep->asks)
      CHECK(a.words.starts_with("\xff\xff\xff\xff"));
  }
}

TEST(a_packed_connect_is_opened_and_closed_again) {
  static const ge::server::ServerGame none;
  const ge::server::ServerGame& g = sn::scaled_server_game(none);
  for (int i = 0; i < g.scale_count; i++) {
    const ge::server::SleepTalk* t = g.scale_games[i].sleep;
    if (t == nullptr || t->recode == nullptr) continue;
    const std::string plain =
        std::string(t->join) + "\"\\challenge\\123456789\\qport\\77\\protocol\\68\\name\\Ann\"";
    std::string packed, opened, cut;
    CHECK(t->recode(true, plain, packed));
    CHECK(packed != plain && packed.starts_with(t->join));
    CHECK(t->recode(false, packed, opened));
    // The number he was given goes along beside the one the server will read.
    CHECK(opened.find("\\name\\Ann") != std::string::npos);
    CHECK(opened.find("\\challenge\\123456789") != std::string::npos);
    CHECK(opened.size() > plain.size());
    CHECK(!t->recode(false,
                     "\xff\xff\xff\xff"
                     "getinfo xxx",
                     cut));
  }
}
