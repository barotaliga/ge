// LAB `rtcw-worn-moves`: ANOTHER GAME'S MOVEMENT ON THE GAME'S MATCH MAPS. A window joins a match
// served by the settings `sv_physics` and `sv_body` (games/rtcw/defs/rtcw_worn_move.hpp), once by
// the game's own movement and once by each older game's, and its player goes the same way each
// time: a run that turns aside where it is held up, then hops that weave at the edge of the turn,
// then a run crouched. The wire is memory, one way 50 ms long, so the window always walks ahead of
// what the server last said.
//
// What it shows: how fast each game's player runs, hops and crouches on the map, how high he
// jumps, how far he gets, and how often the server had to correct the window (never, or the
// window's move is not the server's; a door on the move beside him is counted apart). A chart of
// the speed over time, and the paths from above. Without --content the match is on a hall of its
// own, with a stair, a crate and a low passage.
//
// ge:summary Lab: a match joined and run through by the older games' movement, corrections counted
// ge:keywords lab rtcw-worn-moves rtcw classic-remix sv_physics sv_body worn-move prediction-misses
// ge:keywords run-speed bunny-hop jump-height match-map joined-window
// ge:skill classic shooter labs
// ge:test tests/rtcw_worn_move_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "core/libm/libm.hpp"
#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "net/address.hpp"
#include "net/transport.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_own_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_move.hpp"
#include "shooters_edge/games/rtcw/labs/rtcw_lab_files.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_remote.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_serve.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/remote.hpp"

namespace {

namespace br = ge::bsp;
namespace cl = shooters_edge::client;
namespace cn = shooters_edge::net;
namespace content = ge::classic::content;
namespace gc = ge::classic;
namespace gl = ge::lab;
namespace gn = ge::net;
namespace lm = ge::core::libm;
namespace sv = shooters_edge::server;
using ge::core::num::to_fixed;

constexpr uint16_t kPort = 27960;
constexpr int64_t kFrameUs = 10'000, kWayUs = 50'000;
constexpr int64_t kMoverUs = 500'000;  // how long after a door a correction may still come of it
constexpr int kKeyHeld = 320;          // the hands' full step
constexpr float kAside = 97;           // degrees a held-up player turns by
constexpr double kDegrees = 57.29577951308232;
constexpr double kSettles = 1.5;  // seconds from the choice of a side to standing on the map

// One end of the wire: what is on its way to it, and when it is there.
struct End {
  struct Mail {
    int64_t at_us = 0;
    std::vector<uint8_t> bytes;
  };
  std::deque<Mail> mail;
  End* other = nullptr;
  gn::Address other_at;
  const int64_t* now_us = nullptr;

  static bool send(void* ctx, const gn::Address& /*to*/, const uint8_t* data, size_t size) {
    const End& end = *static_cast<End*>(ctx);
    end.other->mail.push_back({*end.now_us + kWayUs, {data, data + size}});
    return true;
  }
  static int receive(void* ctx, uint8_t* buffer, size_t capacity, gn::Address& from) {
    End& end = *static_cast<End*>(ctx);
    if (end.mail.empty() || end.mail.front().at_us > *end.now_us) return -1;
    const std::vector<uint8_t> first = std::move(end.mail.front().bytes);
    end.mail.pop_front();
    from = end.other_at;
    const size_t n = std::min(capacity, first.size());
    std::copy_n(first.begin(), n, buffer);
    return static_cast<int>(n);
  }
};

struct Ground {
  std::string name;
  const br::Map* map = nullptr;
  const content::SearchPath* files = nullptr;
};

// What one player did by one game's movement.
struct Went {
  std::string fault;
  double run = 0, hops = 0, crouched = 0;  // the most speed in each part, units a second
  double rise = 0, distance = 0;
  double died_s = -1;  // when the map killed him, if it did
  int64_t misses = 0, answers = 0;
  int64_t at_movers = 0;  // corrections beside a door on the move
  float worst = 0;
  gl::Trace speed, path;
};

// THE MATCH and the window beside it.
struct Match {
  const gn::Address served_at = gn::loopback_v4(kPort);
  int64_t now_us = 0;
  End served{{}, &window, gn::loopback_v4(kPort + 1), &now_us};
  End window{{}, &served, served_at, &now_us};
  gn::Transport port, mine;
  std::unique_ptr<br::BrushTracer> tracer;
  std::unique_ptr<cn::RtcwMpServe> serve = std::make_unique<cn::RtcwMpServe>();
  cn::Remote remote;
  const Ground& ground;
  std::vector<std::string> said;

  explicit Match(const Ground& g) : ground(g) {}

  bool open(const std::string& physics, const std::string& body, std::string& why) {
    tracer = std::make_unique<br::BrushTracer>(*ground.map);
    if (!gn::open_pipe_transport(port, gn::DatagramPipe{End::send, End::receive, &served}) ||
        !gn::open_pipe_transport(mine, gn::DatagramPipe{End::send, End::receive, &window})) {
      why = "the wire did not open";
      return false;
    }
    cn::RtcwServeConfig c;
    c.host.server.max_clients = 4;
    c.host.protocol = "classic";
    if (ground.files != nullptr)
      shooters_edge::labs::rtcw_lab_match(*ground.files, ground.name, gc::kRtcwGameObjective,
                                          c.rules);
    c.rules.game_type = gc::kRtcwGameObjective;
    c.rules.physics = physics;
    c.rules.body = body;
    if (!cn::rtcw_serve_open(*serve, port, c, why)) return false;
    if (!cn::rtcw_serve_level(*serve, ground.name, ground.map->entity_text,
                              sv::rtcw_brush_collide(*tracer), ground.map)) {
      why = serve->fault;
      return false;
    }
    cl::rtcw_own_hands() = {};
    remote.game = [] { return cn::net_module("rtcw"); };
    cn::JoinConfig cfg;
    cfg.name = "Runner";
    cn::remote_start(remote, mine, served_at, cfg);
    return true;
  }
  void frame() {
    now_us += kFrameUs;
    serve->serve_frame(now_us);
    const cn::RemoteStep step = cn::remote_step(remote, double(kFrameUs) * 1e-6, said);
    if (step == cn::RemoteStep::new_level) cn::net_module("rtcw")->remote_world(remote, ground.map);
    remote.demo.state.started.clear();
  }
  void wait(double seconds) {
    for (const int64_t until = now_us + static_cast<int64_t>(seconds * 1e6); now_us < until;)
      frame();
  }
  const gc::RtcwPlayerState& me() const { return serve->rules.game.clients[0]; }
};

// Whether a door, a platform or the like is on the move beside the player. The window knows where
// such a thing was when the server last spoke, not where it is by now, so whoever runs into one is
// set right, by any movement.
bool beside_a_mover(const Match& m) {
  constexpr float kBeside = 48;
  const auto still = [](const auto& way) { return way.kind == gc::kRtcwTrStationary; };
  const auto gap = [](float at, float low, float high) {  // how far outside the span, 0 within
    return std::max({low - at, at - high, 0.0f});
  };
  const float(&at)[3] = m.me().origin;
  return std::ranges::any_of(m.serve->rules.game.ents, [&](const auto& e) {
    if (!(e.r.linked && e.r.brush_model) || (still(e.s.pos) && still(e.s.apos))) return false;
    const auto &low = e.r.absmin, &high = e.r.absmax;
    return std::max({gap(at[0], low.x, high.x), gap(at[1], low.y, high.y),
                     gap(at[2], low.z, high.z)}) < kBeside;
  });
}

// The angle between the way a body flies at `speed` and the wish that speeds it up the most.
float gains_at(const std::string& physics, double speed) {
  constexpr double kOwnWish = 256, kSecond = double(kFrameUs) * 1e-6;
  const gc::RtcwWornMove* worn = gc::rtcw_worn_move(physics);
  const double wish = worn != nullptr ? worn->speed : kOwnWish;
  const double pull = worn != nullptr ? double(worn->air_pull) : 1;
  const double held = worn != nullptr && worn->air_wish > 0 ? double(worn->air_wish) : wish;
  const double along = std::clamp((held - pull * wish * kSecond) / speed, 0.0, 1.0);
  return static_cast<float>(lm::acos(along) * kDegrees);
}

Went go(const Ground& ground, const std::string& physics, const std::string& body, double seconds) {
  Went out;
  Match m(ground);
  if (!m.open(physics, body, out.fault)) return out;
  m.wait(3);
  cn::net_module("rtcw")->remote_command(m.remote, "team r 0 3 0 0");
  m.wait(kSettles);
  const gc::RtcwPlayerState& me = m.me();
  if (me.move_type != gc::kRtcwMoveNormal) {
    out.fault = "the player never came to stand on the map";
    return out;
  }
  const auto& ahead = cn::rtcw_remote(m.remote).multi.ahead;
  const int64_t misses = ahead.misses, answers = ahead.answers;
  const int64_t from_us = m.now_us;
  const auto length_us = static_cast<int64_t>(seconds * 1e6);
  float yaw = m.remote.view.y, stood = me.origin[2];
  int held_up = 0;
  int64_t mover_until_us = 0;
  for (int n = 0; m.now_us < from_us + length_us; ++n) {
    const double part = double(m.now_us - from_us) / double(length_us);
    const bool hops = part >= 0.4 && part < 0.8, low = part >= 0.8;
    // The weave: off the ground the strafe key alone, held where this movement gains the most.
    const int side = (n / 60) % 2 == 0 ? 1 : -1;
    const bool off = me.ground_entity == gc::kRtcwEntityNone;
    const double now = ge::core::hypot(double(me.velocity[0]), double(me.velocity[1]));
    const bool weaves = hops && off && now > 40;
    if (weaves) yaw = static_cast<float>(lm::atan2(me.velocity[1], me.velocity[0]) * kDegrees);
    cn::Remote& r = m.remote;
    r.view.y = weaves ? yaw + float(side) * (90 - gains_at(physics, now)) : yaw;
    r.hands.forward = weaves ? 0 : kKeyHeld;
    r.hands.side = static_cast<int16_t>(weaves ? side * kKeyHeld : 0);
    r.hands.up = static_cast<int16_t>(low ? -kKeyHeld : hops && !off && n % 2 == 0 ? kKeyHeld : 0);
    const float x = me.origin[0], y = me.origin[1];
    const int64_t missed = ahead.misses;
    m.frame();
    if (me.stats[gc::kRtcwStatHealth] <= 0) {  // the map killed him: no word of that is a miss
      out.died_s = double(m.now_us - from_us) * 1e-6;
      break;
    }
    if (beside_a_mover(m)) mover_until_us = m.now_us + kMoverUs;
    if (m.now_us < mover_until_us)
      out.at_movers += ahead.misses - missed;
    else if (ahead.misses != missed)
      out.worst = std::max(out.worst, ahead.worst_miss);
    out.distance +=
        ge::core::hypot(double(me.origin[0]) - double(x), double(me.origin[1]) - double(y));
    const double speed = ge::core::hypot(double(me.velocity[0]), double(me.velocity[1]));
    double& most = low ? out.crouched : hops ? out.hops : out.run;
    // The hop's last speed is not the crouch's.
    if (!low || part > 0.85) most = std::max(most, speed);
    if (me.ground_entity != gc::kRtcwEntityNone) stood = me.origin[2];
    if (hops) out.rise = std::max(out.rise, double(me.origin[2]) - double(stood));
    held_up = speed < 40 ? held_up + 1 : 0;
    if (held_up >= 30) yaw += kAside, held_up = 0;
    if (n % 10 == 0) {
      out.speed.x.push_back(double(m.now_us - from_us) * 1e-6);
      out.speed.y.push_back(speed);
      out.path.x.push_back(double(me.origin[0]));
      out.path.y.push_back(double(me.origin[1]));
    }
  }
  out.misses = ahead.misses - misses - out.at_movers;
  out.answers = ahead.answers - answers;
  return out;
}

// The lab's own hall: a stair, a crate to jump and a passage only a crouched player fits.
br::Map hall() {
  br::BrushWorld w;
  w.models.resize(1);
  const auto box = [&w](float x0, float y0, float z0, float x1, float y1, float z1) {
    const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
    w.models[0].push_back(br::box_brush(lo, hi));
  };
  constexpr float kHalf = 1200;
  box(-kHalf, -kHalf, -16, kHalf, kHalf, 0);
  box(-kHalf, -kHalf, 400, kHalf, kHalf, 416);
  box(-kHalf, -kHalf, 0, -kHalf + 16, kHalf, 400);
  box(kHalf - 16, -kHalf, 0, kHalf, kHalf, 400);
  box(-kHalf, -kHalf, 0, kHalf, -kHalf + 16, 400);
  box(-kHalf, kHalf - 16, 0, kHalf, kHalf, 400);
  for (int k = 1; k <= 6; ++k) box(300 + float(k) * 32, -200, 0, 900, 200, float(k) * 16);
  box(-500, 300, 0, -400, 400, 40);
  box(-200, -900, 50, 200, -600, 400);
  for (const char* cls : {"info_player_intermission", "team_CTF_redplayer", "team_CTF_blueplayer"})
    w.entities.push_back({{{"classname", cls}, {"origin", "-600 0 24"}, {"angle", "0"}}});
  std::vector<uint8_t> bytes;
  std::string why;
  br::Map map;
  if (br::write_brush_world(w, &bytes, &why, br::Family::v46)) br::read_bsp(bytes, &map, &why);
  return map;
}

struct Mover {
  const char *id, *name;
};
constexpr Mover kMovers[] = {
    {"", "its own"}, {"q1", "Quake"}, {"q2", "Quake II"}, {"q3", "Quake III Arena"}};

void on_ground(gl::Lab& lab, gl::LabTable& table, const Ground& ground, double seconds) {
  gl::LineChart speed, paths;
  speed.frame = {ground.name + ": SPEED BY EACH GAME'S MOVEMENT",
                 "a run, then weaving hops, then crouched; horizontal speed", "t (s)",
                 "speed (u/s)"};
  paths.frame = {ground.name + " FROM ABOVE", "the same keys by each game's movement", "x (u)",
                 "y (u)"};
  speed.spikes = paths.spikes = false;
  for (const Mover& who : kMovers) {
    Went went = go(ground, who.id, lab.arg("own-box") == "1" ? "" : who.id, seconds);
    if (!went.fault.empty()) {
      lab.fail("rtcw-worn-moves: " + ground.name + " by " + who.name + ": " + went.fault,
               "next: serve the map with `labs rtcw-serve --maps=" + ground.name + "`");
      continue;
    }
    if (went.misses != 0)
      lab.fail("rtcw-worn-moves: " + ground.name + " by " + who.name + ": the server corrected " +
                   std::to_string(went.misses) + " of " + std::to_string(went.answers) +
                   " answers, the worst by " + to_fixed(double(went.worst), 2) + " units",
               "next: hold games/rtcw/net/rtcw_ahead.cpp's move against rtcw_game_rules.cpp's");
    table.rows.push_back({ground.name, who.name, to_fixed(went.run, 0), to_fixed(went.hops, 0),
                          to_fixed(went.crouched, 0), to_fixed(went.rise, 1),
                          to_fixed(went.distance, 0), std::to_string(went.answers),
                          std::to_string(went.misses), std::to_string(went.at_movers)});
    if (went.died_s >= 0)
      lab.note("rtcw-worn-moves: " + ground.name + " killed the player who moves as " + who.name +
               " after " + to_fixed(went.died_s, 1) + " s; his numbers end there");
    const std::string key = ground.name + "." + (who.id[0] != 0 ? who.id : "own");
    lab.metric(key + ".run", went.run, "u/s");
    lab.metric(key + ".hops", went.hops, "u/s");
    lab.metric(key + ".corrections", double(went.misses), "count");
    went.speed.label = went.path.label = who.name;
    speed.traces.push_back(std::move(went.speed));
    paths.traces.push_back(std::move(went.path));
  }
  lab.shot({"speed-" + ground.name,
            speed.frame.title,
            "One player's horizontal speed on " + ground.name +
                " by the game's own movement and by each older game's: a run, hops that weave, "
                "then crouched.",
            "Quake II's run lowest; Quake's hops climbing past the run; the crouch slow for all "
            "but Quake's player, who never crouches",
            {}},
           gl::to_picture(gl::line_chart(speed).plot));
  lab.shot({"paths-" + ground.name,
            paths.frame.title,
            "Where the same keys took the player on " + ground.name + " by each game's movement.",
            "paths from one spot that part where the speeds do; none through a wall",
            {}},
           gl::to_picture(gl::line_chart(paths).plot));
}

void run(gl::Lab& lab) {
  const double seconds = std::max(2.0, std::atof(lab.arg("seconds").c_str()));
  gl::LabTable table{"One player's " + to_fixed(seconds, 0) + " s by each game's movement",
                     {"map", "moves as", "run (u/s)", "hops (u/s)", "crouched (u/s)", "jump (u)",
                      "went (u)", "answers", "corrections", "at a moving door"},
                     {}};
  const std::string root = lab.arg("content");
  if (root.empty()) {
    const br::Map map = hall();
    on_ground(lab, table, {"hall", &map, nullptr}, seconds);
  } else {
    content::SearchPath files;
    std::string error;
    if (!shooters_edge::labs::rtcw_lab_files(root, true, files, error))
      lab.fail("rtcw-worn-moves: " + error, "next: point --content at the folder that holds main/");
    else
      for (const std::string& name : shooters_edge::labs::rtcw_lab_names(lab.arg("maps"))) {
        std::vector<uint8_t> store;
        const auto bytes = content::find_file(files, "maps/" + name + ".bsp", store);
        br::Map map;
        if (bytes.empty() || !br::read_bsp(bytes, &map, &error)) {
          lab.fail(std::format("rtcw-worn-moves: no map {} {}", name, error),
                   "next: name a map of the packs");
          continue;
        }
        on_ground(lab, table, {name, &map, &files}, seconds);
      }
  }
  lab.table(table);
}

const gl::LabSpec kSpec{
    "rtcw-worn-moves",
    gl::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/games/rtcw/defs/rtcw_worn_move.hpp (another game's movement), "
    "games/rtcw/net/rtcw_ahead.hpp (the window's prediction)",
    "classic",
    "How does a player of Return to Castle Wolfenstein run, hop and crouch on a match map by "
    "Quake's, Quake II's and Quake III Arena's movement, and is the window ever corrected?",
    {
        {"seconds", "30", "how long each player goes"},
        {"content", "", "the folder that holds the game's main/ (the maps); empty: a hall"},
        {"maps", "mp_beach,mp_village", "a comma list of the match maps"},
        {"own-box", "0", "1: the game's own box under every movement (sv_physics alone)"},
    },
    "--seconds=10",
    run,
};
GE_LAB(kSpec);

}  // namespace
