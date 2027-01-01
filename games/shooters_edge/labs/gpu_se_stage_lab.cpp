// LAB `se-stage`: A LEVEL STAGED FROM THE COMMAND LINE, FOR ANY CLASSIC GAME. A map is served by
// the game's own server with a player hanging at the camera and one or more bodies stood where you
// say; for some seconds they burn, fire a weapon, hang a sign over themselves, and the things near
// them are used or broken; the picture is what the player at the camera saw.
//
//   labs se-stage --game=q1 --basedir=<paks> --map=dm3 --at="x,y,z,yaw,pitch"
//     --body="x,y,z,yaw" --burn=1 --weapon=7 --fire=1 --moments=1,2
//
// HOW: each player is the window's own client joined over the simulated network (net/remote.hpp),
// so what is drawn went over the wire; the camera's recording is drawn as `-demovideo` draws one.
// A game brings only its row of hooks (labs/stage_hooks.hpp): this file names none.
//
// FROM THE EYES OF ONE WHO IS HIT: `--stand=1` puts the camera's player on his feet, solid and
// mortal, `--fall=<units>` starts him that far up, `--turn=<s>` has the bodies fire one after the
// other, one shot a turn, and `--keep=<file>` leaves his recording, which `se -demovideo` films
// with any setting (`+set v_jolt 0`, `+set v_jolt 1`: the same fight, before and after).
//
// A WALK THROUGH THE LEVEL: `--walk="yaw,pitch,share,seconds;..."` has the camera's player turn to
// each leg's look and walk on at that share of a run, on his feet with `--stand=1`, so what moves
// with a player (his bob, his flashlight, his gun) is seen as he sees it; `--film=<file.mp4>` films
// the staged time through his eyes. Quake II counts a leg's yaw from the one he was put at, so
// stand him at yaw 0 there.
//
// THE BODIES: `--type="give quad damage;use quad damage"` has every body type those lines (a power
// put on), and `--march=<forward>,<side>,<turn>` has them go that way the while (units and degrees
// a second).
//
// With no --basedir (the smoke run) every game with a row is played on a small level of our own
// and nothing is drawn: the bodies' places, the frames the camera saw flames in, the things used
// and broken are the numbers held.
//
// ge:summary Lab: a served level with bodies placed, burning, firing, things used or broken
// ge:keywords lab se-stage staging stage-hooks screenshot set-on-fire fire-weapon use break sign
// ge:keywords ruleset smackdown competition film-from-the-eyes v_jolt knocked fall
// ge:keywords served-level noclip camera one-moment any-game
// ge:keywords walk walk-through film flashlight view-bob
// ge:skill game-pictures shooter labs
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "console/ruleset.hpp"
#include "gpu/device.hpp"
#include "lab/lab.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "net/conditions.hpp"
#include "net/local_pipe.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooter/pmove.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance_switches.hpp"
#include "shooters_edge/classic/rulesets.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_fx.hpp"
#include "shooters_edge/client/demos/demo_video.hpp"
#include "shooters_edge/labs/stage_hooks.hpp"
#include "shooters_edge/net/match_record.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace cn = shooters_edge::net;
namespace fs = std::filesystem;
namespace gl = ge::lab;
namespace gn = ge::net;
namespace gs = ge::server;
namespace sh = ge::shooter;
namespace sl = shooters_edge::labs;

constexpr double kActAt = 0.3;      // s into the staged time: things are used and broken
constexpr double kBurnEvery = 0.1;  // s between two asks to burn
constexpr double kTrigger = 0.12;   // s the trigger is held for one shot
constexpr float kNearEnough = 8;    // units: a body still where it was put (it may drop a step)
constexpr double kRun = 320;        // units a second a whole run asks for
constexpr double kJoinMost = 20;    // s a client may take to be in the game

struct Spot {
  sh::Vec3f at;
  float yaw = 0, pitch = 0;
};

// A part of the camera's walk: where he looks, the share of a run he goes at, how long.
struct Leg {
  float yaw = 0, pitch = 0;
  double share = 0, seconds = 0;
};

struct Stage {
  std::string game, root, map;
  Spot camera;               // his eye
  std::vector<Spot> bodies;  // their feet's origin
  double seconds = 2;
  int weapon = 0;
  bool fire = false, burn = false, breaks = false, use = false;
  bool fixture = false;  // our own small level, no packs
  float radius = 128;
  std::string sign;    // what the bodies say
  bool stand = false;  // the camera's player on his feet, and mortal
  float fall = 0;      // units he starts above --at
  double turn = 0;     // s: the bodies fire one shot each, a turn apart (0: all hold fire)
  std::vector<Leg> walk;
  int16_t march[2] = {0, 0};  // the bodies' units/s forward and to the side, while watched
  float march_turn = 0;       // and the degrees a second they turn, to the left
  std::string types;          // lines each body types as it is put ("impulse 255": his keys')
  std::string server;         // server settings, "name value;name value"
};

struct Player {
  gn::Transport port;
  cn::Remote remote;
  std::vector<std::string> said;
};

struct Played {
  std::vector<uint8_t> recording;
  std::vector<sl::StageTouched> used, broken;
  std::vector<float> strayed;  // how far each body came to stand from where it was put, units
};

std::vector<std::string> split(const std::string& text, char at) {
  std::vector<std::string> out;
  for (size_t from = 0; from < text.size();) {
    size_t to = text.find(at, from);
    if (to == std::string::npos) to = text.size();
    if (to > from) out.push_back(text.substr(from, to - from));
    from = to + 1;
  }
  return out;
}

Spot spot_of(const std::string& text) {
  float v[5] = {};
  size_t n = 0;
  for (const std::string& word : split(text, ','))
    if (n < 5) v[n++] = std::strtof(word.c_str(), nullptr);
  return {{v[0], v[1], v[2]}, v[3], v[4]};
}

std::vector<uint8_t> file_bytes(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// The level served and its players, the camera's first (slot 0), then the bodies'.
struct Show {
  Show(const Stage& what, const sl::StageHooks& how, const cn::NetModule& on)
      : stage(what), hooks(how), module(on) {}
  const Stage& stage;
  const sl::StageHooks& hooks;
  const cn::NetModule& module;
  gn::SimNetwork net;
  gn::Transport port;
  gs::Server server;
  std::vector<std::unique_ptr<Player>> players;

  void step() {
    const int64_t before = server.now_us;
    gn::sim_advance(net, server.now_us);
    gs::server_frame(server);
    const double wall = static_cast<double>(server.now_us - before) * 1e-6;
    for (const auto& p : players) cn::remote_step(p->remote, wall, p->said);
  }
  void wait(double seconds) {
    const int64_t until = server.now_us + static_cast<int64_t>(seconds * 1e6);
    while (server.now_us < until) step();
  }
  bool join(cl::SearchPath& files, std::string& error) {
    const auto n = static_cast<uint32_t>(players.size());
    players.push_back(std::make_unique<Player>());
    Player& p = *players.back();
    gn::open_sim_transport(p.port, net, gn::sim_address(n + 1, module.port));
    p.remote.game = [this] { return &module; };
    p.remote.read_file = [&files](const std::string&, const std::string& path) {
      std::vector<uint8_t> store;
      const std::span<const uint8_t> got = cl::find_file(files, path, store);
      return std::vector<uint8_t>(got.begin(), got.end());
    };
    if (!stage.fixture) {  // a server that checks packs is told ours
      p.remote.packs_from = &files.vfs;
      p.remote.pure_files = &files.pure;
    }
    cn::JoinConfig cfg;
    cfg.name = n == 0 ? "camera" : "body" + std::to_string(n);
    cfg.qport = static_cast<uint16_t>(100 + n);
    cfg.seed = static_cast<int>(n) + 1;
    cfg.fetch_looks = cfg.fetch_content = cfg.fetch_map_pack = cfg.fetch_map_repo = false;
    cfg.read_file = p.remote.read_file;
    cn::remote_start(p.remote, p.port, gn::sim_address(0, module.port), cfg);
    if (n == 0 && hooks.keep_all != nullptr) hooks.keep_all(p.remote);
    const int64_t until = server.now_us + static_cast<int64_t>(kJoinMost * 1e6);
    const auto in = [&] {
      const cn::JoinedEnd* end = module.remote_end(p.remote);
      return end != nullptr && end->stage == cn::ClientStage::active;
    };
    while (server.now_us < until && p.remote.active && !in()) step();
    if (in()) return true;
    error = cfg.name + " never got into the game" + (p.remote.why.empty() ? "" : ": ") +
            p.remote.why + (p.said.empty() ? "" : " (" + p.said.back() + ")");
    return false;
  }
  void place() {
    const Spot& c = stage.camera;
    hooks.place(server.state, 0, c.at - sh::Vec3f{0, 0, hooks.eye}, c.yaw, c.pitch);
    for (size_t i = 0; i < stage.bodies.size(); ++i) {
      const Spot& b = stage.bodies[i];
      hooks.place(server.state, static_cast<int>(i) + 1, b.at, b.yaw, b.pitch);
    }
  }
};

bool open_show(Show& s, cl::SearchPath& files, std::string& error) {
  s.net = gn::make_sim_network(1, {});
  gn::open_sim_transport(s.port, s.net, gn::sim_address(0, s.module.port));
  gs::ServerConfig c;
  c.root = s.stage.root;
  c.map = s.stage.map;
  c.maxclients = static_cast<int32_t>(s.stage.bodies.size()) + 1;
  c.cheats = 1;
  // Each body is told what to do in one breath; a server that hears one line a second from a player
  // would drop all but the first.
  c.rules["sv_floodProtect"] = c.created["sv_floodProtect"] = "0";
  const std::string settings =
      (s.stage.breaks ? std::string(s.hooks.break_server) + ";" : std::string()) + s.stage.server;
  for (const std::string& line : split(settings, ';')) {
    const size_t from = line.find_first_not_of(' '), gap = line.find(' ', from);
    if (from == std::string::npos || gap == std::string::npos) continue;
    // A rule of the match, or a setting made at the start: a game reads one or the other.
    const std::string name = line.substr(from, gap - from), value = line.substr(gap + 1);
    c.rules[name] = c.created[name] = value;
  }
  if (!gs::server_open(s.server, s.module.server_game(), c, &s.port, nullptr, error)) return false;
  for (size_t i = 0; i <= s.stage.bodies.size(); ++i)
    if (!s.join(files, error)) return false;
  return true;
}

// Every body handed the weapon wanted, every player past harm and the camera free of the walls.
void arm(Show& s) {
  s.wait(s.hooks.word_gap);  // what a client types on its own as it enters
  for (size_t i = s.stage.stand ? 1 : 0; i < s.players.size(); ++i)
    cn::remote_command(s.players[i]->remote, "god");
  if (s.stage.stand && s.hooks.armour != nullptr)
    cn::remote_command(s.players[0]->remote, s.hooks.armour);
  s.wait(s.hooks.word_gap);
  for (const auto& p : s.players) cn::remote_command(p->remote, "notarget");
  s.wait(s.hooks.word_gap);
  if (!s.stage.stand) cn::remote_command(s.players[0]->remote, "noclip");
  if (s.stage.weapon > 0) {
    for (const std::string& line : s.hooks.arm(s.stage.weapon)) {
      for (size_t i = 1; i < s.players.size(); ++i) cn::remote_command(s.players[i]->remote, line);
      s.wait(s.hooks.word_gap);
    }
  }
  s.wait(0.5);
}

// The weapon wanted in every body's hand. Asked for where he stands to be seen: where he entered he
// may have stood on another weapon, whose return puts it in his hand.
void hold(Show& s) {
  if (s.stage.weapon > 0) {
    const std::string key = s.module.weapon_command != nullptr
                                ? s.module.weapon_command(s.stage.weapon)
                                : std::string();
    for (size_t i = 1; i < s.players.size(); ++i) {
      if (key.empty())
        s.players[i]->remote.hands.impulse = static_cast<uint8_t>(s.stage.weapon);
      else
        cn::remote_command(s.players[i]->remote, key);
    }
  }
  for (const std::string& line : split(s.stage.types, ';')) {
    for (size_t i = 1; i < s.players.size(); ++i) {
      if (line.starts_with("impulse "))
        s.players[i]->remote.hands.impulse = static_cast<uint8_t>(std::atoi(line.c_str() + 8));
      else
        cn::remote_command(s.players[i]->remote, line);
    }
    s.wait(std::max(s.hooks.word_gap, 0.1));
  }
  s.wait(1.5);  // the switch and the give's notices past
}

// The camera's player's hands `t` s into his walk: he turns to a leg's look in its first part.
void walk(const Stage& stage, double t, cn::Remote& camera) {
  Leg from{stage.camera.yaw, stage.camera.pitch, 0, 0};
  for (const Leg& leg : stage.walk) {
    const double turn = std::remainder(double{leg.yaw} - from.yaw, 360.0);
    if (t < leg.seconds || &leg == &stage.walk.back()) {
      const double takes =
          std::clamp(std::max(std::fabs(turn), std::fabs(double{leg.pitch} - from.pitch)) / 150,
                     0.3, std::max(leg.seconds, 0.3));
      const double u = std::clamp(t / takes, 0.0, 1.0), share = u * u * (3 - 2 * u);
      camera.view = {static_cast<float>(from.pitch + (leg.pitch - from.pitch) * share),
                     static_cast<float>(from.yaw + turn * share), 0};
      camera.hands.forward = static_cast<int16_t>(t < leg.seconds ? leg.share * kRun : 0);
      return;
    }
    t -= leg.seconds;
    from = leg;
  }
}

bool play(const Stage& stage, const sl::StageHooks& hooks, cl::SearchPath& files,
          const fs::path& scratch, Played& out, std::string& error) {
  const cn::NetModule* module = cn::net_module(stage.game);
  if (module == nullptr) {
    error = "this build has no network side for " + stage.game;
    return false;
  }
  auto show = std::make_unique<Show>(stage, hooks, *module);
  Show& s = *show;
  if (!open_show(s, files, error)) return false;
  arm(s);
  s.place();
  hold(s);
  for (size_t i = 0; i < stage.bodies.size(); ++i) {
    // Where the camera's client was last told he stands; none: he never came into its view.
    float far = -1;
    for (const cl::DemoEntity& p : s.players[0]->remote.demo.state.players) {
      const sh::Vec3f off = p.origin - stage.bodies[i].at;
      const float d = std::sqrt((off.x * off.x) + (off.y * off.y));
      if (p.present && (far < 0 || d < far)) far = d;
    }
    out.strayed.push_back(far);
  }
  const fs::path file = scratch / (stage.game + "." + module->record_ext);
  if (!cn::remote_record_open(s.players[0]->remote, file, error)) return false;
  double burnt = -1, told = 0;
  bool acted = false;
  for (size_t i = 1; i < s.players.size() && !stage.sign.empty(); ++i) {
    cn::remote_command(s.players[i]->remote, "say " + stage.sign);
    s.players[i]->remote.keys_caught = hooks.sign_typed;
  }
  if (stage.fall > 0)
    hooks.place(s.server.state, 0, stage.camera.at + sh::Vec3f{0, 0, stage.fall - hooks.eye},
                stage.camera.yaw, stage.camera.pitch);
  // A body aims where it was stood to: a game's client may keep its own pitch through the placing.
  for (size_t i = 1; i < s.players.size() && i <= stage.bodies.size(); ++i)
    s.players[i]->remote.view.x = stage.bodies[i - 1].pitch;
  const int64_t began = s.server.now_us;
  const int64_t until = began + static_cast<int64_t>(stage.seconds * 1e6);
  while (s.server.now_us < until) {
    const double t = static_cast<double>(s.server.now_us - began) * 1e-6;
    const double last = std::exchange(told, t);
    walk(stage, t, s.players[0]->remote);
    for (size_t i = 1; i < s.players.size(); ++i) {
      s.players[i]->remote.hands.forward = stage.march[0];
      s.players[i]->remote.hands.side = stage.march[1];
      s.players[i]->remote.view.y += stage.march_turn * static_cast<float>(t - last);
    }
    if (stage.burn && t - burnt >= kBurnEvery) {
      burnt = t;
      for (size_t i = 1; i < s.players.size(); ++i) hooks.burn(s.server.state, static_cast<int>(i));
    }
    if (!acted && t >= kActAt) {
      acted = true;
      const Spot& by = stage.bodies.empty() ? stage.camera : stage.bodies[0];
      const int slot = stage.bodies.empty() ? 0 : 1;
      if (stage.use) hooks.near(s.server.state, slot, by.at, stage.radius, false, out.used);
      if (stage.breaks) hooks.near(s.server.state, slot, by.at, stage.radius, true, out.broken);
    }
    for (size_t i = 1; i < s.players.size() && stage.fire; ++i) {
      const double since = t - stage.turn * static_cast<double>(i - 1);  // his turn's
      s.players[i]->remote.hands.buttons &= ~sh::kButtonAttack;
      if (stage.turn > 0 && (since < 0 || since > kTrigger)) continue;
      s.players[i]->remote.hands.buttons |= sh::kButtonAttack;
    }
    s.step();
  }
  ge::console::Console con;
  cn::remote_record_close(s.players[0]->remote, con, stage.seconds);
  out.recording = file_bytes(file);
  for (const auto& p : s.players) cn::remote_disconnect(p->remote);
  gs::server_close(s.server);
  return true;
}

// The camera's recording read back: what it was told of over the staged time.
struct Seen {
  int64_t burning = 0;
  double seconds = 0;  // the recording's length, s
};

bool look_back(const Played& p, const sl::StageHooks& hooks, double staged, Seen& out,
               std::string& error) {
  cl::Demo d;
  if (!cl::open_demo(p.recording, d, error)) return false;
  d.named_effects = true;
  cl::DemoFx fx;
  std::vector<double> times;
  double first = -1;
  std::vector<std::pair<double, int64_t>> burns;
  size_t told = 0;
  for (;;) {
    const cl::DemoRead got = cl::next_frame(d, error);
    if (got == cl::DemoRead::error) return false;
    if (got == cl::DemoRead::end) break;
    if (first < 0) first = d.state.time;
    cl::demo_fx_frame(d.state, fx);
    if (told > fx.effects.size()) told = 0;
    int64_t alight = 0;
    for (; told < fx.effects.size(); ++told)
      alight += fx.effects[told].name == "ge_burning" ? 1 : 0;
    if (hooks.alight != nullptr) alight += hooks.alight(d.state);
    burns.emplace_back(d.state.time, alight);
  }
  out.seconds = d.state.time - first;
  for (const auto& [t, n] : burns) {
    if (t < d.state.time - staged) continue;
    out.burning += n;
  }
  return true;
}

std::string touched(const std::vector<sl::StageTouched>& things) {
  std::string out;
  for (const sl::StageTouched& t : things) {
    char at[64];
    std::snprintf(at, sizeof at, " (%.0f %.0f %.0f)", static_cast<double>(t.at.x),
                  static_cast<double>(t.at.y), static_cast<double>(t.at.z));
    out += (out.empty() ? "" : ", ") + t.what + at;
  }
  return out.empty() ? "nothing" : out;
}

// The numbers, and the outcomes asked for that did not happen.
void told(gl::Lab& lab, const Stage& stage, const Played& p, const Seen& seen, gl::Det det) {
  const std::string& id = stage.game;
  lab.metric(id + ".used", static_cast<double>(p.used.size()), "count", det);
  lab.metric(id + ".broken", static_cast<double>(p.broken.size()), "count", det);
  lab.metric(id + ".flames-seen", static_cast<double>(seen.burning), "count", det);
  for (size_t i = 0; i < p.strayed.size(); ++i)
    lab.metric(id + ".body-" + std::to_string(i + 1) + ".strayed", p.strayed[i], "units", det);
  lab.note(id + ": used " + touched(p.used) + "; broke " + touched(p.broken));
  if (stage.burn && seen.burning == 0)
    lab.fail("se-stage: " + id + ": a body was set on fire and the camera saw no flames",
             "Check the body is in the camera's view, then the game's `burn` hook "
             "(<id>/labs/stage_hooks_<id>.cpp). Skill: shooter.");
  if (stage.use && p.used.empty())
    lab.fail("se-stage: " + id + ": nothing near the body to use",
             "Raise --radius, or move --body: `ge map ents` lists the map's things. Skill: "
             "game-pictures.");
  if (stage.breaks && p.broken.empty())
    lab.fail("se-stage: " + id + ": nothing near the body breaks",
             "Raise --radius, or move --body: `ge map ents` lists the map's things. Skill: "
             "game-pictures.");
  for (const float d : p.strayed)
    if (d < 0 || d > kNearEnough)
      lab.fail("se-stage: " + id + ": a body is not where it was put",
               "Pick a --body with room to stand, in the camera's view. Skill: game-pictures.");
}

// The camera's picture at each of --moments, s into the staged time.
void draw(gl::Lab& lab, ge::gpu::Device& device, const cl::SearchPath& files, const Stage& stage,
          const cl::GameAdapter& game, const Played& p, const Seen& seen, const fs::path& scratch) {
  shooters_edge::look::Picture look;
  if (lab.arg("look") == "classic") {  // the pack as it is: every enhancement off
    look.classic = true;
    for (const ge::classic::SwitchSpec& sw : ge::classic::switches()) look.ce.*sw.field = false;
  }
  ge::console::Console con;
  shooters_edge::look::add_picture_cvars(con, look);
  look.overhead.signs = !stage.sign.empty();
  // `--ruleset`: the same moments as a player held to that competition ruleset sees them.
  ge::console::Rulesets rules(con);
  if (const std::string held = lab.arg("ruleset"); !held.empty()) {
    const auto* module = cn::net_module(stage.game);
    const auto own = module != nullptr && module->rulesets != nullptr
                         ? module->rulesets()
                         : std::span<const ge::console::Ruleset>();
    rules.set_book(own.empty() ? ge::classic::competition_rulesets() : own);
    con.execute("ruleset " + held);
    rules.update();
    for (const std::string& line : con.output()) lab.note(line);
  }
  con.execute(lab.cvars());
  const auto size = lab.arg_nums("size");
  const fs::path file = scratch / (stage.game + "." + cn::net_module(stage.game)->record_ext);
  const auto options = [&] {
    cl::DemoVideoOptions o;
    o.demo = file.string();
    o.width = size.empty() ? 960 : static_cast<int>(size[0]) & ~1;
    o.height = size.size() < 2 ? 540 : static_cast<int>(size[1]) & ~1;
    o.fps = 30;
    o.sound = false;
    o.text = o.messages = false;
    o.hud = lab.arg_num("hud") != 0;
    o.named_effects = true;
    o.game = &game;
    o.picture = &look;
    return o;
  };
  if (const std::string film = lab.arg("film"); !film.empty()) {
    cl::DemoVideoOptions o = options();
    o.from_s = std::max(0.0, seen.seconds - stage.seconds);
    o.seconds = stage.seconds;
    o.file = film;
    o.fps = std::max(1, static_cast<int>(lab.arg_num("fps")));
    cl::DemoVideoReport r;
    std::string error;
    if (!cl::demo_video(device, files, o, r, error)) {
      lab.fail("se-stage: " + film + ": " + error, "Read the reason above. Skill: game-pictures.");
      return;
    }
    lab.note("the film: " + film);
  }
  for (const double at : lab.arg_nums("moments")) {
    cl::DemoVideoOptions o = options();
    // Drawn from a moment before, so what lives a while (smoke, flames) is under way.
    constexpr double kLead = 0.5;
    const double moment = seen.seconds - stage.seconds + std::min(at, stage.seconds);
    o.from_s = std::max(0.0, moment - kLead);
    o.seconds = moment - o.from_s + 0.02;
    o.codec = "";
    o.container = "mkv";
    std::vector<uint8_t> bytes;
    o.memory = &bytes;
    gl::Picture last;
    const auto keep = [&](int64_t, double, const gl::Picture& pic) { last = pic; };
    cl::DemoVideoReport r;
    std::string error;
    if (!cl::demo_video(device, files, o, r, error, keep) || last.rgba.empty()) {
      lab.fail("se-stage: " + stage.map + ": " + (error.empty() ? "no picture" : error),
               "Read the reason above. Skill: game-pictures.");
      return;
    }
    char when[32];
    std::snprintf(when, sizeof when, "%.2f", at);
    lab.shot({stage.game + "-" + stage.map + "-" + when,
              stage.map + " AT " + when + " S",
              "The staged level from the camera, " + std::string(when) +
                  " s in. Used: " + touched(p.used) + ". Broken: " + touched(p.broken) + ".",
              "each body where it was put, doing what was asked",
              {{"map", stage.map}, {"at", lab.arg("at")}, {"body", lab.arg("body")}}},
             last, gl::Det::measured);
  }
}

Stage asked(gl::Lab& lab) {
  Stage s;
  s.game = lab.arg("game");
  s.root = lab.arg("basedir");
  s.map = lab.arg("map");
  s.camera = spot_of(lab.arg("at"));
  for (const std::string& b : split(lab.arg("body"), ';')) s.bodies.push_back(spot_of(b));
  s.seconds = lab.arg_num("seconds");
  s.weapon = static_cast<int>(lab.arg_num("weapon"));
  s.fire = lab.arg_num("fire") != 0;
  s.burn = lab.arg_num("burn") != 0;
  s.breaks = lab.arg_num("break") != 0;
  s.use = lab.arg_num("use") != 0;
  s.radius = static_cast<float>(lab.arg_num("radius"));
  s.sign = lab.arg("sign");
  s.server = lab.arg("server");
  s.types = lab.arg("type");
  const auto march = lab.arg_nums("march");
  for (size_t i = 0; i < std::min(march.size(), size_t{2}); ++i)
    s.march[i] = static_cast<int16_t>(march[i]);
  if (march.size() > 2) s.march_turn = static_cast<float>(march[2]);
  s.stand = lab.arg_num("stand") != 0;
  s.fall = static_cast<float>(lab.arg_num("fall"));
  s.turn = lab.arg_num("turn");
  for (const std::string& leg : split(lab.arg("walk"), ';')) {
    const std::vector<std::string> n = split(leg, ',');
    if (n.size() == 4)
      s.walk.push_back({std::strtof(n[0].c_str(), nullptr), std::strtof(n[1].c_str(), nullptr),
                        std::strtod(n[2].c_str(), nullptr), std::strtod(n[3].c_str(), nullptr)});
    else
      lab.fail("se-stage: --walk has a leg of " + std::to_string(n.size()) + " numbers: " + leg,
               "Give each leg yaw,pitch,share,seconds. Skill: game-pictures.");
  }
  return s;
}

const shooters_edge::profiles::GameProfile* profile_of(gl::Lab& lab, const std::string& id) {
  const auto* p = shooters_edge::profiles::find_game(id);
  if (p == nullptr || sl::stage_hooks(id) == nullptr) {
    std::string have;
    for (const std::string& g : sl::stage_games()) have += (have.empty() ? "" : ", ") + g;
    lab.fail("se-stage: no hooks for --game=" + id,
             "Pass one of the games noted above, or add <id>/labs/stage_hooks_<id>.cpp. Skill: "
             "game-pictures.");
    lab.note("games with hooks: " + have);
    return nullptr;
  }
  return p;
}

// Every game with a row, on its own small level, each outcome asked for.
void smoke(gl::Lab& lab, const fs::path& scratch) {
  for (const std::string& id : sl::stage_games()) {
    const auto* profile = profile_of(lab, id);
    if (profile == nullptr) return;
    const sl::StageHooks& hooks = *sl::stage_hooks(id);
    const fs::path root = scratch / id;
    const std::string who = "se-stage: " + id + ": ";
    std::string error;
    Stage s;
    s.game = id;
    s.fixture = true;
    s.map = hooks.fixture(root, error);
    if (s.map.empty()) {
      lab.fail(who + error, "Read the reason above. Skill: bsp.");
      return;
    }
    cl::SearchPath files;
    if (fs::exists(root)) {
      s.root = root.string();
      if (!cl::open_game_dir(s.root, "", files, error,
                             shooters_edge::profiles::content_of(*profile), true)) {
        lab.fail(who + error, "Read the reason above. Skill: classic.");
        return;
      }
    }
    s.camera = {{hooks.stand.x, hooks.stand.y - 100, hooks.stand.z + 40}, 90, 10};
    s.bodies = {{hooks.stand, 90, 0}};
    s.seconds = 1;
    s.burn = s.use = s.breaks = true;
    s.radius = 600;
    Played p;
    Seen seen;
    if (!play(s, hooks, files, scratch, p, error) || !look_back(p, hooks, s.seconds, seen, error)) {
      lab.fail(who + error, "Read the reason above. Skill: net.");
      return;
    }
    if (p.broken.empty() && !hooks.fixture_breaks) s.breaks = false;
    told(lab, s, p, seen, gl::Det::deterministic);
  }
}

void run(gl::Lab& lab) {
  const fs::path scratch =
      fs::temp_directory_path() / ("se-stage-" + std::to_string(gn::local_process_id()));
  std::error_code ec;
  fs::remove_all(scratch, ec);
  fs::create_directories(scratch, ec);
  const Stage stage = asked(lab);
  if (stage.root.empty()) {
    smoke(lab, scratch);
    fs::remove_all(scratch, ec);
    return;
  }
  const auto* profile = profile_of(lab, stage.game);
  if (profile == nullptr) return;
  cl::SearchPath files;
  std::string error;
  // A staged level is a match with several players joined: the packs of the multiplayer order.
  if (!cl::open_game_dir(stage.root, lab.arg("mod"), files, error,
                         shooters_edge::profiles::content_of(*profile), true)) {
    lab.fail(error, "Pass --basedir=<the folder that holds the game folder>. Skill: shooter.");
    return;
  }
  const cl::GameAdapter& game = cl::adapter_of(*profile);
  Played p;
  Seen seen;
  if (!play(stage, *sl::stage_hooks(stage.game), files, scratch, p, error) ||
      !look_back(p, *sl::stage_hooks(stage.game), stage.seconds, seen, error)) {
    lab.fail("se-stage: " + stage.map + ": " + error, "Read the reason above. Skill: net.");
    return;
  }
  told(lab, stage, p, seen, gl::Det::measured);
  if (const std::string keep = lab.arg("keep"); !keep.empty()) {
    std::ofstream to(keep, std::ios::binary);
    to.write(reinterpret_cast<const char*>(p.recording.data()),
             static_cast<std::streamsize>(p.recording.size()));
    lab.note("the recording: " + keep + ", the staged time its last " + lab.arg("seconds") +
             " s of " + std::to_string(seen.seconds));
  }
  auto device = ge::gpu::create_device({.label = "se-stage", .validation = 0});
  if (!device) {
    lab.note("no GPU device: nothing drawn");
    return;
  }
  draw(lab, *device, files, stage, game, p, seen, scratch);
  fs::remove_all(scratch, ec);
}

const gl::LabSpec kSpec{
    "se-stage",
    gl::LabKind::scenario,
    "game:shooters_edge",
    "games/shooters_edge/labs/stage_hooks and each game's row: a served level staged and pictured",
    "game-pictures",
    "Does each classic game place a body, burn it, fire its weapon and use or break what is near, "
    "and does a player watching see it?",
    {{"game", "q1", "the game's module (the smoke run plays every one)"},
     {"basedir", "", "a folder holding the game's folder (none: our own small levels, no picture)"},
     {"mod", "", "with --basedir: a mission pack's or a mod's folder beside the game's (rogue)"},
     {"map", "", "the map served"},
     {"at", "0,0,0,0,0", "the camera's eye: x,y,z,yaw,pitch (map units, degrees, pitch down)"},
     {"body", "", "each body's origin: x,y,z,yaw,pitch, several apart by ;"},
     {"seconds", "2", "how long the level is staged for"},
     {"moments", "1", "the moments drawn, s into the staged time, comma-separated"},
     {"weapon", "0", "the weapon key each body holds (0: the one it spawns with)"},
     {"fire", "0", "1: the bodies hold fire"},
     {"burn", "0", "1: the bodies burn"},
     {"use", "0", "1: the things within --radius of the first body are used"},
     {"break", "0", "1: the things within --radius of the first body are broken"},
     {"radius", "128", "how near is near, map units"},
     {"sign", "", "a line each body says, its sign shown over it"},
     {"server", "", "server settings: \"cr_items q3;sv_gravity 400\""},
     {"type", "", "lines every body types once it stands: \"give quad damage;use quad damage\""},
     {"march", "", "the bodies go: forward,side,turn (units and degrees a second)"},
     {"stand", "0", "1: the camera's player stands on his feet and can be hurt"},
     {"fall", "0", "units above --at the camera's player starts, with --stand"},
     {"turn", "0", "s: the bodies fire one shot each, one after the other (0: all hold fire)"},
     {"walk", "", "the camera's walk, legs of yaw,pitch,share of a run,seconds apart by ;"},
     {"film", "", "an .mp4 the staged time is filmed into through the camera's eyes"},
     {"fps", "30", "the film's frames a second (120 to slow it four times afterwards)"},
     {"keep", "", "a file the camera's recording is kept in, for se -demovideo"},
     {"look", "modern", "modern, or classic: the packs as they are"},
     {"ruleset", "", "drawn under that competition ruleset: smackdown, competition"},
     {"hud", "0", "1: the camera's own HUD in the picture"},
     {"size", "960,540", "the picture's width and height, px"}},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
