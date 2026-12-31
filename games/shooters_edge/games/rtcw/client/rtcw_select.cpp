// Return to Castle Wolfenstein's weapon and held item choice (rtcw_select.hpp).
//
// ge:summary Return to Castle Wolfenstein's weapon ring, its keys and what changes the choice
// ge:keywords rtcw rtcw_select weapon-select weapon-ring weaponbank weapalt weaplastused
// ge:keywords autoswitch out-of-ammo itemnext weapon-bar
// ge:skill shooter classic
// ge:test tests/rtcw_select_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_select.hpp"

#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"

#include <span>

namespace shooters_edge::client {

namespace gc = ge::classic;

namespace {

constexpr int32_t kEntityOffHand = 0x800;  // a chair or the like in the other hand

using Set = uint64_t;
constexpr Set bit(int32_t weapon) { return Set{1} << uint32_t(weapon); }
constexpr bool in(Set set, int32_t weapon) {
  return weapon > 0 && weapon < gc::kRtcwMpWeaponCount && (set & bit(weapon)) != 0;
}

struct RingPlace {
  int32_t weapon, group;
};
struct Pair {
  int32_t a, b;
};

// What a release's weapons are to the choice.
struct Arms {
  std::span<const RingPlace> ring;
  std::span<const Pair> twins;  // the same weapon in the other army's hands, both ways
  int32_t groups;
  Set one_handed;
  Set scopes;  // the other modes the first press only leaves
  Set square;  // a square picture in the bar, the rest one twice as wide
  // Pairs whose second stands in the first's place while it is on.
  Pair silencer, colts;
  int32_t (*other)(int32_t);
  int32_t (*clip)(int32_t);
  int32_t (*reserve)(int32_t);
};

constexpr RingPlace kSingleRing[] = {{gc::kRtcwWeaponKnife, 1},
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
                                     {gc::kRtcwWeaponTesla, 10}};
constexpr Pair kSingleTwins[] = {{gc::kRtcwWeaponLuger, gc::kRtcwWeaponColt},
                                 {gc::kRtcwWeaponMauser, gc::kRtcwWeaponGarand},
                                 {gc::kRtcwWeaponMp40, gc::kRtcwWeaponThompson},
                                 {gc::kRtcwWeaponGrenadeLauncher, gc::kRtcwWeaponGrenadePineapple}};

// Multiplayer's groups by what is in them.
constexpr int32_t kPistols = 2, kGuns = 3, kGrenades = 4;
constexpr RingPlace kMultiRing[] = {{gc::kRtcwMpWeaponKnife, 1},
                                    {gc::kRtcwMpWeaponLuger, kPistols},
                                    {gc::kRtcwMpWeaponColt, kPistols},
                                    {gc::kRtcwMpWeaponMp40, kGuns},
                                    {gc::kRtcwMpWeaponThompson, kGuns},
                                    {gc::kRtcwMpWeaponSten, kGuns},
                                    {gc::kRtcwMpWeaponMauser, kGuns},
                                    {gc::kRtcwMpWeaponGarand, kGuns},
                                    {gc::kRtcwMpWeaponPanzerfaust, kGuns},
                                    {gc::kRtcwMpWeaponVenom, kGuns},
                                    {gc::kRtcwMpWeaponFlamethrower, kGuns},
                                    {gc::kRtcwMpWeaponGrenadeLauncher, kGrenades},
                                    {gc::kRtcwMpWeaponGrenadePineapple, kGrenades},
                                    {gc::kRtcwMpWeaponMedicSyringe, 5},
                                    {gc::kRtcwMpWeaponPliers, 5},
                                    {gc::kRtcwMpWeaponSmokeGrenade, 5},
                                    {gc::kRtcwMpWeaponDynamite, 6},
                                    {gc::kRtcwMpWeaponMedkit, 6},
                                    {gc::kRtcwMpWeaponAmmo, 6}};
constexpr Pair kMultiTwins[] = {
    {gc::kRtcwMpWeaponLuger, gc::kRtcwMpWeaponColt},
    {gc::kRtcwMpWeaponMauser, gc::kRtcwMpWeaponGarand},
    {gc::kRtcwMpWeaponMp40, gc::kRtcwMpWeaponThompson},
    {gc::kRtcwMpWeaponGrenadeLauncher, gc::kRtcwMpWeaponGrenadePineapple}};

constexpr Set kSingleOneHanded = bit(gc::kRtcwWeaponKnife) | bit(gc::kRtcwWeaponLuger) |
                                 bit(gc::kRtcwWeaponSilencer) | bit(gc::kRtcwWeaponColt) |
                                 bit(gc::kRtcwWeaponGrenadeLauncher) |
                                 bit(gc::kRtcwWeaponGrenadePineapple);
constexpr Set kSingleScopes = bit(gc::kRtcwWeaponSniperrifle) | bit(gc::kRtcwWeaponSnooperscope) |
                              bit(gc::kRtcwWeaponFg42scope);
constexpr Set kMultiOneHanded = bit(gc::kRtcwMpWeaponKnife) | bit(gc::kRtcwMpWeaponLuger) |
                                bit(gc::kRtcwMpWeaponColt) | bit(gc::kRtcwMpWeaponGrenadeLauncher) |
                                bit(gc::kRtcwMpWeaponGrenadePineapple);
constexpr Set kMultiWide = bit(gc::kRtcwMpWeaponMp40) | bit(gc::kRtcwMpWeaponThompson) |
                           bit(gc::kRtcwMpWeaponSten) | bit(gc::kRtcwMpWeaponMauser) |
                           bit(gc::kRtcwMpWeaponGarand) | bit(gc::kRtcwMpWeaponVenom) |
                           bit(gc::kRtcwMpWeaponPanzerfaust) | bit(gc::kRtcwMpWeaponFlamethrower);

const Arms kSingleArms = {
    .ring = kSingleRing,
    .twins = kSingleTwins,
    .groups = 10,
    .one_handed = kSingleOneHanded,
    .scopes = kSingleScopes,
    .square = kSingleOneHanded | kSingleScopes | bit(gc::kRtcwWeaponAkimbo) |
              bit(gc::kRtcwWeaponDynamite),
    .silencer = {gc::kRtcwWeaponLuger, gc::kRtcwWeaponSilencer},
    .colts = {gc::kRtcwWeaponColt, gc::kRtcwWeaponAkimbo},
    .other = [](int32_t w) { return int32_t(gc::rtcw_sp_weapon_alternate(w)); },
    .clip = [](int32_t w) { return int32_t(gc::rtcw_sp_clip_slot(w)); },
    .reserve = [](int32_t w) { return int32_t(gc::rtcw_sp_ammo_slot(w)); },
};
// Neither a silencer nor a second colt there: their pairs match no weapon.
const Arms kMultiArms = {
    .ring = kMultiRing,
    .twins = kMultiTwins,
    .groups = 6,
    .one_handed = kMultiOneHanded,
    .scopes = bit(gc::kRtcwMpWeaponSniperrifle) | bit(gc::kRtcwMpWeaponSnooperscope),
    .square = ~kMultiWide,
    .silencer = {},
    .colts = {},
    .other = [](int32_t w) { return gc::rtcw_mp_weapon(w).alternate; },
    .clip = [](int32_t w) { return gc::rtcw_mp_weapon(w).clip_of; },
    .reserve = [](int32_t w) { return gc::rtcw_mp_weapon(w).ammo_of; },
};
const Arms& arms_of(gc::RtcwRelease release) {
  return release == gc::RtcwRelease::kSingle ? kSingleArms : kMultiArms;
}

int32_t twin_of(const Arms& arms, int32_t weapon) {
  for (const Pair& pair : arms.twins) {
    if (pair.a == weapon) return pair.b;
    if (pair.b == weapon) return pair.a;
  }
  return 0;
}

Set carried(const gc::RtcwPlayerState& ps) {
  return Set{uint32_t(ps.weapons[0])} | Set{uint32_t(ps.weapons[1])} << 32u;
}

// One group's stretch of the ring.
struct Stretch {
  int32_t first = 0, count = 0;
};
Stretch stretch_of(const Arms& arms, int32_t group) {
  Stretch s;
  for (int32_t at = 0; at < int32_t(arms.ring.size()); ++at) {
    if (arms.ring[size_t(at)].group != group) continue;
    if (s.count++ == 0) s.first = at;
  }
  return s;
}

// The choice with what the player holds beside it.
struct Hand {
  RtcwSelect& s;
  const gc::RtcwPlayerState& ps;
  int32_t now;
  const Arms& arms = arms_of(s.release);

  bool rounds(int32_t weapon) const {
    return ps.ammo[arms.reserve(weapon)] != 0 || ps.ammo_clip[arms.clip(weapon)] != 0;
  }
  bool scoped() const { return in(arms.scopes, s.chosen); }
  int32_t weapon_at(int32_t at) const {
    const int32_t weapon = arms.ring[size_t(at)].weapon;
    if (weapon == arms.silencer.a && s.silenced) return arms.silencer.b;
    if (weapon == arms.colts.a && s.two_colts) return arms.colts.b;
    return weapon;
  }
  int32_t place_of(int32_t weapon) const {  // -1: none of its own
    for (int32_t at = 0; at < int32_t(arms.ring.size()); ++at) {
      if (weapon_at(at) == weapon) return at;
    }
    return -1;
  }
  bool may(int32_t weapon) const {
    if ((ps.entity_flags & kEntityOffHand) != 0 && !in(arms.one_handed, weapon)) return false;
    // The campaign leaves a scope whatever is left in the rifle.
    if (s.release == gc::RtcwRelease::kSingle && scoped() && arms.other(s.chosen) == weapon)
      return true;
    return in(carried(ps), weapon) && rounds(weapon);
  }
  bool reloading() const { return ps.weapon_state == gc::kRtcwSpHandsReloading; }

  void take(int32_t from, int32_t to) {
    s.chosen_at = now;
    s.chosen = to;
    if (const int32_t at = place_of(to); at >= 0) {
      s.last_in_group[size_t(arms.ring[size_t(at)].group)] = to;
    }
    if (from == to) return;
    // A shot fired with the old one makes it the one to go back to. Changes with no shot between
    // them keep the older one, unless that is where this goes.
    const bool fired = from == s.last_fired;
    if (fired ? !in(arms.scopes, from) : s.before == to) s.before = from;
    RtcwSwitch change{.from = from, .to = to};
    if (arms.other(from) == to) {
      if (to == arms.silencer.b) change.sound = RtcwSwitchSound::kSilencerOn;
      if (to == arms.silencer.a) change.sound = RtcwSwitchSound::kSilencerOff;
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
    if (!scoped() || (s.release == gc::RtcwRelease::kMulti && !may(arms.other(s.chosen))))
      return false;
    take(s.chosen, arms.other(s.chosen));
    return true;
  }
  void along_ring(int32_t step) {
    if (leave_scope()) return;
    const int32_t at = place_of(scoped() ? arms.other(s.chosen) : s.chosen);
    const int32_t from = at >= 0 ? at + step : (step > 0 ? 0 : -1);
    take(s.chosen, round({.first = 0, .count = int32_t(arms.ring.size())}, from, step));
  }
  void along_group(int32_t step) {
    if (leave_scope()) return;
    const int32_t at = place_of(s.chosen);
    if (at < 0) return;
    const Stretch over = stretch_of(arms, arms.ring[size_t(at)].group);
    const int32_t to = round(over, at - over.first + step, step);
    if (to != 0 && to != s.chosen) take(s.chosen, to);
  }
};

int32_t group_of(const Hand& hand, int32_t weapon) {
  const int32_t at = hand.place_of(weapon);
  return at < 0 ? 0 : hand.arms.ring[size_t(at)].group;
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
  if (hand.reloading() || group <= 0 || group > hand.arms.groups) return;
  const Stretch over = stretch_of(hand.arms, group);
  const int32_t last = hand.place_of(hand.s.last_in_group[size_t(group)]);
  int32_t from = last < 0 ? 0 : last - over.first;
  if (last >= 0 && group_of(hand, hand.s.chosen) == group) ++from;
  if (const int32_t to = hand.round(over, from, 1); to != 0) hand.take(hand.s.chosen, to);
}

void weapon_key(Hand& hand, int32_t weapon) {
  if (hand.s.release == gc::RtcwRelease::kMulti) return group_key(hand, weapon);
  hand.s.chosen_at = hand.now;
  if (hand.reloading()) return;
  const int32_t group = group_of(hand, weapon);
  if (group == 0) {
    if (hand.may(weapon)) hand.take(hand.s.chosen, weapon);
    return;
  }
  const Stretch over = stretch_of(hand.arms, group);
  const bool same = group_of(hand, hand.s.chosen) == group;
  const int32_t from = hand.place_of(same ? hand.s.chosen : weapon) - over.first + (same ? 1 : 0);
  const int32_t to = hand.round(over, from, 1);
  if (to != 0 && to != hand.s.chosen) hand.take(hand.s.chosen, to);
}

void other_mode_key(Hand& hand, int32_t /*number*/) {
  if ((hand.ps.entity_flags & gc::kRtcwFlagMountedGun) != 0 || hand.reloading()) return;
  RtcwSelect& s = hand.s;
  const int32_t from = s.chosen;
  const Arms& arms = hand.arms;
  const int32_t other = arms.other(from);
  const int32_t to = other != 0 ? other : from;
  if (!hand.may(to)) return;
  if (from == arms.silencer.a || from == arms.silencer.b) {
    if ((hand.ps.entity_flags & kEntityOffHand) != 0) return;  // it takes two hands to screw on
    s.silenced = from == arms.silencer.a;
  }
  if (from == arms.colts.a || from == arms.colts.b) {
    s.two_colts = from == arms.colts.a;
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

bool is_new(const gc::RtcwPlayerState& ps, int32_t weapon) { return !in(carried(ps), weapon); }

bool wants(const Hand& hand, RtcwTakeUp rule, int32_t weapon) {
  if (rule == RtcwTakeUp::kNever || hand.reloading() || in(hand.arms.scopes, weapon)) return false;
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

void rtcw_select_reborn(RtcwSelect& select, const RtcwSelectSeen& seen) {
  select.chosen = seen.ps.weapon;
  select.chosen_at = seen.now_ms;
  select.held_at = 0;
}

void rtcw_select_empty(RtcwSelect& select, const RtcwSelectSeen& seen) {
  Hand hand{.s = select, .ps = seen.ps, .now = seen.now_ms};
  const int32_t spent = seen.ps.weapon;
  const bool multi = select.release == gc::RtcwRelease::kMulti;
  // The first of a group that may be chosen, taken.
  const auto one_of = [&](int32_t group) {
    const int32_t to = hand.round(stretch_of(hand.arms, group), 0, 1);
    if (to != 0) hand.take(spent, to);
    return to != 0;
  };
  if (multi && select.chosen == gc::kRtcwMpWeaponDynamite && hand.may(gc::kRtcwMpWeaponPliers))
    return hand.take(spent, gc::kRtcwMpWeaponPliers);
  if (multi && select.chosen == gc::kRtcwMpWeaponPanzerfaust &&
      (one_of(kPistols) || one_of(kGrenades)))
    return;
  if (hand.scoped()) {
    select.chosen = hand.arms.other(select.chosen);
    if (hand.may(select.chosen)) return hand.take(spent, select.chosen);
  }
  if (const int32_t twin = twin_of(hand.arms, select.chosen); hand.may(twin))
    return hand.take(spent, twin);
  if (multi && (one_of(kGuns) || one_of(kPistols))) return;
  if (const int32_t at = hand.place_of(select.chosen); at >= 0) {
    // Those after it in its group, then the group's first; the others wait for the ring's turn.
    const Stretch over = stretch_of(hand.arms, hand.arms.ring[size_t(at)].group);
    for (int32_t next = at + 1; next <= over.first + over.count; ++next) {
      const int32_t weapon = hand.weapon_at(next < over.first + over.count ? next : over.first);
      if (hand.may(weapon)) return hand.take(spent, weapon);
    }
  }
  hand.along_ring(1);
}

void rtcw_select_reloads(RtcwSelect& select, const RtcwSelectSeen& seen) {
  const int32_t weapon = seen.ps.weapon;
  Hand hand{.s = select, .ps = seen.ps, .now = seen.now_ms};
  if (in(hand.arms.scopes, weapon)) hand.take(weapon, hand.arms.other(weapon));
}

void rtcw_select_item_gone(RtcwSelect& select, const RtcwSelectSeen& seen) {
  Hand hand{.s = select, .ps = seen.ps, .now = seen.now_ms};
  const int32_t gone = select.held;
  item_round(hand, 1);
  if (select.held == gone) select.held = 0;
}

void rtcw_select_picked(RtcwSelect& select, const RtcwSelectSeen& seen, const RtcwSelectKeys& keys,
                        int32_t item) {
  const bool multi = select.release == gc::RtcwRelease::kMulti;
  const std::span<const gc::RtcwSpItem> items = multi ? gc::rtcw_mp_items() : gc::rtcw_sp_items();
  if (item <= 0 || size_t(item) >= items.size()) return;
  const gc::RtcwSpItem& row = items[size_t(item)];
  if (row.kind == gc::kRtcwItemHoldable && !multi) {
    select.held = row.tag;
    select.held_at = seen.now_ms;
  }
  if (row.kind != gc::kRtcwItemWeapon) return;
  const Hand hand{.s = select, .ps = seen.ps, .now = seen.now_ms};
  int32_t weapon = row.tag;
  if (multi && weapon == gc::kRtcwMpWeaponAmmo) return;  // a pack, not one to throw
  if (!multi && weapon == gc::kRtcwWeaponColt && !is_new(seen.ps, weapon))
    weapon = gc::kRtcwWeaponAkimbo;
  if ((seen.ps.entity_flags & kEntityOffHand) != 0 && !in(hand.arms.one_handed, weapon)) return;
  if (!wants(hand, keys.take_up, weapon)) return;
  select.chosen = weapon;
  select.chosen_at = seen.now_ms;
}

std::vector<hud::RtcwBarIcon> rtcw_weapon_bar(const RtcwSelect& select,
                                              const gc::RtcwPlayerState& ps) {
  constexpr float kSquare = 38, kWide = 72, kSmall = 18, kEdge = 4, kApart = 10, kField = 640;
  std::vector<hud::RtcwBarIcon> bar;
  if (ps.stats[gc::kRtcwStatHealth] <= 0 || select.chosen == 0) return bar;
  RtcwSelect copy = select;
  const Hand hand{.s = copy, .ps = ps, .now = 0};
  int32_t group = group_of(hand, select.chosen);
  if (group == 0) group = group_of(hand, hand.arms.other(select.chosen));
  const Stretch over = stretch_of(hand.arms, group);
  float y = kEdge;
  const auto icon = [&](int32_t weapon, float right, float w, float h) {
    if (!in(carried(ps), weapon)) return false;
    bar.push_back({.at = {right - w, y, w, h},
                   .weapon = weapon,
                   .lit = weapon == select.chosen,
                   .crossed = !hand.rounds(weapon)});
    return true;
  };
  for (int32_t at = over.first; at < over.first + over.count; ++at) {
    const int32_t weapon = hand.weapon_at(at);
    const float width = in(hand.arms.square, weapon) ? kSquare : kWide;
    if (!icon(weapon, kField - kEdge, width, kSquare)) continue;
    icon(hand.arms.other(weapon), kField - kEdge - width - kEdge, kSmall, kSmall);
    y += kSquare + kApart;
  }
  return bar;
}

}  // namespace shooters_edge::client
