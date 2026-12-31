// The level's triggers, switches, doors, lifts, cast, items and objectives, read for the shared
// campaign player (rtcw_tester_things.hpp).
//
// ge:summary A level's triggers, switches, doors, lifts, cast and items as solo things
// ge:keywords rtcw tester solo_thing state ready going done off gone target relay lock charge
// ge:skill shooter bots shooterbots
// ge:test tests/rtcw_tester_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_tester_things.hpp"

#include <algorithm>
#include <array>
#include <span>

#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_pickup.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_tester_guns.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_tester_way.hpp"

namespace shooters_edge::server {
namespace {

using sb::SoloGive;
using sb::SoloKind;
using sb::SoloState;
using sb::SoloThing;
using sb::SoloWork;

constexpr float kArms = 180, kShocks = 280;  // how near hands are a danger, and what shocks
constexpr float kCrouchedLift = 8,
                kInside = 4;               // of a head: over a stooped view, under its box's top
constexpr float kChest = 0.4f;             // of a body's height over its middle
constexpr int32_t kRestsForGood = 60'000;  // ms: an area that rests so long is done
constexpr int32_t kBySteps = 8;            // a button's: it is pressed by who touches it
constexpr int32_t kWrecked = 2;            // an alarm box's frame
constexpr int32_t kArmourAtMost = 100;
constexpr float kFetches = 1600, kShotFrom = 2500;   // how far off a thing he goes for, a shot
constexpr float kFacedFrom = 700, kStoopsFor = 200;  // one so near he does not turn his back on
constexpr float kStoopsTo = 24;                      // his middle over what lies on the floor

// The events that end a level: what calls one is its way out.
constexpr std::array<std::string_view, 8> kObjectives = {"objective1", "objective2", "objective3",
                                                         "objective4", "objective5", "objective6",
                                                         "objective7", "objective8"};

sh::Vec3f place(const RtcwGameRules& r, int32_t who) { return r.game.ents[size_t(who)].r.origin; }

const RtcwSwitch* switch_of(const RtcwGameRules& r, int32_t entity) {
  const auto found = std::ranges::find(r.switches.all, entity, &RtcwSwitch::entity);
  return found == r.switches.all.end() ? nullptr : &*found;
}

// The unseen area through which `button` is pressed; null when it is pressed itself.
const RtcwSpEntity* area_for(const RtcwGameRules& r, const RtcwSpEntity& button) {
  if (button.target_name.empty()) return nullptr;
  for (const RtcwSpEntity& e : r.game.sp)
    if (e.number >= 0 && e.class_name == "func_invisible_user" && e.target == button.target_name)
      return &e;
  return nullptr;
}

SoloState state_of(const RtcwGameRules& r, const RtcwDoorPart& part) {
  if (rtcw_stands_open(r, part)) return SoloState::done;
  return part.state == RtcwDoorState::kShut ? SoloState::ready : SoloState::going;
}

// Whether a blast named `target` brings down a wall nothing else does, or a bar across a door.
bool charge(const RtcwGameRules& r, std::string_view target) {
  if (target.empty()) return false;
  if (std::ranges::any_of(r.breaks.all, [&](const RtcwBreakable& b) {
        return b.state == RtcwBreakState::kWhole && b.tough &&
               r.game.sp[size_t(b.entity)].target_name == target;
      }))
    return true;
  return std::ranges::any_of(r.game.sp, [&](const RtcwSpEntity& lock) {
    return lock.class_name == "target_lock" && lock.target_name == target;
  });
}

class Reading {
 public:
  Reading(const RtcwGameRules& r, int32_t slot, const sb::WayLevel& level,
          const RtcwTesterMemory& memory, std::vector<SoloThing>& out)
      : r_(r), slot_(slot), level_(level), memory_(memory), out_(out) {}

  void read() {
    out_.clear();
    for (const RtcwSpEntity& e : r_.game.sp)
      if (e.number >= 0) entity(e);
    for (const RtcwSpEntity& e : memory_.triggers) went_off(e);
    for (const RtcwFurniture& f : r_.furnishings.all) barrel(f);
    for (size_t i = 0; i < r_.campaign.casts.size(); ++i) cast(i);
    faced_ = watched(rtcw_tester_eye(r_.game.clients[size_t(slot_)]), kFacedFrom);
    for (const RtcwItemOut& i : r_.items.all) item(i);
    for (size_t i = 0; i < kObjectives.size(); ++i) {
      SoloThing t;
      t.id = kRtcwObjectiveIds + int32_t(i);
      t.name = kObjectives[i];
      t.sort = "objective";
      const bool met = (r_.campaign.mission.met & (1U << i)) != 0;
      t.state = met ? SoloState::done : SoloState::ready;
      out_.push_back(t);
    }
  }

 private:
  SoloThing about(const RtcwSpEntity& e) const {
    SoloThing t;
    const RtcwShared& box = r_.game.ents[size_t(e.number)].r;
    t.id = e.number;
    t.sort = e.class_name;
    t.name = e.target_name.empty() ? e.model : e.target_name;
    t.target = e.target;
    t.lo = box.absmin;
    t.hi = box.absmax;
    t.mark = t.middle();
    t.state = box.linked ? SoloState::ready : SoloState::gone;
    return t;
  }

  void entity(const RtcwSpEntity& e) {
    const std::string_view of = e.class_name;
    if (of == "ai_trigger" || of == "trigger_once" || of == "trigger_multiple") return trigger(e);
    if (of == "func_invisible_user") return area(e);
    if (of == "func_button") return button(e);
    if (of.starts_with("func_door")) return door(e);
    if (of == "func_explosive") return breaks(e);
    if (of == "alarm_box") return alarm(e);
    if (of == "script_mover" || of == "func_plat" || of == "func_train") return lift(e);
    if (of == "target_relay" || of == "target_lock" || of == "func_timer" ||
        of == "trigger_counter") {
      // It only passes on what sets it off.
      SoloThing t = about(e);
      t.state = puts_there(e) ? SoloState::done : SoloState::off;
      out_.push_back(t);
    }
  }

  // Whether a relay has put the places it brings into the level.
  bool puts_there(const RtcwSpEntity& relay) const {
    return relay.class_name == "target_relay" && !relay.target.empty() &&
           std::ranges::any_of(r_.game.sp, [&](const RtcwSpEntity& e) {
             return e.number >= 0 && e.class_name == "ai_trigger" &&
                    e.target_name == relay.target && r_.game.ents[size_t(e.number)].r.linked;
           });
  }

  void trigger(const RtcwSpEntity& e) {
    SoloThing t = about(e);
    t.work = SoloWork::touch;
    if (e.class_name == "ai_trigger") {
      // Another client's event: he sets nothing off by coming there.
      if (e.ai_name != "player") return;
      if (rtcw_way_out(r_, e)) t.kind = SoloKind::exit;
    }
    // Something has yet to put it there.
    if (t.state == SoloState::gone) t.state = SoloState::off;
    out_.push_back(t);
  }

  // One that is wiped from the level is done with, unless another calls the same.
  void went_off(const RtcwSpEntity& e) {
    const RtcwSpEntity& now = r_.game.sp[size_t(e.number)];
    if (now.number == e.number && now.class_name == e.class_name) return;
    if (e.class_name == "ai_trigger" && e.ai_name != "player") return;
    for (const SoloThing& t : out_)
      if (t.sort == e.class_name && t.target == e.target) return;
    SoloThing t;
    t.id = kRtcwGoneIds + e.number;
    t.sort = e.class_name;
    t.name = e.target_name;
    t.target = e.target;
    t.state = SoloState::done;
    out_.push_back(t);
  }

  // How far a switch pressed by the hand has got: as far as its button, when it has one that shows.
  SoloState pressed(int32_t entity, const RtcwDoorPart* button) const {
    constexpr int32_t kTakesMs = 1500;  // what it set going shows by then
    const RtcwSwitch* s = switch_of(r_, entity);
    if (s == nullptr || s->spent) return SoloState::done;
    if (button != nullptr && button->state != RtcwDoorState::kShut) return state_of(r_, *button);
    const int32_t now = r_.game.level_time;
    if (s->rest_ms - now > kRestsForGood) return SoloState::done;
    if (!s->on) return SoloState::off;
    if (button != nullptr) return SoloState::ready;
    const bool lately = std::ranges::any_of(memory_.pressed, [&](const auto& p) {
      return p.entity == entity && now - p.at < kTakesMs;
    });
    return lately || s->rest_ms > now ? SoloState::going : SoloState::ready;
  }

  void area(const RtcwSpEntity& e) {
    SoloThing t = about(e);
    if (t.state == SoloState::gone) return;
    t.kind = SoloKind::lever;
    t.work = SoloWork::hand;
    const RtcwDoorPart* shown = nullptr;
    for (const RtcwSpEntity& b : r_.game.sp)
      if (b.number >= 0 && b.class_name == "func_button" && !b.target_name.empty() &&
          b.target_name == e.target) {
        t.also = b.target;
        shown = rtcw_door_of(r_.door_parts, b.number);
      }
    t.state = pressed(e.number, shown);
    // It does nothing for a door that is locked for good.
    if (std::ranges::any_of(r_.door_parts.parts, [&](const RtcwDoorPart& d) {
          return !d.name.empty() && d.name == e.target && d.key == kRtcwDoorKeyLocked;
        }))
      t.state = SoloState::off;
    out_.push_back(t);
  }

  void button(const RtcwSpEntity& e) {
    if (area_for(r_, e) != nullptr) return;
    SoloThing t = about(e);
    const RtcwDoorPart* part = rtcw_door_of(r_.door_parts, e.number);
    if (part == nullptr || t.state == SoloState::gone) return;
    t.kind = SoloKind::lever;
    t.work = (e.spawnflags & kBySteps) != 0 ? SoloWork::touch : SoloWork::hand;
    t.state = state_of(r_, *part);
    // The middle of its open side: aimed at from beside it, a point off the side is past its edge.
    const sh::Vec3f off = sb::solo_open_side(level_, t.lo, t.hi);
    t.mark = {std::clamp(off.x, t.lo.x + 1, t.hi.x - 1), std::clamp(off.y, t.lo.y + 1, t.hi.y - 1),
              std::clamp(off.z, t.lo.z + 1, t.hi.z - 1)};
    out_.push_back(t);
  }

  void door(const RtcwSpEntity& e) {
    SoloThing t = about(e);
    const RtcwDoorPart* part = rtcw_door_of(r_.door_parts, e.number);
    if (part == nullptr || t.state == SoloState::gone) return;
    t.kind = SoloKind::door;
    t.state = state_of(r_, *part);
    if (const RtcwDoorPart* leaf = rtcw_way_leaf(r_, *part); leaf != nullptr) {
      // Of two leaves only one may be unlocked, which he then takes hold of.
      const RtcwShared& box = r_.game.ents[size_t(leaf->entity)].r;
      const float up = std::clamp(rtcw_tester_eye(r_.game.clients[size_t(slot_)]).z,
                                  box.absmin.z + 8, std::max(box.absmin.z + 8, box.absmax.z - 8));
      t.mark = {(box.absmin.x + box.absmax.x) * 0.5f, (box.absmin.y + box.absmax.y) * 0.5f, up};
      t.work = SoloWork::hand;
    }
    out_.push_back(t);
  }

  // The first point of a thing's box, its middle first, where his line meets the thing itself: a
  // board that leans fills but a part of its box.
  sh::Vec3f shows(int32_t entity, sh::Vec3f lo, sh::Vec3f hi) const {
    constexpr int32_t kParts = 5;
    constexpr float kOn = 2000, kNear = 700;
    const sh::Vec3f eye = rtcw_tester_eye(r_.game.clients[size_t(slot_)]),
                    middle = (lo + hi) * 0.5f;
    if (sh::length(middle - eye) > kNear) return middle;
    const auto meets = [&](sh::Vec3f to) {
      sh::Vec3f line = to - eye;
      sh::normalize(line);
      return ge::gen3::space_trace(r_.space, r_.game.ents.data(), eye, {}, {}, eye + line * kOn,
                                   slot_, gc::kRtcwSolid | gc::kRtcwBody)
                 .entity == entity;
    };
    if (meets(middle)) return middle;
    for (int32_t i = 0; i < kParts * kParts * kParts; ++i) {
      const auto part = [](int32_t n) { return (float(n % kParts) + 0.5f) / float(kParts); };
      const sh::Vec3f to =
          lo + sh::Vec3f{(hi.x - lo.x) * part(i / (kParts * kParts)), (hi.y - lo.y) * part(i),
                         (hi.z - lo.z) * part(i / kParts)};
      if (meets(to)) return to;
    }
    return middle;
  }

  void breaks(const RtcwSpEntity& e) {
    SoloThing t = about(e);
    if (t.state == SoloState::gone) return;
    t.kind = SoloKind::wall;
    if (rtcw_way_breaks(r_, e.number)) {
      t.work = SoloWork::shot;
      t.mark = shows(e.number, t.lo, t.hi);
      if (charge(r_, e.target)) t.kind = SoloKind::lever;
    }
    out_.push_back(t);
  }

  void alarm(const RtcwSpEntity& e) {
    SoloThing t = about(e);
    t.kind = SoloKind::lever;
    t.work = SoloWork::shot;
    if (r_.game.ents[size_t(e.number)].s.frame == kWrecked) t.state = SoloState::done;
    out_.push_back(t);
  }

  void barrel(const RtcwFurniture& f) {
    const RtcwSpEntity& e = r_.game.sp[size_t(f.entity)];
    if (!f.barrel || e.number < 0 || e.target.empty()) return;
    SoloThing t = about(e);
    if (t.state == SoloState::gone) return;
    t.kind = SoloKind::lever;
    t.work = SoloWork::shot;
    if (f.state != RtcwFurnitureState::kStands) t.state = SoloState::done;
    out_.push_back(t);
  }

  void lift(const RtcwSpEntity& e) {
    SoloThing t = about(e);
    if (t.state == SoloState::gone) return;
    t.kind = SoloKind::lift;
    if (!e.script_name.empty()) t.name = e.script_name;
    const float(&moves)[3] = r_.game.ents[size_t(e.number)].s.pos.delta;
    const gc::RtcwTrajectory& path = r_.game.ents[size_t(e.number)].s.pos;
    // One come to the end of its path keeps the path until it is sent on another.
    const bool still = path.kind == gc::kRtcwTrStationary ||
                       (moves[0] == 0 && moves[1] == 0 && moves[2] == 0) ||
                       (path.duration > 0 && r_.game.level_time > path.time + path.duration);
    // Where one stands on it: inside its rails, if it has any.
    const sh::Vec3f over{(t.lo.x + t.hi.x) * 0.5f, (t.lo.y + t.hi.y) * 0.5f, t.hi.z + 1};
    const RtcwTrace floor = ge::gen3::space_trace(r_.space, r_.game.ents.data(), over, {}, {},
                                                  {over.x, over.y, t.lo.z}, slot_, gc::kRtcwSolid);
    if (floor.fraction < 1 && floor.entity == e.number) t.hi.z = floor.end.z;
    if (!still) {
      t.state = SoloState::going;
      t.velocity = {moves[0], moves[1], moves[2]};
    }
    out_.push_back(t);
  }

  void cast(size_t i) {
    const RtcwCampaignCast& c = r_.campaign.casts[i];
    SoloThing t;
    t.id = kRtcwCastIds + int32_t(i);
    if (c.spawner >= 0) t.sort = r_.game.sp[size_t(c.spawner)].class_name;
    t.name = c.name;
    t.target = c.target;
    const bool friendly = c.setup.team == int32_t(gc::RtcwCastTeam::kAllies) ||
                          c.setup.team == int32_t(gc::RtcwCastTeam::kNeutral);
    t.kind = friendly ? SoloKind::ally : SoloKind::foe;
    t.health = 1;
    t.state = SoloState::off;  // asleep, wherever its place is
    if (c.spawner >= 0) t.lo = t.hi = t.mark = r_.game.ents[size_t(c.spawner)].r.origin;
    if (c.slot >= 0) {
      const gc::RtcwPlayerState& ps = r_.game.clients[size_t(c.slot)];
      const RtcwShared& box = r_.game.ents[size_t(c.slot)].r;
      t.health = float(ps.stats[gc::kRtcwStatHealth]);
      if (box.linked) t.state = SoloState::ready;
      // Taken from the level again: he is done with.
      if (!box.linked && c.setup.inactive &&
          std::ranges::find(memory_.met, int32_t(i), &RtcwTesterMemory::Press::entity) !=
              memory_.met.end())
        t.health = 0;
      if (t.health <= 0) t.state = SoloState::done;
      t.lo = box.origin + box.mins;
      t.hi = box.origin + box.maxs;
      // One round from a scoped gun is enough wherever it meets him: the easier mark.
      const bool scoped = rtcw_tester_scoped(r_.game.clients[size_t(slot_)].weapon);
      t.mark = !scoped && t.health > 0 && box.linked && rtcw_tester_heads(r_, slot_, c.slot)
                   ? rtcw_tester_head(r_, c.slot)
                   : rtcw_tester_chest(r_, c.slot);
      t.velocity = {ps.velocity[0], ps.velocity[1], ps.velocity[2]};
      t.keep_off = rtcw_tester_arms(r_, c.slot);
      t.awake = r_.campaign.moods[size_t(c.slot)].enemy == slot_;
    }
    out_.push_back(t);
  }

  void item(const RtcwItemOut& i) {
    const gc::RtcwSpItem& row = gc::rtcw_sp_items()[size_t(i.item)];
    // It comes to him though it lies on a shelf or behind a rail.
    constexpr sh::Vec3f kLow{25, 18, -8}, kHigh{25, 18, 16};
    const RtcwEnt& ent = r_.game.ents[size_t(i.entity)];
    SoloThing t;
    t.id = i.entity;
    t.sort = row.class_name;
    t.kind = SoloKind::prize;
    t.work = SoloWork::touch;
    t.lo = ent.r.origin - kLow;
    t.hi = ent.r.origin + kHigh;
    t.mark = ent.r.origin;
    t.state = i.there && ent.r.linked ? SoloState::ready : SoloState::gone;
    if (t.state == SoloState::gone) return;
    t.amount = float(std::max(row.quantity, row.by_skill[size_t(std::clamp(r_.set.skill, 0, 3))]));
    const gc::RtcwPlayerState& ps = r_.game.clients[size_t(slot_)];
    switch (row.kind) {
      case gc::kRtcwItemHealth:
        t.give = SoloGive::health;
        // An empty plate still stands there.
        if (ent.s.density == gc::kRtcwItemSpent) return;
        break;
      case gc::kRtcwItemArmor:
        t.give =
            ps.stats[gc::kRtcwStatArmor] < kArmourAtMost ? SoloGive::armour : SoloGive::nothing;
        break;
      case gc::kRtcwItemWeapon: {
        const gc::RtcwGun* gun = gc::rtcw_sp_gun(row.tag);
        const bool useful = gun != nullptr || row.tag == gc::kRtcwWeaponPanzerfaust ||
                            row.tag == gc::kRtcwWeaponTesla ||
                            rtcw_tester_worn(r_, row.tag) != nullptr;
        t.give = useful ? SoloGive::gun : SoloGive::nothing;
        t.gun = row.tag < gc::kRtcwWeaponCount ? 1 << row.tag : 0;
        break;
      }
      case gc::kRtcwItemAmmo:
        t.give = SoloGive::rounds;
        for (int32_t w = 1; w < gc::kRtcwWeaponMonsterAttack1; ++w)
          if ((gc::rtcw_sp_gun(w) != nullptr || rtcw_tester_worn(r_, w) != nullptr) &&
              gc::rtcw_sp_ammo_slot(w) == gc::rtcw_sp_ammo_slot(row.tag))
            t.gun |= 1 << w;
        break;
      default:
        break;
    }
    if (t.give == SoloGive::nothing) return;
    if (under_fire(ent.r.origin)) t.state = SoloState::off;
    out_.push_back(t);
  }

  // Whether one who is after him, and no brawler, looks at `there` from within `reach`.
  bool watched(sh::Vec3f there, float reach) const {
    return std::ranges::any_of(r_.campaign.casts, [&](const RtcwCampaignCast& c) {
      if (c.slot < 0 || !rtcw_tester_enemy(r_, c.slot)) return false;
      const gc::RtcwPlayerState& ps = r_.game.clients[size_t(c.slot)];
      if (ps.stats[gc::kRtcwStatHealth] <= 0 || rtcw_tester_arms(r_, c.slot) > 0 ||
          r_.campaign.moods[size_t(c.slot)].enemy != slot_)
        return false;
      const sh::Vec3f eye = rtcw_tester_eye(ps);
      if (sh::length(eye - there) > reach) return false;
      const RtcwTrace t = ge::gen3::space_trace(r_.space, r_.game.ents.data(), eye, {}, {}, there,
                                                c.slot, gc::rtcw_mask_shot(true));
      return t.fraction == 1 || t.entity == slot_;
    });
  }

  // Nothing there is worth it: it lies under their eyes, or he would turn his back on one.
  bool under_fire(sh::Vec3f at) const {
    const float far = sh::length(at - place(r_, slot_));
    if (far > kFetches) return false;
    return (faced_ && far > kStoopsFor) || watched(at + sh::Vec3f{0, 0, kStoopsTo}, kShotFrom);
  }

  const RtcwGameRules& r_;
  int32_t slot_;
  const sb::WayLevel& level_;
  const RtcwTesterMemory& memory_;
  std::vector<SoloThing>& out_;
  bool faced_ = false;  // one near by is shooting at him
};

bool shocks(const RtcwGameRules& r, int32_t who) {
  return rtcw_cast_holds(r.game.clients[size_t(who)], gc::kRtcwWeaponMonsterAttack3);
}

}  // namespace

sh::Vec3f rtcw_tester_eye(const gc::RtcwPlayerState& ps) {
  return {ps.origin[0], ps.origin[1], ps.origin[2] + float(ps.view_height)};
}

sh::Vec3f rtcw_tester_chest(const RtcwGameRules& r, int32_t who) {
  return place(r, who) + sh::Vec3f{0, 0, r.game.ents[size_t(who)].r.maxs.z * kChest};
}

sh::Vec3f rtcw_tester_head(const RtcwGameRules& r, int32_t who) {
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(who)];
  const bool down = (ps.move_flags & gc::kRtcwFlagDucked) != 0;
  const float up = down ? ps.crouch_view_height + kCrouchedLift : float(ps.view_height);
  // A beast on all fours looks out from over its own body: a shot at its eyes would pass above it.
  return place(r, who) + sh::Vec3f{0, 0, std::min(up, r.game.ents[size_t(who)].r.maxs.z - kInside)};
}

bool rtcw_tester_heads(const RtcwGameRules& r, int32_t slot, int32_t who) {
  const RtcwTrace t = ge::gen3::space_trace(
      r.space, r.game.ents.data(), rtcw_tester_eye(r.game.clients[size_t(slot)]), {}, {},
      rtcw_tester_head(r, who), slot, gc::rtcw_mask_shot(true));
  return t.fraction == 1 || t.entity == who;
}

bool rtcw_tester_enemy(const RtcwGameRules& r, int32_t who) {
  const RtcwCampaign& c = r.campaign;
  const int32_t cast = c.cast_in[size_t(who)];
  if (cast < 0 || !r.game.ents[size_t(who)].r.linked) return false;
  const int32_t team = c.casts[size_t(cast)].setup.team;
  return team != int32_t(gc::RtcwCastTeam::kAllies) &&
         team != int32_t(gc::RtcwCastTeam::kNeutral) &&
         r.game.clients[size_t(who)].stats[gc::kRtcwStatHealth] > 0;
}

float rtcw_tester_arms(const RtcwGameRules& r, int32_t who) {
  if (shocks(r, who)) return kShocks;
  return rtcw_cast_holds(r.game.clients[size_t(who)], gc::kRtcwWeaponMonsterAttack1) ? kArms : 0;
}

void RtcwTesterMemory::begin(const RtcwGameRules& r) {
  triggers.clear();
  pressed.clear();
  met.clear();
  for (const RtcwSpEntity& e : r.game.sp)
    if (e.number >= 0 && (e.class_name == "ai_trigger" || e.class_name == "trigger_once"))
      triggers.push_back(e);
}

void RtcwTesterMemory::sees(const RtcwGameRules& r) {
  for (size_t i = 0; i < r.campaign.casts.size(); ++i) {
    const RtcwCampaignCast& c = r.campaign.casts[i];
    if (c.slot < 0 || !r.game.ents[size_t(c.slot)].r.linked) continue;
    if (std::ranges::find(met, int32_t(i), &Press::entity) == met.end())
      met.push_back({int32_t(i), r.game.level_time});
  }
}

void RtcwTesterMemory::back_to(int32_t now) {
  pressed.clear();
  std::erase_if(met, [now](const Press& p) { return p.at > now; });
}

void rtcw_tester_things(const RtcwGameRules& r, int32_t slot, const sb::WayLevel& level,
                        const RtcwTesterMemory& memory, std::vector<SoloThing>& out) {
  Reading(r, slot, level, memory, out).read();
}

int32_t rtcw_tester_meets(const RtcwGameRules& r, int32_t slot, sh::Vec3f from, sh::Vec3f to) {
  const RtcwTrace t = ge::gen3::space_trace(r.space, r.game.ents.data(), from, {}, {}, to, slot,
                                            gc::rtcw_mask_shot(true));
  if (t.fraction == 1) return sb::kSoloNobody;
  if (t.entity < 0 || t.entity >= gc::kRtcwEntityWorld) return sb::kSoloWalls;
  if (t.entity < kRtcwGameClients) {
    const int32_t cast = r.campaign.cast_in[size_t(t.entity)];
    return cast < 0 ? sb::kSoloWalls : kRtcwCastIds + cast;
  }
  return t.entity;
}

}  // namespace shooters_edge::server
