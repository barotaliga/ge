// The se-q3-join lab: THE WINDOW JOINED TO A SERVER OF QUAKE III ARENA. A dedicated server of the
// game stands on a simulated network with one scripted player in; the window's shared remote,
// through the game's module row, joins it with the install's packs, and a script moves its
// hands: stand, walk along the view, turn a quarter, walk again, say a line, leave. The lab
// keeps what the window would draw at each of its frames (the recording reader's state) and
// draws the walk from above, the stages in time and the numbers.
//
// With `--basedir` the server serves `--map` out of that install's packs; without, the
// fixture's halls.
//
// ge:summary The se-q3-join lab: the window's remote joined to a Quake III Arena server
// ge:keywords lab se-q3-join q3 remote join window module hands walk stages say leave packs
// ge:skill net labs
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "core/math.hpp"
#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "net/sim_network.hpp"
#include "net/transport.hpp"
#include "server/server.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_host.hpp"
#include "shooters_edge/games/q3/net/q3_remote.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/net/q3_serve_trial.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/remote.hpp"
#include "vfs/search.hpp"

namespace {

namespace gl = ge::lab;
namespace gn = ge::net;
namespace gs = ge::server;
namespace gc = ge::classic;
namespace cn = shooters_edge::net;
namespace cl = shooters_edge::client;
namespace fs = std::filesystem;
using ge::core::num::to_fixed;

bool write_install(const fs::path& root, std::string& error) {
  namespace br = ge::bsp;
  br::Fixture halls = br::sample_fixture();
  br::Entity e;
  e.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "256 192 64"}};
  halls.entities.push_back(e);
  std::vector<uint8_t> bytes;
  if (!br::write_bsp(halls, br::Family::v46, &bytes, &error)) return false;
  std::error_code ec;
  fs::remove_all(root, ec);
  fs::create_directories(root / "baseq3" / "maps", ec);
  std::ofstream(root / "baseq3" / "maps" / "hall.bsp", std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  return true;
}

// What the script's hands do from a time on.
struct Act {
  double from_s;
  const char* what;
  int forward;
  float yaw_turn;   // added to the view's yaw when the act starts
  const char* say;  // a line typed when it starts (null: none)
};

constexpr int64_t kWindowFrameUs = 4000;  // the window's frame: 250 a second

constexpr Act kActs[] = {
    {0.0, "joins and stands", 0, 0, nullptr},
    {3.0, "walks along the view", 320, 0, nullptr},
    {4.0, "turns a quarter left and walks", 320, 90, nullptr},
    {5.0, "stands and says a line", 0, 0, "say good game from the window"},
    {6.0, "leaves", 0, 0, nullptr},
};

void run(gl::Lab& lab) {
  std::string error, root = lab.arg("basedir"), map = lab.arg("map");
  fs::path scratch;
  if (root.empty()) {
    scratch = fs::temp_directory_path() / "ge_lab_se_q3_join";
    if (!write_install(scratch, error)) {
      lab.fail("se-q3-join: the fixture's map was not written: " + error,
               "next: read kits/bsp/write.hpp's `write_bsp`; skill: bsp");
      return;
    }
    root = scratch.string();
    map = "hall";
  }
  const gl::Det det = scratch.empty() ? gl::Det::measured : gl::Det::deterministic;

  gn::LinkConditions conditions;
  gn::conditions_preset(lab.arg("link"), conditions);
  const auto seed = uint32_t(lab.arg_num("seed"));
  gn::SimNetwork net = gn::make_sim_network(seed, conditions);
  gn::Transport port, visitor_port, mine;
  gn::open_sim_transport(port, net, gn::sim_address(0, cn::kPortQ3));
  gn::open_sim_transport(visitor_port, net, gn::sim_address(1, cn::kPortQ3));
  gn::open_sim_transport(mine, net, gn::sim_address(2, cn::kPortQ3));
  gs::Server server;
  gs::ServerConfig c;
  c.root = root;
  c.map = map;
  c.hostname = "The lab's arena";
  c.maxclients = 8;
  c.seed = seed;
  c.rules["sv_protocol"] = "hybrid";
  if (!gs::server_open(server, cn::q3_dedicated_game(), c, &port, nullptr, error) ||
      server.state == nullptr) {
    lab.fail("se-q3-join: the server did not open: " + error,
             "next: point --basedir at the folder that holds the game's base folder and name a "
             "map of its packs in --map; skill: classic");
    return;
  }
  cn::Q3Serve& serve = cn::q3_dedicated_serve(server.state);
  gc::content::SearchPath files;
  if (!gc::content::open_game_dir(root, "", files, error, *gc::content::find_profile("q3"))) {
    lab.fail("se-q3-join: the window's game folder did not open: " + error,
             "next: point --basedir at the folder that holds the game's base folder; skill: vfs");
    return;
  }

  // A scripted player already in, out of the same install.
  auto visitor = std::make_unique<cn::Q3Join>();
  cn::Q3ClientConfig vc;
  vc.info = "\\name\\Visitor\\rate\\25000\\snaps\\20";
  vc.packs = serve.host.end.packs;
  cn::q3_join_start(*visitor, visitor_port, vc, gn::sim_address(0, cn::kPortQ3), true, 7,
                    server.now_us);
  int32_t visitor_move = 0;

  cn::Remote remote;
  remote.game = [] { return cn::net_module("q3"); };
  remote.packs_from = &files.vfs;
  remote.view = {0, float(lab.arg_num("yaw")), 0};
  cn::JoinConfig cfg;
  cfg.name = "Windower";
  bool started = false;

  struct Stage {
    double at_s;
    std::string words;
  };
  std::vector<Stage> stages;
  std::vector<std::string> said;
  std::vector<double> eye_x, eye_y, other_x, other_y, t_s, speed, moved, lens, spans;
  int64_t frames = 0, new_levels = 0, waits = 0;
  uint64_t snapshots = 0;
  size_t most_held = 0, heard = 0;
  double first_frame_s = -1, start_s = 0, view_error = 0;
  float turn = 0;
  bool have_last = false;
  const bool ahead = lab.arg_num("ahead") != 0;
  ge::bsp::Map level;  // the level as the window loaded it
  int64_t window_frames = 0, ahead_frames = 0, misses_seen = 0;
  gl::LabTable corrections{
      "each guess the server corrected", {"seconds in", "units apart", "while the script"}, {}};
  std::vector<double> lead;
  ge::shooter::Vec3f last = {}, origin = {};
  double last_s = 0, walked = 0;
  size_t act = 0;
  int slot = -1;

  const double warm_s = lab.arg_num("warm");
  const double end_s = warm_s + kActs[std::size(kActs) - 1].from_s;
  while (double(server.now_us) / 1e6 < end_s + 1.0) {
    const int64_t before = server.now_us;
    gn::sim_advance(net, server.now_us);
    const int32_t now = int32_t(server.now_us / 1000);
    cn::q3_join_frame(*visitor, server.now_us);
    visitor->end.events.clear();
    if (visitor->end.stage >= cn::Q3ClientStage::primed && now >= visitor_move) {
      visitor_move = now + 10;
      cn::q3_client_move(visitor->end, cn::q3_scripted_move(visitor->end, 0, now, now, true), now);
    }
    cn::q3_join_flush(*visitor, server.now_us);
    gs::server_frame(server);
    const double now_s = double(server.now_us) / 1e6;
    if (!started && now_s >= warm_s) {
      started = true;
      start_s = now_s;
      cn::remote_start(remote, mine, gn::sim_address(0, cn::kPortQ3), cfg);
    }
    if (!started || !remote.active) continue;
    const double since = now_s - start_s;
    while (act + 1 < std::size(kActs) && since >= kActs[act + 1].from_s) {
      const Act& a = kActs[++act];
      remote.hands.forward = int16_t(a.forward);
      remote.view.y += a.yaw_turn;
      if (a.say != nullptr) cn::remote_command(remote, a.say);
      if (act + 1 == std::size(kActs)) {
        for (int i = 0; i < int(serve.host.end.slots.size()); i++)
          if (serve.host.end.slots[size_t(i)].name == cfg.name) slot = i;
        cn::remote_disconnect(remote);
      }
    }
    if (!remote.active) break;
    // The window draws faster than the server steps: its frames come every few milliseconds
    // between the server's, and the last one's answer is the one kept.
    const size_t said_before = said.size();
    const int64_t span_us = server.now_us - before;
    const int parts = int(std::max<int64_t>(1, span_us / kWindowFrameUs));
    cn::RemoteStep step = cn::RemoteStep::waiting;
    for (int k = 1; k <= parts && remote.active; k++) {
      gn::sim_advance(net, before + span_us * k / parts);
      const cn::RemoteStep one = cn::remote_step(remote, double(span_us) * 1e-6 / parts, said);
      for (const auto& p : remote.demo.state.prints)
        heard += p.text.find("good game from the window") != std::string::npos ? 1 : 0;
      if (one == cn::RemoteStep::dropped) {
        step = one;
        break;
      }
      if (one == cn::RemoteStep::waiting) continue;
      window_frames++;
      ahead_frames += remote.predicted ? 1 : 0;
      if (const cn::Q3Predict& g = cn::q3_remote(remote).predict; g.misses != misses_seen) {
        misses_seen = g.misses;
        corrections.rows.push_back(
            {to_fixed(since, 2), to_fixed(double(g.miss_units), 1), kActs[act].what});
      }
      if (step != cn::RemoteStep::new_level) step = one;
      if (one != cn::RemoteStep::new_level) continue;
      // The window loads the level the join named and hands it over for the player run ahead.
      level = {};
      std::vector<uint8_t> bytes;
      const std::string path = "maps/" + remote.demo.state.map + ".bsp";
      const ge::vfs::FileRef* file = ge::vfs::find(files.vfs, path);
      if (!ahead || file == nullptr || !ge::vfs::read(files.vfs, *file, &bytes, &error) ||
          !ge::bsp::read_bsp(bytes, &level, &error))
        continue;
      cn::net_module("q3")->remote_world(remote, &level);
    }
    for (size_t i = said_before; i < said.size(); i++) stages.push_back({since, said[i]});
    const cl::DemoState& st = remote.demo.state;
    most_held = std::max(most_held, remote.demo.bytes.size());
    if (step == cn::RemoteStep::dropped) break;
    if (step == cn::RemoteStep::waiting) {
      waits++;
      continue;
    }
    new_levels += step == cn::RemoteStep::new_level ? 1 : 0;
    frames++;
    if (first_frame_s < 0) first_frame_s = since, origin = st.eye;
    const cn::Q3Remote& q = cn::q3_remote(remote);
    snapshots = q.snapshots_seen;
    turn = gc::q3_short_to_angle(q.join->end.stream.newest.player.delta_angles[1]);
    view_error = std::max(view_error, double(std::abs(st.angles.y - (remote.view.y + turn))));
    if (have_last) {
      const double step_len = ge::core::hypot(double(st.eye.x - last.x), double(st.eye.y - last.y));
      walked += step_len;
      t_s.push_back(since);
      lens.push_back(step_len), spans.push_back(since - last_s);
      double len4 = 0, span4 = 0;
      for (size_t i = lens.size() - std::min<size_t>(lens.size(), 16); i < lens.size(); i++)
        len4 += lens[i], span4 += spans[i];
      speed.push_back(span4 > 0 ? len4 / span4 : 0);
      moved.push_back(ge::core::hypot(double(st.eye.x - origin.x), double(st.eye.y - origin.y)));
      const float* sent = q.join->end.stream.newest.player.origin;
      lead.push_back(ge::core::hypot(double(st.eye.x - sent[0]), double(st.eye.y - sent[1])));
    }
    have_last = true, last = st.eye, last_s = since;
    eye_x.push_back(double(st.eye.x)), eye_y.push_back(double(st.eye.y));
    for (size_t i = 0; i < st.players.size() && i < st.entities.size(); i++) {
      if (int(i) == st.player || !st.players[i].present || !st.entities[i].present) continue;
      other_x.push_back(double(st.entities[i].origin.x));
      other_y.push_back(double(st.entities[i].origin.y));
    }
  }
  // The place the window held, a second after it left.
  const int64_t until = server.now_us + 1'000'000;
  while (server.now_us < until) {
    gn::sim_advance(net, server.now_us);
    gs::server_frame(server);
  }
  const bool freed =
      slot >= 0 && serve.host.end.slots[size_t(slot)].state <= cn::Q3SlotState::zombie;

  const cl::DemoState& st = remote.demo.state;
  gl::LabTable told{"what the window said of the join, and when", {"seconds in", "line"}, {}};
  for (const Stage& s : stages) told.rows.push_back({to_fixed(s.at_s, 2), s.words});
  lab.table(told, det);
  if (!corrections.rows.empty()) lab.table(corrections, det);
  gl::LabTable script{"the script's hands", {"from (s)", "what"}, {}};
  for (const Act& a : kActs) script.rows.push_back({to_fixed(a.from_s, 1), a.what});
  lab.table(script);

  if (!eye_x.empty()) {
    gl::LineChart above;
    above.frame = {"THE WINDOW'S WALK ON THE SERVER, FROM ABOVE",
                   st.map + ": the eye the window draws at each of its frames", "x (units)",
                   "y (units)"};
    above.frame.height = 720;
    above.points = true;
    above.spikes = false;
    above.traces = {{"the window's eye", eye_x, eye_y},
                    {"the player already in", other_x, other_y}};
    lab.shot({"walk",
              above.frame.title,
              "Joined, the hands walk along the view for a second, turn a quarter "
              "left and walk on: each dot is the eye of a frame the window would draw, read "
              "through the recording reader as the server's snapshots come.",
              "one straight run, a corner, a second run at a right angle to the first (where a "
              "wall or an edge does not stop it); the other player's dots apart",
              {{"map", st.map}, {"frames", std::to_string(frames)}}},
             gl::to_picture(gl::line_chart(above).plot), det);
    gl::LineChart pace;
    pace.frame = {"HOW FAR THE HANDS TOOK THE EYE", "distance from where it stood at the join",
                  "seconds since the join began", "units"};
    pace.spikes = false;
    pace.traces = {{"from the first place", t_s, moved},
                   {"speed over sixteen frames (units a second)", t_s, speed},
                   {"the eye ahead of the newest snapshot (units)", t_s, lead}};
    lab.shot({"pace",
              pace.frame.title,
              "The same walk in time: still while the hands rest, then the game's running speed "
              "while the forward key is held. A floor's friction stops it when the key is let "
              "go; off an edge it keeps its speed through the air.",
              "flat until the third second, then a ramp; the speed near 320 on the ramp",
              {{"map", st.map}}},
             gl::to_picture(gl::line_chart(pace).plot), det);
  }

  const bool joined = new_levels == 1 && frames > 20;
  lab.metric("new-levels", double(new_levels), "count", det);
  lab.metric("frames-drawn", double(frames), "count", det);
  lab.metric("snapshots", double(snapshots), "count", det);
  lab.metric("first-frame", first_frame_s, "s", det);
  lab.metric("walked", walked, "units", det);
  lab.metric("view-error", view_error, "deg", det);
  lab.metric("held-at-most", double(most_held), "bytes", det);
  const cn::Q3Predict& guess = cn::q3_remote(remote).predict;
  lab.metric("window-frames", double(window_frames), "count", det);
  lab.metric("frames-run-ahead", double(ahead_frames), "count", det);
  lab.metric("answers", double(guess.answers), "count", det);
  lab.metric("misses", double(guess.misses), "count", det);
  lab.metric("worst-miss", double(guess.worst_miss), "units", det);
  lab.metric("line-heard", double(heard), "count", det);
  lab.metric("place-freed", freed ? 1 : 0, "bool", det);
  lab.metric("unpure-refusals", double(serve.host.end.unpure), "count", det);
  (void)waits;
  // One correction is the spawn's: the first state a server sends carries no gravity until it
  // has run a move, so the first guess stands where the player then falls.
  const bool guessed = !ahead || (ahead_frames * 10 > window_frames * 9 && guess.misses <= 1);
  if (!joined || walked < 60 || view_error > 0.01 || heard == 0 || !freed || !guessed)
    lab.fail("se-q3-join: the window did not join, walk, talk and leave (level " +
                 std::to_string(new_levels) + ", frames " + std::to_string(frames) + ", walked " +
                 to_fixed(walked, 0) + ", heard " + std::to_string(heard) + ", freed " +
                 (freed ? "yes" : "no") + ", corrected " + std::to_string(guess.misses) + ")" +
                 (remote.why.empty() ? "" : ": " + remote.why),
             "next: run tests/shooters_edge_q3_remote_test.cpp, then read "
             "games/shooters_edge/games/q3/net/q3_remote.cpp; skill: net");
  gs::server_close(server);
  if (!scratch.empty()) {
    std::error_code ec;
    fs::remove_all(scratch, ec);
  }
}

const gl::LabSpec kSpec{
    "se-q3-join",
    gl::LabKind::scenario,
    "game:shooters_edge",
    "games/shooters_edge/games/q3/net/q3_remote (the window joined to a server of Quake III Arena)",
    "net",
    "Does the window's remote join a Quake III Arena server through the game's module, draw its "
    "frames, walk by its hands, talk and leave?",
    {
        {"seed", "1", "the server's and the network's seed"},
        {"link", "lan", "the simulated link's conditions"},
        {"basedir", "", "an install whose packs hold --map (empty: the fixture's halls)"},
        {"map", "", "with --basedir: the map served"},
        {"ahead", "1", "1: the player's own moves run ahead of the server; 0: drawn as sent"},
        {"yaw", "0", "the view's yaw when the walk starts"},
        {"warm", "1", "seconds the server runs, and the first player joins, before the window"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
