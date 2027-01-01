// HIT MARKS, FOR ANY SHOOTER: the say a player has over the mark and the sound that tell him his
// shot hurt someone, and when they come. It runs on the client, out of a count of the blows he
// dealt that only the server can know and tells him (a game hands the count in); where no one
// tells, the count stands still and nothing shows: a hit is never guessed.
//
// - `cl_hit_markers`: 0 nothing (the default, as the games shipped), 1 the mark, 2 the mark and
//   the sound. `scr_hit_marker_time`: the milliseconds the mark takes to fade.
// - `HitWatch::step`: whether a new blow landed since the last look. A new level, a jump in a
//   recording or another player watched (`place` changed), or a count that fell, starts afresh.
// - `hit_mark_alpha`: the mark's opacity by the age of the last blow: full at the blow, fading as
//   1 - f * f with f the share of the time gone.
//
// Pure and allocation-free. Drawn and heard by the game's client.
//
// ge:summary Hit marks for any shooter: the settings, when a blow landed, how the mark fades
// ge:keywords hit-marker hit-mark hitmarker hit-sound cl_hit_markers scr_hit_marker_time hit_watch
// ge:keywords hit_mark_alpha add_hit_mark_cvars damage-dealt
// ge:skill shooter variables
// ge:test tests/shooter_hit_marks_test.cpp
#pragma once

#include <cstdint>

#include "console/cvar.hpp"

namespace ge::shooter {

struct HitMarkSettings {
  int show = 0;          // cl_hit_markers: 0 nothing, 1 the mark, 2 the mark and the sound
  double fade_ms = 500;  // scr_hit_marker_time
};

// `cl_hit_markers` and `scr_hit_marker_time` over `s`, which must outlive `cvars`.
void add_hit_mark_cvars(console::Cvars& cvars, HitMarkSettings& s);

// The blows told so far, as last looked at.
struct HitWatch {
  bool known = false;
  int64_t place = 0;
  int64_t hits = 0;
  // Whether `now` hits at `at` (a number of the level, the jump and the player watched) hold a blow
  // not seen yet.
  bool step(int64_t at, int64_t now);
};

// The mark's opacity `age_s` after the last blow, 0..1; 0 with the marks off.
float hit_mark_alpha(const HitMarkSettings& s, double age_s);

}  // namespace ge::shooter
