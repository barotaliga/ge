// THE se-q3-dedicated LAB: Quake III Arena's dedicated server (games/shooters_edge/games/q3/net/
// q3_dedicated.hpp) run by the server core on a simulated port, one client of the game's own
// protocol in it, through an evening's console: a setting, a vote for another map, the console's
// own map change, a map no pack holds, a match's end and the rotation's next map, a kick. After
// each: what does the client hold, and did the match go on?
//
//   --basedir=<install> --maps=a,b,c   the game's own maps out of the player's packs (three
//                                      names) instead of the fixture's halls
//
// ge:summary The se-q3-dedicated lab: Quake III Arena's dedicated server through map changes
// ge:keywords lab q3 dedicated server console map-change vote rotation kick settings timeline
// ge:skill net labs
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "bsp/write.hpp"
#include "core/num_text.hpp"
#include "gen3/oob.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooters_edge/games/q3/net/q3_browse.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_host.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/net/q3_serve_trial.hpp"

namespace {

namespace gl = ge::lab;
namespace cn = shooters_edge::net;
namespace gn = ge::net;
namespace gs = ge::server;
namespace fs = std::filesystem;
using ge::core::num::to_fixed;

// The fixture's halls as three maps of the game's family in a scratch install.
bool write_install(const fs::path& root, std::string& error) {
  namespace br = ge::bsp;
  br::Fixture halls = br::sample_fixture();
  for (const char* at : {"256 192 64", "700 256 64"}) {
    br::Entity e;
    e.pairs = {{"classname", "info_player_deathmatch"}, {"origin", at}};
    halls.entities.push_back(e);
  }
  std::vector<uint8_t> bytes;
  if (!br::write_bsp(halls, br::Family::v46, &bytes, &error)) return false;
  std::error_code ec;
  fs::remove_all(root, ec);
  fs::create_directories(root / "baseq3" / "maps", ec);
  for (const char* name : {"hall.bsp", "yard.bsp", "vault.bsp"})
    std::ofstream(root / "baseq3" / "maps" / name, std::ios::binary)
        .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  return true;
}

struct Step {
  double at_s;
  std::string what;   // as the table says it
  std::string line;   // the console's line ("" none)
  std::string typed;  // the client's command ("" none)
  bool ends_match = false;
};

void run(gl::Lab& lab) {
  std::string error;
  std::string root = lab.arg("basedir");
  std::vector<std::string> maps;
  for (std::string rest = lab.arg("maps"); !rest.empty();) {
    const size_t comma = rest.find(',');
    maps.push_back(rest.substr(0, comma));
    rest = comma == std::string::npos ? "" : rest.substr(comma + 1);
  }
  fs::path scratch;
  if (root.empty()) {
    scratch = fs::temp_directory_path() / "ge_lab_se_q3_dedicated";
    if (!write_install(scratch, error)) {
      lab.fail("se-q3-dedicated: the fixture's maps were not written: " + error,
               "next: read kits/bsp/write.hpp's `write_bsp`; skill: bsp");
      return;
    }
    root = scratch.string();
    maps = {"hall", "yard", "vault"};
  }
  if (maps.size() != 3) {
    lab.fail("se-q3-dedicated: --maps names " + std::to_string(maps.size()) + " maps",
             "next: give three, as --maps=q3dm17,q3dm1,q3dm6; skill: labs");
    return;
  }

  gs::ServerConfig c;
  c.root = root;
  c.map = maps[0];
  c.hostname = "The lab's";
  c.seed = uint32_t(lab.arg_num("seed"));
  c.maprotation = maps[0];
  c.rules["sv_protocol"] = "hybrid";
  gn::LinkConditions conditions;
  if (!gn::conditions_preset(lab.arg("network"), conditions)) {
    lab.fail("se-q3-dedicated: no condition preset is named `" + lab.arg("network") + "`",
             "next: name one of engine/net's presets in --network (lan, wifi, bad); skill: net");
    return;
  }
  gn::SimNetwork net = gn::make_sim_network(c.seed, conditions);
  gn::Transport port, mine, list, master;
  gn::open_sim_transport(port, net, gn::sim_address(0, cn::kPortQ3));
  gn::open_sim_transport(mine, net, gn::sim_address(1, cn::kPortQ3));
  gn::open_sim_transport(list, net, gn::sim_address(2, 27999));
  gn::open_sim_transport(master, net, gn::sim_address(3, cn::kQ3MasterPort));
  c.created["sv_master1"] = gn::to_string(gn::sim_address(3, cn::kQ3MasterPort));
  gs::Server server;
  const gs::ServerGame& game = cn::q3_dedicated_game();
  if (!gs::server_open(server, game, c, &port, nullptr, error) || server.state == nullptr) {
    lab.fail("se-q3-dedicated: the server did not open: " + error,
             "next: point --basedir at the folder that holds the game's base folder and name "
             "its maps in --maps; skill: classic");
    return;
  }
  auto join = std::make_unique<cn::Q3Join>();
  cn::Q3ClientConfig cc;
  cc.info = "\\name\\Visitor\\rate\\25000\\snaps\\20";
  // The client plays out of the same install, so a server that checks packs lets it in.
  cc.packs = cn::q3_dedicated_serve(server.state).host.end.packs;
  cn::q3_join_start(*join, mine, cc, gn::sim_address(0, cn::kPortQ3), true, 7, server.now_us);

  const std::vector<Step> steps = {
      {3, "the console sets fraglimit 7", "fraglimit 7", "", false},
      {5, "the client calls a vote for " + maps[1], "", "callvote map " + maps[1], false},
      {12, "the console types map " + maps[2], "map " + maps[2], "", false},
      {18, "the console types a map no pack holds", "map nosuchmap", "", false},
      {20, "the match ends: the rules ask for the next map", "", "", true},
      {26, "the console kicks the client", "clientkick 0", "", false},
  };
  const double seconds = 29;
  gl::LabTable timeline{
      "the evening, and what the client held just before each next step",
      {"at (s)", "what happened", "the client's map", "its stage", "levels it was given",
       "the fraglimit it is told", "seated", "level clock (s)"},
      {}};
  std::vector<double> sample_s, got, clock_s;
  std::vector<std::string> said;
  cn::Q3Serve& serve = cn::q3_dedicated_serve(server.state);
  size_t next = 0;
  int32_t next_move = 0, snapshot_ms = 0;
  uint64_t counted = 0;
  double next_sample = 1;
  std::string doing = "the server opens on " + maps[0] + " and the client joins";
  double doing_at = 0;
  int faults = 0;
  // A server list beside the client: it asks for the status as each step is taken, and a
  // master hears the heartbeats.
  gl::LabTable browsed{
      "what a server list was told, asked as each step was taken",
      {"answered at (s)", "map", "fraglimit", "seats", "players (score ping name)"},
      {}};
  int beats = 0;
  const auto row = [&] {
    const std::vector<uint8_t> ask = ge::gen3::oob_text("getstatus");
    gn::transport_send(list, gn::sim_address(0, cn::kPortQ3), ask.data(), ask.size(),
                       server.now_us);
    const std::string& info = join->end.stream.game.strings[cn::kQ3CsServerInfo];
    timeline.rows.push_back(
        {to_fixed(doing_at, 0), doing, ge::gen3::packet_info_value(info, "mapname"),
         cn::q3_client_stage_name(join->end.stage), std::to_string(join->end.game_states),
         ge::gen3::packet_info_value(info, "fraglimit"), std::to_string(game.seated(server.state)),
         to_fixed(serve.time / 1000.0, 1)});
  };
  while (double(server.now_us) / 1e6 < seconds) {
    const double now_s = double(server.now_us) / 1e6;
    const int32_t now = int32_t(server.now_us / 1000);
    if (next < steps.size() && now_s >= steps[next].at_s) {
      row();
      const Step& s = steps[next++];
      doing = s.what;
      doing_at = s.at_s;
      if (!s.line.empty() && !game.console(server.state, s.line)) faults++;
      if (!s.typed.empty()) cn::q3_client_command(join->end, s.typed);
      if (s.ends_match) serve.asked.emplace_back("vstr nextmap");
    }
    gn::sim_advance(net, server.now_us);
    cn::q3_join_frame(*join, server.now_us);
    for (const cn::Q3ClientEvent& e : join->end.events)
      if (e.kind == cn::Q3ClientEvent::Kind::snapshot) snapshot_ms = now;
    join->end.events.clear();
    if (join->end.stage >= cn::Q3ClientStage::primed && now >= next_move) {
      next_move = now + 10;
      cn::q3_client_move(join->end, cn::q3_scripted_move(join->end, 0, now, snapshot_ms, true),
                         now);
    }
    cn::q3_join_flush(*join, server.now_us);
    gs::server_frame(server);
    game.console_lines(server.state, said);
    uint8_t buffer[2048];
    gn::Address from;
    for (int n;
         (n = gn::transport_receive(list, buffer, sizeof buffer, from, server.now_us)) > 4;) {
      std::string info, players;
      std::vector<ge::gen3::BrowsePlayer> in;
      if (!ge::gen3::read_status_answer({reinterpret_cast<const char*>(buffer) + 4, size_t(n) - 4},
                                        info, in))
        continue;
      for (const ge::gen3::BrowsePlayer& p : in)
        players += (players.empty() ? "" : ", ") + std::to_string(p.score) + " " +
                   std::to_string(p.ping) + " " + p.name;
      browsed.rows.push_back({to_fixed(now_s, 1), ge::gen3::packet_info_value(info, "mapname"),
                              ge::gen3::packet_info_value(info, "fraglimit"),
                              ge::gen3::packet_info_value(info, "sv_maxclients"),
                              players.empty() ? "nobody" : players});
    }
    while (gn::transport_receive(master, buffer, sizeof buffer, from, server.now_us) > 0) beats++;
    if (now_s >= next_sample) {
      sample_s.push_back(next_sample);
      got.push_back(double(join->end.snapshots - counted));
      clock_s.push_back(serve.time / 1000.0);
      counted = join->end.snapshots;
      next_sample += 1;
    }
  }
  row();
  lab.table(timeline);
  lab.table(browsed);
  gl::LabTable packs{"the packs clients are told, and whether they must prove them",
                     {"pack", "its id", "the game's own", "a client must have it"},
                     {}};
  for (const ge::gen3::Pack& p : serve.host.end.packs.packs)
    packs.rows.push_back(
        {p.name, std::to_string(int32_t(p.id)), p.stock ? "yes" : "no", p.wanted ? "yes" : "no"});
  if (packs.rows.empty()) packs.rows.push_back({"none: loose files", "", "", ""});
  lab.table(packs);
  gl::LabTable console{"what the server's console said", {"line"}, {}};
  for (const std::string& line : said) console.rows.push_back({line});
  lab.table(console);

  // What must hold: three levels after the first, the client back in the game on each, the
  // rotation's map at the match's end, nobody seated after the kick, the rules never stopped.
  const auto told = [&](size_t r) { return timeline.rows[r][2]; };
  if (timeline.rows.size() != 7) faults++;
  if (timeline.rows.size() == 7) {
    faults += told(1) != maps[0] || timeline.rows[1][5] != "7";
    faults += told(2) != maps[1] || timeline.rows[2][3] != std::string("active");
    faults += told(3) != maps[2] || told(4) != maps[2];
    faults += told(5) != maps[0] || timeline.rows[5][3] != std::string("active");
    faults += timeline.rows[6][6] != "0";
  }
  faults += serve.fault.empty() ? 0 : 1;
  lab.metric("levels-given", double(join->end.game_states), "count");
  lab.metric("snapshots", double(join->end.snapshots), "count");
  lab.metric("level-clock", serve.time / 1000.0, "s");
  lab.metric("console-lines", double(said.size()), "count");
  lab.metric("status-answers", double(browsed.rows.size()), "count");
  lab.metric("heartbeats", double(beats), "count");
  lab.metric("packs-checked", serve.host.end.packs.pure ? 1 : 0, "flag");
  lab.metric("unpure-clients", double(serve.host.end.unpure), "count");
  lab.metric("faults", double(faults), "count");
  if (faults != 0)
    lab.fail(
        "se-q3-dedicated: " + std::to_string(faults) + " steps did not end as they must" +
            (serve.fault.empty() ? std::string() : " (the rules stopped: " + serve.fault + ")"),
        "next: read the timeline's row whose map or stage is not the step's, then "
        "games/shooters_edge/games/q3/net/q3_dedicated.cpp's `run_own`; skill: net");

  gl::LineChart chart;
  chart.frame = {"SNAPSHOTS THE CLIENT GOT EACH SECOND, THROUGH THE MAP CHANGES",
                 maps[0] + ", " + maps[1] + ", " + maps[2] + " over the `" + lab.arg("network") +
                     "` network, seed " + lab.arg("seed"),
                 "session time (s)", "snapshots a second"};
  chart.spikes = false;
  chart.traces.push_back({"snapshots a second", sample_s, got});
  chart.traces.push_back({"level clock (s)", sample_s, clock_s});
  for (const Step& s : steps) chart.marks.push_back({s.at_s, s.what});
  lab.shot({"timeline",
            chart.frame.title,
            "One client on the dedicated server while the console and the rules change the map "
            "under it: the snapshots it got each second, and the level's clock, which never "
            "starts again.",
            "twenty a second in the game, a dip of a second or so at each of the three changes "
            "while the client takes the new level, none after the kick; the clock rising all the "
            "way, a few frames ahead at each map's start",
            {{"network", lab.arg("network")}, {"seed", lab.arg("seed")}}},
           gl::to_picture(gl::line_chart(chart).plot));
  gs::server_close(server);
  if (!scratch.empty()) {
    std::error_code ec;
    fs::remove_all(scratch, ec);
  }
}

const gl::LabSpec kSpec{
    "se-q3-dedicated",
    gl::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/games/q3/net/q3_dedicated (Quake III Arena's dedicated server): the "
    "server "
    "core running the served match, one client in it through settings, map changes and a kick",
    "net",
    "Does Quake III Arena's dedicated server serve a map by name, set its rules from the "
    "console, and carry a client through a voted map, a typed map, a match's end and a kick?",
    {
        {"network", "lan", "the network, one of engine/net's presets"},
        {"seed", "1", "the server's and the network's seed"},
        {"basedir", "", "an install whose packs hold --maps (empty: the fixture's halls)"},
        {"maps", "",
         "with --basedir: three maps, the first served, the second voted, the third "
         "typed"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
