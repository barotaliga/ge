// The campaign's cursor hints (rtcw_game_hints.hpp).
//
// ge:summary Return to Castle Wolfenstein's cursor hints found: each kind of thing, its reach
// ge:keywords rtcw cursor-hint cursorhint exit door item knife ladder zoom use-area
// ge:skill shooter
// ge:test tests/rtcw_game_hints_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game_hints.hpp"

#include <algorithm>
#include <array>
#include <initializer_list>
#include <string_view>

#include "gen3/oob.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_hints.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_pickup.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

namespace {

using gc::RtcwHint;
using Who = gc::RtcwCastCharacter;

constexpr float kFar = 1024, kThroughScope = 8192;
constexpr float kHand = 96, kBlow = 64, kStab = 48, kRungs = 100, kShore = 100, kWayOut = 256;

struct Hint {
  RtcwHint what = RtcwHint::kNone;
  float reach = kFar;
  int32_t value = 0;
};

struct Look {
  RtcwGameRules& r;
  const gc::RtcwPlayerState& ps;
  RtcwTrace met;
  float away = 0;
  bool scoped = false;
};

// The list's type is named T, never decltype(what): MSVC refuses that one in a call (C2227).
template <class T>
bool any_of(T what, std::initializer_list<T> list) {
  return std::ranges::find(list, what) != list.end();
}

Hint of_map(const Look& l) {
  if ((l.met.contents & gc::kRtcwWater) != 0) return {RtcwHint::kWater, kShore};
  const bool climbs = (l.ps.move_flags & gc::kRtcwFlagLadder) != 0;
  if ((l.met.surface_flags & gc::kRtcwSurfLadder) != 0 && !climbs)
    return {RtcwHint::kLadder, kRungs};
  return {};
}

// Somebody: a friend is one whatever is in the player's hand; a man who looks the way the player
// does shows him his back.
Hint of_body(const Look& l) {
  constexpr float kSameWay = 0.9f;
  const int32_t n =
      l.met.entity < kRtcwWatchSlots ? l.r.campaign.cast_in[size_t(l.met.entity)] : -1;
  if (n < 0) return {};
  const RtcwCastSetup& who = l.r.campaign.casts[size_t(n)].setup;
  if (any_of(gc::RtcwCastTeam(who.team), {gc::RtcwCastTeam::kAllies, gc::RtcwCastTeam::kNeutral}))
    return {RtcwHint::kFriend, kFar};
  if (l.ps.weapon != gc::kRtcwWeaponKnife ||
      !any_of(who.character, {Who::kSoldier, Who::kAmerican, Who::kEliteGuard, Who::kBlackGuard,
                              Who::kPartisan, Who::kCivilian}))
    return {};
  const auto facing = [](const gc::RtcwPlayerState& ps) {
    return sh::angle_vectors({ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]}).forward;
  };
  if (sh::dot(facing(l.ps), facing(l.r.game.clients[size_t(l.met.entity)])) <= kSameWay) return {};
  return {RtcwHint::kKnife, kStab};
}

Hint of_item(Look& l, int32_t entity) {
  // By the item's kind (RtcwItemKind).
  constexpr std::array<RtcwHint, gc::kRtcwItemTeam + 1> kHints = {
      RtcwHint::kNone,     RtcwHint::kWeapon,    RtcwHint::kAmmo,     RtcwHint::kArmor,
      RtcwHint::kHealth,   RtcwHint::kPowerup,   RtcwHint::kHoldable, RtcwHint::kInventory,
      RtcwHint::kTreasure, RtcwHint::kClipboard, RtcwHint::kNone};
  const RtcwItemOut* item = rtcw_item_at(l.r, entity);
  if (item == nullptr) return {};
  const gc::RtcwItemKind kind = gc::rtcw_sp_items()[size_t(item->item)].kind;
  const bool eaten = l.r.game.ents[size_t(entity)].s.density == gc::kRtcwItemSpent &&
                     any_of(kind, {gc::kRtcwItemHealth, gc::kRtcwItemPowerup});
  return {eaten ? RtcwHint::kNone : kHints[size_t(kind)], kHand};
}

Hint of_way_out(Look& l) {
  constexpr float kMostValue = 255;
  const bool can_leave = rtcw_send_stats(l.r);
  const RtcwHint what = l.scoped ? (can_leave ? RtcwHint::kExitFar : RtcwHint::kNoExitFar)
                                 : (can_leave ? RtcwHint::kExit : RtcwHint::kNoExit);
  return {what, kWayOut, int32_t(std::min(l.away, kMostValue))};
}

// What no list of the rules' knows: by its class.
Hint of_class(const RtcwSpEntity& e) {
  switch (e.spawn) {
    case kRtcwSpawnFuncButton:
      return {RtcwHint::kButton, kHand};
    case kRtcwSpawnPropsFlamebarrel:
    case kRtcwSpawnPropsStatue:
      return {RtcwHint::kBreakable, kBlow};
    case kRtcwSpawnPropsChair:
    case kRtcwSpawnPropsChairHiback:
    case kRtcwSpawnPropsChairSide:
    case kRtcwSpawnPropsChairChat:
    case kRtcwSpawnPropsChairChatarm:
      return {RtcwHint::kChair, kHand};
    default:
      return {};
  }
}

Hint of_thing(Look& l, int32_t entity) {
  const RtcwSpEntity& e = l.r.game.sp[size_t(entity)];
  if (e.spawn == kRtcwSpawnAiTrigger) {
    const bool out =
        ge::gen3::same_word(e.ai_name, "player") && ge::gen3::same_word(e.target, "endmap");
    return out ? of_way_out(l) : Hint{};
  }
  if (const RtcwGunPost* gun = rtcw_gun_at(l.r.game.guns, entity)) {
    const bool aims = any_of(
        l.ps.weapon, {int32_t(gc::kRtcwWeaponSniperrifle), int32_t(gc::kRtcwWeaponSnooperscope),
                      int32_t(gc::kRtcwWeaponFg42scope)});
    return aims || gun->wrecked ? Hint{} : Hint{RtcwHint::kMountedGun, kHand};
  }
  for (const RtcwBreakable& b : l.r.breaks.all)
    if (b.entity == entity)
      return b.health > 0 && !b.tough ? Hint{RtcwHint::kBreakable, kBlow, b.health} : Hint{};
  if (e.spawn == kRtcwSpawnAlarmBox)
    return rtcw_fitting_frail(l.r, entity) ? Hint{RtcwHint::kActivate} : Hint{};
  if (rtcw_item_at(l.r, entity) != nullptr) return of_item(l, entity);
  const RtcwDoorPart* door = rtcw_door_of(l.r.door_parts, entity);
  if (door != nullptr && any_of(e.spawn, {kRtcwSpawnFuncDoor, kRtcwSpawnFuncDoorRotating})) {
    const bool rests = door->state == RtcwDoorState::kShut ||
                       (door->state == RtcwDoorState::kOpen && door->toggle);
    if (!rests) return {};
    return {door->swings ? RtcwHint::kSwingingDoor : RtcwHint::kDoor, kHand};
  }
  return of_class(e);
}

// What the map says of `e` in its `cursorhint` key: only what breaks and use areas have one.
RtcwHint said_of(const RtcwSpEntity& e) {
  if (!any_of(e.spawn, {kRtcwSpawnFuncExplosive, kRtcwSpawnFuncInvisibleUser}))
    return RtcwHint::kNone;
  return gc::rtcw_sp_hint_named(rtcw_sp_spawn_value(e.pairs, "cursorhint"));
}

float reach_said(RtcwHint what) {
  if (what == RtcwHint::kKnife) return kStab;
  if (what == RtcwHint::kBreakable) return kBlow;
  return what == RtcwHint::kLadder ? kRungs : kHand;
}

Hint of_entity(Look& l) {
  const RtcwSpEntity& seen = l.r.game.sp[size_t(l.met.entity)];
  const bool area = seen.spawn == kRtcwSpawnFuncInvisibleUser;
  const int32_t meant = area ? rtcw_hint_meant(l.r, seen.target) : l.met.entity;
  Hint hint = meant < 0 ? Hint{RtcwHint::kBadUser, kThroughScope} : of_thing(l, meant);
  if (area && meant >= 0 && hint.what != RtcwHint::kNone) {
    const RtcwHint said = said_of(l.r.game.sp[size_t(meant)]);
    if (said != RtcwHint::kNone) hint.what = said;
  }
  const RtcwHint said = said_of(seen);
  if (said == RtcwHint::kNone || (!area && hint.what == RtcwHint::kNone)) return hint;
  if (said == RtcwHint::kKnife && l.ps.weapon != gc::kRtcwWeaponKnife) return {};
  return {said, reach_said(said), hint.value};
}

bool said_from_afar(RtcwHint what) {
  return any_of(what,
                {RtcwHint::kMountedGun, RtcwHint::kPlayer, RtcwHint::kTreasure, RtcwHint::kLadder,
                 RtcwHint::kExitFar, RtcwHint::kNoExit, RtcwHint::kNoExitFar, RtcwHint::kFriend,
                 RtcwHint::kNeutral, RtcwHint::kEnemy, RtcwHint::kUnknown});
}

}  // namespace

int32_t rtcw_hint_meant(const RtcwGameRules& r, std::string_view name) {
  if (name.empty()) return -1;
  for (int32_t n = kRtcwSpFirstEntity; n < r.entity_count; ++n)
    if (ge::gen3::same_word(r.game.sp[size_t(n)].target_name, name) && !rtcw_is_broken(r, n))
      return n;
  return -1;
}

RtcwTrace rtcw_look_past(const RtcwGameRules& r, int32_t slot, float reach, int32_t contents,
                         int32_t past) {
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const auto way = sh::angle_vectors({ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]});
  const float(&at)[3] = r.game.ents[size_t(slot)].s.pos.base;
  const sh::Vec3f eye =
      sh::Vec3f{at[0], at[1], at[2] + float(ps.view_height)} + way.right * ps.lean;
  return ge::gen3::space_trace(r.space, r.game.ents.data(), eye, {}, {}, eye + way.forward * reach,
                               past, contents);
}

RtcwTrace rtcw_look_ahead(const RtcwGameRules& r, int32_t slot, float reach, int32_t contents) {
  return rtcw_look_past(r, slot, reach, contents, slot);
}

void rtcw_hints_look(RtcwGameRules& r, int32_t slot) {
  constexpr int32_t kEveryMs = 100;
  constexpr int32_t kAmong =
      gc::kRtcwTrigger | gc::kRtcwSolid | gc::kRtcwPlayerClip | gc::kRtcwBody | gc::kRtcwCorpse;
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  if (r.campaign.mission.leaving == RtcwLeaving::kWaiting) {
    ps.cursor_hint = int32_t(RtcwHint::kExit);
    ps.cursor_hint_value = 0;
    return;
  }
  int32_t& due = r.seats[size_t(slot)].hint_due;
  const int32_t now = r.game.level_time;
  if (now < due && due <= now + kEveryMs) return;
  due = now + kEveryMs;
  ps.cursor_hint = ps.cursor_hint_value = 0;

  Look look{.r = r, .ps = ps, .met = {}, .scoped = (ps.entity_flags & gc::kRtcwEntityZooming) != 0};
  const float reach = look.scoped ? kThroughScope : kFar;
  look.met = rtcw_look_ahead(r, slot, reach, kAmong);
  look.away = look.met.fraction * reach;
  if (look.met.fraction >= 1) return;
  Hint hint;
  if (look.met.entity == gc::kRtcwEntityWorld)
    hint = of_map(look);
  else if (rtcw_is_body(r, look.met.entity))
    hint = of_body(look);
  else
    hint = of_entity(look);
  if (look.scoped ? !said_from_afar(hint.what) : look.away > hint.reach) return;
  ps.cursor_hint = int32_t(hint.what);
  ps.cursor_hint_value = hint.value;
}

}  // namespace shooters_edge::server
