// WHAT IS IN A LIQUID: the list a liquid's picture, its sound and its reactions read of the things
// that touch it. A game (or the wading helpers of render/liquid_wade.hpp for it) notes each thing
// in or crossing a body of liquid every frame; the list says which of them just went in, which are
// still in and for how long, and which left, so an acid can hiss at a boot going in and go on
// eating at a body lying in it, and a crust can be broken by what lands on it.
//
//   note_contact(contacts, {.id = 7, .body = 0, .x = ..., .matter = Matter::flesh}, t);
//   for (const Contact& c : contacts_at(contacts, t)) if (c.entered) splash(c);
//
// - AN ID is the game's own, the same thing the same number frame to frame. A thing with none
//   (0) is an event of one frame: a shot that hit the surface, a thing hurled out of it. It is
//   `entered` every time it is noted and never `left`.
// - ONE ALREADY LYING THERE when it is first noted (a body in a pool the player walks up to, a
//   demo's seek) is noted with `soaked` over 0: it is not `entered`, so nothing splashes or
//   bites anew, and its soak runs on from there.
// - A FRAME is a time: the first note at a new `t` starts one. A clock that jumps back or by more
//   than kContactGap forgets everything, so a level begun again starts clean.
// - ITS MATTER says how it takes a bite (`acid_bite`): flesh fizzes, bleeds and is eaten, metal
//   corrodes, stone hardly minds, a bolt of energy boils what it hits.
//
// ge:summary The things touching a liquid each frame: who went in, who is in and how long, who left
// ge:keywords contact contacts liquid touch enter leave body gib item projectile matter flesh
// ge:keywords metal stone energy acid_bite note_contact contacts_at soaked acid corrosion
// ge:skill water
// ge:test tests/water_contacts_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace ge::water {

enum class Matter : uint8_t { flesh, metal, stone, energy };

struct Contact {
  uint64_t id = 0;                // the game's, the same frame to frame; 0: an event of this frame
  int body = -1;                  // the body of liquid it is in (an index into the game's bodies)
  double x = 0, y = 0, z = 0;     // m: its middle on the plan; y its lowest point
  double vx = 0, vy = 0, vz = 0;  // m/s
  double radius = 0.3;            // m: how wide it is where it cuts the surface
  double depth = 0;               // m: how far its lowest point is under the level
  double height = 0.5;            // m: how tall it is
  double push = 0;  // how hard it hit the surface, 1 a body jumping in (an event's; 0: it wades)
  Matter matter = Matter::flesh;
  double t = 0;  // s: this frame's
  // Filled in by note_contact.
  bool entered = false;  // the first frame it is in
  double soaked = 0;  // s it has been in without a break (handed in: a thing already lying there)
};

struct Contacts {
  std::vector<Contact> now;   // this frame's
  std::vector<Contact> last;  // the frame's before, by which a thing is known to have been in
  std::vector<Contact> left;  // those of `last` with an id that are not in this frame's
  double t = -1e300;
};

inline constexpr double kContactGap = 1;  // s: a clock further on than this starts afresh

// Note `c` at time `t` (its `t`, `entered` and `soaked` filled in); the same id noted twice in a
// frame is one contact, the later note kept.
const Contact& note_contact(Contacts& contacts, Contact c, double t);
// The frame at `t`, every note of it in: the things in, and `contacts.left` those that left since
// the frame before. A time with no notes is an empty frame.
std::span<const Contact> contacts_at(Contacts& contacts, double t);

// What an acid does to a thing of a matter, each a share of flesh's 1.
struct Bite {
  double reaction = 0;  // how fiercely it boils round it
  double froth = 0;     // the foam that throws up
  double stain = 0;     // what of it is dissolved into the liquid (blood, rust)
  double fume = 0;      // the vapour off it
};
Bite acid_bite(Matter matter);

// How fierce the bite is `soaked` s after a thing went in: the first touch the worst, falling over
// kBiteFall to a steady kBiteHeld while it stays in.
inline constexpr double kBiteFall = 1.5;  // s, e-folding
inline constexpr double kBiteHeld = 0.35;
double bite_after(double soaked);

}  // namespace ge::water
