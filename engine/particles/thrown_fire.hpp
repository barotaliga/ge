// THROWN FIRE, AS IT LOOKS (`ge::particles`, docs/rendering.md § Thrown fire): what a stream of
// flames from a nozzle is drawn as. Something else flies the stream (a weapon's rules, a trap);
// this is handed its parts as they stand this frame, the newest first, and gives back flat pictures
// and strips any renderer can draw (render/thrown_look.hpp makes the engine's sprites of them).
//
// - THE PILOT fills the gap before anything burns: the gas still blue, on a strip through the parts
//   younger than `pilot_s`.
// - THE JET: a bright strip through the parts younger than `jet_s`, thin where it leaves, its
//   strength rising out of it and falling at its far end. Points a part would crowd are passed
//   over. Let go, both fade over `let_go_s` instead of going out at once.
// - THE BILLOWS: from `billow_s` each part is a sprite parallel to the screen, of the part's own
//   size, whose film runs from a burst's flash to its smoke once in the part's life. All of its
//   colour and fading is the film's.
// - FEWER, WHERE FEWER DO: neighbours that have come to look alike are joined for good
//   (`FireJoin`; `joined` tells the flight which to drop), and a billow that would add nothing over
//   its neighbour from this view is saved (`crowd`).
// - BY THE EYE: a billow over the eye is a square, at most `cover_most` a frame, and each fades as
//   the eye goes into it (`near_fade`).
// - THE LIGHT: `fire_hearts` gives the places a stream shines from, for a game's lamps.
//
// Lengths are in the caller's own unit, the same in the look, the parts and the eye (the defaults
// are metres), seconds and radians. Pure: the same parts and eye give the same pictures; nothing
// here is random or feeds a simulation. After its first frames a `FireDrawn` allocates nothing.
//
// ge:summary Thrown fire drawn: a stream's parts to pilot cone, jet strip and billow pictures
// ge:keywords particles flamethrower thrown-fire flame-stream jet pilot billow film strip joining
// ge:keywords draw_fire fire_hearts fire-breath fire-trap weapon-effect
// ge:skill render
// ge:test tests/particles_thrown_fire_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "particles/fire_look.hpp"

namespace ge::particles {

// One travelling part of a stream, as its flight left it this frame.
struct FirePart {
  double at[3] = {0, 0, 0};
  float way[3] = {0, 0, 1};  // the way it flies (unit)
  float size = 0;            // across
  float age_s = 0;           // since it left the nozzle
  float burnt = 0;           // the share of its life gone, 0..1
  float roll = 0;            // its picture's turn, rad, clockwise as seen: drawn once, at its birth
  bool resting = false;      // it lies still for good
};

struct FireEye {
  double at[3] = {0, 0, 0};
  double ahead[3] = {0, 0, 1};  // the way it looks (unit)
};

// One sprite parallel to the screen, its middle at `at`.
struct FireBillow {
  double at[3];
  float tall, wide;  // its long side (the film's up, turned by `roll`) and its short
  float roll;        // rad, clockwise as seen
  float film;        // 0..1: how far through the film
  float strength;    // 0..1
};
enum class FireStripKind : uint8_t { pilot, jet };
struct FireStripPoint {
  double at[3];
  float width;     // the strip's full width there
  float strength;  // 0..1
  float along;     // the length of strip before it
};
struct FireStrip {
  FireStripKind kind;
  uint32_t first, count;  // in `points`
};

// What a frame's streams are drawn as; every stream adds to it.
struct FireDrawn {
  std::vector<FireBillow> billows;
  std::vector<FireStripPoint> points;
  std::vector<FireStrip> strips;
  std::vector<uint32_t> joined;  // of the LAST stream drawn: the parts its flight is to drop
  uint32_t covering = 0;         // billows over the eye so far this frame
  uint32_t crowded = 0;          // billows left out as crowded this frame
};
void clear_fire(FireDrawn& out);  // a new frame

// One stream's parts, the newest first, into `out`. `let_go_s`: how long since the nozzle stopped
// feeding, below 0 while it feeds.
void draw_fire(const FireLook& look, std::span<const FirePart> parts, const FireEye& eye,
               double let_go_s, FireDrawn& out);

// Where a stream shines from: its parts parted into at most `hearts.size()` runs of like age, each
// one's middle weighed by its size and by how hot it still is. Returns how many were filled.
struct FireHeart {
  double at[3];
  double sizes;  // the run's sizes summed
  double heat;   // 0..1: what is left to burn, by size
};
int fire_hearts(std::span<const FirePart> parts, std::span<FireHeart> hearts);

}  // namespace ge::particles
