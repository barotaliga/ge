// LAB `se-q2-net`: QUAKE II'S LIVE PROTOCOL (games/shooters_edge/games/q2/net/q2_*.hpp). Without
// `--server` our scripted client joins our Quake II net server on the simulated network
// (deterministic: the smoke run) and a second player walks; with `--server=<host:port>` the client
// joins a live server of Quake II's protocol over UDP by the wall clock. It answers whether the
// client got through the signon, how many frames came and how many were deltas, whether its
// moves moved it (`--walk`), what the link cost, and whether the recording it kept walks whole.
// `--native=1` has the simulated server on sv_protocol hybrid and the client through its node, the
// entities coming as snapshots and written back into each frame and the moves going as inputs
// (games/q2/net/q2_native_ents.hpp); the client's socket's bytes (`q2.wire_in`, `q2.wire_out`)
// count the node's own messages beside the classic packets'. `q2.first_frame` is how long the join
// took;
// `--seed` draws another run of the simulated link's losses and delays.
//
// ge:summary Lab: our Quake II client on our Quake II server, or on a live one, through the signon
// ge:keywords lab se-q2-net q2 protocol-34 live client server signon frames deltas moves
// ge:keywords checksum recording live-server native-protocol native-entities
// ge:keywords native-moves wire-bytes join-time first-frame lossy-signon
// ge:skill net shooter labs
// ge:test tests/shooters_edge_q2_net_test.cpp
#include <chrono>
#include <cmath>
#include <fstream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "core/num_text.hpp"
#include "lab/lab.hpp"
#include "net/conditions.hpp"
#include "net/sim_network.hpp"
#include "net/transport.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/q2/net/q2_client.hpp"
#include "shooters_edge/games/q2/net/q2_net_server.hpp"

namespace {

namespace gl = ge::lab;
namespace gn = ge::net;
namespace br = ge::bsp;
namespace sh = ge::shooter;
namespace cn = shooters_edge::net;
namespace cl = shooters_edge::client;
namespace sv = shooters_edge::server;

br::WorldBrush box(float x0, float y0, float z0, float x1, float y1, float z1) {
  const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
  return br::box_brush(lo, hi, sh::kSqSolid, "world/wall");
}

// A hall of 2048 units with two starts.
std::shared_ptr<const br::Map> hall(std::string& error) {
  br::BrushWorld w;
  w.models.resize(1);
  auto& m = w.models[0];
  m.push_back(box(-1024, -1024, -16, 1024, 1024, 0));
  m.push_back(box(-1040, -1024, -16, -1024, 1024, 256));
  m.push_back(box(1024, -1024, -16, 1040, 1024, 256));
  m.push_back(box(-1040, 1024, -16, 1040, 1040, 256));
  m.push_back(box(-1040, -1040, -16, 1040, -1024, 256));
  for (const char* at : {"-400 -400 24", "400 400 24"}) {
    br::Entity e;
    e.pairs = {{"classname", "info_player_deathmatch"}, {"origin", at}, {"angle", "45"}};
    w.entities.push_back(e);
  }
  std::vector<uint8_t> bytes;
  auto map = std::make_shared<br::Map>();
  if (!br::write_brush_world(w, &bytes, &error) || !br::read_bsp(bytes, map.get(), &error))
    return nullptr;
  return map;
}

struct Seen {
  double x0 = 0, y0 = 0, z0 = 0;
  bool placed = false;
  double at = -1;  // s from the start: the first frame
};

void report(gl::Lab& lab, const cn::Q2ClientEnd& c, const Seen& seen, const std::string& where,
            const cn::Q2NetClient* ours, const gn::Transport& wire, gl::Det det) {
  cl::Demo d;
  std::string error;
  int read = 0;
  bool whole = cl::open_demo(c.demo.bytes, d, error);
  if (whole) {
    cl::DemoRead got;
    while ((got = cl::next_frame(d, error)) == cl::DemoRead::frame) read++;
    whole = got == cl::DemoRead::end && read == c.frames;
  }
  const double dx = c.demo.state.eye.x - seen.x0, dy = c.demo.state.eye.y - seen.y0;
  const double moved = seen.placed ? std::sqrt(dx * dx + dy * dy) : 0;
  gl::LabTable t{"the client on Quake II's server", {"what", "value"}, {}};
  t.rows.push_back({"server", where});
  t.rows.push_back({"the client's last stage", cn::client_stage_name(c.stage)});
  t.rows.push_back({"refused or dropped", c.refused.empty() ? "-" : c.refused});
  t.rows.push_back({"map", c.demo.state.map.empty() ? "-" : c.demo.state.map});
  t.rows.push_back({"signon steps answered", std::to_string(c.signon_steps)});
  t.rows.push_back({"frames read", std::to_string(c.frames)});
  t.rows.push_back({"first frame at (s)", seen.placed ? ge::core::num::to_fixed(seen.at, 2) : "-"});
  t.rows.push_back({"moves sent", std::to_string(c.moves)});
  t.rows.push_back({"units its view moved", ge::core::num::to_fixed(moved, 1)});
  t.rows.push_back(
      {"bytes in / out", std::to_string(c.bytes_in) + " / " + std::to_string(c.bytes_out)});
  // On the client's socket: through the node, its own messages (snapshots, inputs) too.
  t.rows.push_back({"wire bytes in / out",
                    std::to_string(wire.received_bytes) + " / " + std::to_string(wire.sent_bytes)});
  int shown = 0;
  for (const cl::DemoEntity& e : c.demo.state.entities) shown += e.present && e.model != 0 ? 1 : 0;
  t.rows.push_back({"entities in its last frame", std::to_string(shown)});
  t.rows.push_back({"entities came by", c.native_ents.on ? "the node's snapshots" : "the frames"});
  if (c.native_ents.on)
    t.rows.push_back({"frames written back", std::to_string(c.native_ents.spliced)});
  t.rows.push_back({"recording bytes, walks whole",
                    std::to_string(c.demo.bytes.size()) + ", " + (whole ? "yes" : "no")});
  if (ours != nullptr) {
    t.rows.push_back({"server: moves taken / bad checksums",
                      std::to_string(ours->moves) + " / " + std::to_string(ours->bad_checksums)});
    t.rows.push_back({"server: frames / whole frames",
                      std::to_string(ours->frames) + " / " + std::to_string(ours->full_frames)});
  }
  for (size_t i = 0; i < c.prints.size() && i < 6; i++) t.rows.push_back({"print", c.prints[i]});
  lab.table(t, det);
  lab.metric("q2.active", c.frames > 0 ? 1 : 0, "bool", det);
  lab.metric("q2.frames", static_cast<double>(c.frames), "frames", det);
  lab.metric("q2.first_frame", seen.placed ? seen.at : -1, "s", det);
  lab.metric("q2.moved", moved, "units", det);
  lab.metric("q2.recording_whole", whole ? 1 : 0, "bool", det);
  lab.metric("q2.entities", shown, "entities", det);
  lab.metric("q2.wire_in", static_cast<double>(wire.received_bytes), "B", det);
  lab.metric("q2.wire_out", static_cast<double>(wire.sent_bytes), "B", det);
  if (ours != nullptr) lab.metric("q2.full_frames", double(ours->full_frames), "frames", det);
  if (c.frames == 0)
    lab.fail("the client did not get through the signon: " + c.refused,
             "next: run tests/shooters_edge_q2_net_test.cpp; skill: net.");
  else if (!whole)
    lab.fail("the client's recording does not walk whole: " + error,
             "next: run tests/shooters_edge_q2_net_test.cpp; skill: replay.");
}

sh::MoveCmd walk(int tick) {
  sh::MoveCmd m;
  m.forward = 300;
  m.angles.y = static_cast<float>((tick / 100) % 4) * 90.0f;
  return m;
}

void simulated(gl::Lab& lab) {
  struct Rig {
    sv::RulesRunner rules;
    gn::SimNetwork net;
    gn::Transport st, at, bt;
    cn::Q2NetServer server;
    cn::Q2ClientEnd a, b;
  };
  auto owned = std::make_unique<Rig>();
  Rig& r = *owned;
  std::string error;
  auto map = hall(error);
  r.rules = sv::q2_runner(sv::make_q2_server({}));
  r.rules.console("deathmatch 1");
  sv::MapSpec spec;
  spec.name = "hall";
  spec.brushes = map;
  if (map == nullptr || !r.rules.start(spec, error))
    return lab.fail("Quake II's match did not start: " + error,
                    "next: run tests/shooters_edge_q2_net_test.cpp; skill: net.");
  gn::LinkConditions link;
  gn::conditions_preset(lab.arg("conditions"), link);
  r.net = gn::make_sim_network(static_cast<uint32_t>(lab.arg_num("seed")), link);
  const gn::Address at = gn::sim_address(0, cn::kPortQ2);
  gn::open_sim_transport(r.st, r.net, at);
  gn::open_sim_transport(r.at, r.net, gn::sim_address(1, 27901));
  gn::open_sim_transport(r.bt, r.net, gn::sim_address(2, 27901));
  const bool native = lab.arg_num("native") != 0;
  cn::Q2NetConfig sc;
  if (native) sc.native = true;  // sv_protocol hybrid
  if (!cn::q2_net_start(r.server, r.rules, r.st, sc, error))
    return lab.fail(error, "next: skill: net.");
  cn::Q2ClientConfig ac;
  ac.name = "eve";
  ac.qport = 11;
  ac.native = native;
  if (lab.arg_num("walk") != 0) ac.brain = walk;
  cn::q2_client_start(r.a, r.at, at, ac, 0);
  cn::Q2ClientConfig bc;
  bc.name = "bob";
  bc.qport = 12;
  bc.brain = walk;
  cn::q2_client_start(r.b, r.bt, at, bc, 0);
  const int ticks = static_cast<int>(lab.arg_num("seconds") * 1000.0 / 13.0);
  Seen seen;
  int64_t now = 0;
  for (int i = 0; i < ticks; i++) {
    now += 13000;
    gn::sim_advance(r.net, now);
    cn::q2_client_tick(r.a, now);
    cn::q2_client_tick(r.b, now);
    cn::q2_net_frame(r.server, now);
    if (!seen.placed && r.a.frames > 0)
      seen = {r.a.demo.state.eye.x, r.a.demo.state.eye.y, r.a.demo.state.eye.z, true,
              static_cast<double>(now) / 1e6};
  }
  cn::q2_client_stop(r.a);
  report(lab, r.a, seen,
         std::string("ours, simulated network (") + lab.arg("conditions") +
             (native ? ", through the node)" : ")"),
         &r.server.clients[0], r.at, gl::Det::deterministic);
}

void live(gl::Lab& lab, const std::string& server) {
  std::string text = server;
  if (text.find(':') == std::string::npos) text += ":27910";
  gn::Address to;
  if (!gn::parse_address(text, to))
    return lab.fail("'" + server + "' is not host:port", "next: --server=127.0.0.1:27910");
  gn::Transport t;
  std::string error;
  if (!gn::open_udp_transport(t, gn::ipv4(0, 0, 0, 0, 0), &error))
    return lab.fail("the UDP socket did not open: " + error, "next: check the container's network");
  cn::Q2ClientConfig cfg;
  cfg.name = lab.arg("name");
  cfg.spectator = lab.arg_num("spectator") != 0;
  // A fresh qport each run: a server ignores a connect from the address and qport of a slot in use.
  cfg.qport = static_cast<uint16_t>(
      1024 + std::chrono::steady_clock::now().time_since_epoch().count() % 60000);
  cfg.send_every = static_cast<int>(lab.arg_num("every"));
  if (lab.arg_num("walk") != 0) cfg.brain = walk;
  auto c = std::make_unique<cn::Q2ClientEnd>();
  cn::q2_client_start(*c, t, to, cfg, 0);
  const auto start = std::chrono::steady_clock::now();
  const auto seconds = static_cast<int64_t>(lab.arg_num("seconds") * 1e6);
  Seen seen;
  int64_t now_us = 0;
  while (now_us < seconds && c->stage != cn::ClientStage::dropped) {
    std::this_thread::sleep_for(std::chrono::milliseconds(13));
    now_us = std::chrono::duration_cast<std::chrono::microseconds>(
                 std::chrono::steady_clock::now() - start)
                 .count();
    cn::q2_client_tick(*c, now_us);
    if (!seen.placed && c->frames > 0)
      seen = {c->demo.state.eye.x, c->demo.state.eye.y, c->demo.state.eye.z, true,
              static_cast<double>(now_us) / 1e6};
  }
  cn::q2_client_stop(*c);
  // The client's recording kept as a file Quake II's client plays (`--record`).
  if (!lab.arg("record").empty()) {
    std::ofstream out(lab.arg("record"), std::ios::binary);
    out.write(reinterpret_cast<const char*>(c->demo.bytes.data()),
              static_cast<std::streamsize>(c->demo.bytes.size()));
  }
  report(lab, *c, seen, text, nullptr, t, gl::Det::measured);
}

void run(gl::Lab& lab) {
  const std::string& server = lab.arg("server");
  if (server.empty())
    simulated(lab);
  else
    live(lab, server);
}

const gl::LabSpec kSpec{
    "se-q2-net",
    gl::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/games/q2/net/q2_*: Quake II's live protocol, client and server",
    "net",
    "Our Quake II client through a server's signon, on our server simulated or a live one: does it "
    "get frames as deltas, do its moves move it, and does its recording walk whole?",
    {
        {"server", "", "a live Quake II server, as host:port (empty: ours, simulated)"},
        {"seconds", "10", "how long the client plays"},
        {"conditions", "lan", "the simulated link's preset (lan, dsl, bad ...)"},
        {"seed", "1", "the simulated network's seed (its losses and delays)"},
        {"walk", "1", "1: the client walks a square; 0: it stands"},
        {"native", "0", "1: the server on sv_protocol hybrid, the client through its node"},
        {"spectator", "0", "1: join as a spectator"},
        {"name", "edge", "the client's name"},
        {"every", "1", "a live client's ticks (13 ms) between packets"},
        {"record", "", "live: the client's recording written to this .dm2 file"},
    },
    "--seconds=6",
    run,
};
GE_LAB(kSpec);

}  // namespace
