// A LIGHTNING BOLT'S LINE (docs/rendering.md § Seeking bolts), from one place to another.
//
// The way there is cut into equal lengths, each bend pushed aside, less so toward the end. All
// bends come from one number the caller fixes for a mark, so the shape lasts as long as the mark
// does, and `writhe` turns them slowly round the line so it lives without jumping. A bolt that
// holds a foe is whole to its end; one on a wall fades toward it and FORKS.
//
// Lengths are in the caller's own unit (the defaults are metres), seconds and radians. Pure.
//
// ge:summary A lightning bolt's crooked line from here to there: bends that writhe, forks, its width
// ge:keywords particles lightning tesla seeking-bolt bolt_look draw_bolt fork bend writhe strand
// ge:skill render
// ge:test tests/particles_seeking_bolt_test.cpp
#pragma once

#include <cstdint>
#include <vector>

namespace ge::particles {

inline constexpr int kMaxBends = 32;

// The line a bolt takes and how wide it is.
struct BoltLook {
  float lengths = 11;         // the straight way cut into so many (at most kMaxBends)
  float length_least = 0.2f;  // none shorter
  float kick = 0.28f;         // a bend's push aside, a share of a length
  float kick_end = 0.06f;     // the same over the last `calm` of the way
  float kick_most = 0.4f;
  float calm = 0.3f;
  float writhe = 1.5f;        // the bends turn about the line at up to this, rad/s; 0: they stand
  float forks = 2;            // a fading bolt's at most
  float fork_chance = 0.25f;  // at each bend it may leave from
  float fork_from = 0.4f;     // from this share of the way
  float fork_to = 0.85f;      // to this
  float fork_aside = 0.35f;   // how far off the bolt's own end it heads, a share of what is left
  float width = 0.3f;         // full width where it is whole
  float width_faded = 0.5f;   // times this where its strength is gone
  float width_far = 0;        // wider with the eye's distance: half at none, whole at this; 0: not
  float width_least = 0;      // never narrower
};

// A point of a bolt's line.
struct BoltPoint {
  double at[3];
  float strength;  // 1 whole, 0 gone
  float width;
  float along;  // the way to it, in widths: a picture laid by it keeps its proportions
};
struct BoltStrand {
  uint32_t first, count;  // in `points`
  bool fork;
};
struct BoltDrawn {
  std::vector<BoltPoint> points;
  std::vector<BoltStrand> strands;
};

// One line from `from` to `to` and its forks, added to `out`. `struck`: it holds somebody, so it is
// whole and has no forks. `age_s` is what it writhes by (since its mark was found); `eye` is asked
// only when the look widens with distance.
void draw_bolt(const BoltLook& look, const double from[3], const double to[3], bool struck,
               uint32_t dice, double age_s, const double eye[3], BoltDrawn& out);

}  // namespace ge::particles
