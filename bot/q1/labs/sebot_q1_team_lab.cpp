// LAB `sebot-q1-team`: TWO SEBOT TEAMS ON OUR QUAKEWORLD SERVER. Our server runs the baseline mod
// in team play on the simulated network, on the fixture halls (a map written in code) or, with
// `--basedir`, on `--map` from the game folder's packs. Two sebot teams join it as network clients,
// red and blue, `--size` a side, each over its own link of `--ping` ms there and back, as two sebot
// processes would: neither team reads the other or the server, only what each client is sent and
// the map file. The clock is stepped as fast as the machine allows. The chart is each team's frags
// over the match as its own bots were told them; the table every bot's line at the end, the
// metrics each team's frags, so seeds, sizes and features can be swept.
//
// ge:summary Lab: two sebot teams play team deathmatch on our QuakeWorld server, headless and
// ge:summary faster than real time
// ge:keywords lab sebot q1 qw team red blue frags ping basedir halls sebot-q1-team
// ge:skill bots labs
// ge:test tests/shooters_edge_bot_team_test.cpp
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "bot/q1/match.hpp"
#include "bot/q1/squad_q1.hpp"
#include "bot/squad/team.hpp"
#include "bsp/write.hpp"
#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "net/sim_network.hpp"
#include "quakec/entity_text.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/games/q1/net/qw_server.hpp"
#include "shooters_edge/games/q1/net/qw_wire.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/server/bsp_map.hpp"

namespace {

namespace gl = ge::lab;
namespace gn = ge::net;
namespace cn = shooters_edge::net;
namespace cl = shooters_edge::client;
namespace sv = shooters_edge::server;
namespace cc = ge::classic::content;

std::string fixed(double v, int places) { return ge::core::num::to_fixed(v, places); }

// The fixture halls furnished for a team game: the map's bytes, the same file the bots load.
bool halls(std::vector<uint8_t>& bsp, std::string& error) {
  ge::bsp::Fixture fx = ge::bsp::sample_fixture();
  std::vector<ge::quakec::EntityBlock> blocks;
  if (!ge::quakec::parse_entity_text(cn::kTeamHallsEntities, blocks, error)) return false;
  for (const ge::quakec::EntityBlock& b : blocks) {
    ge::bsp::Entity e;
    e.pairs = b.pairs;
    if (e.get("classname") != "worldspawn") fx.entities.push_back(e);
  }
  return ge::bsp::write_bsp(fx, ge::bsp::Family::v29, &bsp, &error);
}

void run(gl::Lab& lab) {
  std::string error;
  const std::string basedir = lab.arg("basedir");
  std::string name = "halls";
  std::vector<uint8_t> bsp;
  if (!basedir.empty()) {
    cc::SearchPath files;
    if (!cc::open_game_dir(basedir, lab.arg("game"), files, error)) {
      lab.fail(error, "Pass --basedir=<the folder that holds the game folder>. Skill: shooter.");
      return;
    }
    name = lab.arg("map");
    std::vector<uint8_t> store;
    const std::span<const uint8_t> f = cc::find_file(files, "maps/" + name + ".bsp", store);
    if (f.empty()) {
      lab.fail("no maps/" + name + ".bsp in the game folder",
               "Name a map the game folder holds (--map). Skill: shooter.");
      return;
    }
    bsp.assign(f.begin(), f.end());
  } else if (!halls(bsp, error)) {
    lab.fail("the fixture halls: " + error, "Run tests/bsp_write_test.cpp. Skill: bsp.");
    return;
  }

  ge::quakec::Progs progs;
  if (!cl::baseline_progs(progs, error)) {
    lab.fail("the baseline mod: " + error,
             "Run tests/shooters_edge_baseline_mod_test.cpp. Skill: quakec.");
    return;
  }
  std::unique_ptr<cl::LoadedMap> map = cl::map_from_bytes(bsp, name, error);
  if (map == nullptr) {
    lab.fail("the map " + name + ": " + error, "Read the reason above. Skill: bsp.");
    return;
  }
  sv::QcServerOptions so;
  so.loop.max_edicts = 1024;
  so.seed = static_cast<uint32_t>(lab.arg_num("seed"));
  sv::RulesRunner rules = sv::qc_runner(sv::make_qc_server(progs, so, error));
  rules.console("deathmatch 1");
  rules.console("teamplay 1");
  if (!rules.start(map->spec, error)) {
    lab.fail("the baseline mod did not start " + name + ": " + error,
             "Read the reason above. Skill: quakec.");
    return;
  }
  sv::use_map_sets(*sv::qc_of(rules), map->bsp);

  const double ping_ms = lab.arg_num("ping");
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport st;
  gn::open_sim_transport(st, net, gn::sim_address(0, cn::kPortServer));
  auto server = std::make_unique<cn::QwServer>();
  cn::ServerConfig scfg;
  if (!cn::qw_start(*server, rules, st, scfg, error)) {
    lab.fail("our server did not start: " + error, "Read games/q1/net/qw_server.cpp. Skill: net.");
    return;
  }

  // Two teams, as two sebot processes: each its own nodes on the network, its own seed.
  const int size = static_cast<int>(lab.arg_num("size"));
  uint32_t next_node = 1;
  const auto side = [&](const char* team, int colour, uint32_t seed, const std::string& features) {
    cn::BotTeamConfig bc;
    bc.game = &cn::squad_q1();
    bc.bots = size;
    bc.team = team;
    bc.colour = colour;
    bc.skills = {lab.arg("skill")};
    if (!features.empty()) bc.features = {features};
    bc.seed = seed;
    bc.address = gn::sim_address(0, cn::kPortServer);
    const uint32_t first = next_node;
    next_node += static_cast<uint32_t>(size);
    bc.open = [&net, first, ping_ms](gn::Transport& t, int k, std::string&) {
      const uint32_t node = first + static_cast<uint32_t>(k);
      gn::open_sim_transport(t, net, gn::sim_address(node, cn::kPortClient));
      gn::LinkConditions half;
      half.latency_ms = ping_ms * 0.5;
      gn::sim_set_link(net, node, 0, half);
      gn::sim_set_link(net, 0, node, half);
      return true;
    };
    bc.read_file = [&bsp, name](const std::string&, const std::string& path) {
      return path == "maps/" + name + ".bsp" ? bsp : std::vector<uint8_t>{};
    };
    return bc;
  };
  const uint32_t seed = static_cast<uint32_t>(lab.arg_num("seed"));
  cn::BotTeam red, blue;
  if (!cn::bot_team_start(red, side("red", 4, seed, lab.arg("red-features")), error) ||
      !cn::bot_team_start(blue, side("blue", 13, seed + 1000, lab.arg("blue-features")), error)) {
    lab.fail("a sebot team did not start: " + error, "Read bot/squad/team.cpp. Skill: bots.");
    return;
  }

  // The lobby's warmup all the way: the bots' show (bot/brain/warmup.hpp) instead of a match.
  const bool warms = lab.arg("warmup") == "1";
  if (warms) cn::qw_set_serverinfo(*server, "status", "Standby");

  const int64_t end_us = static_cast<int64_t>(lab.arg_num("minutes") * 60e6);
  gl::LineChart ch;
  ch.frame = {"Team frags on " + name,
              std::to_string(size) + " against " + std::to_string(size) + " sebots (" +
                  lab.arg("skill") + ", ping " + fixed(ping_ms, 0) + " ms)",
              "t (s)", "frags"};
  ch.spikes = false;
  gl::Trace red_line{"red", {}, {}}, blue_line{"blue", {}, {}};
  int red_frags = 0, blue_frags = 0;
  const auto count = [&] {
    int ours = 0, theirs = 0;
    if (!red.seats.empty() && red.seats[0]->c) cn::team_score(*red.seats[0]->c, ours, theirs);
    red_frags = ours;
    ours = theirs = 0;
    if (!blue.seats.empty() && blue.seats[0]->c) cn::team_score(*blue.seats[0]->c, ours, theirs);
    blue_frags = ours;
  };
  int64_t now = 0;
  for (int step = 0; now < end_us; step++) {
    now += 13000;
    gn::sim_advance(net, now);
    cn::qw_frame(*server, now);
    cn::bot_team_tick(red, now);
    cn::bot_team_tick(blue, now);
    if (step % 400 == 0) {
      count();
      const double t = double(now) * 1e-6;
      red_line.x.push_back(t), red_line.y.push_back(red_frags);
      blue_line.x.push_back(t), blue_line.y.push_back(blue_frags);
    }
  }
  count();

  int joined = 0;
  for (const cn::BotTeam* t : {&red, &blue})
    for (const auto& s : t->seats) joined += s->set_up ? 1 : 0;
  const double minutes = double(end_us) / 60e6;
  lab.metric("red.frags", red_frags, "frags");
  lab.metric("blue.frags", blue_frags, "frags");
  lab.metric("frags.per_minute", (red_frags + blue_frags) / minutes, "frags/min");
  lab.metric("bots.joined", joined, "bots");
  lab.note("red: " + cn::bot_team_report(red));
  lab.note("blue: " + cn::bot_team_report(blue));
  ch.traces = {red_line, blue_line};
  lab.shot({"frags",
            "TWO SEBOT TEAMS ON OUR QUAKEWORLD SERVER",
            "Each team's frags over the match, as its own bots were sent them; both teams joined "
            "as network clients over links of the ping set, reading nothing of each other.",
            "two lines rising from zero; neither flat",
            {{"red", std::to_string(red_frags)}, {"blue", std::to_string(blue_frags)}}},
           gl::to_picture(gl::line_chart(ch).plot));
  if (joined < 2 * size)
    lab.fail(std::to_string(joined) + " of " + std::to_string(2 * size) +
                 " sebots were set up in the match at the end",
             "Read the teams' reports above and bot/q1/squad_q1.cpp's join. Skill: bots.");
  if (warms) {
    int laps = 0, jumps = 0, fun = 0, backs = 0;
    for (const cn::BotTeam* t : {&red, &blue}) {
      for (const auto& s : t->seats) {
        laps += s->warmup.laps;
        fun += s->warmup.play_jumps;
        jumps += s->fighter ? s->fighter->bot.pilot.pilot.stats.rocket_jumps : 0;
        backs += s->warmup.back_hops;
      }
    }
    lab.metric("warmup.laps", laps, "laps");
    lab.metric("warmup.rocket_jumps", jumps, "jumps");
    lab.metric("warmup.play_jumps", fun, "jumps");
    lab.metric("warmup.back_hops", backs, "hops");
  }
  if (!warms && red_frags + blue_frags == 0 && minutes >= 1)
    lab.fail("no frags in " + fixed(minutes, 1) + " minutes",
             "Run with --minutes=2 and read each bot's line (bot_team_report). Skill: bots.");
  if (!cn::bot_team_stop(red, error)) lab.note("red's stop: " + error);
  if (!cn::bot_team_stop(blue, error)) lab.note("blue's stop: " + error);
}

const gl::LabSpec kSpec{
    "sebot-q1-team",
    gl::LabKind::drive,
    "game:shooters_edge",
    "two sebot teams play team deathmatch on our QuakeWorld server",
    "bots",
    "How do two teams of sebots, joined as network clients, play a team game on a map, at a "
    "skill, a size and a ping?",
    {{"minutes", "3", "minutes of the match (game time; the run is faster)"},
     {"size", "2", "sebots a team"},
     {"skill", "expert", "every sebot's skill: novice, average, expert, perfect"},
     {"red-features", "", "red's features over its skill (\"+noroute,-dodge\")"},
     {"blue-features", "", "blue's features over its skill"},
     {"ping", "40", "each sebot's round trip to the server, ms"},
     {"warmup", "0",
      "1: the server's lobby waits all along, so the bots put on their warm-up show"},
     {"seed", "1", "the mod's seed and red's hands' seed (blue's is 1000 more)"},
     {"basedir", "", "a folder holding a game folder: play one of its maps (none: the halls)"},
     {"game", "id1", "the game folder under --basedir"},
     {"map", "dm2", "with --basedir: the map"}},
    "--minutes=1",
    run,
};
GE_LAB(kSpec);

}  // namespace
