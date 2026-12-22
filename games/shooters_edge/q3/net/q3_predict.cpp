// The move Quake III Arena's player is run ahead by, and what the body touches after it
// (q3_predict.hpp).
//
// ge:summary Quake III Arena's own move in the run ahead: items taken and pads launching after it
// ge:keywords q3 prediction pickup-run-ahead jump-pad touch
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_predict_test.cpp
#include "shooters_edge/q3/net/q3_predict.hpp"

#include <algorithm>

#include "shooters_edge/q3/defs/q3_body.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/defs/q3_trajectory.hpp"

namespace shooters_edge::net {

namespace gc = ge::classic;
using ge::shooter::Vec3f;

namespace {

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

}  // namespace

bool Q3AheadGame::ready(const Q3Predict& p) { return p.world.trace != nullptr; }

bool Q3AheadGame::runs_on(const gc::Q3PlayerState& ps) {
  return (ps.move_flags & gc::kQ3MfFollow) == 0 && ps.move_type != gc::kQ3MoveIntermission;
}

void Q3AheadGame::move(Q3Predict& p, const Q3ClientEnd& end, const Q3Snapshot& snap,
                       gc::Q3PlayerState& ps, Beside& /*beside*/, const Q3Command& cmd) {
  gc::Q3Move move;
  move.cmd = cmd;
  move.fixed_msec = p.fixed_msec;
  move.no_footsteps = p.no_footsteps;
  move.worn = p.worn;
  move.feel = p.feel;
  move.collision = p.collision;
  move.body = p.body;
  gc::q3_move(ps, move, p.world);
  if (p.items) touch_items(p, end.stream, snap, ps, move.cmd.server_time);
  touch_pads(p, end.stream, snap, ps, move.mins, move.maxs);
}

bool q3_predict_step(Q3Predict& p, const Q3ClientEnd& end, double dt, Vec3f& drawn) {
  p.taken.clear();
  return ge::gen3::run_ahead_step<Q3AheadGame>(p, end, dt, drawn);
}

}  // namespace shooters_edge::net
