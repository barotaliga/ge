// LAB `sebot-q3-versus`: SEBOTS AGAINST QUAKE III ARENA'S OWN BOTS. Our dedicated server is opened
// on a simulated network on `--root`'s game folder and `--map` (or the hall), Quake III Arena's own
// bots are seated on it by `addbot` (`--q3bots`), and a squad of sebots (`--sebots`, at `--skill`)
// joins it as network clients, each over its own link of `--ping` ms there and back. The clock is
// stepped as fast as the machine allows, so a ten-minute match takes far less. In a team game
// (`--gametype 3`) the sebots play red and Quake III's bots blue; otherwise every player fights for
// himself. The chart is each side's frags over the match; the table every player's score at the
// end, and the metrics each side's frags, so seeds and maps can be swept and summed.
//
// ge:summary Lab: sebots against Quake III Arena's own bots on our server, headless
// ge:summary and faster than real time
// ge:keywords lab sebot q3 benchmark versus botlib addbot frags ping sebot-q3-versus
// ge:skill bots labs
// ge:test tests/bot_q3_squad_test.cpp
#include <algorithm>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "bot/q3/squad_q3.hpp"
#include "bot/squad/team.hpp"
#include "bot/squad/tick_meter.hpp"
#include "core/num_text.hpp"
#include "gen3/text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooters_edge/games/q3/defs/q3_trajectory.hpp"
#include "shooters_edge/games/q3/labs/q3_lab_maps.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"

namespace {

namespace fs = std::filesystem;
namespace gl = ge::lab;
namespace gn = ge::net;
namespace gs = ge::server;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;
namespace lb = shooters_edge::labs;
using namespace shooters_edge::net;

// The hall's roster, for a run without `--root`.
constexpr const char* kRoster = R"(
{ name Rook  aifile bots/rook_c.c }
{ name Gull  aifile bots/gull_c.c }
{ name Wren  aifile bots/wren_c.c }
{ name Kite  aifile bots/kite_c.c }
)";

std::string fixed(double v, int places) { return ge::core::num::to_fixed(v, places); }

std::vector<std::string> split(std::string text, char by) {
  std::vector<std::string> out;
  while (!text.empty()) {
    const size_t at = text.find(by);
    if (std::string one = text.substr(0, at); !one.empty()) out.push_back(one);
    text = at == std::string::npos ? std::string() : text.substr(at + 1);
  }
  return out;
}

constexpr const char* kTeamNames[] = {"free", "red", "blue", "spectator"};

void run(gl::Lab& lab) {
  fs::path root(lab.arg("root"));
  const bool hall = root.empty();
  if (hall && !lb::hall_folder(lab, "ge-sebot-q3-versus", kRoster, root)) return;
  const int gametype = static_cast<int>(lab.arg_num("gametype"));
  const bool teams = gametype >= gc::kQ3GameTeam;
  gs::ServerConfig c;
  c.root = root.string();
  c.map = hall ? "hall" : lab.arg("map");
  c.maxclients = static_cast<int>(lab.arg_num("slots"));
  c.rules["sv_protocol"] = "classic";
  c.created["g_log"] = "";
  c.created["g_gametype"] = std::to_string(gametype);
  c.created["fraglimit"] = "0";
  c.created["timelimit"] = "0";
  c.created["capturelimit"] = "0";
  c.created["bot_minplayers"] = "0";

  const double ping_ms = lab.arg_num("ping");
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport port;
  gn::open_sim_transport(port, net, gn::sim_address(0, kPortQ3));
  TickMeter meter;  // before the server, which says goodbye through its port as it closes
  gs::Server server;
  std::string error;
  if (!gs::server_open(server, q3_dedicated_game(), c, &port, nullptr, error) ||
      server.state == nullptr) {
    lab.fail("our Quake III Arena server did not open " + c.map + ": " + error,
             "Read the reason above, and q3_dedicated.cpp's open_on. Skill: net.");
    return;
  }
  Q3Serve& serve = q3_dedicated_serve(server.state);
  const auto type = [&server](const std::string& line) {
    q3_dedicated_game().console(server.state, line);
  };

  // Quake III Arena's own bots, by name and skill ("sarge 4"); blue in a team game.
  std::vector<std::string> q3bots = split(lab.arg("q3bots"), ',');
  if (q3bots.empty()) q3bots.push_back(hall ? "rook 4" : "sarge 4");
  for (const std::string& words : q3bots) type("addbot " + words + (teams ? " blue" : ""));

  BotTeamConfig bc;
  bc.game = &squad_q3();
  bc.bots = static_cast<int>(lab.arg_num("sebots"));
  bc.team = teams ? "red" : "bots";
  bc.skills = {lab.arg("skill")};
  if (const std::string f = lab.arg("features"); !f.empty()) bc.features = {f};
  bc.basedir = root.string();
  bc.seed = static_cast<uint32_t>(lab.arg_num("seed"));
  bc.address = gn::sim_address(0, kPortQ3);
  bc.open = [&net, ping_ms](gn::Transport& t, int k, std::string&) {
    const uint32_t node = static_cast<uint32_t>(k + 1);
    gn::open_sim_transport(t, net, gn::sim_address(node, 27961));
    gn::LinkConditions half;
    half.latency_ms = ping_ms * 0.5;
    gn::sim_set_link(net, node, 0, half);
    gn::sim_set_link(net, 0, node, half);
    return true;
  };
  BotTeam team;
  if (!bot_team_start(team, bc, error)) {
    lab.fail("the sebots did not start: " + error, "Read bot/squad/team.cpp. Skill: bots.");
    return;
  }

  const double seconds = lab.arg_num("minutes") * 60;
  gl::LineChart ch;
  ch.frame = {"Frags on " + c.map,
              std::to_string(bc.bots) + " sebots (" + bc.skills[0] + ", ping " + fixed(ping_ms, 0) +
                  " ms) against " + std::to_string(q3bots.size()) + " of Quake III Arena's bots",
              "t (s)", "frags"};
  ch.spikes = false;
  gl::Trace ours{"sebots", {}, {}}, theirs{"Quake III Arena's bots", {}, {}};
  if (lab.arg_num("wire") != 0) watch_wire(meter, port);
  const int64_t start_us = server.now_us;
  int ours_frags = 0, theirs_frags = 0;
  const auto count = [&] {
    ours_frags = theirs_frags = 0;
    for (int slot = 0; slot < c.maxclients; slot++) {
      if (serve.game->clients[slot].pers.connected != sv::Q3Connected::yes) continue;
      const int score = serve.game->clients[slot].ps.persistant[gc::kQ3PersScore];
      (((serve.host.end.bots >> slot) & 1u) != 0 ? theirs_frags : ours_frags) += score;
    }
  };
  for (int step = 0;; step++) {
    const double t = double(server.now_us - start_us) * 1e-6;
    if (t > seconds) break;
    gn::sim_advance(net, server.now_us);
    bot_team_tick(team, server.now_us);
    tick(meter, server);
    if (step % 200 == 0) {
      count();
      ours.x.push_back(t), ours.y.push_back(ours_frags);
      theirs.x.push_back(t), theirs.y.push_back(theirs_frags);
    }
  }
  count();

  gl::LabTable table{
      "Every player's score at the end on " + c.map, {"player", "side", "team", "score"}, {}};
  int joined = 0;
  for (int slot = 0; slot < c.maxclients; slot++) {
    if (serve.game->clients[slot].pers.connected != sv::Q3Connected::yes) continue;
    const bool q3bot = ((serve.host.end.bots >> slot) & 1u) != 0;
    joined += q3bot ? 0 : 1;
    table.rows.push_back(
        {ge::gen3::clean_text(ge::gen3::info_get(serve.game->user_info[slot], "name")),
         q3bot ? "Quake III Arena's bot" : "sebot",
         kTeamNames[std::clamp(serve.game->clients[slot].sess.team, 0, 3)],
         std::to_string(serve.game->clients[slot].ps.persistant[gc::kQ3PersScore])});
  }
  lab.table(table);
  const double minutes = seconds / 60;
  if (gametype == gc::kQ3GameCaptureTheFlag) {
    // The team scores are the captures; the sebots play red.
    const int ours_caps = serve.game->level.team_scores[gc::kQ3TeamRed];
    const int theirs_caps = serve.game->level.team_scores[gc::kQ3TeamBlue];
    lab.metric("sebots.captures", ours_caps, "captures");
    lab.metric("q3bots.captures", theirs_caps, "captures");
    lab.note("captures on " + c.map + ": sebots " + std::to_string(ours_caps) +
             ", Quake III Arena's bots " + std::to_string(theirs_caps));
  }
  lab.metric("sebots.frags", ours_frags, "frags");
  lab.metric("q3bots.frags", theirs_frags, "frags");
  lab.metric("sebots.per_minute", ours_frags / minutes, "frags/min");
  lab.metric("q3bots.per_minute", theirs_frags / minutes, "frags/min");
  lab.note(bot_team_report(team));
  tick_report(meter, lab);
  ch.traces = {ours, theirs};
  lab.shot({"frags",
            "SEBOTS AGAINST QUAKE III ARENA'S BOTS",
            "Each side's frags over the match on our server, the sebots joined as network clients "
            "over links of the ping set, Quake III Arena's own bots seated by the server.",
            "two lines rising; the higher one is the better side",
            {{"sebots", std::to_string(ours_frags)}, {"q3 bots", std::to_string(theirs_frags)}}},
           gl::to_picture(gl::line_chart(ch).plot));
  if (joined < bc.bots)
    lab.fail(std::to_string(joined) + " of " + std::to_string(bc.bots) +
                 " sebots were in the match at the end",
             "Read the team's report above and bot/q3/squad_q3.cpp's join. Skill: bots.");
  if (!bot_team_stop(team, error)) lab.note("the sebots' stop: " + error);
  if (hall) {
    std::error_code ec;
    fs::remove_all(root, ec);
  }
}

const gl::LabSpec kSpec{
    "sebot-q3-versus",
    gl::LabKind::drive,
    "game:shooters_edge",
    "sebots against Quake III Arena's own bots on our server",
    "bots",
    "How many frags do sebots score against Quake III Arena's own bots, on a map, at a skill and "
    "a ping?",
    {{"minutes", "10", "minutes of the match (game time; the run is faster)"},
     {"sebots", "1", "sebots joining"},
     {"skill", "expert", "the sebots' skill: novice, average, expert, perfect"},
     {"q3bots", "", "Quake III Arena's bots, name and skill 1-5, comma separated (\"sarge 4\")"},
     {"gametype", "0",
      "g_gametype: 0 free for all (1 against 1 is a duel), 3 team deathmatch, 4 capture the flag "
      "(captures counted; play a flag map such as q3ctf1)"},
     {"features", "", "the sebots' features over their skill's (\"-duelhunt,+hotspam\")"},
     {"ping", "40", "each sebot's round trip to the server, ms"},
     {"wire", "0", "1: the report holds a hash of every datagram the server sent and heard"},
     {"slots", "12", "the server's player slots"},
     {"seed", "1", "the sebots' hands' seed"},
     {"root", "", "a folder holding the game's baseq3 with its packs (none: the hall)"},
     {"map", "q3dm17", "the map played with --root"}},
    "off",  // a test holds that sebots join and fight (tests/bot_q3_squad_test.cpp)
    run,
};
GE_LAB(kSpec);

}  // namespace
