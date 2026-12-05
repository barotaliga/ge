// LAB `se-botnet`: A BOT WITH A TRAINED NET AT ITS HANDS against the same bot on its own pilot, on
// a map's server (genres/shooterbots/net_pilot.hpp, M82b). One fighter alone on the map (it roams
// for items, as a fighter with no foe in sight does) plays `--seconds` twice from the same spawn
// and seed: once on its pilot, once with the net from `--net` driving it along the pilot's routes.
// Tabled for each: how far it went, its speed on the ground (mean and the share of time over 300
// units/s, people's running speed), the items it took, how long it stood still, and for the net's
// run the share of commands the net drove, its decisions and its hand-backs to the pilot (stalls).
// A picture of each run's trail from above on the map's wireframe.
//
// Without `--net` the net is a small one with seeded weights written in code: it drives badly, but
// the whole path (the view, the draw, the hand-back) runs, so the smoke run and CI need no file.
// Without `--basedir` the map is the fixture halls.
//
// ge:summary Lab: a fighter with a trained net at its hands against its own pilot on a real map
// ge:keywords lab se-botnet net-pilot sv_botnet trained-bot bot-ml hand-back stall trail roam
// ge:skill bots labs
// ge:test tests/shooterbots_net_pilot_test.cpp
#include <cmath>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "brush/write.hpp"
#include "core/num_text.hpp"
#include "core/prng.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "shooterbots/fighter.hpp"
#include "shooterbots/net.hpp"
#include "shooterbots/net_pilot.hpp"
#include "shooterbots/net_view.hpp"
#include "shooterbots/traits.hpp"
#include "shooters_edge/bots/pilot_run.hpp"
#include "shooters_edge/bots/quake_maps.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/labs/move_study.hpp"
#include "shooters_edge/labs/wire_view.hpp"
#include "shooters_edge/q1/net/qw_team.hpp"
#include "shooters_edge/q1/net/qw_team_nav.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "shooters_edge/server/commands.hpp"
#include "shooters_edge/server/qc_server.hpp"

namespace {

namespace gl = ge::lab;
namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace la = shooters_edge::labs;
namespace bt = shooters_edge::bots;
namespace sv = shooters_edge::server;
namespace cl = shooters_edge::client;
namespace cn = shooters_edge::net;
using ge::core::num::to_fixed;

constexpr double kHz = 1000.0 / bt::kPilotMsec;
constexpr double kDt = bt::kPilotMsec / 1000.0;
constexpr float kRunSpeed = 300;  // units/s on the ground: people running
constexpr float kStill = 40;      // slower than this on the ground: standing

// A net of the bots' shape with seeded weights: drives badly, runs every path.
std::shared_ptr<const sb::Net> seeded_net() {
  auto net = std::make_shared<sb::Net>();
  net->view_version = sb::kNetViewVersion;
  net->inputs = sb::kNetInputs;
  ge::core::Rng rng = ge::core::make_rng(82);
  uint32_t in = sb::kNetInputs;
  for (uint32_t out : {32u, static_cast<uint32_t>(sb::kNetOutputs)}) {
    sb::NetLayer l;
    l.inputs = in;
    l.outputs = out;
    l.relu = out != static_cast<uint32_t>(sb::kNetOutputs);
    l.weights.resize(static_cast<size_t>(in) * out);
    for (float& w : l.weights) w = static_cast<float>(ge::core::range(rng, -0.3, 0.3));
    l.biases.assign(out, 0.0f);
    net->layers.push_back(std::move(l));
    in = out;
  }
  return net;
}

struct Run {
  std::vector<sh::Vec3f> trail;
  double seconds = 0, path = 0, ground_s = 0, run_s = 0, still_s = 0, speed_sum = 0;
  int items = 0;
  // Standing time by who had the hands: "net", or the pilot's mode.
  std::map<std::string, double> still_by;
  sb::NetPilotStats net;
  std::string error;
};

Run run_once(const cl::LoadedMap& map, const std::string& entities, cn::TeamNav& tn,
             std::shared_ptr<const sb::Net> net, double seconds, uint32_t seed) {
  Run r;
  ge::progs::Progs progs;
  if (!sv::baseline_mod(progs, r.error)) return r;
  sv::QcServerOptions so;
  so.seed = seed;
  so.loop.max_edicts = 1024;
  std::unique_ptr<sv::QcServer> sp = sv::make_qc_server(progs, so, r.error);
  if (!sp) return r;
  sv::QcServer& s = *sp;
  sv::server_command(s, "deathmatch 1");
  if (!sv::load_map(s, map.spec, r.error)) return r;
  sv::connect(s, 0, "netbot", false, true);
  bt::Fighter f;
  const sb::AimSkill skill = sb::AimSkill::average;
  f.features = sb::features_of(skill);
  cn::team_fighter_setup(tn, f, s, 0, entities.c_str(), skill,
                         sb::traits_of(skill, sb::Temper::balanced), kHz, seed, "netbot");
  sb::net_pilot_init(f.bot.net, std::move(net), seed);
  sh::Packet packet;
  sh::MoveCmd recent[3] = {};
  const int frames = static_cast<int>(seconds * kHz);
  sh::Vec3f last = s.sv.edicts[1].origin;
  for (int frame = 0; frame < frames; frame++) {
    const sh::MoveCmd cmd = bt::fighter_command(f, s, 0, bt::kPilotMsec);
    recent[0] = recent[1];
    recent[1] = recent[2];
    recent[2] = cmd;
    packet.client = 0;
    packet.sequence++;
    for (int i = 0; i < 3; i++) packet.cmds[i] = recent[i];
    s.sv.sound_count = 0;
    sv::qc_frame(s, &packet, 1);
    sv::clear_frame(s.out);
    const sh::Edict& e = s.sv.edicts[1];
    const double flat = std::sqrt(e.velocity.x * e.velocity.x + e.velocity.y * e.velocity.y);
    const double step = sh::length(e.origin - last);
    if (step < 96) r.path += step;  // a teleport is no walk
    last = e.origin;
    if ((e.flags & sh::kFlagOnGround) != 0) {
      r.ground_s += kDt;
      r.speed_sum += flat * kDt;
      if (flat >= kRunSpeed) r.run_s += kDt;
      if (flat < kStill) {
        r.still_s += kDt;
        r.still_by[f.bot.net.driving ? std::string("net")
                                     : std::string("pilot ") +
                                           sb::pilot_mode_name(f.bot.pilot.pilot.mode)] += kDt;
      }
    }
    if (frame % 4 == 0) r.trail.push_back(e.origin);
    r.seconds += kDt;
    if (s.map_stopped) {
      r.error = "the mod stopped the map: " + s.stop_reason;
      return r;
    }
  }
  for (const int64_t n : f.stats.took) r.items += static_cast<int>(n);
  r.net = f.bot.net.stats;
  return r;
}

void run(gl::Lab& lab) {
  const std::string basedir = lab.arg("basedir"), net_path = lab.arg("net");
  const double seconds = lab.arg_num("seconds");
  const uint32_t seed = static_cast<uint32_t>(lab.arg_num("seed"));
  std::string error;
  std::string entities;
  std::vector<uint8_t> bytes, store;
  std::span<const uint8_t> file;
  cl::SearchPath files;
  std::string name = "halls";
  if (basedir.empty()) {
    if (!ge::brush::write_bsp(ge::brush::sample_fixture(), ge::brush::Family::v29, &bytes,
                              &error)) {
      lab.fail("se-botnet: the fixture halls: " + error, "next: run tests/brush_write_test.cpp");
      return;
    }
    file = bytes;
    entities = cn::kTeamHallsEntities;
  } else {
    name = lab.arg("map");
    if (!cl::open_game_dir(basedir, lab.arg("game"), files, error)) {
      lab.fail("se-botnet: " + error, "next: pass --basedir=<the folder holding the game folder>");
      return;
    }
    file = cl::find_file(files, "maps/" + name + ".bsp", store);
    if (file.empty()) {
      lab.fail("se-botnet: no maps/" + name + ".bsp under " + basedir,
               "next: pass --map=<a map the game holds>");
      return;
    }
  }
  std::unique_ptr<cl::LoadedMap> map = cl::map_from_bytes(file, name, error);
  if (!map) {
    lab.fail("se-botnet: the map " + name + ": " + error, "next: pass --map=<another map>");
    return;
  }
  if (!entities.empty()) map->spec.entities = entities;

  // The nav, built once on a server of its own (the runs' servers start from the same map).
  cn::TeamNav tn;
  {
    ge::progs::Progs progs;
    sv::QcServerOptions so;
    so.loop.max_edicts = 1024;
    std::unique_ptr<sv::QcServer> qc;
    if (sv::baseline_mod(progs, error)) qc = sv::make_qc_server(progs, so, error);
    if (qc) {
      sv::server_command(*qc, "deathmatch 1");
      if (sv::load_map(*qc, map->spec, error))
        bt::build_map_nav(*qc, map->spec, bt::quake_maps(), "info_player_deathmatch", tn.nav,
                          error);
    }
    if (!error.empty() || tn.nav.graph.nodes.empty()) {
      lab.fail("se-botnet: the nav on " + name + ": " + error,
               "next: run the se-spot lab on the map; skill: bots");
      return;
    }
  }

  std::shared_ptr<const sb::Net> net;
  if (net_path.empty()) {
    net = seeded_net();
  } else {
    auto read = std::make_shared<sb::Net>();
    const std::vector<uint8_t> nb = la::read_whole(net_path);
    if (nb.empty() || !sb::read_net(nb, *read, error) ||
        read->view_version != sb::kNetViewVersion || read->inputs != sb::kNetInputs ||
        read->outputs() != static_cast<uint32_t>(sb::kNetOutputs)) {
      lab.fail("se-botnet: the net " + net_path + " does not read for this build: " + error,
               "next: train it again with this build (genres/shooterbots/train/botml_train.py)");
      return;
    }
    net = std::move(read);
  }
  const std::string entity_text = map->spec.entities;
  const Run pilot = run_once(*map, entity_text, tn, nullptr, seconds, seed);
  const Run driven = run_once(*map, entity_text, tn, net, seconds, seed);
  for (const Run* r : {&pilot, &driven})
    if (!r->error.empty()) {
      lab.fail("se-botnet: a run on " + name + ": " + r->error,
               "next: run the se-bhop lab to see the fighter alone; skill: bots");
      return;
    }

  gl::LabTable t{"a fighter alone on " + name + " for " + to_fixed(seconds, 0) + " s",
                 {"hands", "walked u", "ground u/s", "running %", "standing %", "items",
                  "net drove %", "decisions", "hand-backs"},
                 {}};
  const auto pct = [](double a, double b) { return to_fixed(b > 0 ? 100 * a / b : 0, 1); };
  for (const Run* r : {&pilot, &driven}) {
    t.rows.push_back({r == &pilot ? "its pilot" : "the net", to_fixed(r->path, 0),
                      to_fixed(r->ground_s > 0 ? r->speed_sum / r->ground_s : 0, 0),
                      pct(r->run_s, r->ground_s), pct(r->still_s, r->ground_s),
                      std::to_string(r->items),
                      pct(static_cast<double>(r->net.driven), static_cast<double>(r->net.commands)),
                      std::to_string(r->net.decisions), std::to_string(r->net.hand_backs)});
  }
  lab.table(t);
  gl::LabTable still{"where the standing went on " + name + " (s on the ground slower than " +
                         to_fixed(kStill, 0) + " u/s)",
                     {"hands", "its pilot", "the net"},
                     {}};
  std::map<std::string, std::pair<double, double>> by;
  for (const auto& [k, v] : pilot.still_by) by[k].first = v;
  for (const auto& [k, v] : driven.still_by) by[k].second = v;
  for (const auto& [k, v] : by)
    still.rows.push_back({k, to_fixed(v.first, 1), to_fixed(v.second, 1)});
  lab.table(still);
  lab.metric("pilot.walked", pilot.path, "units");
  lab.metric("net.walked", driven.path, "units");
  lab.metric("net.driven-share",
             driven.net.commands > 0
                 ? static_cast<double>(driven.net.driven) / static_cast<double>(driven.net.commands)
                 : 0,
             "share");
  lab.metric("net.hand-backs", driven.net.hand_backs, "count");
  lab.metric("net.items", driven.items, "count");

  la::StudyMap drawn;  // the map's faces for the picture
  if (!la::load_study_map("", basedir, lab.arg("game"), name, drawn, error)) {
    lab.fail("se-botnet: the map " + name + " for its picture: " + error,
             "next: pass --map=<a map the game holds>");
    return;
  }
  const std::vector<la::WireEdge> edges = la::wire_edges(drawn.map);
  la::WireView v;
  v.fit(la::edge_points(edges));
  gl::Picture p = la::wire_picture(edges, v);
  const auto line = [&](const std::vector<sh::Vec3f>& pts, gl::Rgba c) {
    double px = 0, py = 0;
    for (size_t k = 0; k < pts.size(); ++k) {
      double qx, qy, qf;
      v.pixel(pts[k], qx, qy, qf);
      if (k > 0 && sh::length(pts[k] - pts[k - 1]) < 256) gl::draw_line(p, px, py, qx, qy, c, 2);
      px = qx, py = qy;
    }
  };
  line(pilot.trail, {160, 160, 160, 255});
  line(driven.trail, {244, 114, 48, 255});
  gl::draw_text(p, 10, 9, "grey: the bot on its own pilot; orange: the same bot with the net",
                {40, 40, 40, 255});
  lab.shot(
      {"trails-" + name,
       "A BOT WITH THE NET AT ITS HANDS ON " + name,
       "The map from above. Grey: a fighter alone on its pilot for " + to_fixed(seconds, 0) +
           " s, roaming for items. Orange: the same fighter, same spawn and seed, the net "
           "moving it along the pilot's routes, the pilot taking jumps, lifts, water and "
           "stalls.",
       "the net drove " +
           pct(static_cast<double>(driven.net.driven), static_cast<double>(driven.net.commands)) +
           "% of the commands and walked " + to_fixed(driven.path, 0) + " units against " +
           to_fixed(pilot.path, 0),
       {{"net", net_path.empty() ? "seeded" : net_path}, {"seconds", to_fixed(seconds, 0)}}},
      p);
}

const gl::LabSpec kSpec{
    "se-botnet",
    gl::LabKind::sim,
    "game:shooters_edge",
    "genres/shooterbots/net_pilot.hpp (games/shooters_edge/labs/se_botnet_lab.cpp)",
    "bots",
    "Put a net trained on people's recordings at a bot's hands on a map's server: how far and how "
    "fast does it move along its routes against its own pilot, how much does the net drive, and "
    "how often does it stall and hand back?",
    {
        {"basedir", "", "a folder holding the game folder; empty: the fixture halls"},
        {"game", "id1", "the game folder under --basedir"},
        {"map", "dm6", "the map under --basedir"},
        {"net", "", "a .genet the trainer wrote (empty: seeded weights written in code)"},
        {"seconds", "60", "each run's length, s"},
        {"seed", "1", "the server's and the bot's seed"},
    },
    "--seconds=8",
    run,
};

GE_LAB(kSpec);

}  // namespace
