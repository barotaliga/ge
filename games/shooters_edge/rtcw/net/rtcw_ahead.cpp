// ge:summary Either release's own move in the run ahead: the body through the snapshot's solids
// ge:keywords rtcw run-ahead prediction capsule solids-trace mounted-gun
// ge:skill net shooter
// ge:test tests/rtcw_remote_test.cpp
#include "shooters_edge/rtcw/net/rtcw_ahead.hpp"

#include <algorithm>
#include <cmath>

#include "shooters_edge/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_pickup.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/rtcw/defs/rtcw_numbers.hpp"
#include "shooters_edge/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_items.hpp"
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

// Whether a guess may take `item` at all: what is read or used by hand waits for the server, and so
// does the objective of the player's own side.
bool guessed(const gc::RtcwSpItem& item, const gc::RtcwPlayerState& ps) {
  constexpr int32_t kAxis = 1, kAllies = 2;
  switch (item.kind) {
    case gc::kRtcwItemHoldable:
      return item.tag < gc::kRtcwHoldBook1 || item.tag > gc::kRtcwHoldBook3;
    case gc::kRtcwItemClipboard:
    case gc::kRtcwItemTreasure:
      return false;
    case gc::kRtcwItemTeam: {
      const int32_t team = ps.persistant[kTeamKept];
      return (team != kAxis || item.tag != gc::kRtcwMpPowerRedflag) &&
             (team != kAllies || item.tag != gc::kRtcwMpPowerBlueflag);
    }
    default:
      return true;
  }
}

// A gun is in hand's reach at once, with a round so that the change to it is allowed.
void armed_with(gc::RtcwPlayerState& ps, int32_t weapon) {
  const auto held = [&ps](int32_t w) {
    ps.weapons[w / 32] = int32_t(uint32_t(ps.weapons[w / 32]) | 1U << (w % 32));
  };
  held(weapon);
  if (weapon == gc::kRtcwMpWeaponSnooperscope) held(gc::kRtcwMpWeaponGarand);
  if (weapon == gc::kRtcwMpWeaponGarand) held(gc::kRtcwMpWeaponSnooperscope);
  int32_t& rounds = ps.ammo[gc::rtcw_mp_weapon(weapon).ammo_of];
  rounds = std::max(rounds, 1);
}

bool walked_over(const gc::RtcwPlayerState& ps, const gc::RtcwEntityState& e, int32_t at_ms) {
  constexpr float kReach = 36;
  float at[3];
  server::rtcw_path_at(e.pos, at_ms, at);
  return std::abs(ps.origin[0] - at[0]) <= kReach && std::abs(ps.origin[1] - at[1]) <= kReach &&
         std::abs(ps.origin[2] - at[2]) <= kReach;
}

using MatchGame = RtcwAheadGame<RtcwRelease::kMulti>;

// The things the player stands on after a move, taken as the server will take them.
void take_items(RtcwAhead<RtcwRelease::kMulti>& p, const MatchGame::End& end,
                const MatchGame::Snap& snap, gc::RtcwPlayerState& ps, int32_t at_ms) {
  if (ps.stats[gc::kRtcwStatHealth] <= 0 || ps.move_type != gc::kRtcwMoveNormal) return;
  const auto items = gc::rtcw_mp_items();
  const int32_t type = gc::rtcw_mp_type(server::kRtcwTypeItem);
  for (int32_t n = 0; n < snap.entity_count; ++n) {
    const gc::RtcwEntityState& e = end.stream.entity(snap, n);
    if (e.type != type || (e.flags & gc::kRtcwFlagNoDraw) != 0) continue;
    if (e.model < 1 || size_t(e.model) >= items.size() || !walked_over(ps, e, at_ms)) continue;
    if (std::ranges::find(p.taken, e.number) != p.taken.end()) continue;
    const gc::RtcwSpItem& item = items[size_t(e.model)];
    const gc::RtcwMpOffer offer{
        .item = &item, .helpings = e.density, .let_go = e.other_entity2 != 0, .now = at_ms};
    if (!guessed(item, ps) || !gc::rtcw_mp_wants(offer, ps)) continue;
    p.taken.push_back(e.number);
    gc::rtcw_add_event(ps, gc::rtcw_mp_event(server::kRtcwSpEventPickup), e.model);
    if (item.kind == gc::kRtcwItemWeapon && item.tag != gc::kRtcwMpWeaponAmmo)
      armed_with(ps, item.tag);
  }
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
void RtcwAheadGame<kRelease>::move(Ahead& p, const End& end, const Snap& snap, PlayerState& ps,
                                   Beside& keep, const RtcwCommand& command) {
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
  if constexpr (kRelease == RtcwRelease::kMulti)
    if (p.items) take_items(p, end, snap, ps, command.server_time);
}

template struct RtcwAheadGame<RtcwRelease::kSingle>;
template struct RtcwAheadGame<RtcwRelease::kMulti>;

}  // namespace shooters_edge::net
