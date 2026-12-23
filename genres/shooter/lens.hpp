// A LENS A PLAYER LOOKS THROUGH: a scope, binoculars or the zoom key's, as data any shooter fills
// in, and what it does at a moment. No clock and no cvar of its own: the player's keys
// (controls.hpp) hold which step is on.
//
// - **The view** (`lens_fov`): from the widest to the narrowest view in `steps` views, each
//   magnifying the one before by the same factor, so every step looks like as big a step.
// - **The ease** (`lens_ease`): a straight line from one view to the next over a time, for a game
//   whose lens glides rather than cuts.
// - **The mouse** (`lens_slow`): slowed by as much as the view narrowed, so a thing on the screen
//   takes the same hand to reach through the lens as without.
// - **The drift** (`lens_drift`): the hands' sway moving the aim round a small, never repeating
//   figure about where the player points it. A pure function of the time, so the aim always comes
//   back to where it was put and a run repeats.
//
// ge:summary A scope's, binoculars' or the zoom key's lens as data: its views, steps, ease, drift
// ge:keywords lens scope binoculars zoom zoom-steps magnification sway lens-drift sniper-scope
// ge:keywords lens_fov lens_slow lens_ease lens_drift spyglass
// ge:skill shooter
// ge:test tests/shooter_lens_test.cpp
#pragma once

namespace ge::shooter {

struct Lens {
  double widest = 35, narrowest = 35;  // the view across, degrees at 4:3
  int steps = 1;                       // the views from one to the other, both counted
  double drift = 0;                    // the most the aim sways each way, degrees (0: held still)
  double drift_s = 5;                  // one sway across and back, s
};

// The view of `step` (0 the widest; held to the lens's own steps), degrees across at 4:3.
double lens_fov(const Lens& lens, int step);

// `step` one narrower (`by` 1) or wider (-1), held to the lens's steps.
int lens_step(const Lens& lens, int step, int by);

// The mouse's scale through a view of `fov` degrees for a player whose own is `own` (0: 90).
double lens_slow(double fov, double own);

// The view on its way from `from` to `to`, `since` seconds after it set off, over `over_s`; `to`
// from then on, and before it set off.
double lens_ease(double from, double to, double since, double over_s);

struct LensDrift {
  double pitch = 0, yaw = 0;  // added to where the player aims, degrees
};
// The sway at `t` seconds; none at 0.
LensDrift lens_drift(const Lens& lens, double t);

}  // namespace ge::shooter
