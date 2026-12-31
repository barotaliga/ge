// THE SCRIPT PLAYER: several of our clients play a written game (gen3_play_script.hpp) on a server
// of a third-generation game, any program that speaks its protocol, and what each was told is
// kept as text. The same script on the original's server and on ours gives two transcripts to set
// side by side.
//
// THE TRANSCRIPT is the time, the player and one fact a line:
//
//    1.204 p1 plays q3dm17 as client 0
//    1.254 p1 is at -368 1072 24, view 0 90
//    1.254 p1 is alive, health 125, armor 0, weapon 2
//    3.020 p1 told: Visor entered the game
//
// his place at most once a second and only when he moved, his state when it changes, a line the
// server told when the game's table says it is worth one, what was refused or dropped and why;
// and at the end each player's snapshots, and how often a step he foresaw was answered otherwise.
//
// EVERY PLAYER HAS A SOCKET of his own (`PlayOptions::open`) and, when asked, a line made worse
// on purpose both ways (bad_line.hpp). The clock is the caller's: `play_step` with the time since
// the start, so a test steps it over the simulated network and a lab over the wall's.
//
// WHAT A GAME HANDS IN, a struct of static functions (`Q3PlayGame`,
// games/q3/labs/q3_play_game.hpp, is one):
//   End                      the game on the kit's client end
//   info()                   the user info a player joins with, his name left out
//   hands(h, now_s, stream, cmd)   the buttons, the up move and the weapon of what is held
//   state(player)            how he is, as text, without his place
//   told(command)            a server's command as the line it is worth ("": none)
//   place(entity, at_ms)     where a figure stands
//   Maps                     what foreseeing needs of the levels, made once for the run
//   Ahead                    one player's run ahead: `level(end, maps, said)`, `step(end, dt)`,
//                            `answers()`, `misses()` and `worst()`
//
// ge:summary The script player: our clients play timed lines on any server of a third-generation
// ge:summary game and keep a transcript of what each was told
// ge:keywords script-player transcript interop play_begin play_step play_end several-clients
// ge:keywords existing-server compare-servers foreseen-steps bad-line gen3
// ge:skill net labs gen3
// ge:test tests/shooters_edge_gen3_script_player_test.cpp
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <functional>
#include <memory>
#include <numbers>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/libm/libm.hpp"
#include "core/num_text.hpp"
#include "gen3/client_end.hpp"
#include "gen3/oob.hpp"
#include "net/address.hpp"
#include "net/transport.hpp"
#include "shooters_edge/labs/bad_line.hpp"
#include "shooters_edge/labs/gen3_play_script.hpp"

namespace shooters_edge::labs {

// What a player's hands hold now.
struct PlayHands {
  double forward = 0, side = 0;  // -1 to 1
  double pitch = 0, yaw = 0;     // degrees in the world, once `aimed`
  double turning = 0;            // degrees a second
  bool aimed = false;            // until then he looks where the server faced him
  double fire_until = -1, jump_until = -1, duck_until = -1, use_until = -1;  // seconds
  int key = 0;           // the weapon asked for; 0: the one in hand
  bool walking = false;  // `to`: toward `to_x`, `to_y` until within `near`
  double to_x = 0, to_y = 0, near = 24;
  double best = 0, best_s = 0;  // the nearest he has come, and when
};

struct PlayOptions {
  ge::net::Address server;
  // A socket for player `n` (1 and up). False when none opened.
  std::function<bool(int n, ge::net::Transport& t)> open;
  std::string name = "Player";  // each player's number goes after it
  ge::net::LinkConditions line;
  bool worse = false;  // `line` is laid between every player and the server
  uint32_t seed = 1;
};

struct PlayFact {
  double at_s = 0;
  int player = 0;
  std::string text;
};

// What one player saw in all, his joins added together.
struct PlayTotals {
  int64_t snapshots = 0, deltas = 0, thrown = 0, told = 0, foreseen = 0, answers = 0, misses = 0;
  int64_t moves = 0, line_lost = 0, line_twice = 0, line_sent = 0;
  double walked = 0, worst_miss = 0;
  std::vector<double> path_x, path_y;  // a snapshot each
};

template <class G>
struct ScriptPlayer {
  std::unique_ptr<ge::gen3::ClientEnd<typename G::End>> end;  // null: not on the server
  ge::net::Transport socket;
  BadLine line;
  typename G::Ahead ahead;
  PlayHands hands;
  std::string info;
  PlayTotals totals;
  std::string state, record_to, fetch_to;
  bool playing = false;  // his first snapshot in the level came
  bool placed = false;   // `last` holds a place
  float last[3] = {}, said_at[3] = {};
  double place_said_s = -1;
  int32_t snapshot_ms = 0, move_ms = 0, move_time = 0;
  int joins = 0;
};

template <class G>
struct ScriptRun {
  PlayOptions options;
  std::vector<PlayLine> script;
  size_t next = 0;
  std::vector<ScriptPlayer<G>> players;  // [0] is player 1
  std::vector<PlayFact> facts;
  typename G::Maps maps;
  double now_s = 0;
};

namespace play_detail {

inline constexpr int32_t kMoveGapMs = 11;
inline constexpr double kStuckS = 3;  // no nearer for so long: he gives the walk up
inline constexpr double kPlaceSaidS = 1;
inline constexpr float kRespawnUnits = 100;  // a snapshot's step past this is not walking

inline std::string whole(double v) { return ge::core::num::to_fixed(v, 0); }

inline std::string place_text(const float* at) {
  return whole(double(at[0])) + " " + whole(double(at[1])) + " " + whole(double(at[2]));
}

inline int32_t turn_of(double degrees) {
  return int32_t(int64_t(std::floor(degrees * 65536.0 / 360.0 + 0.5)) & 0xffff);
}

inline double degrees_of(double radians) { return radians * 180.0 / std::numbers::pi; }

inline void aim_at(PlayHands& h, double dx, double dy, double dz) {
  h.aimed = true;
  h.yaw = degrees_of(ge::core::libm::atan2(dy, dx));
  h.pitch = -degrees_of(ge::core::libm::atan2(dz, std::sqrt(dx * dx + dy * dy)));
}

template <class G>
void say(ScriptRun<G>& run, int player, std::string text) {
  for (char& c : text)
    if (c == '\n' || c == '\r') c = ' ';
  while (!text.empty() && text.back() == ' ') text.pop_back();
  run.facts.push_back({run.now_s, player, std::move(text)});
}

template <class G>
void write_recording(ScriptRun<G>& run, int n, ScriptPlayer<G>& p) {
  if (p.record_to.empty()) return;
  ge::gen3::client_record_stop(*p.end);
  const std::vector<uint8_t>& bytes = p.end->recording.bytes;
  std::ofstream out(p.record_to, std::ios::binary);
  out.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  say(run, n,
      out ? "wrote " + p.record_to + ", " + std::to_string(bytes.size()) + " bytes"
          : "could not write " + p.record_to);
  p.record_to.clear();
}

// The player is off the server: what he saw added up, his end and his socket let go.
template <class G>
void let_go(ScriptRun<G>& run, int n, ScriptPlayer<G>& p) {
  write_recording(run, n, p);
  PlayTotals& t = p.totals;
  t.snapshots += int64_t(p.end->snapshots);
  t.deltas += int64_t(p.end->snapshots_delta);
  t.thrown += int64_t(p.end->snapshots_thrown);
  t.moves += int64_t(p.end->moves_out);
  t.answers += p.ahead.answers();
  t.misses += p.ahead.misses();
  t.worst_miss = std::max(t.worst_miss, p.ahead.worst());
  t.line_sent += int64_t(p.line.out.sent + p.line.in.sent);
  t.line_lost += int64_t(p.line.out.lost + p.line.in.lost);
  t.line_twice += int64_t(p.line.out.twice + p.line.in.twice);
  p.end.reset();
  p.ahead = {};
  p.line = {};
  p.playing = p.placed = false;
  p.state.clear();
  p.fetch_to.clear();
  ge::net::close_transport(p.socket);
}

template <class G>
void send(ScriptRun<G>& run, ScriptPlayer<G>& p, const ge::net::Address& to,
          std::span<const uint8_t> bytes) {
  const auto now_us = int64_t(run.now_s * 1e6);
  if (run.options.worse)
    bad_line_put(p.line, p.line.out, to, bytes, now_us);
  else
    ge::net::transport_send(p.socket, to, bytes.data(), bytes.size(), now_us);
}

template <class G>
void join(ScriptRun<G>& run, int n, ScriptPlayer<G>& p) {
  if (p.end) return say(run, n, "is on the server already");
  p.socket = {};
  if (!run.options.open(n, p.socket)) return say(run, n, "has no socket to join from");
  p.joins++;
  p.line = {};
  p.line.conditions = run.options.line;
  p.line.rng = ge::core::Rng(run.options.seed * 7919u + uint32_t(n * 64 + p.joins));
  p.hands = {};
  p.move_time = 0;
  ge::gen3::ClientConfig config;
  config.qport = uint16_t(run.options.seed * 251u + uint32_t(n * 577 + p.joins * 31));
  config.info = p.info;
  config.max_packets = 100;
  p.end = std::make_unique<ge::gen3::ClientEnd<typename G::End>>();
  ScriptPlayer<G>* const who = &p;
  ScriptRun<G>* const all = &run;
  ge::gen3::client_start(*p.end, config,
                         [all, who](const ge::net::Address& to, std::span<const uint8_t> bytes) {
                           send(*all, *who, to, bytes);
                         });
  ge::gen3::client_connect(*p.end, run.options.server, int32_t(run.now_s * 1000));
  say(run, n, "asks to join");
}

// The place and the state, told when they are news (`all`: whatever they are).
template <class G>
void tell_player(ScriptRun<G>& run, int n, ScriptPlayer<G>& p, bool all) {
  const auto& me = p.end->stream.newest.player;
  const bool moved = std::abs(me.origin[0] - p.said_at[0]) >= 1 ||
                     std::abs(me.origin[1] - p.said_at[1]) >= 1 ||
                     std::abs(me.origin[2] - p.said_at[2]) >= 1;
  if (all || (moved && run.now_s - p.place_said_s >= kPlaceSaidS)) {
    p.place_said_s = run.now_s;
    std::copy(me.origin, me.origin + 3, p.said_at);
    say(run, n,
        "is at " + place_text(me.origin) + ", view " + whole(double(me.view_angles[0])) + " " +
            whole(double(me.view_angles[1])));
  }
  std::string state = G::state(me);
  if (all || state != p.state) say(run, n, "is " + state);
  p.state = std::move(state);
}

template <class G>
void took_snapshot(ScriptRun<G>& run, int n, ScriptPlayer<G>& p) {
  const auto& s = p.end->stream.newest;
  p.snapshot_ms = int32_t(run.now_s * 1000);
  if (s.flags & ge::gen3::kSnapNotActive) return;
  const float* at = s.player.origin;
  if (!p.playing) {
    p.playing = true;
    p.place_said_s = -1;
    const std::string& server = p.end->stream.game.strings[size_t(ge::gen3::kCsServerInfo)];
    say(run, n,
        "plays " + ge::gen3::packet_info_value(server, "mapname") + " as client " +
            std::to_string(p.end->stream.game.client));
    tell_player(run, n, p, true);
  }
  PlayTotals& t = p.totals;
  if (p.placed) {
    const float dx = at[0] - p.last[0], dy = at[1] - p.last[1];
    const float far = std::sqrt(dx * dx + dy * dy);
    if (far < kRespawnUnits) t.walked += double(far);
  }
  p.placed = true;
  std::copy(at, at + 3, p.last);
  t.path_x.push_back(double(at[0]));
  t.path_y.push_back(double(at[1]));
  tell_player(run, n, p, false);
}

template <class G>
void take_events(ScriptRun<G>& run, int n, ScriptPlayer<G>& p) {
  using Kind = ge::gen3::ClientEvent::Kind;
  std::string dropped;
  bool gone = false;
  for (const ge::gen3::ClientEvent& e : p.end->events) {
    switch (e.kind) {
      case Kind::refused:
        say(run, n, "is refused: " + e.text);
        break;
      case Kind::dropped:
        gone = true;
        dropped = e.text;
        break;
      case Kind::game_state: {
        p.playing = p.placed = false;
        p.move_time = 0;
        std::string why;
        if (!p.ahead.level(*p.end, run.maps, why) && !why.empty())
          say(run, n, "foresees nothing here: " + why);
        break;
      }
      case Kind::snapshot:
        took_snapshot(run, n, p);
        break;
      case Kind::command:
        if (std::string line = G::told(e.text); !line.empty()) {
          p.totals.told++;
          say(run, n, "told: " + line);
        }
        break;
      case Kind::printed:
        say(run, n, "console: " + e.text);
        break;
      case Kind::unfetched:
        say(run, n, "is not sent the pack: " + e.text);
        break;
      case Kind::fetched: {
        const std::vector<uint8_t>& bytes = p.end->fetch.bytes;
        say(run, n, "has the pack, " + std::to_string(bytes.size()) + " bytes");
        if (p.fetch_to.empty()) break;
        std::ofstream(p.fetch_to, std::ios::binary)
            .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
        break;
      }
    }
  }
  p.end->events.clear();
  if (!gone) return;
  say(run, n, "is dropped: " + dropped);
  let_go(run, n, p);
}

template <class G>
void tell_sight(ScriptRun<G>& run, int n, const ScriptPlayer<G>& p) {
  const auto& stream = p.end->stream;
  const auto& s = stream.newest;
  std::string seen;
  for (int i = 0; i < s.entity_count; i++) {
    const auto& e = stream.entity(s, i);
    if (e.number >= kPlayersMost) continue;
    const auto at = G::place(e, s.server_time);
    const float place[3] = {at.x, at.y, at.z};
    seen += (seen.empty() ? "client " : "; client ") + std::to_string(e.number) + " at " +
            place_text(place);
  }
  say(run, n, seen.empty() ? "sees nobody" : "sees " + seen);
}

// One line of the script, for a player on the server.
template <class G>
void do_playing(ScriptRun<G>& run, int n, ScriptPlayer<G>& p, const PlayLine& line) {
  PlayHands& h = p.hands;
  double v[3] = {};
  const size_t numbers = play_numbers(line.rest, v);
  const auto& me = p.end->stream.newest.player;
  const double until = run.now_s + (numbers > 0 ? v[0] : 0.1);
  std::string_view rest = line.rest;
  const std::string& word = line.word;
  if (word == "server") {
    ge::gen3::client_command(*p.end, line.rest);
  } else if (word == "go") {
    h.walking = false;
    h.forward = std::clamp(v[0], -1.0, 1.0);
    h.side = std::clamp(v[1], -1.0, 1.0);
  } else if (word == "to") {
    h.walking = true;
    h.to_x = v[0];
    h.to_y = v[1];
    h.near = numbers > 2 ? v[2] : 24;
    h.best = 1e9;
    h.best_s = run.now_s;
  } else if (word == "look") {
    h.aimed = true;
    h.pitch = v[0];
    h.yaw = v[1];
  } else if (word == "turn") {
    if (!h.aimed) h.yaw = double(me.view_angles[1]);
    h.aimed = true;
    h.turning = v[0];
  } else if (word == "at") {
    aim_at(h, v[0] - double(me.origin[0]), v[1] - double(me.origin[1]),
           v[2] - double(me.origin[2]) - double(me.view_height));
  } else if (word == "face") {
    const auto other = size_t(v[0]) - 1;
    if (other >= run.players.size() || !run.players[other].placed)
      return say(run, n, "cannot face player " + whole(v[0]) + ", who is not in the level");
    const float* at = run.players[other].last;
    aim_at(h, double(at[0] - me.origin[0]), double(at[1] - me.origin[1]),
           double(at[2] - me.origin[2]));
  } else if (word == "fire") {
    h.fire_until = until;
  } else if (word == "jump") {
    h.jump_until = until;
  } else if (word == "duck") {
    h.duck_until = until;
  } else if (word == "use") {
    h.use_until = until;
  } else if (word == "key") {
    h.key = int(v[0]);
  } else if (word == "rcon") {
    const std::string password(next_play_word(rest));
    send(run, p, run.options.server,
         ge::gen3::oob_text("rcon \"" + password + "\"" + std::string(rest)));
  } else if (word == "fetch") {
    const std::string pack(next_play_word(rest));
    p.fetch_to = next_play_word(rest);
    ge::gen3::client_fetch(*p.end, pack);
  } else if (word == "record") {
    p.record_to = line.rest;
    ge::gen3::client_record(*p.end);
  } else if (word == "recorded") {
    write_recording(run, n, p);
  } else if (word == "where") {
    if (!p.playing) return say(run, n, "is not in the level yet");
    tell_player(run, n, p, true);
  } else if (word == "sight") {
    tell_sight(run, n, p);
  }
}

template <class G>
void do_line(ScriptRun<G>& run, const PlayLine& line) {
  const int n = line.player;
  ScriptPlayer<G>& p = run.players[size_t(n) - 1];
  if (line.word == "join") return join(run, n, p);
  if (line.word == "setup") {
    std::string_view rest = line.rest;
    const std::string key(next_play_word(rest));
    rest.remove_prefix(std::min(rest.find_first_not_of(' '), rest.size()));
    ge::gen3::packet_info_set(p.info, key, rest);
    if (p.end) ge::gen3::client_set_info(*p.end, p.info);
    return;
  }
  if (!p.end) return say(run, n, "is not on the server, so `" + line.word + "` does nothing");
  if (line.word == "leave") {
    ge::gen3::client_disconnect(*p.end, int32_t(run.now_s * 1000));
    // His goodbye is past the line's reach once he is gone: what is on its way out goes now.
    bad_line_take(p.line.out, INT64_MAX, [&](const auto& to, std::span<const uint8_t> bytes) {
      ge::net::transport_send(p.socket, to, bytes.data(), bytes.size(), int64_t(run.now_s * 1e6));
    });
    say(run, n, "leaves");
    return let_go(run, n, p);
  }
  if (line.word == "vanish") {
    say(run, n, "vanishes");
    return let_go(run, n, p);
  }
  do_playing(run, n, p, line);
}

// The walk `to` a place, the turn, and the move they make.
template <class G>
void move(ScriptRun<G>& run, int n, ScriptPlayer<G>& p, double dt) {
  PlayHands& h = p.hands;
  auto& end = *p.end;
  const auto& newest = end.stream.newest;
  if (h.turning != 0) h.yaw = std::fmod(h.yaw + h.turning * dt, 360.0);
  if (h.walking && p.playing) {
    const double dx = h.to_x - double(newest.player.origin[0]);
    const double dy = h.to_y - double(newest.player.origin[1]);
    const double far = std::sqrt(dx * dx + dy * dy);
    if (far < h.best - 1) {
      h.best = far;
      h.best_s = run.now_s;
    }
    const bool there = far <= h.near, stuck = run.now_s - h.best_s > kStuckS;
    if (there || stuck) {
      say(run, n, there ? "is there" : "gets no nearer, " + whole(far) + " units away");
      h.walking = false;
      h.forward = h.side = 0;
    } else {
      h.yaw = degrees_of(ge::core::libm::atan2(dy, dx));
      h.aimed = true;
      h.forward = 1;
      h.side = 0;
    }
  }
  const auto now_ms = int32_t(run.now_s * 1000);
  if (end.stage < ge::gen3::ClientStage::primed || now_ms - p.move_ms < kMoveGapMs) return;
  p.move_ms = now_ms;
  typename G::End::Command cmd = {};
  // The server's clock as this player knows it, never back.
  p.move_time = std::max(p.move_time, newest.server_time + (now_ms - p.snapshot_ms));
  cmd.server_time = p.move_time;
  if (h.aimed) {
    cmd.angles[0] = (turn_of(h.pitch) - newest.player.delta_angles[0]) & 0xffff;
    cmd.angles[1] = (turn_of(h.yaw) - newest.player.delta_angles[1]) & 0xffff;
  }
  cmd.forward_move = int8_t(std::lround(h.forward * 127));
  cmd.right_move = int8_t(std::lround(h.side * 127));
  G::hands(h, run.now_s, end.stream, cmd);
  ge::gen3::client_move(end, cmd, now_ms);
}

template <class G>
void hear(ScriptRun<G>& run, ScriptPlayer<G>& p) {
  const auto now_us = int64_t(run.now_s * 1e6);
  const auto now_ms = int32_t(run.now_s * 1000);
  uint8_t buffer[ge::gen3::kMaxPacket + 64];
  ge::net::Address from;
  for (int size;
       (size = ge::net::transport_receive(p.socket, buffer, sizeof buffer, from, now_us)) >= 0;) {
    const std::span<const uint8_t> bytes(buffer, size_t(size));
    if (run.options.worse)
      bad_line_put(p.line, p.line.in, from, bytes, now_us);
    else
      ge::gen3::client_receive(*p.end, from, bytes, now_ms);
  }
  bad_line_take(p.line.in, now_us, [&](const auto& other, std::span<const uint8_t> bytes) {
    ge::gen3::client_receive(*p.end, other, bytes, now_ms);
  });
}

}  // namespace play_detail

// The run made ready: nobody is on the server until the script says so. `run` stays where it is.
template <class G>
void play_begin(ScriptRun<G>& run, PlayOptions options, std::vector<PlayLine> script) {
  run.options = std::move(options);
  run.script = std::move(script);
  int most = 0;
  for (const PlayLine& line : run.script) most = std::max(most, line.player);
  run.players = std::vector<ScriptPlayer<G>>(size_t(most));
  for (int n = 1; n <= most; n++) {
    std::string& info = run.players[size_t(n) - 1].info;
    info = G::info();
    ge::gen3::packet_info_set(info, "name", run.options.name + std::to_string(n));
  }
}

// Every player `now_s` seconds after the start. True while a line is still to come.
template <class G>
bool play_step(ScriptRun<G>& run, double now_s) {
  using namespace play_detail;  // NOLINT(google-build-using-namespace)
  const double dt = now_s - run.now_s;
  run.now_s = now_s;
  for (size_t i = 0; i < run.players.size(); i++) {
    ScriptPlayer<G>& p = run.players[i];
    if (!p.end) continue;
    hear(run, p);
    ge::gen3::client_frame(*p.end, int32_t(now_s * 1000));
    take_events(run, int(i) + 1, p);
  }
  for (; run.next < run.script.size() && run.script[run.next].at_s <= now_s; run.next++)
    do_line(run, run.script[run.next]);
  for (size_t i = 0; i < run.players.size(); i++) {
    ScriptPlayer<G>& p = run.players[i];
    if (!p.end) continue;
    move(run, int(i) + 1, p, dt);
    if (p.playing && p.ahead.step(*p.end, dt)) p.totals.foreseen++;
    bad_line_take(
        p.line.out, int64_t(now_s * 1e6), [&](const auto& to, std::span<const uint8_t> bytes) {
          ge::net::transport_send(p.socket, to, bytes.data(), bytes.size(), int64_t(now_s * 1e6));
        });
  }
  return run.next < run.script.size();
}

// Whoever is still on the server says goodbye, and each player's last line is what he saw in all.
template <class G>
void play_end(ScriptRun<G>& run) {
  using namespace play_detail;  // NOLINT(google-build-using-namespace)
  for (size_t i = 0; i < run.players.size(); i++) {
    const int n = int(i) + 1;
    ScriptPlayer<G>& p = run.players[i];
    if (p.end) do_line(run, {run.now_s, n, "leave", ""});
    const PlayTotals& t = p.totals;
    std::string line = "in all " + std::to_string(t.snapshots) + " snapshots, " +
                       std::to_string(t.snapshots - t.deltas) + " whole, " +
                       std::to_string(t.thrown) + " thrown away; walked " + whole(t.walked) +
                       " units; ";
    line += t.answers == 0 ? "foresaw nothing"
                           : std::to_string(t.misses) + " of " + std::to_string(t.answers) +
                                 " steps foreseen wrong, by " +
                                 ge::core::num::to_fixed(t.worst_miss, 1) + " units at most";
    if (run.options.worse)
      line += "; the line lost " + std::to_string(t.line_lost) + " of " +
              std::to_string(t.line_sent) + " and doubled " + std::to_string(t.line_twice);
    say(run, n, line);
  }
}

// The facts as the text a script's two runs are compared by.
inline std::string transcript(const std::vector<PlayFact>& facts) {
  std::string out;
  for (const PlayFact& f : facts) {
    std::string at = ge::core::num::to_fixed(f.at_s, 3);
    at.insert(0, at.size() < 8 ? 8 - at.size() : 0, ' ');
    out += at + " p" + std::to_string(f.player) + " " + f.text + "\n";
  }
  return out;
}

}  // namespace shooters_edge::labs
