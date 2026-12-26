// The console every served match answers alike (gen3/server_desk.hpp) over a toy game's server:
// status, the info texts, a player let go by name, by slot, with the bots, the player on this
// machine kept, a chat line, the remote console's lines run; the line that names a map and the
// rotation (gen3/map_line.hpp); and the masters looked up and told (gen3/masters.hpp).
//
// ge:summary Test: a served match's console over a toy game, the map line, rotation and masters
// ge:keywords test server-desk status kick allbots clientkick dumpuser rcon map-line rotation
// ge:keywords masters heartbeat killserver
// ge:skill gen3 console testing
#include "gen3/server_desk.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "gen3/map_line.hpp"
#include "gen3/masters.hpp"
#include "gen3_toy_server.hpp"
#include "net/transport.hpp"

namespace gn = ge::gen3;

namespace {

using Lines = std::vector<std::string>;

// A server with Ann on this machine (slot 0), ^1Bob from outside (slot 1) and the bot Cyd (slot 2).
struct Match {
  toy::ToyServer server{4};
  gn::ServerDesk desk;
  Lines said;
  std::string bot_why;
  Match() {
    server.join(ge::net::loopback_v4(27960), 7, 0, "Ann");
    server.join(ge::net::ipv4(9, 2, 3, 4, 27961), 7, 0, "^1Bob");
    server.end.bots = 1U << 2;
    server.end.slots[2].name = "Cyd";
    server.end.slots[1].score = 12;
    server.end.slots[2].score = -3;
    desk.map = "toyland";
    desk.kicked = "was shown out";
    desk.drop_bot = [this](int slot, const char* why) {
      bot_why = why;
      server.end.bots &= ~(uint64_t{1} << slot);
      return true;
    };
  }
  bool type(std::string_view line) {
    said.clear();
    Lines words;
    gn::line_words(line, words);
    return gn::server_line(server.end, desk, words, said);
  }
  bool in(int slot) const {
    return server.end.slots[size_t(slot)].state == gn::SlotState::connected;
  }
  bool has_bot() const { return server.end.bots != 0; }
};

}  // namespace

TEST(status_shows_the_map_the_people_and_then_the_bots) {
  Match m;
  m.server.end.now_ms = 250;
  CHECK(m.type("status") && m.said.size() == 6);
  CHECK(m.said[0] == "map: toyland");
  CHECK(m.said[3].starts_with("  0     0 CNCT Ann                 250 127.0.0.1:27960 "));
  CHECK(m.said[4].starts_with("  1    12 CNCT ^1Bob"));
  // The rate each is served at, not the one asked: no limit on this machine, `max_rate` outside.
  CHECK(m.said[3].ends_with(" 99999"));
  m.server.end.slots[1].rate = 25000;
  m.server.end.config.max_rate = 8000;
  m.server.end.config.lan_force_rate = false;
  m.server.end.slots[0].rate = 5000;
  CHECK(m.type("status") && m.said[3].ends_with("  5000") && m.said[4].ends_with("  8000"));
  CHECK(m.said[5] == "  2    -3    0 Cyd                   0 bot                       0     0");
  CHECK(gn::server_people(m.server.end) == 2);
}

TEST(a_player_is_let_go_by_name_or_slot_and_the_one_on_this_machine_never) {
  Match m;
  CHECK(m.type("kick bob") && !m.in(1) && m.said.empty());
  CHECK(m.server.end.slots[1].state == gn::SlotState::zombie);
  CHECK(m.type("kick Ann") && m.in(0) && m.said.empty());
  CHECK(m.type("clientkick 0") && m.in(0));
  CHECK(m.type("clientkick 2") && !m.has_bot() && m.bot_why == "was shown out");
  CHECK(m.type("clientkick 3") && m.said == Lines{"No client sits in slot 3."});
  CHECK(m.type("kick Dee") && m.said == Lines{"No player here is named Dee."});
  CHECK(m.type("kick") && m.said.size() == 1);
}

TEST(kick_takes_all_or_the_bots_alone) {
  Match bots;
  CHECK(bots.type("kick allbots") && bots.in(0) && bots.in(1) && !bots.has_bot());
  Match all;
  CHECK(all.type("kick all") && all.in(0) && !all.in(1) && !all.has_bot() && all.said.empty());
  Match by_name;
  CHECK(by_name.type("kick cyd") && !by_name.has_bot() && by_name.in(1));
}

TEST(the_info_texts_are_told_a_key_a_line) {
  Match m;
  CHECK(m.type("serverinfo"));
  CHECK(m.said ==
        Lines({"Server info settings:", "mapname             toy", "g_gametype          0"}));
  CHECK(m.type("systeminfo") && m.said == Lines{"System info settings:"});
  CHECK(m.type("dumpuser bob") && m.said[0] == "userinfo");
  CHECK(std::find(m.said.begin(), m.said.end(), "name                ^1Bob") != m.said.end());
  CHECK(m.type("dumpuser cyd") && m.said == Lines{"No player here is named cyd."});
}

TEST(say_reaches_everyone_and_killserver_empties_the_server) {
  Match m;
  for (int slot : {0, 1}) m.server.end.slots[size_t(slot)].state = gn::SlotState::active;
  const int32_t before = m.server.end.slots[1].command_sequence;
  CHECK(m.type("say") && m.server.end.slots[1].command_sequence == before);
  CHECK(m.type("say hello all") && m.server.end.slots[1].command_sequence == before + 1);
  CHECK(m.type("heartbeat") && m.desk.beat_asked);
  CHECK(m.type("killserver") && !m.in(0) && !m.in(1));
  CHECK(m.said == Lines{"Everyone was let go: killserver"});
  CHECK(!m.type("fraglimit 20") && !m.type(""));  // the game's own
}

TEST(a_remote_line_is_run_and_what_it_said_goes_back) {
  Match m;
  const ge::net::Address from = ge::net::ipv4(9, 2, 3, 4, 27961);
  const auto run = [&m](const std::string& line) {
    Lines words;
    gn::line_words(line, words);
    return gn::server_line(m.server.end, m.desk, words, m.said);
  };
  m.server.ask(from, "rcon pass serverinfo", 5000);
  m.server.out.clear();
  gn::server_run_rcons(m.server.end, m.said, run);
  CHECK(m.server.out.size() == 1 && m.server.last_line() == "print");
  CHECK(std::find(m.said.begin(), m.said.end(), "Server info settings:") != m.said.end());
  CHECK(m.server.end.rcon_asked.empty());
  m.server.ask(from, "rcon pass dance", 10000);
  gn::server_run_rcons(m.server.end, m.said, run);
  CHECK(!m.said.empty() && m.said.back() == "Unknown command \"dance\"");
}

TEST(a_map_line_is_read_and_never_acted_on) {
  gn::MapLine line;
  CHECK(gn::read_map_line({"MAP", "toy", "fraglimit", "20", "cheats", "1", "odd"}, line));
  CHECK(line.name == "toy" && line.dev && !line.single);
  CHECK(line.settings.size() == 1 && line.settings[0].second == "20");
  CHECK(gn::read_map_line({"spdevmap", "toy"}, line) && line.dev && line.single);
  CHECK(gn::read_map_line({"spmap", "toy"}, line) && !line.dev && line.single);
  CHECK(gn::read_map_line({"map"}, line) && line.name.empty());
  CHECK(!gn::read_map_line({"maps"}, line) && !gn::read_map_line({}, line));
}

TEST(the_rotation_goes_round_only_when_asked) {
  gn::MapRotation maps = gn::read_rotation("  one two   three ");
  CHECK(maps.maps == Lines({"one", "two", "three"}));
  Lines played;
  for (int i = 0; i < 4; i++) played.push_back(gn::rotation_next(maps));
  CHECK(played == Lines({"one", "two", "three", "one"}));
  gn::MapRotation none;
  CHECK(gn::rotation_next(none).empty());
}

TEST(the_masters_are_looked_up_when_named_and_told_when_it_is_time) {
  gn::ToldMasters told;
  ge::net::Transport nowhere;  // nothing leaves it
  const Lines names = {"", "none", "10.1.1.1:27950"};
  gn::MastersNow now{.names = names, .game_word = "Toy-1", .max_clients = 4};
  Lines said;
  gn::masters_beat(told, now, nowhere, 1000000, said);
  CHECK(said.size() == 3 && said[1] == "The master 10.1.1.1:27950 is at 10.1.1.1:27950.");
  CHECK(said.size() == 3 && said[2] == "Telling the master 10.1.1.1:27950 this server is up.");
  said.clear();
  gn::masters_beat(told, now, nowhere, 2000000, said);
  CHECK(said.empty());  // neither moved nor due
  now.force = true;
  gn::masters_beat(told, now, nowhere, 3000000, said);
  CHECK(said.size() == 1);
  now.listed = false;
  gn::masters_beat(told, now, nowhere, 4000000, said);
  CHECK(said.size() == 1);
}
