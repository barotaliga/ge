// THROWN FIRE, AS IT LOOKS (`ge::particles`, docs/rendering.md § Thrown fire): what a stream of
// flames from a nozzle is drawn as. Something else flies the stream (a weapon's rules, a trap);
// this is handed its parts as they stand this frame, the newest first, and gives back flat pictures
// and strips any renderer can draw (render/thrown_look.hpp makes the engine's sprites of them).
//
// - THE PILOT: a short blue cone at the nozzle, a strip through the parts younger than `pilot_s`.
// - THE JET: a bright strip through the parts younger than `jet_s`, thin at the nozzle, its
//   strength rising out of it and falling at its far end. Points a part would crowd are passed
//   over. Let go, both fade over `let_go_s` instead of going out at once.
// - THE BILLOWS: from `billow_s` on each part is one flat picture turned to the eye, as large as
//   it is, showing a film of a burst of fire from its flash to its smoke once over the part's life.
//   All of its colour and fading is the film's.
// - FEWER, WHERE FEWER DO: neighbours that have come to look alike are joined for good
//   (`FireJoin`; `joined` tells the flight which to drop), and one the eye sees right behind the
//   last one drawn is left out this frame (`crowd`).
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
// ge:keywords fire_look draw_fire fire_hearts set_fire_knob fire-breath fire-trap weapon-effect
// ge:skill render
// ge:test tests/particles_thrown_fire_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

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

// When two neighbours past the jet are one from then on: the newer is dropped and the older flies
// on.
struct FireJoin {
  float reach = 0.3f;        // their gap, a share of the older's size; 0: none are joined
  float young = 0.2f;        // that share for one just born, growing to all of it by its end
  float size_gap = 1.0f;     // their sizes differ by less
  float born_gap_s = 0.05f;  // their births do
  float cosine = 0.995f;     // their ways are this alike
};

struct FireLook {
  // The strips.
  float pilot_s = 0.05f;     // parts younger than this carry the blue cone; 0: none
  float pilot_width = 1.0f;  // its width, times the part's size
  float jet_s = 0.32f;       // parts younger than this carry the jet; 0: none
  float jet_width = 0.5f;    // its width, times the part's size
  float jet_most = 0.9f;     // and never wider
  float jet_rise = 0.2f;     // its strength is whole after this share of `jet_s`
  float jet_fall = 0.3f;     // and falls over this last share
  float let_go_s = 0.12f;    // the strips fade over this when the trigger goes; 0: at once
  // The billows.
  float billow_s = 0.05f;  // a part's picture begins at this age
  float film_s = 0;        // the film runs once from `billow_s` to this age; 0: to its life's end
  float billow_least = 0.3f;  // a picture's long side at least
  float billow_ratio = 1.0f;  // its long side over its short
  float cover = 0.6f;         // one nearer ahead of the eye than this share of its size covers it
  float cover_most = 6;       // of those, so many a frame
  float near_fade = 0.8f;     // it fades within this share of its size of the eye; 0: never
  // One right behind the last drawn is left out: its gap to it (as the eye sees it, times the
  // eye's distance over its size) under `crowd`, less for one smaller than `crowd_size`.
  float crowd = 0.1f;  // 0: none is left out
  float crowd_size = 0.75f;
  float crowd_line = 0.1f;  // the share of the gap that counts when it is straight behind
  FireJoin join;
};

// The knobs by name, for a data file, a console or a lab.
struct FireKnob {
  std::string_view name;
  float FireLook::*field = nullptr;
  float FireJoin::*join = nullptr;
  float lo = 0, hi = 0;
};
std::span<const FireKnob> fire_knobs();
// Sets knob `name`, held within its ends; false for an unknown name.
bool set_fire_knob(FireLook& look, std::string_view name, float value);

struct FireEye {
  double at[3] = {0, 0, 0};
  double ahead[3] = {0, 0, 1};  // the way it looks (unit)
};

// One flat picture turned to the eye, its middle at `at`.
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
