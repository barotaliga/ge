// Return to Castle Wolfenstein's items (rtcw_game_items.hpp).
//
// ge:summary Return to Castle Wolfenstein's items: put down, thrown by the dead, reached, taken
// ge:keywords rtcw item pickup drop dropped-weapon treasure clipboard respawn autoactivate
// ge:skill shooter
// ge:test tests/rtcw_game_items_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game_items.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

#include "gen3/contents.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_pickup.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_pickup.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_missile_path.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script_mover.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;

namespace {

// A map's item, by its flags.
constexpr int32_t kHangs = 1, kSpins = 2, kStays = 4, kComesBack = 8;
constexpr float kHalf = 10;
constexpr int32_t kSpinning = 0x400;

const gc::RtcwSpItem& row_of(const RtcwGameRules& r, int32_t item) {
  return r.game.single() ? gc::rtcw_sp_items()[size_t(item)] : gc::rtcw_mp_items()[size_t(item)];
}

RtcwItemOut* find(RtcwItems& items, int32_t entity) {
  const auto at = std::find_if(items.all.begin(), items.all.end(),
                               [&](const RtcwItemOut& i) { return i.entity == entity; });
  return at == items.all.end() ? nullptr : &*at;
}

void rest_at(RtcwEnt& e, sh::Vec3f at) {
  e.s.pos = {};
  for (int k = 0; k < 3; ++k) e.s.pos.base[k] = e.s.origin[k] = at[k];
  e.r.origin = at;
}

void show(RtcwGameRules& r, RtcwItemOut& i) {
  i.there = true;
  i.back_ms = 0;
  g3::space_link(r.space, r.game.ents[size_t(i.entity)]);
}

void hide(RtcwGameRules& r, RtcwItemOut& i) {
  i.there = false;
  g3::space_unlink(r.space, r.game.ents[size_t(i.entity)]);
}

// What a wearing-down item starts with: a helping for each look it has after the first.
int32_t helpings_of(const gc::RtcwSpItem& item) {
  if (item.kind != gc::kRtcwItemHealth && item.kind != gc::kRtcwItemAmmo &&
      item.kind != gc::kRtcwItemPowerup)
    return 0;
  const auto looks = std::find_if(std::begin(item.models), std::end(item.models),
                                  [](std::string_view m) { return m.empty(); });
  return std::max(int32_t(looks - std::begin(item.models)) - 1, 0);
}

// The map's item `i` put down where it lies; false when it is inside something.
bool put_down(RtcwGameRules& r, RtcwItemOut& i) {
  constexpr float kFar = 4096;
  RtcwEnt& e = r.game.ents[size_t(i.entity)];
  const sh::Vec3f at = e.r.origin;
  if (i.hangs) {
    rest_at(e, at);
    return true;
  }
  const sh::Vec3f lo = e.r.mins, hi{kHalf, kHalf, kHalf / 2};
  const sh::Vec3f down = at - sh::Vec3f{0, 0, kFar};
  const auto fall = [&](sh::Vec3f from) {
    return g3::space_trace(r.space, r.game.ents.data(), from, lo, hi, down, i.entity,
                           gc::kRtcwMaskSolid);
  };
  RtcwTrace way = fall(at);
  // One the map set a little into a shelf from above starts under it.
  if (way.start_solid) way = fall(at - sh::Vec3f{0, 0, kHalf});
  if (way.start_solid) return false;
  rest_at(e, way.end);
  e.s.ground_entity = way.entity;
  return true;
}

void put_all_down(RtcwGameRules& r) {
  r.items.down_ms = -1;
  for (RtcwItemOut& i : r.items.all) {
    if (!put_down(r, i)) {
      ++r.items.stuck;
      i.entity = -1;
    } else if (r.game.sp[size_t(i.entity)].target_name.empty()) {
      show(r, i);
    }
  }
  std::erase_if(r.items.all, [](const RtcwItemOut& i) { return i.entity < 0; });
}

// One step of an item in the air; false when it is gone.
bool falls(RtcwGameRules& r, RtcwItemOut& i) {
  constexpr float kKeeps = 0.5f, kRests = 40;
  RtcwEnt& e = r.game.ents[size_t(i.entity)];
  const int32_t was = r.game.previous_time, now = r.game.level_time;
  float to[3];
  rtcw_path_at(e.s.pos, now, to);
  const RtcwTrace met =
      g3::space_trace(r.space, r.game.ents.data(), e.r.origin, e.r.mins, e.r.maxs,
                      {to[0], to[1], to[2]}, i.entity, gc::kRtcwMaskSolid | gc::kRtcwMissileClip);
  e.r.origin = met.end;
  g3::space_link(r.space, e);
  const float fraction = met.start_solid ? 0 : met.fraction;
  if (fraction == 1) return true;
  const int32_t in = g3::space_point_contents(r.space, r.game.ents.data(), met.end, -1);
  if ((uint32_t(in) & g3::kContentsNoDrop) != 0) return false;
  const int32_t struck = was + int32_t(float(now - was) * fraction);
  const sh::Vec3f came = rtcw_path_rate_at(e.s.pos, struck);
  const sh::Vec3f goes = (came - met.normal * (2 * sh::dot(came, met.normal))) * kKeeps;
  if (met.normal.z > 0 && goes.z < kRests) {
    const sh::Vec3f up = met.end + sh::Vec3f{0, 0, 1};
    rest_at(e, {std::trunc(up.x), std::trunc(up.y), std::trunc(up.z)});
    e.s.ground_entity = met.entity;
  } else {
    e.r.origin = met.end + met.normal;
    e.s.pos.time = now;
    for (int k = 0; k < 3; ++k) {
      e.s.pos.base[k] = e.r.origin[k];
      e.s.pos.delta[k] = goes[k];
    }
  }
  g3::space_link(r.space, e);
  return true;
}

void drop(RtcwGameRules& r, const RtcwDrop& d) {
  constexpr float kAhead = 150, kUp = 200, kUpBy = 50;
  const int32_t item = gc::rtcw_sp_find_weapon_item(d.weapon);
  if (item == 0) return;
  const RtcwEnt& body = r.game.ents[size_t(d.slot)];
  const float yaw = r.game.clients[size_t(d.slot)].view_angles[1];
  sh::Vec3f way = sh::angle_vectors({0, yaw, 0}).forward * kAhead;
  way.z += kUp + float(ge::core::range(r.dice, -1, 1)) * kUpBy;
  const float(&at)[3] = body.s.pos.base;
  rtcw_item_toss(r, {.item = item, .by = d.slot, .from = {at[0], at[1], at[2]}, .way = way});
}

// How many seconds a kind of thing stays away for before it comes back; 0: for good.
float back_after(const gc::RtcwSpItem& item, bool multi) {
  constexpr int32_t kGreatHealth = 100;
  switch (item.kind) {
    case gc::kRtcwItemWeapon:
      return 5;
    case gc::kRtcwItemAmmo:
      return 40;
    case gc::kRtcwItemHoldable:
      return 60;
    case gc::kRtcwItemPowerup:
      return 120;
    case gc::kRtcwItemKey:
      return 4;
    case gc::kRtcwItemArmor:
      return multi ? 25.0f : 0.0f;
    case gc::kRtcwItemHealth:
      return !multi ? 0.0f : item.quantity == kGreatHealth ? 120.0f : 35.0f;
    default:
      return 0;
  }
}

// How long until the map brings it back, in ms; 0: never.
int32_t gone_for(RtcwGameRules& r, const RtcwItemOut& i) {
  constexpr int32_t kSecondMs = 1000;
  if (i.dropped) return 0;
  const RtcwSpEntity& e = r.game.sp[size_t(i.entity)];
  const bool multi = !r.game.single();
  float seconds =
      multi || (e.spawnflags & kComesBack) != 0 ? back_after(row_of(r, i.item), multi) : 0;
  if (e.wait != 0) seconds = e.wait;
  if (e.random != 0)
    seconds = std::max(seconds + float(ge::core::range(r.dice, -1, 1)) * e.random, 1.0f);
  return seconds <= 0 ? 0 : int32_t(seconds * kSecondMs);
}

// The clipboard's page opened for its reader; false when it stays where it is.
bool read_page(RtcwGameRules& r, const RtcwItemOut& i, gc::RtcwPlayerState& ps) {
  gc::rtcw_add_event(ps, kRtcwSpEventPopup, r.game.ents[size_t(i.entity)].s.density);
  if (i.page != 0) gc::rtcw_add_event(ps, kRtcwSpEventGivePage, i.page);
  return i.dropped || (r.game.sp[size_t(i.entity)].spawnflags & kStays) == 0;
}

// Whether only the use key takes it.
bool by_hand_only(const RtcwGameRules& r, int32_t item) {
  const int32_t kind = row_of(r, item).kind;
  return kind == gc::kRtcwItemClipboard ||
         (!r.game.single() && (kind == gc::kRtcwItemHoldable || kind == gc::kRtcwItemTreasure));
}

// The gift of `i` to `ps`, by the list of the game played; false when it is of no use to it.
bool give(RtcwGameRules& r, const RtcwItemOut& i, gc::RtcwPlayerState& ps, int32_t helpings) {
  const gc::RtcwSpItem& item = row_of(r, i.item);
  const int32_t count = i.dropped ? i.count : r.game.sp[size_t(i.entity)].count;
  const gc::RtcwWorn* worn = gc::rtcw_worn(r.set.wear, r.set.release);
  if (gc::rtcw_worn_item(worn, i.item) != nullptr)
    return gc::rtcw_worn_take({.worn = worn,
                               .row = i.item,
                               .helpings = helpings,
                               .count = r.game.single() && i.dropped ? 0 : count,
                               .let_go = !r.game.single() && i.dropped,
                               .now = r.game.level_time},
                              ps, r.dice);
  if (r.game.single()) {
    const gc::RtcwOffer offer{.item = &item,
                              .helpings = helpings,
                              .count = i.dropped ? 0 : count,
                              .skill = r.game.skill,
                              .now = r.game.level_time};
    if (!gc::rtcw_sp_wants(offer, ps)) return false;
    gc::rtcw_sp_take(offer, ps, r.dice);
    return true;
  }
  const gc::RtcwMpOffer offer{.item = &item,
                              .helpings = helpings,
                              .count = count,
                              .let_go = i.dropped,
                              .now = r.game.level_time};
  if (!gc::rtcw_mp_wants(offer, ps)) return false;
  gc::rtcw_mp_take(offer, ps);
  return true;
}

void take(RtcwGameRules& r, RtcwItemOut& i, int32_t slot) {
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  RtcwEnt& e = r.game.ents[size_t(i.entity)];
  const gc::RtcwSpItem& item = row_of(r, i.item);
  const RtcwSpEntity* by = i.dropped ? nullptr : &r.game.sp[size_t(i.entity)];
  const bool in_parts = item.kind == gc::kRtcwItemHealth || item.kind == gc::kRtcwItemPowerup;
  const int32_t helpings = in_parts ? e.s.density : 0;
  if (!i.there || (e.r.contents & gc::kRtcwItem) == 0 || ps.stats[gc::kRtcwStatHealth] < 1) return;
  if (!give(r, i, ps, helpings)) return;
  if (!r.game.single() && rtcw_match_item_taken(r, i, slot)) return;
  if (item.kind == gc::kRtcwItemClipboard && !read_page(r, i, ps)) return;
  ++r.items.taken;
  if (item.kind == gc::kRtcwItemTreasure) {
    ++r.campaign.mission.treasure_found;
    rtcw_send_stats(r);
  }
  if (i.sound != 0) rtcw_tell_player(r, slot, kRtcwSpEventSound, i.sound);
  rtcw_tell_player(r, slot, i.sound != 0 ? kRtcwSpEventPickupQuiet : kRtcwSpEventPickup, i.item);
  if (item.kind == gc::kRtcwItemPowerup || item.kind == gc::kRtcwItemTeam) {
    RtcwEnt& told = rtcw_tell(r, e.r.origin, kRtcwSpEventPickupAll);
    told.s.event_parm = i.item;
    told.r.sv_flags |= kRtcwSvBroadcast;
  }
  // By number from here: what its targets do may move the list.
  const int32_t entity = i.entity;
  const bool forever = (by && by->wait == -1) || item.kind == gc::kRtcwItemTeam;
  if (by) rtcw_use_named(r, by->target, entity, slot);
  RtcwItemOut* left = find(r.items, entity);
  if (!left) return;
  const bool whole =
      gc::rtcw_worn_item(gc::rtcw_worn(r.set.wear, r.set.release), left->item) != nullptr;
  if (!forever && !whole && (helpings == 1 || helpings == 2)) {
    // A helping fewer; the last leaves the plate.
    e.s.density = helpings == 1 ? gc::kRtcwItemSpent : 1;
    return;
  }
  const int32_t away = forever ? 0 : gone_for(r, *left);
  hide(r, *left);
  left->back_ms = away == 0 ? 0 : r.game.level_time + away;
}

}  // namespace

void rtcw_item_spawn(RtcwGameRules& r, const RtcwSpEntity& e) {
  constexpr int32_t kSettleMs = 200, kPages = 64;
  const gc::RtcwSpItem& item = row_of(r, e.item);
  RtcwEnt& ent = r.game.ents[size_t(e.number)];
  RtcwItemOut& i = r.items.all.emplace_back();
  i.entity = e.number;
  i.item = e.item;
  i.hangs = (e.spawnflags & kHangs) != 0;
  const std::string_view noise = rtcw_sp_spawn_value(e.pairs, "noise");
  if (!noise.empty()) i.sound = rtcw_file_number(r, kRtcwSpTextSounds, noise);

  ent.s.type = kRtcwTypeItem;
  ent.s.model = e.item;
  ent.s.frame = e.stand;  // the tag of its stand
  if (!e.model.empty()) ent.s.model2 = rtcw_file_number(r, kRtcwSpTextModels, e.model);
  if ((e.spawnflags & kSpins) != 0) ent.s.flags |= kSpinning;
  ent.s.density = helpings_of(item);
  if (item.kind == gc::kRtcwItemClipboard) {
    const std::string_view page = rtcw_sp_spawn_value(e.pairs, "notebookpage");
    i.page = std::atoi(std::string(page).c_str());
    ent.s.density =
        rtcw_file_number(r, kRtcwSpTextClipboards,
                         e.message.empty() ? std::string_view("clip_test") : e.message, kPages);
  }
  ent.r.mins = {-kHalf, -kHalf, i.hangs ? -kHalf : 0};
  ent.r.maxs = {kHalf, kHalf, kHalf};
  ent.r.contents = gc::kRtcwTrigger | gc::kRtcwItem;
  r.items.down_ms = r.game.level_time + kSettleMs;
}

void rtcw_items_known(RtcwGameRules& r) {
  const bool multi = !r.game.single();
  std::string known(multi ? gc::rtcw_mp_items().size() : gc::rtcw_sp_items().size(), '0');
  const auto mark = [&](int32_t item) {
    if (item > 0) known[size_t(item)] = '1';
  };
  if (multi) {
    // Whatever a class carries is known, and so what it leaves behind.
    for (int32_t w = 1; w < gc::kRtcwMpWeaponCount; ++w) mark(gc::rtcw_mp_find_weapon_item(w));
    mark(gc::rtcw_mp_find_item("item_health"));
  } else {
    mark(gc::rtcw_sp_find_item_by_pickup("Med Health"));
  }
  for (const RtcwItemOut& i : r.items.all) mark(i.item);
  for (const RtcwCampaignCast& c : r.campaign.casts)
    for (const RtcwCastWeapon& w : c.setup.weapons) mark(gc::rtcw_sp_find_weapon_item(w.weapon));
  rtcw_say_text(r, kRtcwSpTextItems, known);
  if (!multi) rtcw_send_stats(r);
}

RtcwEnt& rtcw_item_toss(RtcwGameRules& r, const RtcwItemToss& toss) {
  RtcwEnt& e = rtcw_borrow(r);
  e.s.type = kRtcwTypeItem;
  e.s.model = toss.item;
  e.s.other_entity2 = 1;  // the clients know a dropped one by this
  e.s.flags = kRtcwMissileBouncesHalf;
  e.r.mins = {-kHalf, -kHalf, 0};
  e.r.maxs = {kHalf, kHalf, 2 * kHalf};
  e.r.contents = gc::kRtcwTrigger | gc::kRtcwItem;
  rest_at(e, toss.from);
  e.s.pos.kind = gc::kRtcwTrGravity;
  e.s.pos.time = r.game.level_time;
  for (int k = 0; k < 3; ++k) e.s.pos.delta[k] = toss.way[k];
  e.s.ground_entity = gc::kRtcwEntityNone;
  RtcwItemOut& i = r.items.all.emplace_back();
  i.entity = e.s.number;
  i.item = toss.item;
  i.dropped = true;
  i.by = toss.by;
  i.count = toss.count;
  i.gone_ms = toss.gone_ms;
  show(r, i);
  return e;
}

RtcwItemOut* rtcw_item_at(RtcwGameRules& r, int32_t entity) { return find(r.items, entity); }

void rtcw_item_away(RtcwGameRules& r, int32_t entity) {
  RtcwItemOut* i = find(r.items, entity);
  if (!i) return;
  hide(r, *i);
  i->back_ms = 0;
}

void rtcw_items_frame(RtcwGameRules& r) {
  const int32_t now = r.game.level_time;
  if (r.items.down_ms >= 0 && now >= r.items.down_ms) put_all_down(r);
  for (const RtcwDrop& d : r.campaign.drops) drop(r, d);
  r.campaign.drops.clear();
  for (RtcwItemOut& i : r.items.all) {
    RtcwEnt& e = r.game.ents[size_t(i.entity)];
    rtcw_hush(r, e);
    if (i.back_ms != 0 && now >= i.back_ms) rtcw_item_use(r, i.entity);
    if (!i.there) continue;
    if (i.gone_ms != 0 && now >= i.gone_ms) {
      hide(r, i);
      continue;
    }
    if (e.s.pos.kind != gc::kRtcwTrGravity) {
      // Pushed off what it lay on, it falls.
      if (i.hangs || e.s.ground_entity != gc::kRtcwEntityNone) continue;
      e.s.pos.kind = gc::kRtcwTrGravity;
      e.s.pos.time = now;
    }
    if (!falls(r, i)) hide(r, i);
  }
  // A dropped one that was taken or lost is no more.
  std::erase_if(r.items.all, [&](const RtcwItemOut& i) {
    if (!i.dropped || i.there) return false;
    rtcw_match_item_lost(r, i);
    rtcw_give_back(r, i.entity);
    return true;
  });
}

void rtcw_items_reached(RtcwGameRules& r, int32_t slot) {
  constexpr float kAside = 36;
  const float ahead = r.game.single() ? 44 : kAside, behind = r.game.single() ? 50 : kAside;
  if (r.game.single() && slot != 0) return;
  if (std::atoi(g3::info_get(r.seats[size_t(slot)].info, "cg_autoactivate").c_str()) == 0) return;
  const float(&at)[3] = r.game.clients[size_t(slot)].origin;
  std::vector<int32_t> near;
  for (const RtcwItemOut& i : r.items.all) {
    if (!i.there || by_hand_only(r, i.item)) continue;
    float lies[3];
    rtcw_path_at(r.game.ents[size_t(i.entity)].s.pos, r.game.level_time, lies);
    const float dx = at[0] - lies[0];
    if (dx <= ahead && dx >= -behind && std::fabs(at[1] - lies[1]) <= kAside &&
        std::fabs(at[2] - lies[2]) <= kAside)
      near.push_back(i.entity);
  }
  std::sort(near.begin(), near.end());
  for (const int32_t entity : near)
    if (RtcwItemOut* i = find(r.items, entity)) take(r, *i, slot);
}

bool rtcw_item_activate(RtcwGameRules& r, int32_t entity, int32_t slot) {
  RtcwItemOut* i = find(r.items, entity);
  if (!i) return false;
  take(r, *i, slot);
  return true;
}

bool rtcw_item_use(RtcwGameRules& r, int32_t entity) {
  RtcwItemOut* i = find(r.items, entity);
  if (!i) return false;
  show(r, *i);
  rtcw_tell_on(r, r.game.ents[size_t(entity)], kRtcwSpEventItemBack, 0);
  return true;
}

bool rtcw_item_crushed(RtcwGameRules& r, int32_t entity) {
  if (!find(r.items, entity)) return false;
  rtcw_item_away(r, entity);
  return true;
}

void rtcw_held_used(RtcwGameRules& r, int32_t slot, int32_t events_before) {
  constexpr int32_t kWineHeals = 25, kFreshMs = 60000;
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const int32_t last = ps.event_sequence;
  for (int32_t n = std::max(events_before, last - gc::kRtcwMaxEvents); n < last; ++n) {
    const int32_t held =
        (ps.events[n & (gc::kRtcwMaxEvents - 1)] & 0xff) - gc::kRtcwSpEventUseItem0;
    int32_t& health = ps.stats[gc::kRtcwStatHealth];
    if (held == gc::kRtcwHoldWine)
      health = std::min(health + kWineHeals, ps.stats[gc::kRtcwStatMaxHealth]);
    if (held == gc::kRtcwHoldStamina) ps.powerups[gc::kRtcwPowerNofatigue] = kFreshMs;
    if (held >= gc::kRtcwHoldBook1 && held <= gc::kRtcwHoldBook3)
      gc::rtcw_add_event(ps, kRtcwSpEventBook, held - gc::kRtcwHoldBook1 + 1);
  }
}

bool rtcw_send_stats(RtcwGameRules& r) {
  bool can_leave = false;
  rtcw_set_text(r, kRtcwSpTextStats, rtcw_mission_stats(r.campaign.mission, can_leave));
  return can_leave;
}

}  // namespace shooters_edge::server
