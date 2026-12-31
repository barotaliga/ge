// Tests: QuakeWorld's coaches (games/shooters_edge/games/q1/net/qw_coach.hpp) on the dedicated
// server, three classic players and a spectator over the simulated network in a lobby's warmup
// (which puts ana and cid on red, ben on blue). The spectator asks to coach red and the players'
// yes elect him; red's team lines reach him and his reach red alone, as "(Coach dee)"; his tracking
// of a blue player is moved on to a red one; a player asking to coach is refused, a vote waits
// while an election is open, out of team play there are no coaches, and the administrator's
// `uncoach` takes one off.
//
// ge:summary Tests: QuakeWorld's coaches: the election, the team chat both ways, the tracking held
// ge:keywords test qw-coach coach coach-election coach-chat coach-track uncoach
// ge:skill net shooter testing
#include <array>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "net/sim_network.hpp"
#include "server/main.hpp"
#include "server/server.hpp"
#include "shooters_edge/games/q1/net/qw_client.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"

using namespace ge::server;
namespace gn = ge::net;
namespace se = shooters_edge::net;

namespace {

constexpr uint16_t kPort = 27500;
constexpr int kClients = 4;  // three players and a spectator

ServerConfig arena(bool teamplay = true) {
  ServerConfig c;
  c.lobby = 1;
  c.hostname = "Coaches Night";
  c.map = "arena";
  c.maxclients = 8;
  c.seed = 7;
  if (teamplay) c.rules["teamplay"] = "1";
  return c;
}

// What one client says or presses, at a frame: a line, or a number key (`impulse`) when `key`.
struct Act {
  int at;
  std::string line;
  int key = 0;
};

struct Four {
  gn::SimNetwork net;
  gn::Transport server_port, ports[kClients];
  Server s;
  se::QwClientEnd clients[kClients];
  std::array<int, kClients> key{};  // the number key each client presses on its next move
  std::string error;
  bool opened = false;
};

struct Who {
  const char* name;
  const char* team;
  int color;
  bool spectator = false;
};

// The server and `n` clients for `frames` frames; each says or presses its acts at their frames.
void run(Four& r, const ServerConfig& c, int frames, const std::vector<std::vector<Act>>& acts,
         int n = kClients,
         const std::array<Who, kClients>& who = {
             {{"ana", "red", 4}, {"ben", "red", 4}, {"cid", "blue", 13}, {"dee", "", 0, true}}}) {
  gn::LinkConditions lan;
  r.net = gn::make_sim_network(c.seed, lan);
  gn::open_sim_transport(r.server_port, r.net, gn::sim_address(0, kPort));
  r.opened = server_open(r.s, se::qw_game(), c, &r.server_port, nullptr, r.error);
  if (!r.opened) return;
  for (int i = 0; i < n; i++)
    gn::open_sim_transport(r.ports[i], r.net, gn::sim_address(1 + i, uint16_t(27001 + i)));
  for (int f = 0; f < frames; f++) {
    const int64_t now = r.s.now_us;
    gn::sim_advance(r.net, now);
    for (int i = 0; i < n; i++) {
      if (f == 0) {
        se::ClientConfig cc;
        cc.files = {"skins/base.pcx"};
        cc.name = who[static_cast<size_t>(i)].name;
        cc.team = who[static_cast<size_t>(i)].team;
        cc.topcolor = cc.bottomcolor = who[static_cast<size_t>(i)].color;
        cc.spectator = who[static_cast<size_t>(i)].spectator;
        int* key = &r.key[static_cast<size_t>(i)];
        cc.brain = [key](int tick) {
          ge::shooter::MoveCmd m = se::default_script(tick, 0);
          m.buttons = 0;
          m.impulse = static_cast<uint8_t>(*key);
          *key = 0;
          return m;
        };
        se::client_start(r.clients[i], r.ports[i], gn::sim_address(0, kPort), cc,
                         static_cast<double>(now) / 1e6);
      }
      if (i < static_cast<int>(acts.size()))
        for (const Act& a : acts[static_cast<size_t>(i)])
          if (f == a.at) {
            if (a.key != 0)
              r.key[static_cast<size_t>(i)] = a.key;
            else
              se::client_command(r.clients[i], a.line);
          }
      se::client_tick(r.clients[i], now);
    }
    server_frame(r.s);
  }
}

bool printed(const se::QwClientEnd& c, const std::string& part) {
  for (const std::string& p : c.prints)
    if (p.find(part) != std::string::npos) return true;
  return false;
}

}  // namespace

TEST(qw_coach_elected_hears_his_team_and_speaks_to_it) {
  Four r;
  run(r, arena(), 600,
      {{{170, "yes"}, {250, "say_team \"hold the quad\""}},
       {{175, "yes"}},
       {{180, "coach blue"}},
       {{150, "coach red"}, {270, "say_team \"push now\""}, {300, "coaches"}}});
  CHECK_MSG(r.opened, r.error);
  const se::QwClientEnd& ana = r.clients[0];
  const se::QwClientEnd& cid = r.clients[2];
  const se::QwClientEnd& dee = r.clients[3];
  CHECK(printed(ana, "dee asks to coach"));
  CHECK(printed(dee, "Type coach again to withdraw."));
  CHECK(printed(ana, "ana agrees (1 of 2)."));
  CHECK(printed(ana, "dee now coaches 'red'."));
  CHECK(printed(cid, "Only a spectator can coach a team."));
  CHECK(printed(dee, "(ana): hold the quad"));
  CHECK(printed(ana, "(Coach dee): push now"));
  CHECK(printed(cid, "(Coach dee): push now"));
  CHECK(!printed(r.clients[1], "push now"));
  CHECK(!printed(r.clients[1], "hold the quad"));
  CHECK(printed(dee, "'red': dee"));
}

TEST(qw_coach_tracking_stays_on_his_team) {
  Four r;
  run(r, arena(), 500,
      {{{170, "yes"}}, {{175, "yes"}}, {}, {{150, "coach red"}, {300, "ptrack 1"}}});
  CHECK_MSG(r.opened, r.error);
  CHECK(printed(r.clients[3], "dee now coaches"));
  CHECK(printed(r.clients[3], "You coach red: tracking cid."));
}

TEST(qw_coach_a_vote_waits_and_the_admin_takes_him_off) {
  ServerConfig c = arena();
  c.rules["k_admincode"] = "123456";
  Four r;
  run(r, c, 600,
      {{{140, "admin 123456"}, {300, "uncoach red"}},
       {{160, "vote map dm4"}, {175, "yes"}},
       {{170, "yes"}},
       {{150, "coach red"}}});
  CHECK_MSG(r.opened, r.error);
  CHECK(printed(r.clients[1], "A coach election is under way. Call your vote when it ends."));
  CHECK(printed(r.clients[0], "dee now coaches"));
  CHECK(printed(r.clients[0], "dee no longer coaches 'red'."));
}

TEST(qw_coach_none_out_of_team_play) {
  Four r;
  run(r, arena(false), 300, {{}, {}, {}, {{150, "coach red"}}});
  CHECK_MSG(r.opened, r.error);
  CHECK(printed(r.clients[3], "Coaches are for team matches only."));
}
