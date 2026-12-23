// LAB `se-rtcw-interop`: does our multiplayer client play on a live server of the game, over real
// UDP? The window's own join (rtcw/net/rtcw_remote.hpp), once a player, goes by a script of
// timed lines; what the server says and does to each player is told as a transcript. The same
// script against the original's server and against ours makes two transcripts to lay side by side.
//
//   --server=<host:port>  the server; without it (the smoke run) the lab says "not run".
//   --script=<file>       lines of `<seconds> <player> <word> <rest>`; '#' begins a remark.
//   --transcript=<file>   the transcript.
//   --keep=1              packs the server sends are kept beside the ones under --content.
//
// THE WORDS of a script (players count from 1; a player joins at his first line):
//   say anything for the server:  `server team r 0 3 0 0`
//   the hands:  `go <forward> <side>`, `jump 0|1`, `fire 0|1`, `use 0|1`, `duck 0|1`,
//               `key +reload` (every word of the game's own keys), `setup <n>`
//   the eyes:   `look <pitch> <yaw>`, `at <x> <y> <z>`, `face <client number>`,
//               `sight <weapon number>`: the nearest thrown one of that weapon
//   the way:    `to <x> <y> <z>` walks there in a straight line and stops
//   `leave`, `join`; `vanish`: no goodbye, he is just gone; `rcon <password> <line>`;
//   `record <file>`, `recorded`; `where`: his place and state in the transcript;
//   `seen`: every entity of his newest snapshot there, `resting`: every one the level began with
//
// ge:summary Lab: our multiplayer clients on a live server of the game by a script, over UDP,
// ge:summary with a transcript of what the server says and does (else: not run)
// ge:keywords lab se-rtcw-interop rtcw interop protocol-60 existing-server udp script transcript
// ge:keywords live-server remote prediction-misses not-run
// ge:skill net labs
// ge:test tests/rtcw_remote_test.cpp
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <limits>
#include <memory>
#include <numbers>
#include <span>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "console/console.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "core/num_text.hpp"
#include "lab/lab.hpp"
#include "net/address.hpp"
#include "net/transport.hpp"
#include "shooter/pmove.hpp"
#include "shooters_edge/net/match_record.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/net/window_words.hpp"
#include "shooters_edge/rtcw/client/rtcw_own_hands.hpp"
#include "shooters_edge/rtcw/labs/rtcw_lab_files.hpp"
#include "shooters_edge/rtcw/net/rtcw_remote.hpp"
#include "shooters_edge/rtcw/net/rtcw_serve_level.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace cn = shooters_edge::net;
namespace content = ge::classic::content;
namespace gc = ge::classic;
namespace gl = ge::lab;
namespace gn = ge::net;
namespace sh = ge::shooter;
using ge::core::num::to_fixed;

constexpr float kDegrees = 180.0f / std::numbers::pi_v<float>;
constexpr int kRun = 400;    // the hands' full step
constexpr float kNear = 20;  // units: a walk is over
constexpr float kEye = 40;   // units above the origin
constexpr size_t kTeam = 3;  // of the kept values
constexpr size_t kRowsShown = 60;

struct Line {
  double at_s = 0;
  size_t who = 0;
  std::string word, rest;
};

struct Player {
  std::unique_ptr<cn::Remote> remote;
  gn::Transport link;
  cl::RtcwOwnHands hands;
  std::shared_ptr<cn::RtcwServeLevel> level;
  int32_t commands = 0;  // the server's, told so far
  uint64_t states = 0;   // game states
  int32_t events = -1;
  bool walks = false, looks_at = false;
  sh::Vec3f to, at;
  int faces = -1;
  int32_t lies = 0;   // the weapon whose nearest thrown one he looks at
  std::string state;  // as last told
  uint64_t frames = 0, levels = 0;
  int64_t misses = 0, answers = 0;
  float worst = 0;
};

struct Run {
  gn::Address server;
  content::SearchPath files;
  std::vector<Player> players;
  std::ofstream out;
  std::vector<std::string> shown;
  std::shared_ptr<cn::RtcwServeLevel> level;  // the newest map read, for all
  ge::console::Console console;               // the game's own keys, by their words
  double now_s = 0;
  bool fine = false;  // `--events`: the players' own events too
  bool keeps = false;

  void tell(size_t who, std::string_view what, std::string text) {
    for (char& c : text)
      if (c == '\n' || c == '\r') c = '|';
    std::string row = to_fixed(now_s, 2) + " p" + std::to_string(who + 1) + " ";
    row.append(what).append(" ").append(text);
    out << row << "\n";
    out.flush();
    if (shown.size() < kRowsShown) shown.push_back(std::move(row));
  }
};

auto& half(Player& p) { return cn::rtcw_remote(*p.remote).multi; }

bool joins(Run& run, size_t who) {
  Player& p = run.players[who];
  p = Player{};
  std::string error;
  if (!gn::open_udp_transport(p.link, gn::ipv4(0, 0, 0, 0, 0), &error)) {
    run.tell(who, "socket", error);
    return false;
  }
  p.remote = std::make_unique<cn::Remote>();
  p.remote->game = [] { return cn::net_module("rtcw"); };
  p.remote->packs_from = &run.files.vfs;
  if (run.keeps)
    p.remote->keep_pack = [&run](const std::string& name, std::span<const uint8_t> bytes,
                                 std::string& why) {
      return cn::keep_fetched_pack(run.files, name, bytes, why);
    };
  cn::JoinConfig cfg;
  cfg.name = "ge" + std::to_string(who + 1);
  cn::remote_start(*p.remote, p.link, run.server, cfg);
  run.tell(who, "joins", gn::to_string(run.server));
  return true;
}

void tells_entities(Run& run, size_t who, bool resting);

// One word of the script.
void does(Run& run, const Line& line) {
  Player& p = run.players[line.who];
  std::istringstream rest(line.rest);
  if (line.word == "join" || !p.remote) joins(run, line.who);
  if (!p.remote || line.word == "join") return;
  cn::Remote& r = *p.remote;
  const auto on = [&](int button) {
    int down = 0;
    rest >> down;
    r.hands.buttons = uint8_t(down != 0 ? r.hands.buttons | button : r.hands.buttons & ~button);
  };
  run.tell(line.who, ">", line.word + " " + line.rest);
  if (line.word == "server") {
    cn::remote_command(r, line.rest);
  } else if (line.word == "go") {
    int forward = 0, side = 0;
    rest >> forward >> side;
    r.hands.forward = int16_t(forward), r.hands.side = int16_t(side);
    p.walks = false;
  } else if (line.word == "duck") {
    int down = 0;
    rest >> down;
    r.hands.up = int16_t(down != 0 ? -kRun : 0);
  } else if (line.word == "jump") {
    on(sh::kButtonJump);
  } else if (line.word == "fire") {
    on(sh::kButtonAttack);
  } else if (line.word == "use") {
    on(sh::kButtonUse);
  } else if (line.word == "key") {
    std::swap(cl::rtcw_own_hands(), p.hands);
    run.console.execute(line.rest);
    std::swap(cl::rtcw_own_hands(), p.hands);
  } else if (line.word == "setup") {
    int setup = 0;
    rest >> setup;
    p.hands.match_setup = int8_t(setup);
  } else if (line.word == "look") {
    sh::Vec3f to;
    rest >> to.x >> to.y;
    const auto& me = half(p).join->end.stream.newest.player;
    r.view.x = to.x - float(me.delta_angles[0]) * 360 / 65536;
    r.view.y = to.y - float(me.delta_angles[1]) * 360 / 65536;
    p.looks_at = false, p.faces = -1, p.lies = 0;
  } else if (line.word == "at") {
    rest >> p.at.x >> p.at.y >> p.at.z;
    p.looks_at = true, p.faces = -1;
  } else if (line.word == "face") {
    rest >> p.faces;
  } else if (line.word == "sight") {
    rest >> p.lies;
  } else if (line.word == "to") {
    rest >> p.to.x >> p.to.y >> p.to.z;
    p.walks = true;
  } else if (line.word == "leave") {
    cn::remote_disconnect(r);
    p.remote.reset();
  } else if (line.word == "vanish") {
    p.link = {};
    p.remote.reset();
  } else if (line.word == "rcon") {
    std::string error;
    if (!cn::remote_rcon(r, "", "rcon " + line.rest, error)) run.tell(line.who, "rcon", error);
  } else if (line.word == "record") {
    std::string error;
    if (!cn::remote_record_open(r, line.rest, error)) run.tell(line.who, "record", error);
  } else if (line.word == "recorded") {
    run.tell(line.who, "record", cn::remote_record_close(r, run.console, run.now_s));
  } else if (line.word == "where") {
    p.state.clear();
  } else if (line.word == "seen" || line.word == "resting") {
    tells_entities(run, line.who, line.word == "resting");
  }
}

std::string three(const float* v) {
  return to_fixed(double(v[0]), 0) + " " + to_fixed(double(v[1]), 0) + " " +
         to_fixed(double(v[2]), 0);
}

// An entity in words, what it is drawn and heard by under the names the server gave the numbers.
std::string as_words(const gc::RtcwEntityState& e, const std::vector<std::string>& strings) {
  constexpr size_t kModels = 64, kSounds = kModels + 256;
  constexpr int32_t kBrushModel =
      0xffffff;  // `solid` of a piece of the map, whose model is its own
  const auto n = [](int32_t v) { return std::to_string(v); };
  const auto named = [&](size_t first, int32_t at) {
    const size_t i = first + size_t(std::max(at, 0));
    return at > 0 && i < strings.size() && !strings[i].empty() ? strings[i] : n(at);
  };
  const bool of_map = e.solid == kBrushModel;
  return n(e.number) + " type " + n(e.type) + " flags " + n(e.flags) + " model " +
         (of_map ? "*" + n(e.model) : named(kModels, e.model)) + " model2 " +
         named(kModels, e.model2) + " at " + three(e.pos.base) + " moves " + n(e.pos.kind) + " " +
         n(e.pos.duration) + " " + three(e.pos.delta) + " turned " + three(e.apos.base) + " " +
         n(e.apos.kind) + " " + three(e.apos.delta) + " origin " + three(e.origin) + " / " +
         three(e.origin2) + " angles " + three(e.angles) + " / " + three(e.angles2) + " others " +
         n(e.other_entity) + " " + n(e.other_entity2) + " ground " + n(e.ground_entity) +
         " sound " + named(kSounds, e.loop_sound) + " light " + n(e.constant_light) + " " +
         n(e.light_intensity) + " frame " + n(e.frame) + " client " + n(e.client) + " solid " +
         n(e.solid) + " event " + n(e.event) + " " + n(e.event_parm) + " powers " + n(e.powerups) +
         " weapon " + n(e.weapon) + " anims " + n(e.legs_anim) + " " + n(e.torso_anim) +
         " density " + n(e.density) + " damage " + n(e.damage_flags) + " team " + n(e.team) +
         " times " + n(e.time) + " " + n(e.time2) + " " + n(e.effect_times[0]) + " " +
         n(e.effect_times[1]) + " " + n(e.effect_times[2]);
}

void tells_entities(Run& run, size_t who, bool resting) {
  Player& p = run.players[who];
  if (!half(p).join) return;
  const auto& stream = half(p).join->end.stream;
  if (resting) {
    for (const gc::RtcwEntityState& e : stream.game.baselines)
      if (e.number != 0) run.tell(who, "resting", as_words(e, stream.game.strings));
    return;
  }
  for (int i = 0; stream.newest.valid && i < stream.newest.entity_count; ++i)
    run.tell(who, "seen", as_words(stream.entity(stream.newest, i), stream.game.strings));
}

// What the newest snapshot says of the player, told when it says something else than before.
void tells_state(Run& run, size_t who) {
  Player& p = run.players[who];
  const auto& snap = half(p).join->end.stream.newest;
  const gc::RtcwPlayerState& me = snap.player;
  const auto n = [](int32_t v) { return std::to_string(v); };
  std::string now = "client " + n(me.client) + " team " + n(me.persistant[kTeam]) + " class " +
                    n(me.stats[gc::kRtcwStatPlayerClass]) + " move " + n(me.move_type) + " flags " +
                    n(me.move_flags & (gc::kRtcwFlagFollow | gc::kRtcwFlagLimbo)) + " health " +
                    n(me.stats[gc::kRtcwStatHealth]) + " score " + n(me.persistant[0]) +
                    " weapon " + n(me.weapon) + " clip " +
                    n(me.ammo_clip[size_t(me.weapon) % gc::kRtcwMaxWeapons]) + " hint " +
                    n(me.cursor_hint);
  if (now != p.state) {
    p.state = now;
    run.tell(who, "is", now + " at " + three(me.origin));
  }
  if (run.fine && p.events >= 0)
    for (int32_t e = std::max(p.events, me.event_sequence - gc::kRtcwMaxEvents);
         e < me.event_sequence; ++e)
      run.tell(who, "event", n(me.events[e & 3] & 255) + " " + n(me.event_parms[e & 3]));
  p.events = me.event_sequence;
}

void aims(Player& p) {
  const auto& stream = half(p).join->end.stream;
  const gc::RtcwPlayerState& me = stream.newest.player;
  cn::Remote& r = *p.remote;
  sh::Vec3f at = p.at;
  bool aims = p.looks_at;
  if (p.faces >= 0)
    for (int i = 0; i < stream.newest.entity_count; ++i)
      if (const auto& e = stream.entity(stream.newest, i); e.number == p.faces) {
        at = {e.pos.base[0], e.pos.base[1], e.pos.base[2]};
        aims = true;
      }
  float nearest = std::numeric_limits<float>::max();
  for (int i = 0; p.lies != 0 && i < stream.newest.entity_count; ++i) {
    const auto& e = stream.entity(stream.newest, i);
    if (e.number < cn::kRtcwMaxClients || e.weapon != p.lies) continue;
    const float away =
        float(ge::core::hypot(e.pos.base[0] - me.origin[0], e.pos.base[1] - me.origin[1]));
    if (away >= nearest) continue;
    nearest = away;
    at = {e.pos.base[0], e.pos.base[1], e.pos.base[2]};
    aims = true;
  }
  const auto turn = [&me](int k) { return float(me.delta_angles[k]) * 360 / 65536; };
  if (aims) {
    const float x = at.x - me.origin[0], y = at.y - me.origin[1], z = at.z - me.origin[2] - kEye;
    r.view.y = float(ge::core::libm::atan2(y, x)) * kDegrees - turn(1);
    r.view.x = float(-ge::core::libm::atan2(z, ge::core::hypot(x, y))) * kDegrees - turn(0);
  }
  if (!p.walks) return;
  const float x = p.to.x - me.origin[0], y = p.to.y - me.origin[1],
              far = float(ge::core::hypot(x, y));
  if (far < kNear) {
    r.hands.forward = r.hands.side = 0;
    p.walks = false;
    return;
  }
  if (!aims) {
    r.view.y = float(ge::core::libm::atan2(y, x)) * kDegrees - turn(1);
    r.view.x = -turn(0);
  }
  const float way = float(ge::core::libm::atan2(y, x)) - (r.view.y + turn(1)) / kDegrees;
  r.hands.forward = int16_t(std::lround(ge::core::libm::cos(way) * float(kRun)));
  r.hands.side = int16_t(std::lround(-ge::core::libm::sin(way) * float(kRun)));
}

void reads_level(Run& run, size_t who) {
  Player& p = run.players[who];
  const std::string map = p.remote->demo.state.map;
  if (!run.level || run.level->name != map) {
    std::string why;
    run.level = cn::rtcw_read_serve_level(run.files, map, why);
    if (!run.level) return run.tell(who, "map", why);
  }
  p.level = run.level;
  p.levels++;
  cn::net_module("rtcw")->remote_world(*p.remote, &p.level->map);
  run.tell(who, "level", map);
}

void steps(Run& run, size_t who, double wall_s) {
  Player& p = run.players[who];
  std::swap(cl::rtcw_own_hands(), p.hands);
  std::vector<std::string> said;
  if (half(p).join && half(p).join->end.stream.newest.valid) aims(p);
  const cn::RemoteStep step = cn::remote_step(*p.remote, wall_s, said);
  std::swap(cl::rtcw_own_hands(), p.hands);
  for (const std::string& line : said) run.tell(who, "console", line);
  p.remote->demo.state.started.clear();
  cn::remote_record_flush(*p.remote);
  if (step == cn::RemoteStep::dropped || !p.remote->active) {
    run.tell(who, "dropped", p.remote->why);
    p.remote.reset();
    return;
  }
  p.frames += step == cn::RemoteStep::frame ? 1 : 0;
  auto& q = half(p);
  const auto& end = q.join->end;
  if (end.game_states != p.states) {
    p.states = end.game_states;
    p.commands = end.stream.game.command_sequence;
    p.events = -1;
    run.tell(who, "told", "a level, as client " + std::to_string(end.stream.game.client));
    for (size_t n = 0; n < end.stream.game.strings.size(); ++n)
      if (const std::string& text = end.stream.game.strings[n]; !text.empty())
        run.tell(who, "string", std::to_string(n) + " " + text);
  }
  while (p.commands < end.stream.command_sequence)
    run.tell(who, "command", end.stream.command(++p.commands));
  if (step == cn::RemoteStep::new_level) reads_level(run, who);
  if (end.stream.newest.valid) tells_state(run, who);
  if (q.ahead.misses != p.misses && run.fine)
    run.tell(who, "miss",
             std::to_string(q.ahead.misses) + " of " + std::to_string(q.ahead.answers) +
                 ", the worst " + to_fixed(double(q.ahead.worst_miss), 2));
  p.misses = q.ahead.misses;
  p.answers = q.ahead.answers;
  p.worst = q.ahead.worst_miss;
}

bool reads_script(gl::Lab& lab, const std::string& path, std::vector<Line>& script) {
  std::ifstream in(path);
  std::string row;
  for (int number = 1; std::getline(in, row); ++number) {
    if (row.empty() || row[0] == '#') continue;
    std::istringstream words(row);
    Line line;
    if (!(words >> line.at_s >> line.who >> line.word) || line.who < 1 || line.who > 16) {
      std::string what = "se-rtcw-interop: line " + std::to_string(number);
      what.append(" of ").append(path).append(" reads '").append(row).append("'");
      lab.fail(what, "next: write `<seconds> <player 1 to 16> <word> <rest>`");
      return false;
    }
    line.who--;
    std::getline(words >> std::ws, line.rest);
    script.push_back(std::move(line));
  }
  std::ranges::stable_sort(script, {}, &Line::at_s);
  if (script.empty())
    lab.fail("se-rtcw-interop: no script in '" + path + "'", "next: name one with --script");
  return !script.empty();
}

void run_lab(gl::Lab& lab) {
  const std::string server = lab.arg("server");
  if (server.empty()) {
    lab.metric("interop.run", 0, "bool");
    lab.note(
        "se-rtcw-interop: not run. Start a server of the game (`wolfded +set dedicated 1 +set "
        "net_port 27961 +map mp_beach`, or `sesv`), then give --server=127.0.0.1:27961 "
        "--content=<the folder that holds main/> --script=<file>.");
    return;
  }
  Run run;
  run.fine = lab.arg("events") == "1";
  run.keeps = lab.arg("keep") == "1";
  cl::add_rtcw_hand_words(run.console);
  std::string error;
  std::vector<Line> script;
  if (!gn::parse_address(server, run.server)) {
    lab.fail("se-rtcw-interop: '" + server + "' is no host:port", "next: --server=127.0.0.1:27961");
    return;
  }
  if (!shooters_edge::labs::rtcw_lab_files(lab.arg("content"), true, run.files, error)) {
    lab.fail("se-rtcw-interop: " + error, "next: point --content at the folder that holds main/");
    return;
  }
  if (!reads_script(lab, lab.arg("script"), script)) return;
  size_t most = 0;
  for (const Line& line : script) most = std::max(most, line.who + 1);
  run.players.resize(most);
  if (const std::string told = lab.arg("transcript"); !told.empty()) run.out.open(told);

  using Clock = std::chrono::steady_clock;
  const auto start = Clock::now();
  const double seconds = std::max(lab.arg_num("seconds"), script.back().at_s + 1);
  size_t next = 0;
  while (run.now_s < seconds) {
    std::this_thread::sleep_for(std::chrono::milliseconds(4));
    const double now = std::chrono::duration<double>(Clock::now() - start).count();
    const double wall = now - run.now_s;
    run.now_s = now;
    for (; next < script.size() && script[next].at_s <= now; ++next) does(run, script[next]);
    for (size_t who = 0; who < run.players.size(); ++who)
      if (run.players[who].remote) steps(run, who, wall);
  }

  gl::LabTable facts{"each player",
                     {"player", "stage", "levels", "frames", "snapshots", "thrown", "moves",
                      "answers", "misses", "worst"},
                     {}};
  for (size_t who = 0; who < run.players.size(); ++who) {
    Player& p = run.players[who];
    if (!p.remote) {
      facts.rows.push_back({std::to_string(who + 1), "gone"});
      facts.rows.back().resize(facts.columns.size());
      continue;
    }
    const auto& end = half(p).join->end;
    const auto n = [](uint64_t v) { return std::to_string(v); };
    facts.rows.push_back({n(who + 1), ge::gen3::client_stage_name(end.stage), n(p.levels),
                          n(p.frames), n(end.snapshots), n(end.snapshots_thrown), n(end.moves_out),
                          n(uint64_t(p.answers)), n(uint64_t(p.misses)),
                          to_fixed(double(p.worst), 2)});
    run.tell(who, "ends",
             "answers " + n(uint64_t(p.answers)) + " misses " + n(uint64_t(p.misses)) + " worst " +
                 to_fixed(double(p.worst), 2));
    cn::remote_disconnect(*p.remote);
  }
  lab.table(facts);
  gl::LabTable rows{"the transcript's first rows", {"row"}, {}};
  for (std::string& row : run.shown) rows.rows.push_back({std::move(row)});
  lab.table(rows);
  lab.metric("interop.run", 1, "bool");
}

const gl::LabSpec kSpec{
    "se-rtcw-interop",
    gl::LabKind::drive,
    "game:shooters_edge",
    "games/shooters_edge/rtcw/net (the window's join of a match) on a live server over UDP",
    "net",
    "Do our multiplayer clients join a live server, and does it take what they do? "
    "(--server=<host:port> --script=<file>; without: not run.)",
    {{"server", "", "a live server, as host:port (empty: not run)"},
     {"content", "", "the folder that holds main/ with the game's packs"},
     {"script", "", "what each player does, and when"},
     {"seconds", "0", "wall seconds at least; the script's last line and one more otherwise"},
     {"events", "0", "1: each player's own events and missed moves in the transcript too"},
     {"keep", "0", "1: a pack the server sends is kept beside --content's"},
     {"transcript", "", "the transcript's file"}},
    "",
    run_lab,
};
GE_LAB(kSpec);

}  // namespace
