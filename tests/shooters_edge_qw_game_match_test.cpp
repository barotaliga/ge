// games/shooters_edge/games/q1/net/qw_game: the dedicated server's match. The lobby warms up until
// everyone is ready; a timeout stops it; votes change a rule, restart on the move, move to a map,
// kick, grant the easy jump or the aim help; sv_intermission; a client joins the window's own match
// and is heard talking; overtime, prewar, a spectator announced; setmaster; the move's settings
// reach the client; the stats words; team with no lobby.
//
// ge:summary Test: the dedicated server's match: lobby, votes, intermission, voice, overtime,
// ge:summary master
// ge:keywords test classic-game sv_lobby lobby warmup ready vote timeout intermission voice
// ge:keywords overtime prewar setmaster team
// ge:skill net shooter testing

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "bot/q1/match.hpp"
#include "bot/q1/squad_q1.hpp"
#include "bot/squad/beside.hpp"
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "console/cfg_tidy.hpp"
#include "console/console.hpp"
#include "console/words.hpp"
#include "net/directory.hpp"
#include "net/rendezvous.hpp"
#include "net/sim_network.hpp"
#include "quakec/assembler.hpp"
#include "quakec/layout.hpp"
#include "server/config.hpp"
#include "server/main.hpp"
#include "server/server.hpp"
#include "shooters_edge/games/q1/net/qw_browse.hpp"
#include "shooters_edge/games/q1/net/qw_client.hpp"
#include "shooters_edge/games/q1/net/qw_endpoint_cfg.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/net/qw_server.hpp"
#include "shooters_edge/games/q1/server/test_mod.hpp"
#include "shooters_edge/games/q2/net/q2_game.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/server/chat_rules.hpp"
#include "shooters_edge/server/rjump_rules.hpp"
#include "shooters_edge/server/rules_runner.hpp"
#include "shooters_edge/server/shot_help.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"

namespace {

using namespace ge::server;

namespace gn = ge::net;

namespace se = shooters_edge::net;

constexpr uint16_t kPort = 27500, kClientPort = 27001;

ServerConfig arena(uint32_t seed = 1) {
  ServerConfig c;
  c.hostname = "Arena Night";
  c.map = "arena";
  c.maxclients = 8;
  c.seed = seed;
  return c;
}

struct Session {
  gn::SimNetwork net;
  gn::Transport server_port, client_port;
  Server s;
  se::QwClientEnd client;
  std::string error;
  bool opened = false;
  uint64_t digest = 1469598103934665603ull;
  int look_at = -1;    // a frame whose status is kept
  std::string looked;  // its status
  // Sebot clients playing beside the visitor (bot/squad/beside.hpp), on the halls unless the
  // config names another map in its own root; joined before the visitor starts.
  int sebots = 0;
  bool sebots_ready = false;  // they say `ready` in a lobby
  std::string sebot_skill = "expert";
  se::Beside bots;
  // A second client of the same kind as the visitor, `guest`, who stands still and says `ready`
  // with it.
  bool with_guest = false;
  gn::Transport guest_port;
  se::QwClientEnd guest;
};

// The core's server on the simulated network, one classic client joining at once, `frames`
// frames; the digest folds every frame's hash and the client's end.
// The client says `ready` at frame `ready_at` (-1: never), and each of `lines` at its frame.
void run_session(Session& r, const ServerConfig& c, int frames, const std::string& password = "",
                 int ready_at = -1, const std::vector<std::pair<int, std::string>>& lines = {}) {
  gn::LinkConditions lan;
  r.net = gn::make_sim_network(c.seed, lan);
  gn::open_sim_transport(r.server_port, r.net, gn::sim_address(0, kPort));
  gn::open_sim_transport(r.client_port, r.net, gn::sim_address(1, kClientPort));
  ServerConfig hosted = c;
  if (r.sebots > 0 && c.map == "arena") {
    hosted.map = "halls";
    hosted.root = (std::filesystem::temp_directory_path() / "ge_se_qw_game_match_sebots").string();
    if (!se::team_halls_folder(hosted.root, r.error)) return;
  }
  r.opened = server_open(r.s, se::qw_game(), hosted, &r.server_port, nullptr, r.error);
  if (!r.opened) return;
  if (r.sebots > 0) {
    se::BesideConfig bc;
    bc.game = &se::squad_q1();
    bc.net = &r.net;
    bc.server = gn::sim_address(0, kPort);
    bc.sides = {{"", 4, r.sebots}};
    bc.skills = {r.sebot_skill};
    bc.seed = c.seed;
    bc.first_node = 2;
    bc.ready = r.sebots_ready;
    bc.basedir = hosted.root;
    r.opened = se::beside_start(r.bots, bc, r.error);
    // On the map (and ready, when they say it) for 20 frames.
    const auto settled = [&r] {
      if (se::beside_on_map(r.bots) < r.sebots) return false;
      for (const auto& t : r.bots.sides)
        for (const auto& seat : t->seats)
          if (r.sebots_ready && !seat->said_ready) return false;
      return true;
    };
    for (int f = 0, on = 0; f < 1500 && r.opened && on < 20; f++) {
      gn::sim_advance(r.net, r.s.now_us);
      server_frame(r.s);
      se::beside_tick(r.bots, r.s.now_us);
      on = settled() ? on + 1 : 0;
    }
    if (se::beside_on_map(r.bots) < r.sebots) {
      r.opened = false;
      r.error = std::to_string(se::beside_on_map(r.bots)) + " sebots on the map";
      return;
    }
  }
  se::ClientConfig cc;
  cc.name = "visitor";
  cc.files = {"skins/base.pcx"};
  cc.password = password;
  se::client_start(r.client, r.client_port, gn::sim_address(0, kPort), cc,
                   static_cast<double>(r.s.now_us) / 1e6);
  if (r.with_guest) {
    gn::open_sim_transport(r.guest_port, r.net, gn::sim_address(9, kClientPort));
    se::ClientConfig gc = cc;
    gc.name = "guest";
    se::client_start(r.guest, r.guest_port, gn::sim_address(0, kPort), gc,
                     static_cast<double>(r.s.now_us) / 1e6);
  }
  for (int f = 0; f < frames; f++) {
    const int64_t now = r.s.now_us;
    gn::sim_advance(r.net, now);
    if (f == ready_at) se::client_command(r.client, "ready");
    if (f == ready_at && r.with_guest) se::client_command(r.guest, "ready");
    if (r.with_guest) se::client_tick(r.guest, now);
    for (const auto& [at, line] : lines)
      if (f == at) se::client_command(r.client, line);
    se::client_tick(r.client, now);
    server_frame(r.s);
    se::beside_tick(r.bots, r.s.now_us);
    if (f == r.look_at) r.looked = server_status(r.s);
    r.digest = (r.digest ^ server_digest(r.s)) * 1099511628211ull;
  }
  r.digest = (r.digest ^ static_cast<uint64_t>(r.client.stage)) * 1099511628211ull;
}

bool printed(const se::QwClientEnd& c, const std::string& part) {
  for (const std::string& p : c.prints)
    if (p.find(part) != std::string::npos) return true;
  return false;
}

bool always_talks(int, int) { return true; }

}  // namespace

TEST(classic_game_the_lobby_warms_up_until_everyone_is_ready) {
  ServerConfig c = arena();
  c.lobby = 1;
  c.rules["fraglimit"] = "20";
  Session r;
  r.sebots = 1;  // a sebot client, ready once on the map
  r.sebots_ready = true;
  r.look_at = 399;
  run_session(r, c, 1100, "", 400);  // ready at 5.2 s, the countdown's 5 s, the restart
  CHECK_MSG(r.looked.find("lobby=warmup ready=1/2") != std::string::npos, r.looked);
  CHECK_MSG(r.looked.find("fraglimit=0") != std::string::npos, r.looked);  // warmup holds it
  const std::string status = server_status(r.s);
  CHECK_MSG(status.find("lobby=match") != std::string::npos, status);
  CHECK_MSG(status.find("matches=1") != std::string::npos, status);
  CHECK_MSG(status.find("fraglimit=20") != std::string::npos, status);
  CHECK(r.client.stage == se::ClientStage::active);
  CHECK_MSG(r.client.spawncount == 2, "spawncount " + std::to_string(r.client.spawncount));
  // The phase reaches the client as the server info's `status` (a match recording starts on it).
  CHECK_MSG(se::info_get(r.client.serverinfo, "status") == "In progress", r.client.serverinfo);
  Session again;
  again.sebots = 1;
  again.sebots_ready = true;
  again.look_at = 399;
  run_session(again, c, 1100, "", 400);
  CHECK(r.digest == again.digest);
}

TEST(classic_game_a_timeout_stops_the_match_and_play_resumes) {
  ServerConfig c = arena();
  c.timeout_length_s = 10;
  c.timeout_resume_s = 2;
  Session r;
  r.look_at = 500;
  run_session(r, c, 1200, "", -1, {{100, "timein"}, {120, "timeout"}, {200, "pause"}});
  CHECK_MSG(r.opened, r.error);
  CHECK(printed(r.client, "There is no timeout to end."));
  CHECK(printed(r.client, "visitor calls a timeout. The game stops for 10 seconds."));
  CHECK(printed(r.client, "The game is in a timeout."));
  CHECK_MSG(r.looked.find("timeout=out") != std::string::npos, r.looked);
  CHECK(printed(r.client, "Play resumes in 2 seconds."));
  CHECK(printed(r.client, "Play!"));
  const std::string status = server_status(r.s);
  CHECK_MSG(status.find("timeout=") == std::string::npos, status);
}

TEST(classic_game_a_vote_changes_a_rule_for_the_map) {
  ServerConfig c = arena();
  c.rules["timelimit"] = "0.05";  // the match ends at 3 s, the map changes at about 8 s
  Session r;
  r.look_at = 200;
  run_session(r, c, 900, "", -1, {{120, "vote hostname mine"}, {140, "vote fraglimit 30"}});
  CHECK_MSG(r.opened, r.error);
  CHECK(printed(r.client, "hostname may not be voted on here"));
  CHECK(printed(r.client, "visitor calls fraglimit 30: vote yes/no"));
  CHECK(printed(r.client, "Vote passed: fraglimit 30 for this map"));
  CHECK_MSG(r.looked.find("fraglimit=30") != std::string::npos, r.looked);
  // The map changed: the vote's change went back to the server's own (the mod's 0).
  CHECK_MSG(r.client.spawncount == 2, "spawncount " + std::to_string(r.client.spawncount));
  CHECK(printed(r.client, "fraglimit back to default for the new map"));
  const std::string status = server_status(r.s);
  CHECK_MSG(status.find("fraglimit=0") != std::string::npos, status);
  Session again;
  again.look_at = 200;
  run_session(again, c, 900, "", -1, {{120, "vote hostname mine"}, {140, "vote fraglimit 30"}});
  CHECK(r.digest == again.digest);
}

TEST(classic_game_a_vote_on_the_move_restarts_the_map_and_is_kept) {
  ServerConfig c = arena();
  Session r;
  run_session(r, c, 400, "", -1, {{140, "vote sv_gravity 400"}});
  CHECK_MSG(r.opened, r.error);
  CHECK(printed(r.client, "Vote passed: sv_gravity 400"));
  CHECK(printed(r.client, "The map restarts so everyone moves by the new setting"));
  CHECK_MSG(r.client.spawncount == 2, "spawncount " + std::to_string(r.client.spawncount));
  CHECK(r.client.stage == se::ClientStage::active);
  CHECK_MSG(r.client.movevars[0] == 400.0f, std::to_string(r.client.movevars[0]));  // gravity
  CHECK(!printed(r.client, "back to"));  // a restart keeps it
  Session refused;
  run_session(refused, c, 300, "", -1, {{140, "vote sv_gravity heavy"}, {160, "vote sv_coop 1"}});
  CHECK(refused.client.spawncount == 1);
  CHECK(printed(refused.client, "sv_coop may not be voted on"));
}

TEST(classic_game_a_vote_moves_the_server_to_a_map) {
  Session r;
  run_session(r, arena(), 400, "", -1, {{120, "vote map nowhere"}, {140, "vote map arena"}});
  CHECK_MSG(r.opened, r.error);
  CHECK(printed(r.client, "There is no map called nowhere on this server."));
  CHECK(printed(r.client, "visitor calls map arena (now arena): vote yes/no"));
  CHECK(printed(r.client, "Vote passed: map arena"));
  CHECK(!printed(r.client, "Vote passed: map arena for this map"));  // an act, not a setting
  CHECK(printed(r.client, "The vote moves the server to arena"));
  CHECK_MSG(r.client.spawncount == 2, "spawncount " + std::to_string(r.client.spawncount));
  CHECK(r.client.stage == se::ClientStage::active);
  CHECK(!printed(r.client, "back to"));
}

TEST(classic_game_a_vote_kicks_a_player) {
  Session r;
  run_session(r, arena(), 300, "", -1, {{120, "vote kick nobody"}, {140, "vote kick visitor"}});
  CHECK_MSG(r.opened, r.error);
  CHECK(printed(r.client, "No player is called nobody. Type \"users\" to see the ids and names."));
  CHECK(printed(r.client, "visitor calls kick visitor: vote yes/no"));
  CHECK(r.client.stage != se::ClientStage::active);  // the server let him go
  const std::string status = server_status(r.s);
  CHECK_MSG(status.find("visitor") == std::string::npos, status);
}

TEST(classic_game_a_vote_grants_one_player_the_easy_jump_for_the_map) {
  ServerConfig c = arena();
  c.rules["timelimit"] = "0.05";  // the match ends at 3 s, the map changes at about 8 s
  Session r;
  run_session(r, c, 900, "", -1,
              {{120, "vote speedjump nobody on"},
               {130, "vote speedjump visitor sometimes"},
               {140, "vote speedjump visitor on"}});
  CHECK_MSG(r.opened, r.error);
  CHECK(printed(r.client, "No player is called nobody. Type \"users\" to see the ids and names."));
  CHECK(printed(r.client,
                "easy jump is turned \"on\" or \"off\" or given a share from 0 to 1, "
                "not \"sometimes\"."));
  CHECK(printed(r.client, "visitor calls speedjump visitor on (now visitor off): vote yes/no"));
  CHECK(printed(r.client, "Vote passed: speedjump visitor on for this map"));
  CHECK(printed(r.client, "visitor is granted the easy jump (share 0.8, cl_speedjump 1)"));
  // The map changed: the grant went back with it.
  CHECK_MSG(r.client.spawncount == 2, "spawncount " + std::to_string(r.client.spawncount));
  CHECK(printed(r.client, "speedjump back to visitor off for the new map"));
  CHECK(printed(r.client, "visitor's easy jump is no longer granted"));
}

TEST(classic_game_a_vote_grants_one_player_the_aim_help_for_the_map) {
  ServerConfig c = arena();
  c.rules["timelimit"] = "0.05";  // the match ends at 3 s, the map changes at about 8 s
  Session r;
  run_session(r, c, 900, "", -1,
              {{120, "vote aimhelp visitor 0.5"}, {140, "vote aimhelp visitor on"}});
  CHECK_MSG(r.opened, r.error);
  CHECK(printed(r.client, "aim help is turned \"on\" or \"off\", not \"0.5\"."));
  CHECK(printed(r.client, "visitor calls aimhelp visitor on (now visitor off): vote yes/no"));
  CHECK(printed(r.client, "Vote passed: aimhelp visitor on for this map"));
  CHECK(printed(r.client, "visitor is granted the aim help (24 across, 48 up and down)"));
  CHECK_MSG(r.client.spawncount == 2, "spawncount " + std::to_string(r.client.spawncount));
  CHECK(printed(r.client, "aimhelp back to visitor off for the new map"));
  CHECK(printed(r.client, "visitor's aim help is no longer granted"));
}

TEST(classic_game_sv_intermission_holds_the_next_map) {
  ServerConfig c = arena();
  c.lobby = 1;
  c.countdown_s = 1;
  c.intermission_s = 4;
  c.rules["timelimit"] = "0.05";  // the match's 3 s
  Session r;
  r.look_at = 1149;  // 15 s
  // Ready at 3.9 s: the match from about 5 s to 8 s, the mod's own end until about 13 s, then
  // the next map held 4 s more.
  run_session(r, c, 1700, "", 300);
  CHECK_MSG(r.opened, r.error);
  CHECK_MSG(r.looked.find("lobby=intermission") != std::string::npos, r.looked);
  CHECK_MSG(r.client.spawncount == 3, "spawncount " + std::to_string(r.client.spawncount));
  const std::string status = server_status(r.s);
  CHECK_MSG(status.find("lobby=warmup") != std::string::npos, status);  // the next map
  Session again;
  again.look_at = 1149;
  run_session(again, c, 1700, "", 300);
  CHECK(r.digest == again.digest);
}

TEST(classic_game_a_client_joins_the_window_s_own_match) {
  ge::quakec::Progs progs;
  std::string error;
  CHECK_MSG(shooters_edge::client::baseline_progs(progs, error), error);
  gn::LinkConditions lan;
  gn::SimNetwork net = gn::make_sim_network(1, lan);
  gn::Transport port, client_port;
  gn::open_sim_transport(port, net, gn::sim_address(0, kPort));
  gn::open_sim_transport(client_port, net, gn::sim_address(1, kClientPort));
  shooters_edge::client::Listen l;
  shooters_edge::client::ListenOptions opt = se::listen_options();
  opt.transport = &port;
  opt.player = "host";
  shooters_edge::client::SearchPath none;
  auto map = shooters_edge::client::load_named_map(none, "arena", error);
  CHECK_MSG(map != nullptr, error);
  CHECK_MSG(shooters_edge::client::listen_start(l, progs, std::move(map), opt, error), error);
  CHECK(l.match != nullptr && l.match->own_protocol);  // the core's server, on the window's side
  se::QwClientEnd visitor;
  se::ClientConfig cc;
  cc.name = "visitor";
  cc.files = {"skins/base.pcx"};
  se::client_start(visitor, client_port, gn::sim_address(0, kPort), cc, 0);
  ge::shooter::MoveCmd idle;
  for (int f = 0; f < 400; f++) {
    const int64_t now = l.match->now_us;
    gn::sim_advance(net, now);
    se::client_tick(visitor, now);
    shooters_edge::client::listen_frame(l, idle);
  }
  CHECK(visitor.stage == se::ClientStage::active);
  CHECK(l.server->clients[0].active && l.server->clients[1].active);  // the host and the visitor
  // The visitor sees the window's player as a player, not a bot.
  CHECK(se::info_get(visitor.userinfos[0], "name") == "host");
  CHECK(se::info_get(visitor.userinfos[0], "*bot").empty());
  // A mod reads the server's settings by its game's names (`cvar("maxclients")`).
  const ge::console::Cvar* most = l.server->cvars.find("maxclients");
  CHECK(most != nullptr && std::atoi(most->value.c_str()) >= 2);
  CHECK(l.server->cvars.find("hostname") != nullptr);
  shooters_edge::client::listen_stop(l);
}

// `sv_modern 1`: a modern server in each game's own terms (engine/server's GameMeta). Quake II's
// rewinds every shot, rocket and bolt to what its shooter drew; QuakeWorld's every shot's line and
// its projectiles, and at 2 lifts the rate cap on a LAN. A setting named anywhere wins over it, and
// turning it off puts back what it set.
TEST(sv_modern_turns_on_each_games_own_modern_network) {
  using ge::console::Source;
  {
    ge::console::Cvars cvars;
    ge::server::ServerConfig c;
    ge::server::add_server_cvars(cvars, c, se::q2_game());
    CHECK(c.metas["sv_modern"] == "0" && c.rules["sv_antilag"].empty());
    cvars.set("sv_modern", "1", Source::local);
    CHECK(c.rules["sv_antilag"] == "2" && c.rules["sv_antilag_projectiles"] == "1" &&
          c.rules["sv_antilag_interp"] == "1");
    cvars.set("sv_antilag_interp", "0", Source::local);  // the operator's own line wins
    cvars.set("sv_modern", "0", Source::local);
    cvars.set("sv_modern", "1", Source::local);
    CHECK(c.rules["sv_antilag_interp"] == "0" && c.rules["sv_antilag"] == "2");
    cvars.set("sv_modern", "0", Source::local);
    CHECK(c.rules["sv_antilag"].empty());  // put back
  }
  {
    ge::console::Cvars cvars;
    ge::server::ServerConfig c;
    ge::server::add_server_cvars(cvars, c, se::qw_game());
    cvars.set("sv_modern", "2", Source::local);
    CHECK(c.rules["sv_antilag"] == "2" && c.rules["sv_antilag_projectiles"] == "1");
    CHECK(c.rules["sv_lanrate"] == "1");
    const ge::console::Cvar* m = cvars.find("sv_modern");
    CHECK(m != nullptr && !m->help.empty());
  }
}

TEST(classic_game_the_window_s_player_hears_a_visitor_and_is_heard_on_its_own_match) {
  namespace cl = shooters_edge::client;
  ge::quakec::Progs progs;
  std::string error;
  CHECK_MSG(cl::baseline_progs(progs, error), error);
  gn::LinkConditions lan;
  gn::SimNetwork net = gn::make_sim_network(1, lan);
  gn::Transport port, client_port;
  gn::open_sim_transport(port, net, gn::sim_address(0, kPort));
  gn::open_sim_transport(client_port, net, gn::sim_address(1, kClientPort));
  cl::Listen l;
  cl::ListenOptions opt = se::listen_options();
  opt.transport = &port;
  opt.player = "host";
  cl::SearchPath none;
  auto map = cl::load_named_map(none, "arena", error);
  CHECK_MSG(map != nullptr, error);
  CHECK_MSG(cl::listen_start(l, progs, std::move(map), opt, error), error);
  CHECK(cl::listen_voice(l));
  se::QwClientEnd visitor;
  se::ClientConfig cc;
  cc.name = "visitor";
  cc.voice = true;
  cc.talk = always_talks;
  se::client_start(visitor, client_port, gn::sim_address(0, kPort), cc, 0);
  std::vector<float> tone(48000 / 77);  // a frame's worth of a microphone
  for (size_t i = 0; i < tone.size(); i++) tone[i] = (i / 24) % 2 == 0 ? 0.25f : -0.25f;
  ge::shooter::MoveCmd idle;
  size_t heard = 0, from_visitor = 0;
  const auto run = [&](int frames, bool talking) {
    for (int f = 0; f < frames; f++) {
      const int64_t now = l.match->now_us;
      gn::sim_advance(net, now);
      se::client_tick(visitor, now);
      cl::listen_mic(l, tone, talking);
      cl::listen_frame(l, idle);
      for (const cl::DemoVoice& v : l.voices) {
        heard++;
        if (v.sender == visitor.playernum) from_visitor++;
      }
      l.voices.clear();
    }
  };
  run(400, false);
  CHECK(visitor.stage == se::ClientStage::active);
  CHECK(visitor.ext.has(se::ExtFamily::x2, se::kX2Voice));
  CHECK_MSG(
      from_visitor > 0 && from_visitor == heard,
      std::to_string(from_visitor) + " of " + std::to_string(heard) + " voices the visitor's");
  CHECK_MSG(visitor.voice_heard[0] == 0, "the host was heard without talking");
  run(200, true);
  CHECK_MSG(visitor.voice_heard[0] > 0, "the visitor heard nothing of the host");
  CHECK(l.voice.sent > 0);
  cl::listen_stop(l);
}

TEST(classic_game_a_tied_match_plays_overtime) {
  ServerConfig c = arena();
  c.lobby = 1;
  c.rules["timelimit"] = "0.05";  // the match's 3 s, tied at nothing each
  c.rules["sv_overtime"] = "1";
  c.rules["sv_overtime_minutes"] = "1";
  // A guest beside the visitor, both standing still: nobody scores.
  const auto tied = [](Session& r) { r.with_guest = true; };
  Session r;
  tied(r);
  r.look_at = 1149;  // the match's 10th s: in extra time
  run_session(r, c, 1200, "", 300);
  CHECK_MSG(r.opened, r.error);
  CHECK(printed(r.client, "Time is up and the game is a draw."));
  CHECK(printed(r.client, "1 minute of overtime follows."));
  CHECK_MSG(r.looked.find("lobby=match") != std::string::npos, r.looked);
  CHECK_MSG(r.looked.find("timelimit=1.05") != std::string::npos, r.looked);
  c.rules["sv_overtime"] = "2";
  Session sudden;
  tied(sudden);
  run_session(sudden, c, 900, "", 300);
  CHECK(printed(sudden.client, "Sudden death overtime begins."));
  c.rules["sv_overtime"] = "0";
  Session off;
  tied(off);
  run_session(off, c, 900, "", 300);
  CHECK(!printed(off.client, "overtime"));
}

TEST(classic_game_prewar_holds_the_fire_of_the_warmup) {
  ServerConfig c = arena();
  c.lobby = 1;
  c.prewar = 0;  // the client's script fires now and then: held, and told
  Session r;
  r.sebots = 1;  // never ready: the warmup holds
  run_session(r, c, 400);
  CHECK_MSG(r.opened, r.error);
  CHECK(printed(r.client, "Nobody may fire before the match."));
  c.prewar = 1;
  Session free;
  free.sebots = 1;
  run_session(free, c, 400);
  CHECK(!printed(free.client, "may fire"));
}

// Quake's rules (a game folder's pack loaded) tell everyone when a spectator comes.
TEST(classic_game_a_spectator_is_announced_under_quakes_rules) {
  namespace fs = std::filesystem;
  const fs::path root = fs::temp_directory_path() / "ge_se_classic_game_spectator";
  ge::test::clear_dir(root);
  fs::create_directories(root / se::kGameFolder);
  std::string error;
  std::vector<uint8_t> bsp, pak;
  CHECK_MSG(ge::bsp::write_bsp(ge::bsp::sample_fixture(), ge::bsp::Family::v29, &bsp, &error),
            error);
  CHECK_MSG(ge::vfs::write_pak({{"maps/halls.bsp", bsp}}, &pak, &error), error);
  {
    std::ofstream out(root / se::kGameFolder / "pak0.pak", std::ios::binary);
    out.write(reinterpret_cast<const char*>(pak.data()), static_cast<std::streamsize>(pak.size()));
  }
  ServerConfig c = arena();
  c.map = "halls";
  c.root = root.string();
  c.maxclients = 1;
  c.max_spectators = 1;
  c.rules["sv_fullspectate"] = "1";
  Session r;
  r.sebots = 1;  // the one player slot taken: the visitor watches
  run_session(r, c, 500);
  CHECK(r.client.stage == se::ClientStage::active);
  bool told = false;
  for (const std::string& p : r.client.prints)
    told |= p.find("Spectator visitor entered the game") != std::string::npos;
  CHECK(told);
  ge::test::clear_dir(root);
}

// `setmaster` on a classic server: the master is pinged, then hears a heartbeat at once; the
// quit tells it the server is gone.
TEST(classic_game_setmaster_pings_and_beats_to_the_master) {
  ServerConfig c = arena();
  gn::LinkConditions lan;
  gn::SimNetwork net = gn::make_sim_network(c.seed, lan);
  gn::Transport port, master;
  gn::open_sim_transport(port, net, gn::sim_address(0, kPort));
  gn::open_sim_transport(master, net, gn::sim_address(7, 27000));
  Server s;
  std::string error;
  CHECK_MSG(server_open(s, se::qw_game(), c, &port, nullptr, error), error);
  CHECK(se::qw_game().console(s.state, "setmaster sim:7"));
  std::vector<std::string> heard;
  const auto listen = [&] {
    uint8_t buf[256];
    gn::Address from;
    for (int n; (n = gn::transport_receive(master, buf, sizeof buf, from, s.now_us)) >= 0;)
      heard.emplace_back(reinterpret_cast<const char*>(buf), static_cast<size_t>(n));
  };
  for (int f = 0; f < 20; f++) {
    gn::sim_advance(net, s.now_us);
    server_frame(s);
    listen();
  }
  std::vector<std::string> lines;
  se::qw_game().console_lines(s.state, lines);
  std::string told;
  for (const std::string& l : lines) told += l + " | ";
  CHECK_MSG(told.find("Master server at sim:7:27000") != std::string::npos, told);
  CHECK_MSG(heard.size() >= 2, told);
  if (heard.size() >= 2) {
    CHECK(heard[0] == std::string("k\0", 2));
    CHECK(heard[1].starts_with("a\n") && heard[1].ends_with("\n0\n"));
  }
  server_close(s);
  gn::sim_advance(net, s.now_us + 1000000);
  listen();
  CHECK(!heard.empty() && heard.back() == "C\n");
}

// The move's server settings reach a joined client as the server set them (its server data's move
// values: gravity, stop speed, top speed, a spectator's speed, the accelerations on the ground and
// in water, friction and water friction), so its prediction moves as the server does.
TEST(classic_game_the_moves_settings_reach_the_joined_client) {
  ServerConfig c = arena();
  c.rules["sv_gravity"] = "700";
  c.rules["sv_stopspeed"] = "50";
  c.rules["sv_maxspeed"] = "300";
  c.rules["sv_spectatormaxspeed"] = "400";
  c.rules["sv_accelerate"] = "7";
  c.rules["sv_wateraccelerate"] = "6";
  c.rules["sv_friction"] = "3";
  c.rules["sv_waterfriction"] = "2";
  Session r;
  run_session(r, c, 200);
  CHECK_MSG(r.opened, r.error);
  CHECK(r.client.stage == se::ClientStage::active);
  const float want[10] = {700, 50, 300, 400, 7, 0, 6, 3, 2, 0};
  for (int i = 0; i < 10; i++)
    if (i != 5 && i != 9)  // the air's acceleration and the entity gravity are not set here
      CHECK_MSG(r.client.movevars[i] == want[i],
                "move value " + std::to_string(i) + " is " + std::to_string(r.client.movevars[i]));
}

// The match's stats words are the server's own: each is answered once, and never also called a
// bad command after its answer.
TEST(classic_game_the_stats_words_answer_and_are_not_bad_commands) {
  Session r;
  run_session(r, arena(), 700, "", -1,
              {{500, "stats"}, {520, "teamstats"}, {540, "laststats"}, {560, "nosuchword"}});
  bool bad_stats = false, bad_other = false;
  std::string all;
  for (const std::string& p : r.client.prints) {
    all += p;
    bad_stats |= p.find("Bad user command: stats") != std::string::npos ||
                 p.find("Bad user command: teamstats") != std::string::npos ||
                 p.find("Bad user command: laststats") != std::string::npos;
    bad_other |= p.find("Bad user command: nosuchword") != std::string::npos;
  }
  CHECK_MSG(!bad_stats, all);
  CHECK_MSG(bad_other, all);  // an unknown word is still refused
}

// With no lobby, `team <name>` keeps Quake's meaning on our server: the player's team in his user
// info (teamplay's teams, team chat), never a bad command; `team` alone says it.
TEST(classic_game_team_with_no_lobby_sets_the_players_team) {
  Session r;
  run_session(r, arena(), 700, "", -1, {{500, "team blue"}, {560, "team"}});
  std::string all;
  for (const std::string& p : r.client.prints) all += p;
  CHECK_MSG(all.find("Bad user command: team") == std::string::npos, all);
  CHECK_MSG(all.find("\"team\" is \"blue\"") != std::string::npos, all);
  bool blue = false;
  for (const std::string& info : r.client.userinfos)
    blue |= ge::classic::protocol::info_get(info, "team") == "blue";
  CHECK(blue);
  // The same beside two sebot clients (a room, still no lobby).
  Session b;
  b.sebots = 2;
  ServerConfig c = arena();
  run_session(b, c, 700, "", -1, {{500, "team blue"}, {560, "team"}});
  all.clear();
  for (const std::string& p : b.client.prints) all += p;
  CHECK_MSG(all.find("Bad user command: team") == std::string::npos, all);
  CHECK_MSG(all.find("\"team\" is \"blue\"") != std::string::npos, all);
}
