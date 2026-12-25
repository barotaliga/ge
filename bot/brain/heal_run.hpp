// A FIGHT BROKEN OFF FOR HEALTH THAT LIES NEAR, in a campaign: its monsters wait and its boxes do
// not come back, so a weak player runs for the box a few seconds off, firing as he goes, and turns
// to the fight again healthy. A foe at the box or on the way to it keeps him from it; one beside or
// behind him does not. The box is held as his goal until he has it, it is gone, or it has taken too
// long.
//
// (With nobody about, way_tend.hpp's breather takes what lies near.)
//
// ge:summary Weak in a campaign's fight: the health box near enough to run for, and holding to it
// ge:keywords heal_run heal weak health-box retreat break-off campaign monster fight
// ge:skill shooterbots bots
// ge:test tests/bot_heal_run_test.cpp
#pragma once

#include "bot/brain/fighter.hpp"

namespace ge::shooterbots {

// How strong he is as a fight wears him down, points of damage: his armour takes its share of each
// hit and no more, so it is worth no more than his health lets it be; and with his health low he is
// weak whatever he wears (boss2's hornet: 28 health under 154 armour, and dead a second later).
float heal_strength(const Stats& st);

// The longest run a player of `strong` (`heal_strength`) makes for a box in a fight, s; 0
// when he is fit to fight on.
double heal_run_most_s(float strong);

// The item he runs for at `t` from `at`, or -1.
int32_t heal_run(Fighter& f, const BotView& s, float strong, ge::shooter::Vec3f at, double t);

}  // namespace ge::shooterbots
