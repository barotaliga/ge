// ge:summary Either release's own move in the run ahead: the body through the snapshot's solids
// ge:keywords rtcw run-ahead prediction capsule solids-trace mounted-gun
// ge:skill net shooter
// ge:test tests/rtcw_remote_test.cpp
#include "shooters_edge/games/rtcw/net/rtcw_ahead.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

#include "gen3/oob.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_grounds.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_pickup.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_numbers.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script_mover.hpp"

namespace shooters_edge::net {

namespace gc = ge::classic;
using ge::shooter::Vec3f;

namespace {

template <RtcwRelease kRelease, bool kCapsule>
gc::RtcwTrace swept(void* ctx, Vec3f start, Vec3f mins, Vec3f maxs, Vec3f end, int32_t pass,
                    int32_t mask) {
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
bool RtcwAheadGame<kRelease>::takes(const Ahead& /*p*/, const gc::RtcwEntityState& e,
                                    const PlayerState& ps, int32_t at_ms) {
  const auto items = gc::rtcw_mp_items();
  if (e.type != gc::rtcw_mp_type(server::kRtcwTypeItem) || (e.flags & gc::kRtcwFlagNoDraw) != 0)
    return false;
  if (e.model < 1 || size_t(e.model) >= items.size() || !walked_over(ps, e, at_ms)) return false;
  const gc::RtcwSpItem& item = items[size_t(e.model)];
  const gc::RtcwMpOffer offer{
      .item = &item, .helpings = e.density, .let_go = e.other_entity2 != 0, .now = at_ms};
  return guessed(item, ps) && gc::rtcw_mp_wants(offer, ps);
}

template <RtcwRelease kRelease>
void RtcwAheadGame<kRelease>::took(Ahead& /*p*/, const gc::RtcwEntityState& e, PlayerState& ps) {
  gc::rtcw_add_event(ps, gc::rtcw_mp_event(server::kRtcwSpEventPickup), e.model);
  const gc::RtcwSpItem& item = gc::rtcw_mp_items()[size_t(e.model)];
  if (item.kind == gc::kRtcwItemWeapon && item.tag != gc::kRtcwMpWeaponAmmo)
    armed_with(ps, item.tag);
}

// The ground round an objective is marked by a brush the maps have as solid as a wall and the
// server lets everyone through: it is not in a guess's way either.
template <RtcwRelease kRelease>
void open_grounds(const typename RtcwAheadGame<kRelease>::End& end,
                  const typename RtcwAheadGame<kRelease>::Snap& snap,
                  RtcwSolids<kRelease>& solids) {
  for (int i = 0; i < snap.entity_count; ++i) {
    const gc::RtcwEntityState& e = end.stream.entity(snap, i);
    if (e.type != client::kRtcwTypeGround) continue;
    std::erase_if(solids.solids,
                  [&e](const ge::gen3::RunSolid& s) { return s.number == e.number; });
  }
}

template <RtcwRelease kRelease>
void rtcw_ahead_body(RtcwAhead<kRelease>& p, gc::RtcwPlayerState& ps, gc::RtcwMoveKeep& keep,
                     const gc::RtcwCommand& command) {
  gc::RtcwMove m;
  m.cmd = command;
  m.dice = {nullptr, even_dice};
  m.fixed_msec = p.fixed_ms;
  m.no_footsteps = p.silent;
  m.no_weapon_clips = p.no_clips;
  m.worn = p.worn;
  if constexpr (kRelease == RtcwRelease::kMulti) {
    m.trace_mask = stopped_by(ps);
    m.auto_reload = p.reloads;
  }
  m.body = p.body;
  m.physics = p.physics;
  if (p.physics != nullptr) {
    const server::RtcwRulesHeld held(p.tracer, p.physics->collision().trace_rules);
    const gc::RtcwWorld world{p.solids, swept<kRelease, false>, stands_in<kRelease>};
    gc::rtcw_move(ps, keep, m, world, p.rules);
  } else {
    constexpr bool kCapsule = kRelease == RtcwRelease::kSingle;
    const gc::RtcwWorld world{p.solids, swept<kRelease, kCapsule>, stands_in<kRelease>};
    gc::rtcw_move(ps, keep, m, world, p.rules);
  }
}

template <RtcwRelease kRelease>
void RtcwAheadGame<kRelease>::move(Ahead& p, const End& end, const Snap& snap, PlayerState& ps,
                                   Beside& keep, const RtcwCommand& command) {
  if constexpr (kRelease == RtcwRelease::kMulti) open_grounds<kRelease>(end, snap, *p.solids);
  rtcw_ahead_body(p, ps, keep, command);
  if constexpr (kRelease == RtcwRelease::kMulti) {
    const bool may = ps.stats[gc::kRtcwStatHealth] > 0 && ps.move_type == gc::kRtcwMoveNormal;
    if (p.items && may)
      ge::gen3::run_ahead_take<RtcwAheadGame>(p, end.stream, snap, ps, command.server_time);
  }
}

template <RtcwRelease kRelease>
void rtcw_ahead_told(RtcwAhead<kRelease>& p, std::span<const std::string> strings) {
  const std::string& info = strings[size_t(ge::gen3::kCsServerInfo)];
  const std::string& system = strings[size_t(ge::gen3::kCsSystemInfo)];
  p.worn = gc::rtcw_worn(ge::gen3::packet_info_value(system, "sv_wear"), kRelease);
  p.physics = gc::rtcw_worn_move(ge::gen3::packet_info_value(system, "sv_physics"));
  p.body = ge::shooter::body_boxes(ge::gen3::packet_info_value(system, "sv_body"));
  if constexpr (kRelease == RtcwRelease::kSingle) return;
  const auto number = [](const std::string& from, const char* key, int32_t unset) {
    const std::string told = ge::gen3::packet_info_value(from, key);
    return told.empty() ? unset : int32_t(std::atoi(told.c_str()));
  };
  p.rules.game_type = number(info, "g_gametype", gc::kRtcwGameObjective);
  p.rules.soldier_charge_ms = number(info, "g_soldierChargeTime", 20000);
  p.rules.engineer_charge_ms = number(info, "g_engineerChargeTime", 30000);
  p.rules.medic_charge_ms = number(info, "g_medicChargeTime", 45000);
  p.rules.lieutenant_charge_ms = number(info, "g_LTChargeTime", 40000);
  const int32_t play_flags = number(info, "dmflags", 0);
  p.silent = (play_flags & server::kRtcwPlaySilent) != 0;
  p.no_clips = (play_flags & server::kRtcwPlayNoClips) != 0;
  constexpr int32_t kUsualMs = 8, kLongestMs = 33;
  const bool cut = number(system, "pmove_fixed", 0) != 0;
  p.fixed_ms = cut ? std::clamp(number(system, "pmove_msec", kUsualMs), kUsualMs, kLongestMs) : 0;
}

template void rtcw_ahead_body(RtcwAhead<RtcwRelease::kSingle>&, gc::RtcwPlayerState&,
                              gc::RtcwMoveKeep&, const gc::RtcwCommand&);
template void rtcw_ahead_body(RtcwAhead<RtcwRelease::kMulti>&, gc::RtcwPlayerState&,
                              gc::RtcwMoveKeep&, const gc::RtcwCommand&);
template void rtcw_ahead_told(RtcwAhead<RtcwRelease::kSingle>&, std::span<const std::string>);
template void rtcw_ahead_told(RtcwAhead<RtcwRelease::kMulti>&, std::span<const std::string>);
template struct RtcwAheadGame<RtcwRelease::kSingle>;
template struct RtcwAheadGame<RtcwRelease::kMulti>;

}  // namespace shooters_edge::net
