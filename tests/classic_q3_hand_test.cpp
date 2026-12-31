// Tests: the weapon a Quake III Arena player's commands name (games/shooters_edge/games/q3/defs/
// q3_hand.hpp). A new life takes the weapon the rules put in hand; a weapon picked up is taken
// when autoswitch is on, the machinegun never, and nothing with it off; a trigger pulled on an
// empty weapon moves to the highest weapon with rounds; a key takes a weapon carried, empty or
// not, and no other; the step goes round the weapons with rounds, past the gauntlet, both ways.
//
// ge:summary Test: Quake III Arena's weapon in hand by life, pickup, empty click, key and step
// ge:keywords test q3 q3-hand autoswitch weapnext weapprev out-of-ammo weapon-key event-ring
// ge:skill classic testing
#include "check.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_hand.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"

namespace {

using namespace ge::classic;  // NOLINT(google-build-using-namespace)

// A player on their first life with the gauntlet and a loaded machinegun, the machinegun in hand.
Q3PlayerState fresh() {
  Q3PlayerState ps{};
  ps.persistant[kQ3PersSpawnCount] = 1;
  ps.stats[kQ3StatWeapons] = (1 << kQ3Gauntlet) | (1 << kQ3Machinegun);
  ps.ammo[kQ3Gauntlet] = -1;
  ps.ammo[kQ3Machinegun] = 100;
  ps.weapon = kQ3Machinegun;
  return ps;
}

void carry(Q3PlayerState& ps, int weapon, int rounds) {
  ps.stats[kQ3StatWeapons] |= 1 << weapon;
  ps.ammo[weapon] = rounds;
}

// `weapon` picked up off the floor, as the rules tell it: carried, and the pickup's event.
void pick_up(Q3PlayerState& ps, const char* class_name, int weapon, int rounds, bool outside) {
  carry(ps, weapon, rounds);
  const int32_t row = q3_find_item(class_name);
  CHECK(row > 0);
  if (!outside) {
    q3_add_event(ps, kQ3EvItemPickup, row);
    return;
  }
  const int32_t turn = ((ps.external_event & kQ3EventBits) + kQ3EventBit1) & kQ3EventBits;
  ps.external_event = kQ3EvItemPickup | turn;
  ps.external_event_parm = row;
}

TEST(a_new_life_takes_the_weapon_the_rules_put_in_hand) {
  Q3PlayerState ps = fresh();
  Q3WeaponHand hand;
  q3_hand_look(hand, ps, true);
  CHECK(hand.wanted == kQ3Machinegun);
  carry(ps, kQ3RocketLauncher, 10);
  CHECK(q3_hand_pick(hand, ps, kQ3RocketLauncher));
  // Dead and back: the old life's events are nothing to the new one.
  q3_add_event(ps, kQ3EvNoAmmo, 0);
  ps = fresh();
  ps.persistant[kQ3PersSpawnCount] = 2;
  ps.event_sequence = 7;
  q3_hand_look(hand, ps, true);
  CHECK(hand.wanted == kQ3Machinegun);
}

TEST(a_weapon_picked_up_is_taken_in_hand_when_autoswitch_is_on) {
  for (const bool outside : {false, true}) {
    Q3PlayerState ps = fresh();
    Q3WeaponHand hand;
    q3_hand_look(hand, ps, true);
    pick_up(ps, "weapon_shotgun", kQ3Shotgun, 10, outside);
    q3_hand_look(hand, ps, true);
    CHECK(hand.wanted == kQ3Shotgun);
    // Looked at again, the same event is not a second pickup.
    CHECK(q3_hand_pick(hand, ps, kQ3Machinegun));
    q3_hand_look(hand, ps, true);
    CHECK(hand.wanted == kQ3Machinegun);
    // One already carried is taken in hand all the same; the machinegun never.
    pick_up(ps, "weapon_shotgun", kQ3Shotgun, 20, outside);
    q3_hand_look(hand, ps, true);
    CHECK(hand.wanted == kQ3Shotgun);
    pick_up(ps, "weapon_machinegun", kQ3Machinegun, 150, outside);
    q3_hand_look(hand, ps, true);
    CHECK(hand.wanted == kQ3Shotgun);
    // Off: the weapon in hand stays.
    pick_up(ps, "weapon_railgun", kQ3Railgun, 10, outside);
    q3_hand_look(hand, ps, false);
    CHECK(hand.wanted == kQ3Shotgun);
    // Something that is no weapon moves nothing.
    q3_add_event(ps, kQ3EvItemPickup, q3_find_item("item_health"));
    q3_hand_look(hand, ps, true);
    CHECK(hand.wanted == kQ3Shotgun);
  }
}

TEST(a_trigger_pulled_on_an_empty_weapon_moves_to_the_best_with_rounds) {
  Q3PlayerState ps = fresh();
  Q3WeaponHand hand;
  q3_hand_look(hand, ps, true);
  carry(ps, kQ3Shotgun, 5);
  carry(ps, kQ3RocketLauncher, 0);
  carry(ps, kQ3Railgun, 0);
  // A key takes an empty weapon: nothing moves until the trigger clicks.
  CHECK(q3_hand_pick(hand, ps, kQ3Railgun));
  q3_hand_look(hand, ps, true);
  CHECK(hand.wanted == kQ3Railgun);
  q3_add_event(ps, kQ3EvNoAmmo, 0);
  q3_hand_look(hand, ps, true);
  CHECK(hand.wanted == kQ3Shotgun);
  // With nothing loaded it is the gauntlet.
  ps.ammo[kQ3Shotgun] = 0;
  ps.ammo[kQ3Machinegun] = 0;
  q3_add_event(ps, kQ3EvNoAmmo, 0);
  q3_hand_look(hand, ps, true);
  CHECK(hand.wanted == kQ3Gauntlet);
}

TEST(a_key_takes_a_weapon_carried_and_no_other) {
  Q3PlayerState ps = fresh();
  Q3WeaponHand hand;
  q3_hand_look(hand, ps, true);
  CHECK(!q3_hand_pick(hand, ps, kQ3Railgun));
  CHECK(!q3_hand_pick(hand, ps, 0));
  CHECK(!q3_hand_pick(hand, ps, 99));
  CHECK(hand.wanted == kQ3Machinegun);
  CHECK(q3_hand_pick(hand, ps, kQ3Gauntlet));
  CHECK(hand.wanted == kQ3Gauntlet);
}

TEST(the_step_goes_round_the_weapons_with_rounds_past_the_gauntlet) {
  Q3PlayerState ps = fresh();
  Q3WeaponHand hand;
  q3_hand_look(hand, ps, true);
  // Alone, the machinegun stays: the gauntlet is never stepped to.
  q3_hand_step(hand, ps, 1);
  CHECK(hand.wanted == kQ3Machinegun);
  carry(ps, kQ3Shotgun, 10);
  carry(ps, kQ3RocketLauncher, 0);
  carry(ps, kQ3Railgun, 5);
  q3_hand_step(hand, ps, 1);
  CHECK(hand.wanted == kQ3Shotgun);
  q3_hand_step(hand, ps, 1);  // past the empty rocket launcher
  CHECK(hand.wanted == kQ3Railgun);
  q3_hand_step(hand, ps, 1);  // round, past the gauntlet
  CHECK(hand.wanted == kQ3Machinegun);
  q3_hand_step(hand, ps, -1);
  CHECK(hand.wanted == kQ3Railgun);
  q3_hand_step(hand, ps, -1);
  CHECK(hand.wanted == kQ3Shotgun);
  CHECK(q3_weapon_ready(ps, kQ3Gauntlet));
  CHECK(!q3_weapon_ready(ps, kQ3RocketLauncher));
  CHECK(!q3_weapon_ready(ps, kQ3Bfg));
}

}  // namespace
