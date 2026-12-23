// THE PLAYER RUN AHEAD of the server. A snapshot shows the player as the server left it after
// the last move it ran: a round trip old by the time it is drawn. The client end still holds
// every move it sent, so the player is run on from the newest snapshot through the moves the
// server has not answered, on the very move the server runs over the same world. With both sides
// on the same floats the answer, when it comes, is the one already drawn.
//
// THE GAME hands in `G` (all static), and its own record `P` made from `RunAhead<G>`:
//   using PlayerState          the snapshot's player
//   using Beside               what its move keeps outside that state (`NoBeside`: nothing)
//   using Trace                its trace, as its space's (gen3/space.hpp)
//   kEntityNone, kEntityWorld, kSolidBrushModel, kPutMark (the bit of `entity_flags` the server
//                              flips when it puts the player somewhere at once)
//   place_path(e), turn_path(e)   an entity's paths (gen3/path.hpp), for the solids
//   ready(p)                   the level is there to move in
//   player_of(stream)          (when it has one) the newest snapshot's player with its numbers
//                              where the game's move reads them, for a server that sends others
//   runs_on(player)            a client may run on from this player (not followed, not at an
//                              intermission)
//   move(p, end, snap, ps, beside, cmd)   one move run, then what the body touches after it
// The state is read by the kit's own names (`command_time`, `origin`, `ground_entity`,
// `entity_flags`, `event_sequence`, `events`, `event_parms`), a command by `server_time`.
//
// WHAT A MOVE KEEPS BESIDE THE STATE is never sent, so each guess keeps a copy: a replay starts
// from the copy made with the move the snapshot answers, or from the last one found.
//
// WHEN THE ANSWER DIFFERS (a MISS: a hit, another player in the way) the new guess is taken at
// once and the jump is glided away over `error_decay_ms`; a miss inside a glide adds to what is
// left of it. A player the server PUT somewhere (a teleporter, a fresh start) is there at once:
// the guesses and the glide are dropped.
//
// ONE ANSWER IS WEIGHED ONCE. A server may stop a player's clock while its snapshots go on (a
// round's end standing still): a snapshot whose player has run no move since the last one says
// nothing new of any guess, so it is no miss, whatever place it shows him at.
//
// WHAT IS IN THE WAY: the level and, off the newest snapshot, every entity the server marked
// solid (`SolidWorld`): a door, a lift or any brush model where its path has it at the snapshot's
// time, and another player or thing as the box its state packs. The player itself is left out.
// A LIFT CARRIES a player who stands on it by as far as its path goes on to the move's time, and
// its answer is taken with nothing glided: the server moves a lift once a frame of its own.
//
// NOT RUN AHEAD: a player `runs_on` refuses, the switch `off`, or more unanswered moves than the
// end holds (the oldest are gone): the snapshot is drawn as it is, `predicted` false.
//
// EVENTS the move raises are handed out the first time their sequence number is reached and never
// again, however often the move is replayed; a miss does not replay the ones already heard.
//
// ge:summary A client's own player run ahead of the server: unanswered moves replayed, misses
// ge:summary glided away, the snapshot's solids in the way, a lift that carries, events once
// ge:keywords run-ahead prediction predict replay unanswered-moves miss smoothing correction
// ge:keywords run_ahead_step run_ahead_take taken items-walked-over
// ge:keywords solid_world solids_from solid_carries packed-box beside-state events
// ge:skill gen3 net shooter
// ge:test tests/gen3_run_ahead_test.cpp
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <vector>

#include "gen3/client_end.hpp"
#include "gen3/path.hpp"
#include "gen3/space.hpp"
#include "shooter/predict.hpp"

namespace ge::gen3 {

struct NoBeside {};

// One thing in the way.
struct RunSolid {
  int32_t number = 0;    // the entity
  bool brushes = false;  // a brush model of the map (`model`), else a box
  int32_t model = 0;
  sh::Vec3f origin, angles;  // where it stands at the snapshot's time
  sh::Vec3f mins, maxs;      // a box's, about its origin
  Path path{};               // a brush model's, to say where it goes on to
};

// The level and what stands in it; `map` must be set before a trace.
template <class G>
struct SolidWorld {
  Collide<typename G::Trace> map;
  std::vector<RunSolid> solids;
};

// The box through the level, then each solid but `pass`: the nearest hit kept, a start inside one
// kept whatever follows. `capsule`: the box stands for its capsule against brushes (the map's
// `sweep_capsule`); a box in the way is met as a box.
template <class G>
typename G::Trace solids_trace(const SolidWorld<G>& w, sh::Vec3f start, sh::Vec3f mins,
                               sh::Vec3f maxs, sh::Vec3f end, int32_t pass, int32_t mask,
                               bool capsule = false) {
  using Trace = typename G::Trace;
  const auto& map = w.map;
  const auto through = capsule && map.sweep_capsule != nullptr ? map.sweep_capsule : map.sweep;
  Trace best = through(map.ctx, start, end, mins, maxs, 0, {}, {}, mask);
  best.entity = best.fraction != 1.0f ? G::kEntityWorld : G::kEntityNone;
  if (best.fraction == 0) return best;
  for (const RunSolid& s : w.solids) {
    if (s.number == pass) continue;
    Trace hit =
        s.brushes ? through(map.ctx, start, end, mins, maxs, s.model, s.origin, s.angles, mask)
                  : map.sweep_box(map.ctx, start, end, mins, maxs, s.mins, s.maxs, s.origin, mask);
    if (hit.all_solid) {
      best.all_solid = true;
      break;
    }
    best.start_solid = best.start_solid || hit.start_solid;
    if (hit.fraction >= best.fraction) continue;
    hit.start_solid = hit.start_solid || best.start_solid;
    hit.entity = s.number;
    best = hit;
  }
  return best;
}

template <class G>
int32_t solids_contents(const SolidWorld<G>& w, sh::Vec3f point, int32_t pass) {
  const auto& map = w.map;
  int32_t all = map.contents(map.ctx, point, 0, {}, {});
  for (const RunSolid& s : w.solids) {
    if (s.number == pass) continue;
    all |= s.brushes ? map.contents(map.ctx, point, s.model, s.origin, s.angles)
                     : map.box_contents(map.ctx, point, s.mins, s.maxs, s.origin);
  }
  return all;
}

// How far the brush model `number` goes on from where the snapshot has it by `at_ms` (a lift's
// rise under a player who stands on it); nothing for a box or an entity not held.
template <class G>
sh::Vec3f solid_carries(const SolidWorld<G>& w, int32_t number, int32_t at_ms) {
  for (const RunSolid& s : w.solids)
    if (s.number == number && s.brushes) return path_at(s.path, at_ms) - s.origin;
  return {};
}

// Whether `number` is a brush model on its way somewhere.
template <class G>
bool solid_moves(const SolidWorld<G>& w, int32_t number) {
  for (const RunSolid& s : w.solids)
    if (s.number == number && s.brushes) return s.path.kind != PathKind::still;
  return false;
}

// `out` as `snap` of `stream` has it, the entity `self` left out. The number kept.
template <class G, class Stream, class Snap>
int solids_from(const Stream& stream, const Snap& snap, int32_t self, std::vector<RunSolid>& out) {
  out.clear();
  if (!snap.valid) return 0;
  for (int i = 0; i < snap.entity_count; i++) {
    const auto& e = stream.entity(snap, i);
    if (e.solid == 0 || e.number == self) continue;
    RunSolid s;
    s.number = e.number;
    s.path = G::place_path(e);
    s.origin = path_at(s.path, snap.server_time);
    if (e.solid == G::kSolidBrushModel) {
      s.brushes = true;
      s.model = e.model;
      s.angles = path_at(G::turn_path(e), snap.server_time);
    } else {
      const auto half = float(e.solid & 255);
      s.mins = {-half, -half, -float((e.solid >> 8) & 255)};
      s.maxs = {half, half, float((e.solid >> 16) & 255) - 32.0f};
    }
    out.push_back(s);
  }
  return int(out.size());
}

// THINGS WALKED OVER, taken in the guess. The game says which (`G::takes(p, e, ps, at_ms)`: the
// entity is a thing to take, the body is over it and the rules let it have one) and what a taking
// does to the guess (`G::took(p, e, ps)`: its pickup event, a weapon put in hand). Each once a
// step, kept in `p.taken` so the drawing leaves it out until a snapshot says. Called from
// `G::move`, after the move, with the command's time.
template <class G, class P, class Stream, class Snap, class PlayerState>
void run_ahead_take(P& p, const Stream& stream, const Snap& snap, PlayerState& ps, int32_t at_ms) {
  for (int i = 0; i < snap.entity_count; i++) {
    const auto& e = stream.entity(snap, i);
    if (std::find(p.taken.begin(), p.taken.end(), e.number) != p.taken.end()) continue;
    if (!G::takes(p, e, ps, at_ms)) continue;
    p.taken.push_back(e.number);
    G::took(p, e, ps);
  }
}

struct RunEvent {
  int32_t event = 0, parm = 0;
};

template <class G>
struct RunAhead {
  using Beside = typename G::Beside;

  // Set: filled off each new snapshot with the doors, lifts and other players in the way; a lift
  // stood on carries the guess with it.
  SolidWorld<G>* solids = nullptr;
  bool off = false;  // draw the server's state (the game's own "no prediction" switch)

  // A miss is glided away over `error_decay_ms` of drawing (the game's own setting; 0: none, the
  // answer drawn at once): the error drawn shrinks in a straight line from all of it at the miss
  // to none. `smooth.correction` holds the part drawn this frame; `clock_ms` is the drawing's own
  // clock.
  sh::Smoothing smooth;
  int32_t error_decay_ms = 100;
  sh::Vec3f error;
  double error_ms = 0, clock_ms = 0;

  typename G::PlayerState state = {};  // the newest guess (the snapshot's when not predicted)
  Beside beside{};                     // what the move keeps outside it, after the same moves
  Beside answered{};                   // and as it was after the move the snapshot answers
  bool predicted = false;              // the last step ran moves on from the snapshot
  int replayed = 0;                    // how many
  int32_t base_message = -1;           // the snapshot the last step started from
  std::vector<RunEvent> events;        // raised by the last step, each handed out once
  int32_t events_heard = 0;            // the event sequence handed out so far
  std::vector<int32_t> taken;          // the things the last step's guess took (run_ahead_take)

  // Where each move's guess ended, by the move's time, to hold the server's answer against.
  struct Guess {
    int32_t server_time = 0;
    sh::Vec3f origin;
    Beside beside{};
  };
  std::array<Guess, kMovesHeld> guesses = {};
  int64_t answers = 0;   // snapshots whose player could be held against a guess
  int64_t misses = 0;    // of those, how many differed
  float miss_units = 0;  // the last miss's size
  float worst_miss = 0;
  int32_t weighed_time = 0;  // the player's clock in the last snapshot (0: none seen)
  int32_t put_mark = -1;     // the put mark in the last snapshot (-1: none seen)
  int64_t puts = 0;          // how many times it flipped
};

namespace run_ahead_detail {

inline constexpr float kMissUnits = 0.1f;  // an answer this far from its guess is a miss

template <class PlayerState>
sh::Vec3f place(const PlayerState& ps) {
  return {ps.origin[0], ps.origin[1], ps.origin[2]};
}

// The share of the last miss's error still drawn: all of it at the miss, none once the glide's
// time has passed (or with no glide at all).
template <class G>
double left_of_glide(const RunAhead<G>& p) {
  if (p.error_decay_ms <= 0) return 0;
  return std::clamp((p.error_decay_ms - (p.clock_ms - p.error_ms)) / p.error_decay_ms, 0.0, 1.0);
}

// The answer in hand: the guess it is held against, what the move kept beside it, the miss.
// `puts_down`: the server put the player here. `rode`: a lift had him, whose answer is taken.
// `moved_on`: he ran a move since the last snapshot; if not, a difference is no miss.
template <class G, class PlayerState>
void answered(RunAhead<G>& p, const PlayerState& player, bool puts_down, bool rode, bool moved_on) {
  for (const auto& g : p.guesses) {
    if (g.server_time != player.command_time || g.server_time == 0) continue;
    p.answered = g.beside;
    if (puts_down || rode) break;
    p.answers++;
    const sh::Vec3f off = g.origin - place(player);
    const float far = std::sqrt(off.x * off.x + off.y * off.y + off.z * off.z);
    if (moved_on && far > kMissUnits) {
      p.misses++;
      p.miss_units = far;
      p.worst_miss = std::max(p.worst_miss, far);
      // The moves after the answered one carry the same error on: the drawing starts from where
      // the guess was and glides to the answer.
      if (!p.smooth.off) {
        p.error = p.error * float(left_of_glide(p)) + off;
        p.error_ms = p.clock_ms;
      }
    }
    break;
  }
}

}  // namespace run_ahead_detail

// One drawn frame, `dt` seconds after the last: `p.state` is the player to draw and `drawn` its
// origin with the correction still being glided away. False while there is no snapshot to draw at
// all. `end` is the game's `ClientEnd`.
template <class G, class P, class End>
bool run_ahead_step(P& p, const End& end, double dt, sh::Vec3f& drawn) {
  using run_ahead_detail::place;
  p.events.clear();
  p.taken.clear();
  p.replayed = 0;
  p.predicted = false;
  const auto& snap = end.stream.newest;
  if (!snap.valid || end.stage < ClientStage::primed) return false;
  p.clock_ms += dt * 1000.0;
  const bool fresh = snap.message != p.base_message;

  if (fresh) {
    const int32_t mark = snap.player.entity_flags & G::kPutMark;
    const bool put = p.put_mark >= 0 && mark != p.put_mark;
    p.put_mark = mark;
    if (p.solids != nullptr) solids_from<G>(end.stream, snap, snap.player.client, p.solids->solids);
    const bool rode = p.solids != nullptr && solid_moves(*p.solids, snap.player.ground_entity);
    if (put || rode) p.error = {};
    const bool moved_on = snap.player.command_time != p.weighed_time;
    p.weighed_time = snap.player.command_time;
    if (p.base_message >= 0) run_ahead_detail::answered<G>(p, snap.player, put, rode, moved_on);
    if (put) {
      p.puts++;
      for (auto& g : p.guesses) g = {};
    }
    p.base_message = snap.message;
  }

  auto ps = snap.player;
  if constexpr (requires { G::player_of(end.stream); }) ps = G::player_of(end.stream);
  auto beside = p.answered;
  sh::Vec3f lifted;  // how far a lift stood on has gone on from where the snapshot has it
  if (!p.off && G::ready(p) && G::runs_on(ps)) {
    // The moves the server has not run, oldest first; all of them must still be held.
    const int32_t held = std::min<int32_t>(end.move_number, kMovesHeld);
    const auto slot = [&](int32_t i) {
      return size_t((end.move_number - held + 1 + i) & (kMovesHeld - 1));
    };
    int32_t first = 0;
    while (first < held && end.moves[slot(first)].server_time <= ps.command_time) first++;
    const bool oldest_gone = first == 0 && held == kMovesHeld;
    for (int32_t i = first; i < held && !oldest_gone; i++) {
      const auto& cmd = end.moves[slot(i)];
      G::move(p, end, snap, ps, beside, cmd);
      if (p.solids != nullptr) lifted = solid_carries(*p.solids, ps.ground_entity, cmd.server_time);
      p.guesses[slot(i)] = {cmd.server_time, place(ps) + lifted, beside};
      p.replayed++;
    }
    p.predicted = !oldest_gone;
  }

  // The events past the last one handed out; at most as many as the state still holds.
  constexpr auto kHeld = int32_t(std::size(decltype(ps.events){}));
  for (int32_t n = std::max(p.events_heard, ps.event_sequence - kHeld); n < ps.event_sequence; n++)
    p.events.push_back({ps.events[n & (kHeld - 1)], ps.event_parms[n & (kHeld - 1)]});
  p.events_heard = std::max(p.events_heard, ps.event_sequence);

  p.state = ps;
  p.beside = beside;
  p.smooth.correction = p.error * float(run_ahead_detail::left_of_glide<G>(p));
  drawn = sh::smoothed(p.smooth, place(ps) + lifted);
  return true;
}

}  // namespace ge::gen3
