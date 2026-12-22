// Return to Castle Wolfenstein's weapon and held item choice (rtcw_select.hpp).
//
// ge:summary Return to Castle Wolfenstein's weapon ring, its keys and what changes the choice
// ge:keywords rtcw rtcw_select weapon-select weapon-ring weaponbank weapalt weaplastused
// ge:keywords autoswitch out-of-ammo itemnext weapon-bar
// ge:skill shooter classic
// ge:test tests/rtcw_select_test.cpp
#include "shooters_edge/rtcw/client/rtcw_select.hpp"

#include "shooters_edge/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_items.hpp"

#include <span>

namespace shooters_edge::client {

namespace gc = ge::classic;

namespace {

constexpr int32_t kEntityOffHand = 0x800;  // a chair or the like in the other hand

constexpr uint32_t bit(int32_t weapon) { return 1u << uint32_t(weapon); }
constexpr uint32_t kOneHanded = bit(gc::kRtcwWeaponKnife) | bit(gc::kRtcwWeaponLuger) |
                                bit(gc::kRtcwWeaponSilencer) | bit(gc::kRtcwWeaponColt) |
                                bit(gc::kRtcwWeaponGrenadeLauncher) |
                                bit(gc::kRtcwWeaponGrenadePineapple);
constexpr uint32_t kScopes = bit(gc::kRtcwWeaponSniperrifle) | bit(gc::kRtcwWeaponSnooperscope) |
                             bit(gc::kRtcwWeaponFg42scope);
// Pistols, grenades and the knife have a square picture in the bar, the rest one twice as wide.
constexpr uint32_t kSquarePicture =
    kOneHanded | bit(gc::kRtcwWeaponAkimbo) | bit(gc::kRtcwWeaponDynamite) | kScopes;

constexpr bool in(uint32_t set, int32_t weapon) {
  return weapon > 0 && weapon < gc::kRtcwWeaponCount && (set & bit(weapon)) != 0;
}

struct RingPlace {
  int32_t weapon, group;
};
constexpr std::array<RingPlace, 16> kRing = {{{gc::kRtcwWeaponKnife, 1},
                                              {gc::kRtcwWeaponLuger, 2},
                                              {gc::kRtcwWeaponColt, 2},
                                              {gc::kRtcwWeaponMp40, 3},
                                              {gc::kRtcwWeaponThompson, 3},
                                              {gc::kRtcwWeaponSten, 3},
                                              {gc::kRtcwWeaponMauser, 4},
                                              {gc::kRtcwWeaponGarand, 4},
                                              {gc::kRtcwWeaponFg42, 5},
                                              {gc::kRtcwWeaponGrenadeLauncher, 6},
                                              {gc::kRtcwWeaponGrenadePineapple, 6},
                                              {gc::kRtcwWeaponDynamite, 6},
                                              {gc::kRtcwWeaponPanzerfaust, 7},
                                              {gc::kRtcwWeaponVenom, 8},
                                              {gc::kRtcwWeaponFlamethrower, 9},
                                              {gc::kRtcwWeaponTesla, 10}}};
constexpr int32_t kPlaces = 16;

// The same weapon in the other army's hands, both ways.
constexpr int32_t kTwins[4][2] = {
    {gc::kRtcwWeaponLuger, gc::kRtcwWeaponColt},
    {gc::kRtcwWeaponMauser, gc::kRtcwWeaponGarand},
    {gc::kRtcwWeaponMp40, gc::kRtcwWeaponThompson},
    {gc::kRtcwWeaponGrenadeLauncher, gc::kRtcwWeaponGrenadePineapple}};

int32_t twin_of(int32_t weapon) {
  for (const auto& pair : kTwins) {
    if (pair[0] == weapon) return pair[1];
    if (pair[1] == weapon) return pair[0];
  }
  return 0;
}

bool has_rounds(const gc::RtcwPlayerState& ps, int32_t weapon) {
  return ps.ammo[gc::rtcw_sp_ammo_slot(weapon)] != 0 ||
         ps.ammo_clip[gc::rtcw_sp_clip_slot(weapon)] != 0;
}

// One group's stretch of the ring.
struct Stretch {
  int32_t first = 0, count = 0;
};
Stretch stretch_of(int32_t group) {
  Stretch s;
  for (int32_t at = 0; at < kPlaces; ++at) {
    if (kRing[size_t(at)].group != group) continue;
    if (s.count++ == 0) s.first = at;
  }
  return s;
}

// The choice with what the player holds beside it.
struct Hand {
  RtcwSelect& s;
  const gc::RtcwPlayerState& ps;
  int32_t now;

  int32_t weapon_at(int32_t at) const {
    const int32_t weapon = kRing[size_t(at)].weapon;
    if (weapon == gc::kRtcwWeaponLuger && s.silenced) return gc::kRtcwWeaponSilencer;
    if (weapon == gc::kRtcwWeaponColt && s.two_colts) return gc::kRtcwWeaponAkimbo;
    return weapon;
  }
  int32_t place_of(int32_t weapon) const {  // -1: none of its own
    for (int32_t at = 0; at < kPlaces; ++at) {
      if (weapon_at(at) == weapon) return at;
    }
    return -1;
  }
  bool may(int32_t weapon) const {
    if (weapon <= 0 || weapon >= gc::kRtcwWeaponCount) return false;
    if ((ps.entity_flags & kEntityOffHand) != 0 && !in(kOneHanded, weapon)) return false;
    if (in(kScopes, s.chosen) && gc::rtcw_sp_weapon_alternate(s.chosen) == weapon) return true;
    return in(uint32_t(ps.weapons[0]), weapon) && has_rounds(ps, weapon);
  }
  bool reloading() const { return ps.weapon_state == gc::kRtcwSpHandsReloading; }

  void take(int32_t from, int32_t to) {
    s.chosen_at = now;
    s.chosen = to;
    if (const int32_t at = place_of(to); at >= 0) {
      s.last_in_group[size_t(kRing[size_t(at)].group)] = to;
    }
    if (from == to) return;
    // A shot fired with the old one makes it the one to go back to. Changes with no shot between
    // them keep the older one, unless that is where this goes.
    const bool fired = from == s.last_fired;
    if (fired ? !in(kScopes, from) : s.before == to) s.before = from;
    RtcwSwitch change{.from = from, .to = to};
    if (gc::rtcw_sp_weapon_alternate(from) == to) {
      if (to == gc::kRtcwWeaponSilencer) change.sound = RtcwSwitchSound::kSilencerOn;
      if (to == gc::kRtcwWeaponLuger) change.sound = RtcwSwitchSound::kSilencerOff;
    }
    s.switches.push_back(change);
  }

  // The first that may be chosen of a stretch, from its place `from` on (it wraps), `step` at a
  // time, once round; 0 for none.
  int32_t round(Stretch over, int32_t from, int32_t step) const {
    for (int32_t k = 0; k < over.count; ++k) {
      const int32_t off = (from + step * k) % over.count;
      const int32_t weapon = weapon_at(over.first + (off < 0 ? off + over.count : off));
      if (may(weapon)) return weapon;
    }
    return 0;
  }

  bool leave_scope() {
    if (!in(kScopes, s.chosen)) return false;
    take(s.chosen, gc::rtcw_sp_weapon_alternate(s.chosen));
    return true;
  }
  void along_ring(int32_t step) {
    if (leave_scope()) return;
    const int32_t at = place_of(s.chosen);
    const int32_t from = at >= 0 ? at + step : (step > 0 ? 0 : -1);
    take(s.chosen, round({.first = 0, .count = kPlaces}, from, step));
  }
  void along_group(int32_t step) {
    if (leave_scope()) return;
    const int32_t at = place_of(s.chosen);
    if (at < 0) return;
    const Stretch over = stretch_of(kRing[size_t(at)].group);
    const int32_t to = round(over, at - over.first + step, step);
    if (to != 0 && to != s.chosen) take(s.chosen, to);
  }
};

int32_t group_of(const Hand& hand, int32_t weapon) {
  const int32_t at = hand.place_of(weapon);
  return at < 0 ? 0 : kRing[size_t(at)].group;
}

void ring_key(Hand& hand, int32_t step) {
  hand.s.chosen_at = hand.now;
  if (!hand.reloading()) hand.along_ring(step);
}
void next_key(Hand& hand, int32_t /*number*/) { ring_key(hand, 1); }
void previous_key(Hand& hand, int32_t /*number*/) { ring_key(hand, -1); }
void next_in_group_key(Hand& hand, int32_t /*number*/) {
  hand.s.chosen_at = hand.now;
  hand.along_group(1);
}
void previous_in_group_key(Hand& hand, int32_t /*number*/) {
  hand.s.chosen_at = hand.now;
  hand.along_group(-1);
}

void group_key(Hand& hand, int32_t group) {
  hand.s.chosen_at = hand.now;
  if (hand.reloading() || group <= 0 || group > kRtcwWeaponGroups) return;
  const Stretch over = stretch_of(group);
  const int32_t last = hand.place_of(hand.s.last_in_group[size_t(group)]);
  int32_t from = last < 0 ? 0 : last - over.first;
  if (last >= 0 && group_of(hand, hand.s.chosen) == group) ++from;
  if (const int32_t to = hand.round(over, from, 1); to != 0) hand.take(hand.s.chosen, to);
}

void weapon_key(Hand& hand, int32_t weapon) {
  hand.s.chosen_at = hand.now;
  if (hand.reloading()) return;
  const int32_t group = group_of(hand, weapon);
  if (group == 0) {
    if (hand.may(weapon)) hand.take(hand.s.chosen, weapon);
    return;
  }
  const Stretch over = stretch_of(group);
  const bool same = group_of(hand, hand.s.chosen) == group;
  const int32_t from = hand.place_of(same ? hand.s.chosen : weapon) - over.first + (same ? 1 : 0);
  const int32_t to = hand.round(over, from, 1);
  if (to != 0 && to != hand.s.chosen) hand.take(hand.s.chosen, to);
}

void other_mode_key(Hand& hand, int32_t /*number*/) {
  if ((hand.ps.entity_flags & gc::kRtcwFlagMountedGun) != 0 || hand.reloading()) return;
  RtcwSelect& s = hand.s;
  const int32_t from = s.chosen;
  const int32_t other = gc::rtcw_sp_weapon_alternate(from);
  const int32_t to = other != 0 ? other : from;
  if (!hand.may(to)) return;
  if (from == gc::kRtcwWeaponLuger || from == gc::kRtcwWeaponSilencer) {
    if ((hand.ps.entity_flags & kEntityOffHand) != 0) return;  // it takes two hands to screw on
    s.silenced = from == gc::kRtcwWeaponLuger;
  }
  if (from == gc::kRtcwWeaponColt || from == gc::kRtcwWeaponAkimbo) {
    s.two_colts = from == gc::kRtcwWeaponColt;
  }
  hand.take(from, to);
}

void last_used_key(Hand& hand, int32_t /*number*/) {
  RtcwSelect& s = hand.s;
  s.chosen_at = hand.now;
  if (hand.reloading()) return;
  if (s.before == 0) {
    s.before = s.chosen;
  } else if (hand.may(s.before)) {
    hand.take(s.chosen, s.before);
  } else {
    s.before = 0;
  }
}

void item_round(Hand& hand, int32_t step) {
  RtcwSelect& s = hand.s;
  s.held_at = hand.now;
  s.chosen_at = 0;  // the two bars never stand together
  for (int32_t k = 1; k < gc::kRtcwHoldCount; ++k) {
    const int32_t item = (s.held + step * k + gc::kRtcwHoldCount * 2) % gc::kRtcwHoldCount;
    if (hand.ps.holdable[item] == 0) continue;
    s.held = item;
    return;
  }
}
void next_item_key(Hand& hand, int32_t /*number*/) { item_round(hand, 1); }
void previous_item_key(Hand& hand, int32_t /*number*/) { item_round(hand, -1); }

struct KeyWord {
  std::string_view word;
  void (*run)(Hand&, int32_t);
  bool waits;  // for the gap after the last key
  bool wheel;  // zooms while a scope or the binoculars are up
};
constexpr KeyWord kWords[] = {
    {"weapnext", next_key, true, true},
    {"weapprev", previous_key, true, true},
    {"weapnextinbank", next_in_group_key, true, true},
    {"weapprevinbank", previous_in_group_key, true, true},
    {"weaponbank", group_key, true, false},
    {"weapon", weapon_key, false, false},
    {"weapalt", other_mode_key, true, false},
    {"weaplastused", last_used_key, true, false},
    {"itemnext", next_item_key, false, false},
    {"itemprev", previous_item_key, false, false},
};

bool is_new(const gc::RtcwPlayerState& ps, int32_t weapon) {
  return !in(uint32_t(ps.weapons[0]), weapon);
}

bool wants(const Hand& hand, RtcwTakeUp rule, int32_t weapon) {
  if (rule == RtcwTakeUp::kNever || hand.reloading() || in(kScopes, weapon)) return false;
  if (hand.s.chosen == 0 || rule == RtcwTakeUp::kAlways) return true;
  const bool fresh = is_new(hand.ps, weapon);
  // Better is a later group. A mode with no place in the ring compares with nothing.
  const int32_t mine = group_of(hand, hand.s.chosen), its = group_of(hand, weapon);
  const bool compared = mine != 0 && its != 0;
  const bool better = compared && its > mine;
  switch (rule) {
    case RtcwTakeUp::kNew:
      return fresh;
    case RtcwTakeUp::kBetter:
      return better;
    case RtcwTakeUp::kNewOrBetter:
      return fresh || better;
    default:
      return fresh && (better || !compared);
  }
}

}  // namespace

bool rtcw_select_key(RtcwSelect& select, const RtcwSelectSeen& seen, const RtcwSelectKeys& keys,
                     bool zoomed, std::string_view word, int32_t number) {
  for (const KeyWord& k : kWords) {
    if (k.word != word) continue;
    if (k.wheel && zoomed && (keys.wheel_zooms == 1 || keys.wheel_zooms == 2)) return false;
    if (k.waits && seen.now_ms - select.chosen_at < keys.key_gap_ms) return true;
    Hand hand{.s = select, .ps = seen.ps, .now = seen.now_ms};
    k.run(hand, number);
    return true;
  }
  return false;
}

void rtcw_select_frame(RtcwSelect& select, const RtcwSelectSeen& seen) {
  const gc::RtcwPlayerState& ps = seen.ps;
  if (select.chosen == 0 && ps.weapon != 0) {
    select.chosen = ps.weapon;
    select.chosen_at = seen.now_ms;
  }
  const float* v = ps.velocity;
  constexpr auto kLimit = float(kRtcwScopeRunSpeed * kRtcwScopeRunSpeed);
  if (v[0] * v[0] + v[1] * v[1] + v[2] * v[2] > kLimit) {
    Hand{.s = select, .ps = ps, .now = seen.now_ms}.leave_scope();
  }
}

void rtcw_select_fired(RtcwSelect& select, int32_t weapon) { select.last_fired = weapon; }

void rtcw_select_empty(RtcwSelect& select, const RtcwSelectSeen& seen) {
  Hand hand{.s = select, .ps = seen.ps, .now = seen.now_ms};
  const int32_t spent = seen.ps.weapon;
  if (in(kScopes, select.chosen)) {
    select.chosen = gc::rtcw_sp_weapon_alternate(select.chosen);
    if (hand.may(select.chosen)) return hand.take(spent, select.chosen);
  }
  if (const int32_t twin = twin_of(select.chosen); hand.may(twin)) return hand.take(spent, twin);
  if (const int32_t at = hand.place_of(select.chosen); at >= 0) {
    // Those after it in its group, then the group's first; the others wait for the ring's turn.
    const Stretch over = stretch_of(kRing[size_t(at)].group);
    for (int32_t next = at + 1; next <= over.first + over.count; ++next) {
      const int32_t weapon = hand.weapon_at(next < over.first + over.count ? next : over.first);
      if (hand.may(weapon)) return hand.take(spent, weapon);
    }
  }
  hand.along_ring(1);
}

void rtcw_select_reloads(RtcwSelect& select, const RtcwSelectSeen& seen) {
  const int32_t weapon = seen.ps.weapon;
  if (!in(kScopes, weapon)) return;
  Hand{.s = select, .ps = seen.ps, .now = seen.now_ms}.take(weapon,
                                                            gc::rtcw_sp_weapon_alternate(weapon));
}

void rtcw_select_item_gone(RtcwSelect& select, const RtcwSelectSeen& seen) {
  Hand hand{.s = select, .ps = seen.ps, .now = seen.now_ms};
  const int32_t gone = select.held;
  item_round(hand, 1);
  if (select.held == gone) select.held = 0;
}

void rtcw_select_picked(RtcwSelect& select, const RtcwSelectSeen& seen, const RtcwSelectKeys& keys,
                        int32_t item) {
  const std::span<const gc::RtcwSpItem> items = gc::rtcw_sp_items();
  if (item <= 0 || size_t(item) >= items.size()) return;
  const gc::RtcwSpItem& row = items[size_t(item)];
  if (row.kind == gc::kRtcwItemHoldable) {
    select.held = row.tag;
    select.held_at = seen.now_ms;
  }
  if (row.kind != gc::kRtcwItemWeapon) return;
  const Hand hand{.s = select, .ps = seen.ps, .now = seen.now_ms};
  int32_t weapon = row.tag;
  if (weapon == gc::kRtcwWeaponColt && !is_new(seen.ps, weapon)) weapon = gc::kRtcwWeaponAkimbo;
  if ((seen.ps.entity_flags & kEntityOffHand) != 0 && !in(kOneHanded, weapon)) return;
  if (!wants(hand, keys.take_up, weapon)) return;
  select.chosen = weapon;
  select.chosen_at = seen.now_ms;
}

std::vector<RtcwBarIcon> rtcw_weapon_bar(const RtcwSelect& select, const gc::RtcwPlayerState& ps) {
  constexpr float kSquare = 38, kWide = 72, kSmall = 18, kEdge = 4, kApart = 10, kField = 640;
  std::vector<RtcwBarIcon> bar;
  if (ps.stats[gc::kRtcwStatHealth] <= 0 || select.chosen == 0) return bar;
  RtcwSelect copy = select;
  const Hand hand{.s = copy, .ps = ps, .now = 0};
  int32_t group = group_of(hand, select.chosen);
  if (group == 0) group = group_of(hand, gc::rtcw_sp_weapon_alternate(select.chosen));
  const Stretch over = stretch_of(group);
  float y = kEdge;
  const auto icon = [&](int32_t weapon, float right, float w, float h) {
    if (!in(uint32_t(ps.weapons[0]), weapon)) return false;
    bar.push_back({.x = right - w,
                   .y = y,
                   .w = w,
                   .h = h,
                   .weapon = weapon,
                   .lit = weapon == select.chosen,
                   .crossed = !has_rounds(ps, weapon)});
    return true;
  };
  for (int32_t at = over.first; at < over.first + over.count; ++at) {
    const int32_t weapon = hand.weapon_at(at);
    const float width = in(kSquarePicture, weapon) ? kSquare : kWide;
    if (!icon(weapon, kField - kEdge, width, kSquare)) continue;
    icon(gc::rtcw_sp_weapon_alternate(weapon), kField - kEdge - width - kEdge, kSmall, kSmall);
    y += kSquare + kApart;
  }
  return bar;
}

}  // namespace shooters_edge::client
