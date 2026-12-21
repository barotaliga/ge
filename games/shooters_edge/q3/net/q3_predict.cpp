// The replay, the miss and the events of Quake III Arena's prediction (q3_predict.hpp).
//
// ge:summary Quake III Arena's prediction step: replay, answer held against guess, events once
// ge:keywords q3 prediction replay miss guess smoothing events
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_predict_test.cpp
#include "shooters_edge/q3/net/q3_predict.hpp"

#include <algorithm>
#include <cmath>

#include "shooters_edge/q3/defs/q3_body.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/defs/q3_trajectory.hpp"

namespace shooters_edge::net {

namespace gc = ge::classic;
using ge::shooter::Vec3f;

namespace {

constexpr float kMissUnits = 0.1f;  // an answer this far from its guess is a miss

Vec3f place(const gc::Q3PlayerState& ps) { return {ps.origin[0], ps.origin[1], ps.origin[2]}; }

float apart(Vec3f a, Vec3f b) {
  const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
  return std::sqrt(x * x + y * y + z * z);
}

// Whether the server's state is one a client may run on from.
bool runs_on(const gc::Q3PlayerState& ps) {
  return (ps.move_flags & gc::kQ3MfFollow) == 0 && ps.move_type != gc::kQ3MoveIntermission;
}

// The items of `snap` the run ahead at `ps` touches at `at_ms` and may take, taken: the event
// raised, the entity kept in `p.taken`, a weapon put in hand.
void touch_items(Q3Predict& p, const Q3ServerStream& stream, const Q3Snapshot& snap,
                 gc::Q3PlayerState& ps, int32_t at_ms) {
  const auto items = gc::q3_items(true);
  for (int i = 0; i < snap.entity_count; i++) {
    const Q3EntityState& e = stream.entity(snap, i);
    if (e.type != gc::kQ3KindItem || (e.flags & gc::kQ3EfNoDraw) != 0) continue;
    if (e.model < 1 || size_t(e.model) >= items.size()) continue;
    if (std::find(p.taken.begin(), p.taken.end(), e.number) != p.taken.end()) continue;
    if (!gc::q3_touches_item(ps, gc::q3_at(e.pos, at_ms))) continue;
    if (!gc::q3_can_grab(p.game_type, e.model, e.model2 != 0, ps, 0, p.worn_items)) continue;
    const gc::Q3Item& item = items[size_t(e.model)];
    const int32_t team = ps.persistant[gc::kQ3PersTeam];
    const bool own_flag = p.game_type == gc::kQ3GameCaptureTheFlag &&
                          ((team == gc::kQ3TeamRed && item.tag == gc::kQ3PowerRedFlag) ||
                           (team == gc::kQ3TeamBlue && item.tag == gc::kQ3PowerBlueFlag));
    if (item.kind == gc::kQ3ItemTeam && own_flag) continue;
    gc::q3_add_event(ps, gc::kQ3EvItemPickup, e.model);
    p.taken.push_back(e.number);
    if (item.kind == gc::kQ3ItemWeapon) {  // in hand at once, so the switch to it can run ahead
      ps.stats[gc::kQ3StatWeapons] |= 1 << item.tag;
      if (ps.ammo[item.tag] == 0) ps.ammo[item.tag] = 1;
    }
  }
}

// The jump pads of `snap` the run ahead at `ps` stands in after a move (its box `mins`, `maxs`)
// launch it as they would on the server: the pad's velocity whole and its event once. A command
// that ends on no pad lets the last one go, so the next touch is a new launch.
void touch_pads(const Q3Predict& p, const Q3ServerStream& stream, const Q3Snapshot& snap,
                gc::Q3PlayerState& ps, Vec3f mins, Vec3f maxs) {
  if (p.solids == nullptr || p.solids->map.sweep == nullptr) return;
  if (ps.stats[gc::kQ3StatHealth] <= 0 || ps.move_type != gc::kQ3MoveNormal) return;
  const server::Q3Collide& map = p.solids->map;
  const Vec3f at{ps.origin[0], ps.origin[1], ps.origin[2]};
  for (int i = 0; i < snap.entity_count; i++) {
    const Q3EntityState& e = stream.entity(snap, i);
    if (e.type != gc::kQ3KindPushTrigger || e.solid != server::kQ3SolidBrushModel) continue;
    const gc::Q3Trace in =
        map.sweep(map.ctx, at, at, mins, maxs, e.model, gc::q3_at(e.pos, snap.server_time),
                  gc::q3_at(e.apos, snap.server_time), -1);
    if (in.start_solid)
      gc::q3_touch_jump_pad(ps, e.number, {e.origin2[0], e.origin2[1], e.origin2[2]});
  }
  if (ps.jumppad_frame != ps.move_frame_count) ps.jumppad_frame = 0, ps.jumppad_entity = 0;
}

// The share of the last miss's error still drawn: all of it at the miss, none once the glide's
// time has passed (or with no glide at all).
double left_of_glide(const Q3Predict& p) {
  if (p.error_decay_ms <= 0) return 0;
  return std::clamp((p.error_decay_ms - (p.clock_ms - p.error_ms)) / p.error_decay_ms, 0.0, 1.0);
}

// A guess the server answered elsewhere, by `off`: added to what is left of the glide before.
void missed(Q3Predict& p, Vec3f off) {
  p.error = p.error * float(left_of_glide(p)) + off;
  p.error_ms = p.clock_ms;
}

}  // namespace

bool q3_predict_step(Q3Predict& p, const Q3ClientEnd& end, double dt, Vec3f& drawn) {
  p.events.clear();
  p.taken.clear();
  p.replayed = 0;
  p.predicted = false;
  const Q3Snapshot& snap = end.stream.newest;
  if (!snap.valid || end.stage < Q3ClientStage::primed) return false;
  p.clock_ms += dt * 1000.0;
  const bool had = p.base_message >= 0;
  const bool fresh = snap.message != p.base_message;

  // The server put the player somewhere at once: the guesses made before it are of the old
  // place, and what was being glided away went with it.
  const int32_t mark = snap.player.entity_flags & gc::kQ3EfTeleportBit;
  const bool put = fresh && p.put_mark >= 0 && mark != p.put_mark;
  if (fresh) p.put_mark = mark;
  if (put) {
    p.puts++;
    p.error = {};
    for (Q3Predict::Guess& g : p.guesses) g = {};
  }

  // Carried by a lift the last snapshot had him on: its answer is taken as it comes.
  if (fresh && p.solids != nullptr)
    q3_solids_from(end.stream, snap, snap.player.client, p.solids->solids);
  const bool rode = p.solids != nullptr && q3_solid_moves(*p.solids, snap.player.ground_entity);
  if (fresh && rode) p.error = {};

  // A new snapshot answers one of the moves already guessed.
  if (fresh && had && !put && !rode) {
    for (const Q3Predict::Guess& g : p.guesses) {
      if (g.server_time != snap.player.command_time || g.server_time == 0) continue;
      p.answers++;
      const float off = apart(g.origin, place(snap.player));
      if (off > kMissUnits) {
        p.misses++;
        p.miss_units = off;
        p.worst_miss = std::max(p.worst_miss, off);
        // The moves after the answered one carry the same error on: the drawing starts from
        // where the guess was and glides to the answer.
        if (!p.smooth.off) missed(p, g.origin - place(snap.player));
      }
      break;
    }
  }
  p.base_message = snap.message;

  gc::Q3PlayerState ps = snap.player;
  // Where a lift stood on has gone on to by `at_ms`, from where the snapshot has it.
  const auto carried = [&](int32_t at_ms) {
    return p.solids != nullptr ? q3_solid_carries(*p.solids, ps.ground_entity, at_ms) : Vec3f{};
  };
  Vec3f lifted;
  if (!p.off && p.world.trace != nullptr && runs_on(ps)) {
    // The moves the server has not run, oldest first; all of them must still be held.
    const int32_t held = std::min<int32_t>(end.move_number, kQ3MovesHeld);
    int first = 0;
    while (
        first < held &&
        end.moves[size_t((end.move_number - held + 1 + first) & (kQ3MovesHeld - 1))].server_time <=
            ps.command_time)
      first++;
    const bool oldest_gone = first == 0 && held == kQ3MovesHeld;
    if (!oldest_gone) {
      for (int i = first; i < held; i++) {
        const int32_t number = end.move_number - held + 1 + i;
        gc::Q3Move move;
        move.cmd = end.moves[size_t(number & (kQ3MovesHeld - 1))];
        move.fixed_msec = p.fixed_msec;
        move.no_footsteps = p.no_footsteps;
        move.worn = p.worn;
        move.feel = p.feel;
        move.collision = p.collision;
        move.body = p.body;
        gc::q3_move(ps, move, p.world);
        if (p.items) touch_items(p, end.stream, snap, ps, move.cmd.server_time);
        touch_pads(p, end.stream, snap, ps, move.mins, move.maxs);
        lifted = carried(move.cmd.server_time);
        p.guesses[size_t(number & (kQ3MovesHeld - 1))] = {move.cmd.server_time, place(ps) + lifted};
        p.replayed++;
      }
      p.predicted = true;
    }
  }

  // The events past the last one handed out; at most the two the state still holds.
  const int32_t oldest = std::max(p.events_heard, ps.event_sequence - gc::kQ3MaxPlayerEvents);
  for (int32_t n = oldest; n < ps.event_sequence; n++) {
    const size_t at = size_t(n & (gc::kQ3MaxPlayerEvents - 1));
    p.events.push_back({ps.events[at], ps.event_parms[at]});
  }
  p.events_heard = std::max(p.events_heard, ps.event_sequence);

  p.state = ps;
  p.smooth.correction = p.error * float(left_of_glide(p));
  drawn = ge::shooter::smoothed(p.smooth, place(ps) + lifted);
  return true;
}

}  // namespace shooters_edge::net
