// engine/server/server.hpp's `sv_bots_rest`: on a server people can join, a match with only bots
// on rests (the game's frame is not run and its state stands still, the game told once) until a
// person is on, then runs again; with `sv_bots_rest 0`, offline, or a game that cannot count its
// people, it never rests.
//
// ge:summary Tests for a server with only bots left: the match rests until a person joins
// ge:keywords test sv_bots_rest bots-alone server_bots_alone rest people only-bots
// ge:skill testing net
#include <string>

#include "check.hpp"
#include "net/sim_network.hpp"
#include "net/transport.hpp"
#include "server/sample.hpp"
#include "server/server.hpp"

namespace gs = ge::server;
namespace gn = ge::net;

namespace {

int g_people = 0;  // the game's people, as the test sets them
int g_rests = 0, g_wakes = 0;

gs::ServerGame counted_game() {
  gs::ServerGame game = gs::sample_game();
  game.people = [](const void*) { return g_people; };
  game.rest = [](void*, bool resting) { ++(resting ? g_rests : g_wakes); };
  return game;
}

gs::ServerConfig config(const gs::ServerGame& game) {
  gs::ServerConfig c;
  c.map = game.default_map;
  c.port = game.default_port;
  c.bots = 2;
  c.maxclients = 4;
  return c;
}

}  // namespace

TEST(only_bots_on_a_joinable_server_rest_until_a_person_is_on) {
  const gs::ServerGame game = counted_game();
  gs::ServerConfig c = config(game);
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport sock;
  gn::open_sim_transport(sock, net, gn::sim_address(1, static_cast<uint16_t>(c.port)));
  gs::Server s;
  std::string error;
  CHECK_MSG(gs::server_open(s, game, c, &sock, nullptr, error), error);
  g_people = 0;
  g_rests = g_wakes = 0;
  CHECK(gs::server_bots_alone(s));
  gs::server_frame(s);
  const uint64_t still = game.hash(s.state);
  for (int i = 0; i < 30; ++i) gs::server_frame(s);
  CHECK(s.resting && g_rests == 1 && g_wakes == 0);
  CHECK(game.hash(s.state) == still);  // no frame of the game run
  g_people = 1;
  for (int i = 0; i < 30; ++i) gs::server_frame(s);
  CHECK(!s.resting && g_rests == 1 && g_wakes == 1);
  CHECK(game.hash(s.state) != still);
}

TEST(sv_bots_rest_0_offline_or_a_game_that_cannot_count_never_rests) {
  gs::ServerGame game = counted_game();
  g_people = 0;
  {
    gs::ServerConfig c = config(game);
    c.bots_rest = 0;
    gn::SimNetwork net = gn::make_sim_network(1, {});
    gn::Transport sock;
    gn::open_sim_transport(sock, net, gn::sim_address(1, static_cast<uint16_t>(c.port)));
    gs::Server s;
    std::string error;
    CHECK_MSG(gs::server_open(s, game, c, &sock, nullptr, error), error);
    gs::server_frame(s);
    CHECK(!gs::server_bots_alone(s) && !s.resting);
  }
  {
    gs::ServerConfig c = config(game);
    c.offline = true;
    gs::Server s;
    std::string error;
    CHECK_MSG(gs::server_open(s, game, c, nullptr, nullptr, error), error);
    gs::server_frame(s);
    CHECK(!gs::server_bots_alone(s) && !s.resting);
  }
  {
    game.people = nullptr;
    gs::ServerConfig c = config(game);
    gn::SimNetwork net = gn::make_sim_network(1, {});
    gn::Transport sock;
    gn::open_sim_transport(sock, net, gn::sim_address(1, static_cast<uint16_t>(c.port)));
    gs::Server s;
    std::string error;
    CHECK_MSG(gs::server_open(s, game, c, &sock, nullptr, error), error);
    gs::server_frame(s);
    CHECK(!gs::server_bots_alone(s) && !s.resting);
  }
}
