// THE TECHS of capture the flag on our Quake II server: four lasting powers, one of each on the
// map and one to a player, who keeps his until he throws it down or falls.
//
//   Disruptor Shield   half the harm that got past his armour
//   Power Amplifier    twice the harm he does
//   Time Accel         his weapons work twice as fast
//   AutoDoc            his health and the armour he wears grow back, to 150 each
//
// A tech lies as a dropped item (`Q2Server::drops`), so what draws, moves and saves one does it for
// these too. `techs_frame` keeps the set whole: one that nobody holds and that lies nowhere (the
// level just started, or its minute on the floor is over) is thrown up from a deathmatch start
// picked at random. `dmflags` 524288 plays without them.
//
// ge:summary Quake II's four techs: placed, taken, thrown down, and what each does for its owner
// ge:keywords q2-techs techs disruptor-shield power-amplifier time-accel autodoc item_tech1
// ge:keywords regeneration haste strength resistance drop-tech dmflags-524288 q2-ctf
// ge:skill shooter
// ge:test tests/shooters_edge_q2_techs_test.cpp
#pragma once

#include <cstdint>
#include <span>

namespace shooters_edge::server {

struct Q2Drop;
struct Q2Server;

// In the order of the item rows' `amount`, from 1.
enum class Q2Tech : uint8_t { none, shield, amplifier, accel, autodoc };
inline constexpr int kQ2Techs = 4;

// What the rules keep of a player's tech (`Q2Player::tech`), beside the item he holds. Level
// times, s.
struct Q2TechSeat {
  double told_at = -10;   // the last "one each" he was told
  double heard_at = -10;  // the last sound his tech made
  double heals_at = 0;    // the AutoDoc's next dose
};

bool techs_on(const Q2Server& s);
bool tech_item(int item);
Q2Tech tech_of(const Q2Server& s, int slot);
int tech_item_of(const Q2Server& s, int slot);  // its item row, -1 none

std::span<const char* const> tech_sounds();  // what a level lists

void techs_frame(Q2Server& s);
// Player `slot` touches `drop`: false when it is no tech; `taken` when it is his now.
bool tech_touch(Q2Server& s, int slot, const Q2Drop& drop, bool& taken);
// Thrown down by its owner (`drop tech`), and flung off as he dies or leaves.
void tech_drop(Q2Server& s, int slot);
void tech_lost(Q2Server& s, int slot);

// The harm `attacker` does, and what of it `target` feels once his armour has taken its share.
int tech_harm_done(const Q2Server& s, int attacker, int damage);
int tech_harm_felt(Q2Server& s, int target, int damage);
// He fired: what his tech is heard to do for it.
void tech_fired(Q2Server& s, int slot);

}  // namespace shooters_edge::server
