// THE FOUR TECHS, ONE CODE FOR EVERY RULES THAT PLAY WITH THEM: what each does for the one who has
// it, when the set is placed and what it is drawn and heard with. Quake II's own rules lay them
// down in capture the flag, any game's by classic remix's `cr_techs q2`.
//
//   Disruptor Shield   half the harm that got past his armour
//   Power Amplifier    twice the harm he does
//   Time Accel         his weapons work twice as fast
//   AutoDoc            his health and the armour he wears grow back, to 150 each
//
// One of each is about, and one to a player. A tech nobody has and that lies nowhere is thrown up
// from a start picked at random; one that lay a minute untouched is taken away, and so comes back
// elsewhere.
//
// ge:summary Quake II's four techs as one code for every game: what each does, its times and files
// ge:keywords q2_tech techs cr_techs sv_techs disruptor-shield power-amplifier time-accel autodoc
// ge:keywords item_tech1 one-path remix q2_techs_whole q2_tech_dose
// ge:skill shooter classic
// ge:test tests/shooters_edge_q2_hook_test.cpp
#pragma once

#include <cstdint>

namespace ge::classic {

enum class Q2Tech : uint8_t { none, shield, amplifier, accel, autodoc };
inline constexpr int kQ2Techs = 4;

struct Q2TechRow {
  const char *classname, *name, *model, *icon, *sound;
};
inline constexpr Q2TechRow kQ2TechRows[kQ2Techs] = {
    {"item_tech1", "Disruptor Shield", "models/ctf/resistance/tris.md2", "tech1", "ctf/tech1.wav"},
    {"item_tech2", "Power Amplifier", "models/ctf/strength/tris.md2", "tech2", "ctf/tech2.wav"},
    {"item_tech3", "Time Accel", "models/ctf/haste/tris.md2", "tech3", "ctf/tech3.wav"},
    {"item_tech4", "AutoDoc", "models/ctf/regeneration/tris.md2", "tech4", "ctf/tech4.wav"}};
// The Power Amplifier's sound while its owner has quad damage too.
inline constexpr const char* kQ2TechAmplifiedQuad = "ctf/tech2x.wav";
inline constexpr const char* kQ2TechTaken = "items/pkup.wav";
inline constexpr const char* kQ2TechOneEach = "One tech at a time. Drop yours to take this one.\n";

constexpr const Q2TechRow& q2_tech_row(Q2Tech t) { return kQ2TechRows[int(t) - 1]; }

// Times, s.
inline constexpr double kQ2TechsFirst_s = 2;       // into the level they come
inline constexpr double kQ2TechLies_s = 60;        // on the floor before it tries another place
inline constexpr double kQ2TechToldEvery_s = 2;    // "one tech at a time"
inline constexpr double kQ2TechHeardEvery_s = 1;   // a player's tech makes a sound at most
inline constexpr double kQ2TechDoseEvery_s = 0.5;  // a dose of health and one of armour each take
// How one is thrown: up and along the floor from over a start; and flung each way as he falls.
inline constexpr float kQ2TechHop = 300, kQ2TechDrift = 100, kQ2TechAbove = 16;
inline constexpr int kQ2TechFling = 300;
inline constexpr float kQ2TechDose = 5, kQ2TechHealsTo = 150;

// What the shooter's tech makes of his harm, and what the struck one's lets through of the harm his
// armour left.
constexpr float q2_tech_does(Q2Tech his, float damage) {
  return his == Q2Tech::amplifier ? damage * 2 : damage;
}
constexpr bool q2_tech_shields(Q2Tech his, float damage) {
  return his == Q2Tech::shield && damage > 0;
}
// How many times as fast his weapons work.
constexpr int q2_tech_pace(Q2Tech his) { return his == Q2Tech::accel ? 2 : 1; }

// The AutoDoc's dose at `now`: 5 points of health and 5 of the armour he wears, each up to 150. True
// when it did something; `heals_at` is then when the next is due.
template <class Points, class Armour>
constexpr bool q2_tech_dose(Points& health, Armour& armour, double& heals_at, double now) {
  if (now + 0.001 < heals_at) return false;
  double busy = 0;
  const auto grow = [&busy](auto& points) {
    using P = decltype(points + 0);
    if (points >= P(kQ2TechHealsTo)) return;
    const P to = points + P(kQ2TechDose);
    points = to < P(kQ2TechHealsTo) ? to : P(kQ2TechHealsTo);
    busy += kQ2TechDoseEvery_s;
  };
  grow(health);
  if (armour > 0) grow(armour);
  if (busy > 0) heals_at = now + busy;
  return busy > 0;
}

// The set kept whole, each frame at level time `now`. The host answers for its world:
//   bool tech_about(Q2Tech);    a player has it, or it lies somewhere
//   void tech_place(Q2Tech);    thrown up from a start picked at random
template <class Host>
void q2_techs_whole(Host& h, double now) {
  if (now < kQ2TechsFirst_s) return;
  for (int t = 1; t <= kQ2Techs; t++)
    if (!h.tech_about(Q2Tech(t))) h.tech_place(Q2Tech(t));
}

}  // namespace ge::classic
