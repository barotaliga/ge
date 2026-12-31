// The weapon a Quake III Arena player's commands name (q3_hand.hpp).
//
// ge:summary The weapon a Quake III Arena player asks for, moved by pickups, keys and empties
// ge:keywords q3 q3-hand autoswitch weapon-cycle out-of-ammo event-ring
// ge:skill classic shooter
// ge:test tests/classic_q3_hand_test.cpp
#include "shooters_edge/games/q3/defs/q3_hand.hpp"

#include <algorithm>
#include <utility>

#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"

namespace ge::classic {

namespace {

bool carried(const Q3PlayerState& ps, int weapon) {
  return weapon > kQ3WeaponNone && weapon < kQ3MaxWeapons &&
         (ps.stats[kQ3StatWeapons] & (1 << weapon)) != 0;
}

// The weapon an item's row is, or none.
int weapon_of_item(int32_t row) {
  const auto items = q3_items();
  if (row <= 0 || size_t(row) >= items.size() || items[size_t(row)].kind != kQ3ItemWeapon)
    return kQ3WeaponNone;
  return items[size_t(row)].tag;
}

void best_ready(Q3WeaponHand& hand, const Q3PlayerState& ps) {
  for (int w = kQ3MaxWeapons - 1; w > kQ3WeaponNone; --w)
    if (q3_weapon_ready(ps, w)) {
      hand.wanted = uint8_t(w);
      return;
    }
}

void happened(Q3WeaponHand& hand, const Q3PlayerState& ps, int32_t event, int32_t parm,
              bool autoswitch) {
  event &= ~kQ3EventBits;
  if (event == kQ3EvNoAmmo) {
    best_ready(hand, ps);
  } else if (event == kQ3EvItemPickup && autoswitch) {
    const int weapon = weapon_of_item(parm);
    if (weapon != kQ3WeaponNone && weapon != kQ3Machinegun) hand.wanted = uint8_t(weapon);
  }
}

}  // namespace

bool q3_weapon_ready(const Q3PlayerState& ps, int weapon) {
  return carried(ps, weapon) && ps.ammo[weapon] != 0;
}

void q3_hand_look(Q3WeaponHand& hand, const Q3PlayerState& ps, bool autoswitch) {
  const int32_t life = ps.persistant[kQ3PersSpawnCount];
  const int32_t count = ps.event_sequence;
  // The ring keeps the newest events only: older ones than it holds were never seen.
  const int32_t from = std::max(hand.events_read, count - kQ3MaxPlayerEvents);
  hand.events_read = count;
  // An event from outside the move (a pickup the player's client does not run ahead) changes its
  // two counting bits each time it is put there.
  const int32_t outside = ps.external_event;
  const int32_t was_outside = std::exchange(hand.outside_read, outside);
  if (hand.life != life) {  // a new life: what happened to the old one is nothing to this one
    hand.life = life;
    hand.wanted = uint8_t(ps.weapon);
    return;
  }
  for (int32_t n = from; n < count; ++n) {
    const int slot = n & (kQ3MaxPlayerEvents - 1);
    happened(hand, ps, ps.events[slot], ps.event_parms[slot], autoswitch);
  }
  if (outside != 0 && outside != was_outside)
    happened(hand, ps, outside, ps.external_event_parm, autoswitch);
}

bool q3_hand_pick(Q3WeaponHand& hand, const Q3PlayerState& ps, int weapon) {
  if (!carried(ps, weapon)) return false;
  hand.wanted = uint8_t(weapon);
  return true;
}

void q3_hand_step(Q3WeaponHand& hand, const Q3PlayerState& ps, int way) {
  int at = hand.wanted;
  for (int tried = 0; tried < kQ3MaxWeapons; ++tried) {
    at = (at + (way < 0 ? kQ3MaxWeapons - 1 : 1)) % kQ3MaxWeapons;
    if (at == kQ3Gauntlet || !q3_weapon_ready(ps, at)) continue;
    hand.wanted = uint8_t(at);
    return;
  }
}

}  // namespace ge::classic
