// The knobs of lightning that finds its mark (particles/seeking_bolt.hpp says what it does with
// them): how a source looks for foes and faces and how long it holds one, and the line a bolt
// takes. Lengths are in the caller's own unit (the defaults are metres), seconds and radians.
//
// ge:summary Seeking lightning's knobs: reach, probes, stay, scatter; bends, forks, width; by name
// ge:keywords particles lightning tesla seeking-bolt seek_law bolt_look seek_knobs set_seek_knob
// ge:skill render
// ge:test tests/particles_seeking_bolt_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "particles/bolt_line.hpp"

namespace ge::particles {

enum class BoltProbe : uint8_t { cone, below, around };

struct SeekLaw {
  float bolts = 4;  // at once (at most kMaxBolts)
  // Foes.
  float look_every_s = 0.2f;  // they are looked for this often
  float reach = 12;           // from the source
  float find_cos = 0.8f;      // this far off the aim at most, as the bearer sees it
  float share_foes = 0;       // 1: bolts left over double up on the foes found
  float aim_down = 0.2f;      // a bolt ends this far under a foe's place
  float scatter = 0.15f;      // and within this of it on the level, thrown anew every frame
  float scatter_up = 0.5f;    // and this up or down
  // What it holds when there is no foe.
  BoltProbe probe = BoltProbe::cone;
  float tries = 10;           // probes a bolt may send a frame
  float probe_reach = 12;     // a cone's length; how far about the bearer or the spot
  float spread_up = 0.65f;    // a cone's half angle up and down, rad
  float spread_side = 0.8f;   // and to the sides
  float stay_least_s = 0.5f;  // it holds a wall for a time between these
  float stay_most_s = 1.5f;
  float keep_cos = 0.7f;  // and while it is no further off the aim than this
  float watch = 1;        // 1: it lets go when something comes between, looked at with the foes
  float creep = 0;        // how far its end slides along the face while it stays
};

inline constexpr int kMaxBolts = 16;

// Knobs by name, for a data file, a console or a lab.
struct SeekKnob {
  std::string_view name;
  float SeekLaw::*law = nullptr;
  float BoltLook::*look = nullptr;
  float lo = 0, hi = 0;
};
std::span<const SeekKnob> seek_knobs();
bool set_seek_knob(SeekLaw& law, BoltLook& look, std::string_view name, float value);

}  // namespace ge::particles
