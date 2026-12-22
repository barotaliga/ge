// THE PILOT AT A GAP TRICK (pilot.hpp, nav_gaps.hpp): where the gap is in the hop's stretch,
// whether one over water lies close enough ahead for a curve into it from a walk, and the curve's
// own look (`gap_circle`): aimed across at the landing, or the jump now when one lands across;
// and short of the lip, the run on to it that brings a place a jump lands from (`gap_run`).
// The pilot's own parts (`pilot_parts`): only pilot.cpp and pilot_gaps.cpp include this.
//
// ge:summary The pilot at a gap trick: the gap in the stretch, the curve and the run to its lip
// ge:keywords pilot gap-trick gap_in gap_curve_near gap_curve gap-circle curve-into-gap gapbuild
// ge:keywords gap_run gap_lands run-to-the-lip ground-strafe side-to-side rollout gap_takeoff
// ge:keywords gap_off gap_lands_late jump-key-late hop_cast pilotcast pilot-copy forecast
// ge:skill shooterbots bots
// ge:test tests/shooterbots_nav_gaps_test.cpp
#pragma once

#include <cstdint>

#include "bot/brain/pilot.hpp"
#include "shooterbots/nav_gaps.hpp"

#include "shooterbots/kit.hpp"

namespace ge::shooterbots::pilot_parts {

inline constexpr float kGapLand = 48;  // a gap's jump lands across within this of its landing
inline constexpr float kGapUp = 32;    // and within this up or down
// (`gapturn`) a run this fast, heading this far off a gap's jump (degrees), is turned to the gap
// on the ground this long at most (s) before the gap is given up.
inline constexpr float kGapTurnSpeed = 150, kGapTurnOff = 60;
inline constexpr double kGapTurnMost_s = 1.5;
// And turned, a gap too near to curve into is backed off from to this far behind its lip on its
// line (within `kGapBackNear`), until this long after the turn began (s).
inline constexpr float kGapTurnBack = 180, kGapBackNear = 40;
inline constexpr double kGapBackMost_s = 4;
inline constexpr float kGapCurveFrom = 160;   // a curve into a gap begun this near its start, units
inline constexpr float kGapNearShare = 0.9f;  // (`gapnear`) a near gap planned at this of its speed

// Whether a jump pressed at `at` moving at `velocity` comes down across, by the gap's landing `T`:
// flown by the move (nav_gaps.hpp `fly_jump`), forward at the landing all the way.
// `past` (`gappast`): a landing up to this far on past T along the jump's line, or beside it
// across the line, on its floor (32 up or down), lands too: a jump a little too fast or off its
// line still comes down on the floor across (a wider landing's: lower, it is refused by the 32).
// `strafe` (`airgap`): flown strafed across (nav_gaps.hpp `fly_jump`).
bool gap_lands(const MoveWorld& world, const MoveSettings& move, Vec3f at, Vec3f velocity, Vec3f T,
               int msec, float past = 0, bool strafe = false);

// Whether a jump from `at` that comes down at `end` lands by the gap's landing `T` (`gap_lands`'
// test on a flight already flown).
bool lands_by(Vec3f at, Vec3f end, Vec3f T, float past = 0);

// Under a keyboard (`curve_keys`): whether a jump asked now still lands across by `T` when its key
// goes down one or two commands late, the keys held now (the curve's side key) and the view still.
bool gap_lands_late(const Pilot& p, const PilotSense& s, int msec, Vec3f T);

// `pilotcast`: a hop's jump pressed now, flown by a COPY of the pilot (`forecasting`: its own
// forecasts off, this landing's jump pressed; its hands, its strafe and its view as they will
// press, the keys a keyboard's eight sets when `curve_keys`) on a copy of the move, until it comes
// down: where (`landed` false when it does not within `kCastMost` commands, or comes down in a
// liquid), and when.
JumpFlight hop_cast(const Pilot& p, const PilotSense& s, int msec);

// (`hopharm`) Whether a hop pressed now, or held in the air for the landing the run falls to, comes
// down in lava or slime, or far under the way's floor beside it: not one to press where the air
// brakes no run.
bool hop_into_harm(const Pilot& p, const PilotSense& s, int msec);

// (`gaphold`) In a hop's air with a gap trick ahead: the box let fall with no keys comes down
// within a keyboard's late press, and from there the gap's takeoff would jump (across the gap, or a
// hop that lands short and safe this side): the jump held for the landing frame.
bool gap_hold_jumps(const Pilot& p, const PilotSense& s, int msec);

// A gap trick given up: off every route this player plans for a while.
void gap_off(Pilot& p, NavExtraLink l);

// The gap's takeoff on a hop's landing (pilot_gaps.cpp): true to jump now; `replanned` when the
// gap was given up and the caller must plan the goal again.
bool gap_takeoff(Pilot& p, const PilotSense& s, int msec, const char*& because, bool& replanned);

// The route index of the gap trick's start in the hop's stretch [max(k, from), end), or -1.
int32_t gap_in(const Pilot& p, int32_t end, size_t from = 0);

// A gap trick over water within the next few links, its start near and the player moving at a
// walk or more (`gap_circle`: a curve into it begins here).
bool gap_curve_near(const Pilot& p, const PilotSense& s);

// The hop's first jump at the gap in its stretch (`p.gap_k`) as a curve (`gap_circle`): false
// when it is no curve (switched off, far, over lava or slime); else `now` when a jump pressed now
// lands across, and `err` the aim across at its landing off the velocity (degrees, + left).
bool gap_curve(const Pilot& p, const PilotSense& s, int msec, float& err, bool& now);

// THE RUN TO A GAP'S LIP (`gap_circle`), asked on the ground near a gap when no jump from here
// lands across: the move rolled on from here a command at a time straight at the lip, or curving on
// the ground to either side with the wish at the best angle for speed (people curve into a gap at a
// walk and take off at 430-490), or strafing on the ground side to side along the line (the side
// key swapped every few commands: the speed of a curve without leaving the line), a jump tried
// from each place near the lip. The way whose jump lands across soonest: its first command's view
// and side key (0 straight), and the commands to its jump; `found` false when none does.
struct GapRun {
  bool found = false;
  int8_t side = 0;
  int flip = 0;  // the side key swapped every this many commands (0: one curve)
  int way = -1;  // which way (`Pilot::gap_way` keeps it, and its commands so far)
  int n = 0;
  float yaw = 0;
};
GapRun gap_run(const Pilot& p, const PilotSense& s, int msec);

}  // namespace ge::shooterbots::pilot_parts
