// SEBOT ON QUAKE II (bot/q2/squad_q2.hpp): a team of two bots joins our Quake II server over the
// simulated network as a server it cannot read, beside a player who stands still: each bot loads
// the map file, builds its nav off the Quake II mirror (bot/q2/mirror.hpp), runs about the hall,
// takes the rocket launcher lying in it (the weapon read back off its view model), and fights her.
// The mirror's own player (predicted ahead of the frames) stays near where the server has him, and
// with no mates (a team that names no look plays deathmatch) no bot says a team line, which a
// Quake II server would say to everyone.
//
// ge:summary Tests sebot's Quake II row: bots join, build nav, run, pick up a weapon and fight
// ge:keywords test sebot q2 squad-q2 q2-mirror live-server prediction weapon-pickup
// ge:skill bots net testing
// test-links: bot_games
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "bot/q2/mirror.hpp"
#include "bot/q2/squad_q2.hpp"
#include "bot/squad/squad_games.hpp"
#include "bot/squad/team.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooters_edge/games/q2/net/q2_client.hpp"
#include "shooters_edge/games/q2/net/q2_game.hpp"
#include "shooters_edge/games/q2/net/q2_net.hpp"

namespace {

namespace br = ge::bsp;
namespace sh = ge::shooter;
namespace gn = ge::net;
namespace sv = ge::server;
namespace cn = shooters_edge::net;

br::WorldBrush box(float x0, float y0, float z0, float x1, float y1, float z1) {
  const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
  return br::box_brush(lo, hi, sh::kSqSolid, "world/wall");
}

br::Entity entity(std::vector<std::pair<std::string, std::string>> pairs) {
  br::Entity e;
  e.pairs = std::move(pairs);
  return e;
}

// A walled hall with four deathmatch spots, a rocket launcher and rockets: the map's bytes.
std::vector<uint8_t> hall() {
  br::BrushWorld w;
  w.models.resize(1);
  auto& m = w.models[0];
  m.push_back(box(-512, -512, -16, 512, 512, 0));
  m.push_back(box(-528, -512, -16, -512, 512, 256));
  m.push_back(box(512, -512, -16, 528, 512, 256));
  m.push_back(box(-528, 512, -16, 528, 528, 256));
  m.push_back(box(-528, -528, -16, 528, -512, 256));
  w.entities.push_back(entity({{"classname", "worldspawn"}}));
  for (const char* at : {"-300 -300 24", "300 300 24", "-300 300 24", "300 -300 24"})
    w.entities.push_back(
        entity({{"classname", "info_player_deathmatch"}, {"origin", at}, {"angle", "0"}}));
  w.entities.push_back(entity({{"classname", "weapon_rocketlauncher"}, {"origin", "0 0 16"}}));
  w.entities.push_back(entity({{"classname", "ammo_rockets"}, {"origin", "64 0 16"}}));
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
  return bytes;
}

sh::MoveCmd stand(int) { return {}; }

}  // namespace

TEST(a_player_s_run_is_read_off_two_frames_and_a_teleport_is_no_run) {
  sh::Server sv;
  sv.edicts.resize(8);
  sv.num_edicts = 4;
  sh::Edict& foe = sv.edicts[3];
  foe.free = false;
  foe.modelindex = 255;
  cn::Q2Moves moves;
  moves.clear(sv.edicts.size());
  const auto at = [&](int32_t frame, sh::Vec3f origin) {
    foe.origin = origin;
    moves.watch(sv, frame, 0);
    return foe.velocity;
  };
  CHECK(at(10, {100, 0, 24}).x == 0);  // seen once: at rest
  const sh::Vec3f run = at(11, {130, 0, 24});
  CHECK_MSG(std::fabs(run.x - 300) < 0.1f && run.y == 0,
            "30 units in a server frame were not read as 300 units/s (Q2Moves::watch in "
            "bot/q2/mirror.cpp): shots at him are not led");
  CHECK(std::fabs(at(11, {130, 0, 24}).x - 300) < 0.1f);  // between frames the run is kept
  CHECK(std::fabs(at(13, {190, 0, 24}).x - 300) < 0.1f);  // a frame lost: over the two
  CHECK(at(14, {1900, 0, 24}).x == 0);                    // a teleporter
  CHECK(at(30, {1930, 0, 24}).x == 0);                    // out of sight long: no run known
}

TEST(sebot_holds_quake_ii_beside_quakeworld) {
  const cn::SquadGame* q2 = cn::squad_game("q2");
  CHECK(q2 != nullptr && q2 == &cn::squad_q2() && q2->port == 27910);
  CHECK(cn::q2_row_of_view_model("models/weapons/v_rocket/tris.md2") >= 0);
  CHECK(cn::q2_row_of_view_model("models/weapons/v_none/tris.md2") == -1);
}

TEST(a_sebot_team_joins_a_quake_ii_server_runs_arms_itself_and_fights) {
  const std::vector<uint8_t> bsp = hall();
  sv::ServerConfig c;
  c.map = "hall";
  c.maxclients = 4;
  c.seed = 3;
  const std::filesystem::path root =
      std::filesystem::temp_directory_path() / "ge_bot_q2_squad_test";
  std::filesystem::create_directories(root / "baseq2" / "maps");
  std::ofstream(root / "baseq2" / "maps" / "hall.bsp", std::ios::binary)
      .write(reinterpret_cast<const char*>(bsp.data()), static_cast<std::streamsize>(bsp.size()));
  c.root = root.string();
  gn::SimNetwork net = gn::make_sim_network(4, gn::LinkConditions{});
  gn::Transport port;
  gn::open_sim_transport(port, net, gn::sim_address(0, cn::kPortQ2));
  sv::Server s;
  std::string error;
  CHECK_MSG(sv::server_open(s, cn::q2_game(), c, &port, nullptr, error), error);
  if (!s.state) return;

  gn::Transport mine;
  gn::open_sim_transport(mine, net, gn::sim_address(1, 27901));
  cn::Q2ClientEnd ana;
  cn::Q2ClientConfig cc;
  cc.name = "ana";
  cc.brain = stand;
  cc.qport = 101;
  cn::q2_client_start(ana, mine, gn::sim_address(0, cn::kPortQ2), cc,
                      static_cast<double>(s.now_us) / 1e6);

  cn::BotTeamConfig bc;
  bc.game = &cn::squad_q2();
  bc.bots = 2;
  bc.team = "bots";  // names no look: deathmatch
  bc.address = gn::sim_address(0, cn::kPortQ2);
  bc.open = [&net](gn::Transport& t, int k, std::string&) {
    gn::open_sim_transport(t, net, gn::sim_address(static_cast<uint32_t>(k + 2), 27902));
    return true;
  };
  bc.read_file = [&bsp](const std::string&, const std::string& path) {
    return path == "maps/hall.bsp" ? bsp : std::vector<uint8_t>{};
  };
  cn::BotTeam team;
  CHECK_MSG(cn::bot_team_start(team, bc, error), error);
  std::vector<sh::Vec3f> first(team.seats.size());
  float most_moved = 0, most_apart = 0;
  bool armed = false;
  for (int f = 0; f < 3000; f++) {  // half a minute
    gn::sim_advance(net, s.now_us);
    cn::q2_client_tick(ana, s.now_us);
    cn::bot_team_tick(team, s.now_us);
    sv::server_frame(s);
    for (size_t k = 0; k < team.seats.size(); k++) {
      const cn::BotSeat& seat = *team.seats[k];
      if (!seat.set_up || !seat.mirror) continue;
      const int me = seat.c->slot();
      const sh::Vec3f at = seat.mirror->s.sv.edicts[static_cast<size_t>(me) + 1].origin;
      if (first[k].x == 0 && first[k].y == 0) first[k] = at;
      const sh::Vec3f d = at - first[k];
      most_moved = std::max(most_moved, std::sqrt(d.x * d.x + d.y * d.y));
      armed |= seat.c->weapon() == "Rocket Launcher";
      // The predicted place against the frame's (at most a frame's run and a round trip off).
      const cn::Q2ClientEnd* end = cn::q2_client_of(*seat.c);
      CHECK(end != nullptr);
      if (end == nullptr || end->cfg.into == nullptr) continue;
      const auto& players = end->cfg.into->state.players;
      if (static_cast<size_t>(me) < players.size() && players[static_cast<size_t>(me)].present) {
        const sh::Vec3f g = at - players[static_cast<size_t>(me)].origin;
        most_apart = std::max(most_apart, std::sqrt(g.x * g.x + g.y * g.y));
      }
    }
  }
  CHECK(team.nav != nullptr);
  for (const auto& seat : team.seats) {
    CHECK(seat->set_up);
    CHECK_MSG(seat->commands > 1000, std::to_string(seat->commands));
  }
  CHECK_MSG(most_moved > 200, std::to_string(most_moved));
  CHECK_MSG(most_apart < 96, std::to_string(most_apart));
  CHECK(armed);
  // They fought her: a frag on the board, the bots' or hers.
  int frags = 0;
  for (int i = 0; i < 4; i++) frags += std::abs(team.seats[0]->c->frags(i));
  CHECK_MSG(frags > 0, std::to_string(frags));
  // In a deathmatch they have no mates: no team line, which Quake II would say to everyone.
  for (const std::string& p : ana.prints)
    CHECK_MSG(p.find("enemy at") == std::string::npos && p.find("help [") == std::string::npos, p);
  CHECK(
      team.voice.stats.said == 0 &&
      team.voice.waiting.empty());  // nor a word over the squad's voice: they are each other's foes
  CHECK(cn::bot_team_stop(team, error));
  sv::server_close(s);
}
