// A match's cursor hints (rtcw_match_hints.hpp).
//
// ge:summary Return to Castle Wolfenstein's match hints found: the eye's line, each kind of thing
// ge:keywords rtcw match cursor-hint item door mounted-gun missile breakable use-area
// ge:skill shooter
// ge:test tests/rtcw_match_hints_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_match_hints.hpp"

#include <algorithm>
#include <array>
#include <optional>

#include "gen3/oob.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_classes.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_hints.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_hints.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_grounds.hpp"

namespace shooters_edge::server {

namespace {

using gc::RtcwHint;

constexpr float kSight = 256, kThroughScope = 8192;
constexpr float kHand = 96, kNear = 64, kNeedle = 48, kAround = 100;
constexpr int32_t kByte = 255;

struct Told {
  RtcwHint what = RtcwHint::kNone;
  float reach = kSight;
  int32_t value = 0;
};

// Nothing said, and nothing for the client to say instead.
constexpr Told kHush{RtcwHint::kForcedNone, kThroughScope, 0};

// One player's look: what was met, how far off, and who looks.
class Looker {
 public:
  Looker(RtcwGameRules& r, int32_t slot)
      : r_(r),
        ps_(r.game.clients[size_t(slot)]),
        slot_(slot),
        side_(r.seats[size_t(slot)].team),
        class_(r.match.players[size_t(slot)].play_as),
        scoped_((ps_.entity_flags & gc::kRtcwEntityZooming) != 0) {}

  Told look() {
    if (!meet(slot_)) return {};
    if (looked_past() && !meet(met_.entity)) return {};
    Told told = met_.entity == gc::kRtcwEntityWorld ? of_map()
                : rtcw_is_body(r_, met_.entity)     ? of_player()
                                                    : of_thing();
    if (told.what == RtcwHint::kForcedNone) return told;
    if (scoped_ ? !worth_a_scope(told.what) : away_ > told.reach) return {};
    return told;
  }

 private:
  // The first thing along the line but `past`.
  bool meet(int32_t past) {
    constexpr int32_t kAmong =
        gc::kRtcwTrigger | gc::kRtcwSolid | gc::kRtcwPlayerClip | gc::kRtcwBody | gc::kRtcwCorpse;
    const float reach = scoped_ ? kThroughScope : kSight;
    met_ = rtcw_look_past(r_, slot_, reach, kAmong, past);
    away_ = met_.fraction * reach;
    return met_.fraction < 1;
  }

  bool looked_past() const {
    if (rtcw_is_body(r_, met_.entity)) return class_ != gc::kRtcwMpMedic;
    if (met_.entity >= int32_t(r_.game.sp.size())) return false;
    const auto spawn = r_.game.sp[size_t(met_.entity)].spawn;
    return spawn == kRtcwSpawnTriggerObjectiveInfo || spawn == kRtcwSpawnTriggerMultiple;
  }

  static bool worth_a_scope(RtcwHint what) {
    constexpr std::array kWorth = {RtcwHint::kPlayer, RtcwHint::kTreasure, RtcwHint::kLadder,
                                   RtcwHint::kExit,   RtcwHint::kFriend,   RtcwHint::kNeutral,
                                   RtcwHint::kEnemy,  RtcwHint::kUnknown};
    return std::ranges::find(kWorth, what) != kWorth.end();
  }

  Told of_map() const {
    if ((met_.contents & gc::kRtcwWater) != 0) return {RtcwHint::kWater, kAround};
    const bool rungs = (met_.surface_flags & gc::kRtcwSurfLadder) != 0;
    const bool on_it = (ps_.move_flags & gc::kRtcwFlagLadder) != 0;
    return rungs && !on_it ? Told{RtcwHint::kLadder, kAround} : Told{};
  }

  Told of_player() const {
    const int32_t who = met_.entity;
    const bool can_be_saved = class_ == gc::kRtcwMpMedic && r_.seats[size_t(who)].team == side_ &&
                              r_.game.clients[size_t(who)].move_type == gc::kRtcwMoveDead &&
                              !rtcw_match_in_limbo(r_, who);
    return can_be_saved ? Told{RtcwHint::kRevive, kNeedle} : Told{};
  }

  Told of_thing() {
    const RtcwSpEntity& seen = r_.game.sp[size_t(met_.entity)];
    if (seen.spawn == kRtcwSpawnTriggerAidoor) return {};
    if (seen.spawn != kRtcwSpawnFuncInvisibleUser) {
      const Told told = of(met_.entity);
      const RtcwHint said = said_of(seen);
      const bool put = told.what > RtcwHint::kForcedNone && said != RtcwHint::kNone;
      return put ? Told{said, told.reach, told.value} : told;
    }
    // A use area: what the map says of it, or else what it works.
    if (const RtcwHint said = said_of(seen); said != RtcwHint::kNone) return {said, kHand};
    const int32_t works = rtcw_hint_meant(r_, seen.target);
    if (works < 0) return {RtcwHint::kBadUser, kThroughScope};
    Told told = of(works);
    const RtcwHint said = said_of(r_.game.sp[size_t(works)]);
    if (told.what > RtcwHint::kForcedNone && said != RtcwHint::kNone) told.what = said;
    return told;
  }

  // What the map says in the thing's `cursorhint` key: only what breaks and use areas have one.
  static RtcwHint said_of(const RtcwSpEntity& e) {
    const bool may = e.spawn == kRtcwSpawnFuncExplosive || e.spawn == kRtcwSpawnFuncInvisibleUser;
    if (!may) return RtcwHint::kNone;
    return gc::rtcw_mp_hint_named(rtcw_sp_spawn_value(e.pairs, "cursorhint"));
  }

  Told of(int32_t entity) {
    // Each kind in turn, until one says that the thing is its own.
    constexpr std::array kKinds = {&Looker::missile, &Looker::gun,  &Looker::breakable,
                                   &Looker::item,    &Looker::door, &Looker::fitting};
    for (const auto kind : kKinds)
      if (const std::optional<Told> told = (this->*kind)(entity)) return *told;
    return {};
  }

  std::optional<Told> missile(int32_t entity) {
    const RtcwMissileInAir* m = rtcw_missile_at(r_, entity);
    if (m == nullptr) return {};
    if (class_ != gc::kRtcwMpEngineer) return Told{};
    return Told{RtcwHint::kDisarm, kNear, m->charge->laid ? std::min(m->work, kByte) : 0};
  }

  std::optional<Told> gun(int32_t entity) {
    constexpr float kHighest = 40;
    const RtcwGunPost* g = rtcw_gun_at(r_.game.guns, entity);
    if (g == nullptr) return {};
    if (ps_.weapon == gc::kRtcwMpWeaponSniperrifle || entity != met_.entity) return Told{};
    const bool mends = g->wrecked && class_ == gc::kRtcwMpEngineer;
    if (g->health <= 0 && !(mends && away_ <= kNear)) return kHush;
    if (mends) return Told{RtcwHint::kBuild, kNear, std::min(g->health, kByte)};
    const sh::Vec3f gap =
        r_.game.ents[size_t(slot_)].r.origin - r_.game.ents[size_t(entity)].r.origin;
    const bool before_it = sh::dot(gap, sh::angle_vectors(g->rest).forward) > 0;
    const bool in_reach =
        gap.z < 0 && gap.z > -kHighest && !before_it && (ps_.move_flags & gc::kRtcwFlagDucked) == 0;
    return g->health < kByte || in_reach ? Told{RtcwHint::kMountedGun, kHand} : Told{};
  }

  std::optional<Told> breakable(int32_t entity) {
    const auto b = std::ranges::find(r_.breaks.all, entity, &RtcwBreakable::entity);
    if (b == r_.breaks.all.end()) return {};
    if (b->by == RtcwBreakBy::kDynamite)
      return may_blow_up() ? Told{RtcwHint::kDynamiteOnly, 2 * kNear, b->health} : kHush;
    return b->health > 0 && !b->tough ? Told{RtcwHint::kBreakable, kNear, b->health} : Told{};
  }

  // The player stands in a ground of the other side's.
  bool may_blow_up() const {
    constexpr sh::Vec3f kRound{40, 40, 52};
    const sh::Vec3f at{ps_.origin[0], ps_.origin[1], ps_.origin[2]};
    const auto grounds = rtcw_grounds_in(r_, at - kRound, at + kRound);
    return !grounds.empty() && r_.match.grounds[grounds.front()].side != side_;
  }

  std::optional<Told> item(int32_t entity) {
    // By the item's kind (RtcwItemKind); a flag and a weapon ask who looks.
    constexpr std::array<RtcwHint, gc::kRtcwItemTeam + 1> kSaid = {
        RtcwHint::kNone,     RtcwHint::kWeapon,    RtcwHint::kAmmo,     RtcwHint::kArmor,
        RtcwHint::kHealth,   RtcwHint::kPowerup,   RtcwHint::kHoldable, RtcwHint::kInventory,
        RtcwHint::kTreasure, RtcwHint::kClipboard, RtcwHint::kPowerup};
    const RtcwItemOut* lies = rtcw_item_at(r_, entity);
    if (lies == nullptr) return {};
    const gc::RtcwSpItem& row = gc::rtcw_mp_items()[size_t(lies->item)];
    const bool for_them = row.kind == gc::kRtcwItemWeapon ? takes(row.tag)
                          : row.kind == gc::kRtcwItemTeam ? of_the_enemy(row.tag)
                                                          : true;
    return Told{for_them ? kSaid[size_t(row.kind)] : RtcwHint::kNone, kHand};
  }

  bool takes(int32_t weapon) const {
    if (weapon == gc::kRtcwMpWeaponLuger || weapon == gc::kRtcwMpWeaponColt) return false;
    if (class_ == gc::kRtcwMpSoldier) return true;
    return class_ == gc::kRtcwMpLieutenant &&
           (weapon == gc::kRtcwMpWeaponThompson || weapon == gc::kRtcwMpWeaponMp40 ||
            weapon == gc::kRtcwMpWeaponSten);
  }

  bool of_the_enemy(int32_t flag) const {
    return side_ == (flag == gc::kRtcwMpPowerRedflag ? kRtcwTeamAllies : kRtcwTeamAxis);
  }

  std::optional<Told> door(int32_t entity) {
    const RtcwDoorPart* part = rtcw_door_of(r_.door_parts, entity);
    const auto spawn = r_.game.sp[size_t(entity)].spawn;
    if (part == nullptr || (spawn != kRtcwSpawnFuncDoor && spawn != kRtcwSpawnFuncDoorRotating))
      return {};
    if (part->state != RtcwDoorState::kShut) return Told{};
    return Told{part->swings ? RtcwHint::kSwingingDoor : RtcwHint::kDoor, kHand};
  }

  std::optional<Told> fitting(int32_t entity) {
    const RtcwSpEntity& e = r_.game.sp[size_t(entity)];
    if (e.spawn == kRtcwSpawnFuncButton) return Told{RtcwHint::kButton, kHand};
    if (e.spawn == kRtcwSpawnAlarmBox && rtcw_fitting_frail(r_, entity))
      return Told{RtcwHint::kActivate};
    const bool way_out = e.spawn == kRtcwSpawnAiTrigger && entity == met_.entity &&
                         ge::gen3::same_word(e.ai_name, "player") &&
                         ge::gen3::same_word(e.target, "endmap");
    if (way_out) return Told{RtcwHint::kExit, kSight, int32_t(std::min(away_, float(kByte)))};
    return {};
  }

  RtcwGameRules& r_;
  const gc::RtcwPlayerState& ps_;
  int32_t slot_, side_, class_;
  bool scoped_;
  RtcwTrace met_;
  float away_ = 0;
};

}  // namespace

void rtcw_match_hints_look(RtcwGameRules& r, int32_t slot) {
  constexpr int32_t kEveryMs = 100;
  if (r.match.players[size_t(slot)].watching != RtcwWatching::kNone) return;
  int32_t& due = r.seats[size_t(slot)].hint_due;
  const int32_t now = r.game.level_time;
  if (now < due && due <= now + kEveryMs) return;
  due = now + kEveryMs;
  const Told told = Looker(r, slot).look();
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  ps.cursor_hint = gc::rtcw_mp_hint_number(told.what);
  ps.cursor_hint_value = told.what == RtcwHint::kNone ? 0 : told.value;
}

}  // namespace shooters_edge::server
