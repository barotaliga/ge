// The knobs of thrown fire's look (particles/thrown_fire.hpp says what each part of it is): when a
// flame is pilot, jet and billow, how wide, how it fades, and where fewer are drawn. Lengths are in
// the caller's own unit (the defaults are metres), seconds.
//
// ge:summary Thrown fire's knobs: strips, billows, joining, crowding, each by name for a data file
// ge:keywords particles flamethrower thrown-fire fire_look fire_knobs set_fire_knob knobs joining
// ge:skill render
// ge:test tests/particles_thrown_fire_test.cpp
#pragma once

#include <span>
#include <string_view>

namespace ge::particles {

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
  // The least gap across the view between two billows in turn, scaled by distance over size; one
  // smaller than `crowd_size` needs less.
  float crowd = 0.1f;  // 0: none is left out
  float crowd_size = 0.75f;
  float crowd_line = 0.1f;  // how much a gap along the line of sight counts beside one across it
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

}  // namespace ge::particles
