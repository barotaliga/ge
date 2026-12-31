// Tests: the commands a shooter's frame ran, handed to the server core's recorder
// (games/shooters_edge/server/commands_ran.hpp, genres/shooter's `Server::ran`). The loop keeps
// each command as the speed check let it through and the hand-over keeps every field; a match of
// sebot clients on the furnished halls, recorded, holds every bot's commands on the commands track
// with the loop's buttons named, while the recording still plays back; `sv_demo_inputs 0` leaves
// the track out.
//
// ge:summary Tests: a shooter's commands kept as run and recorded on the commands track
// ge:keywords test commands-track tv_commands ran_commands player-input recording demo-inputs
// ge:skill replay shooter testing
#include <set>
#include <string>
#include <vector>

#include <filesystem>

#include "bot/q1/match.hpp"
#include "bot/q1/squad_q1.hpp"
#include "bot/squad/beside.hpp"
#include "check.hpp"
#include "net/sim_network.hpp"
#include "replay/commands.hpp"
#include "server/playback.hpp"
#include "server/record.hpp"
#include "server/server.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/server/commands_ran.hpp"

namespace gn = ge::net;
namespace gs = ge::server;
namespace rp = ge::replay;
namespace sh = ge::shooter;
namespace se = shooters_edge::net;
namespace ss = shooters_edge::server;

namespace {

gs::ServerConfig arena(int demo_inputs, const std::string& root) {
  gs::ServerConfig c;
  c.hostname = "Arena Night";
  c.map = "halls";
  c.root = root;
  c.maxclients = 8;
  c.seed = 5;
  c.demo_inputs = demo_inputs;
  c.bots_rest = 0;  // a match of bots alone, recorded: it plays on with no person on
  return c;
}

// Seven seconds of a match of four sebot clients recorded, once all four play; its bytes.
std::vector<uint8_t> record_match(int demo_inputs, std::string& error) {
  const std::string root = (std::filesystem::temp_directory_path() / "ge_se_commands_ran").string();
  if (!se::team_halls_folder(root, error)) return {};
  gn::SimNetwork net = gn::make_sim_network(5, {});
  gn::Transport port;
  gn::open_sim_transport(port, net, gn::sim_address(0, 27500));
  gs::Server s;
  if (!gs::server_open(s, se::qw_game(), arena(demo_inputs, root), &port, nullptr, error))
    return {};
  se::Beside bots;
  se::BesideConfig bc;
  bc.game = &se::squad_q1();
  bc.net = &net;
  bc.server = gn::sim_address(0, 27500);
  bc.sides = {{"", 4, 4}};
  bc.basedir = root;
  if (!se::beside_start(bots, bc, error)) return {};
  const auto frame = [&] {
    gn::sim_advance(net, s.now_us);
    gs::server_frame(s);
    se::beside_tick(bots, s.now_us);
  };
  for (int f = 0; f < 77 * 10 && se::beside_on_map(bots) < 4; f++) frame();
  if (se::beside_on_map(bots) < 4) {
    error = std::to_string(se::beside_on_map(bots)) + " of 4 sebots on the map after 10 s";
    return {};
  }
  for (int f = 0; f < 77; f++) frame();
  gs::Recording rec;
  rec.keyframe_seconds = 2;
  if (!gs::record_begin(rec, s, error)) return {};
  for (int f = 0; f < 77 * 7; f++) {
    frame();
    gs::record_frame(rec, s);
  }
  gs::record_finish(rec, s);
  se::beside_stop(bots);
  gs::server_close(s);
  return rec.bytes;
}

}  // namespace

TEST(the_hand_over_keeps_every_field_of_a_command_as_run) {
  sh::Server sv;
  sh::MoveCmd m;
  m.msec = 13;
  m.angles = {-12.5f, 270.25f, 3.0f};
  m.forward = 400;
  m.side = -200;
  m.up = 32;
  m.buttons = sh::kButtonAttack | sh::kButtonJump;
  m.impulse = 7;
  sv.ran.push_back({3, m});
  std::vector<rp::PlayerCommand> out;
  ss::ran_commands(sv, out);
  CHECK(out.size() == 1);
  const rp::PlayerCommand& c = out[0];
  CHECK(c.player == 3 && c.msec == 13 && c.buttons == 3 && c.select == 7);
  CHECK(c.view[0] == -12.5f && c.view[1] == 270.25f && c.view[2] == 3.0f);
  CHECK(c.move[0] == 400.0f && c.move[1] == -200.0f && c.move[2] == 32.0f);
  CHECK(c.mouse[0] == 0 && c.mouse[1] == 0);
}

TEST(a_recorded_match_holds_every_bots_commands) {
  std::string error;
  const std::vector<uint8_t> bytes = record_match(1, error);
  CHECK_MSG(!bytes.empty(), error);
  rp::CommandLayout layout;
  std::vector<rp::TimedCommand> commands;
  CHECK_MSG(rp::stream_commands(bytes, layout, commands, error), error);
  CHECK(layout.by == "server");
  CHECK_MSG(layout.buttons == ss::kLoopButtons, layout.buttons);
  CHECK(rp::button_name(layout, 1) == "jump");
  std::set<uint32_t> players;
  int moving = 0;
  for (const rp::TimedCommand& t : commands) {
    players.insert(t.command.player);
    moving += t.command.move[0] != 0 || t.command.move[1] != 0 ? 1 : 0;
  }
  CHECK_MSG(players.size() == 4, std::to_string(players.size()) + " players with commands");
  // About a command a frame for each bot over the seven seconds.
  // About a command a frame for each bot over the seven seconds, each frame's once: the list starts
  // over every frame, so nothing is written twice.
  CHECK_MSG(commands.size() > size_t{4} * 77 * 6 && commands.size() < size_t{4} * 77 * 8,
            std::to_string(commands.size()) + " commands");
  CHECK_MSG(moving > static_cast<int>(commands.size()) / 2, std::to_string(moving) + " moving");
  CHECK(commands.front().time_ms <= commands.back().time_ms);

  // The playback reads its own tracks and passes by the commands.
  gs::Playback pb;
  CHECK_MSG(gs::playback_open(pb, se::qw_game(), bytes, error), error);
  CHECK_MSG(pb.frames.size() == size_t{77} * 7, std::to_string(pb.frames.size()) + " frames");
}

TEST(sv_demo_inputs_0_keeps_the_commands_out) {
  std::string error;
  const std::vector<uint8_t> bytes = record_match(0, error);
  CHECK_MSG(!bytes.empty(), error);
  rp::CommandLayout layout;
  std::vector<rp::TimedCommand> commands;
  CHECK(!rp::stream_commands(bytes, layout, commands, error));
  CHECK(commands.empty());
}
