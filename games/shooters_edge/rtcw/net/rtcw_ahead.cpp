// ge:summary The campaign's own move in the run ahead: the capsule through the snapshot's solids
// ge:keywords rtcw run-ahead prediction capsule solids-trace mounted-gun
// ge:skill net shooter
// ge:test tests/rtcw_remote_test.cpp
#include "shooters_edge/rtcw/net/rtcw_ahead.hpp"

#include "shooters_edge/rtcw/defs/rtcw_move_scenarios.hpp"
#include "shooters_edge/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/rtcw/server/rtcw_script_mover.hpp"

namespace shooters_edge::net {

namespace gc = ge::classic;
using ge::shooter::Vec3f;

namespace {

gc::RtcwTrace swept(void* ctx, Vec3f start, Vec3f mins, Vec3f maxs, Vec3f end, int32_t pass,
                    int32_t mask) {
  const server::RtcwTrace t = ge::gen3::solids_trace(*static_cast<const RtcwSolids*>(ctx), start,
                                                     mins, maxs, end, pass, mask, true);
  return {.all_solid = t.all_solid,
          .start_solid = t.start_solid,
          .fraction = t.fraction,
          .end = t.end,
          .normal = t.normal,
          .surface_flags = t.surface_flags,
          .contents = t.contents,
          .entity = t.entity};
}

int32_t stands_in(void* ctx, Vec3f point, int32_t pass) {
  return ge::gen3::solids_contents(*static_cast<const RtcwSolids*>(ctx), point, pass);
}

// The middle throw, always: what the hands roll for is the server's.
int32_t even_dice(void* /*ctx*/) { return 0x3fff; }

}  // namespace

ge::gen3::Path RtcwAheadGame::place_path(const gc::RtcwEntityState& e) {
  return server::rtcw_kit_path(e.pos);
}
ge::gen3::Path RtcwAheadGame::turn_path(const gc::RtcwEntityState& e) {
  return server::rtcw_kit_path(e.apos);
}

bool RtcwAheadGame::ready(const RtcwAhead& p) {
  return p.solids != nullptr && p.solids->map.sweep != nullptr;
}

bool RtcwAheadGame::runs_on(const PlayerState& ps) {
  const bool at_gun = ps.persistant[gc::rtcw_player_look(gc::RtcwRelease::kSingle).gun_kept] != 0 ||
                      (ps.entity_flags & gc::kRtcwFlagMountedGun) != 0;
  return !at_gun && (ps.move_flags & (gc::kRtcwFlagFollow | gc::kRtcwFlagIgnoreInput)) == 0 &&
         ps.move_type != gc::kRtcwMoveIntermission && ps.move_type != gc::kRtcwMoveFreeze;
}

void RtcwAheadGame::move(RtcwAhead& p, const RtcwSpClientEnd& /*end*/, const Snap& /*snap*/,
                         PlayerState& ps, Beside& keep, const RtcwCommand& command) {
  gc::RtcwMove m;
  m.cmd = command;
  m.dice = {nullptr, even_dice};
  const gc::RtcwWorld world{p.solids, swept, stands_in};
  gc::rtcw_move(ps, keep, m, world, gc::rtcw_move_rules(gc::RtcwRelease::kSingle));
}

}  // namespace shooters_edge::net
