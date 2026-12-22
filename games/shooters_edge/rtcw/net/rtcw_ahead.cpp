// ge:summary Either release's own move in the run ahead: the body through the snapshot's solids
// ge:keywords rtcw run-ahead prediction capsule solids-trace mounted-gun
// ge:skill net shooter
// ge:test tests/rtcw_remote_test.cpp
#include "shooters_edge/rtcw/net/rtcw_ahead.hpp"

#include "shooters_edge/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/rtcw/server/rtcw_script_mover.hpp"

namespace shooters_edge::net {

namespace gc = ge::classic;
using ge::shooter::Vec3f;

namespace {

template <RtcwRelease kRelease>
gc::RtcwTrace swept(void* ctx, Vec3f start, Vec3f mins, Vec3f maxs, Vec3f end, int32_t pass,
                    int32_t mask) {
  constexpr bool kCapsule = kRelease == RtcwRelease::kSingle;
  const server::RtcwTrace t = ge::gen3::solids_trace(*static_cast<const RtcwSolids<kRelease>*>(ctx),
                                                     start, mins, maxs, end, pass, mask, kCapsule);
  return {.all_solid = t.all_solid,
          .start_solid = t.start_solid,
          .fraction = t.fraction,
          .end = t.end,
          .normal = t.normal,
          .surface_flags = t.surface_flags,
          .contents = t.contents,
          .entity = t.entity};
}

template <RtcwRelease kRelease>
int32_t stands_in(void* ctx, Vec3f point, int32_t pass) {
  return ge::gen3::solids_contents(*static_cast<const RtcwSolids<kRelease>*>(ctx), point, pass);
}

// The middle throw, always: what the hands roll for is the server's.
int32_t even_dice(void* /*ctx*/) { return 0x3fff; }

constexpr int32_t kTeamKept = 3, kWatcher = 3;  // the kept value that is the team, and its number

// Bodies lying about stop neither the dead nor those who watch.
int32_t stopped_by(const gc::RtcwPlayerState& ps) {
  const bool passes = ps.move_type == gc::kRtcwMoveDead || ps.persistant[kTeamKept] == kWatcher ||
                      (ps.move_flags & gc::kRtcwFlagLimbo) != 0;
  return passes ? gc::kRtcwMaskDeadSolid : gc::kRtcwMaskPlayerSolid;
}

}  // namespace

template <RtcwRelease kRelease>
ge::gen3::Path RtcwAheadGame<kRelease>::place_path(const gc::RtcwEntityState& e) {
  return server::rtcw_kit_path(e.pos);
}
template <RtcwRelease kRelease>
ge::gen3::Path RtcwAheadGame<kRelease>::turn_path(const gc::RtcwEntityState& e) {
  return server::rtcw_kit_path(e.apos);
}

template <RtcwRelease kRelease>
bool RtcwAheadGame<kRelease>::ready(const Ahead& p) {
  return p.solids != nullptr && p.solids->map.sweep != nullptr;
}

template <RtcwRelease kRelease>
bool RtcwAheadGame<kRelease>::runs_on(const PlayerState& ps) {
  const bool at_gun = ps.persistant[gc::rtcw_player_look(kRelease).gun_kept] != 0 ||
                      (ps.entity_flags & gc::kRtcwFlagMountedGun) != 0;
  return !at_gun && (ps.move_flags & (gc::kRtcwFlagFollow | gc::kRtcwFlagIgnoreInput)) == 0 &&
         ps.move_type != gc::kRtcwMoveIntermission && ps.move_type != gc::kRtcwMoveFreeze;
}

template <RtcwRelease kRelease>
void RtcwAheadGame<kRelease>::move(Ahead& p, const End& /*end*/, const Snap& /*snap*/,
                                   PlayerState& ps, Beside& keep, const RtcwCommand& command) {
  gc::RtcwMove m;
  m.cmd = command;
  m.dice = {nullptr, even_dice};
  m.fixed_msec = p.fixed_ms;
  m.no_footsteps = p.silent;
  m.no_weapon_clips = p.no_clips;
  if (kRelease == RtcwRelease::kMulti) {
    m.trace_mask = stopped_by(ps);
    m.auto_reload = p.reloads;
  }
  const gc::RtcwWorld world{p.solids, swept<kRelease>, stands_in<kRelease>};
  gc::rtcw_move(ps, keep, m, world, p.rules);
}

template struct RtcwAheadGame<RtcwRelease::kSingle>;
template struct RtcwAheadGame<RtcwRelease::kMulti>;

}  // namespace shooters_edge::net
