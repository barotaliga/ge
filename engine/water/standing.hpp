// WATER THAT STANDS UPRIGHT (docs/water.md § Standing water): a sheet of water held in a frame by
// nothing real, as a teleporter's is. Its surface is one small field of waves; whoever comes close
// it swells toward and closes around, and whatever goes through it throws drops out sideways,
// which it draws back in.
//
// The sheet's own frame: x along it, y up it (m from its middle), z out of its FRONT. Its water has
// two faces and is thin, so they move as one: a dent in the front is a bulge at the back.
//
// - THE WAVES (`h`, m along z): a wave equation on a grid of `cell`-wide cells with a pull back to
//   flat (long waves lag short ones, so a ring trails ripples as on real water), stepped at a
//   fixed 1/120 s, the frame's edges turning the waves back. `stir_standing` pushes it, a few slow
//   breaths of its own (`breath`) keep it from ever lying still.
// - THE REACH (`StandingBody`): the nearer a body is before the sheet, the farther the water comes
//   out to meet it: a low swell first, then arms round its outline that grow past it and close over
//   it (`close`: how far the arms lean in toward its middle). Each body's `hold` runs after its
//   distance on a spring, so the water lags, overshoots and lets go with a ring.
// - THE SPLASH (`splash_standing`): a blow at a point raises a crown of water out of the face it
//   leaves by, a ragged wall that opens and sinks back, a jet from its middle after it
//   (`StandingCrown`), and drops off its points. A drop flies out, hangs, and is pulled back into
//   the sheet (`drop_at`, a cubic from where it left to where it lands), and lands with a ring of
//   its own.
//
// `standing_field` writes what a drawer needs: a cell's height, its two slopes and `close`.
// Deterministic: a seed and the same calls give the same water on every platform.
//
// ge:summary Standing water: a sheet held upright that waves, reaches for bodies and splashes
// ge:keywords water standing teleporter portal sheet wave-equation reach grab splash drops crown
// ge:keywords make_standing step_standing stir_standing splash_standing standing_field drop_at
// ge:skill water
// ge:test tests/water_standing_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "core/prng.hpp"

namespace ge::water {

inline constexpr int kStandingCells = 128;          // a side of the grid, at most
inline constexpr double kStandingStep = 1.0 / 120;  // s
inline constexpr size_t kMaxStandingDrops = 768;    // the oldest go first
inline constexpr size_t kMaxStandingCrowns = 24;    // the oldest go first
inline constexpr size_t kMaxStandingBodies = 4;     // the nearest are met

inline constexpr double kStandingCrownLife = 0.62;  // s
// A shape's height by which way a place lies from its middle: straight pieces once round.
inline constexpr int kStandingTurns = 256;
using StandingTurns = std::array<float, kStandingTurns + 2>;

struct StandingSettings {
  double cell = 0.019;   // m, wider on a sheet of more than kStandingCells of them
  double speed = 1.45;   // m/s: how fast a ring runs, slower where the cells ask for it
  double pull = 60;      // 1/s^2 back to flat
  double drag = 1.5;     // 1/s
  double breath = 0.05;  // m/s: the push of its own slow breaths; 0: a still sheet
  double reach = 0.62;   // m: how far out the arms come for a body right before it
  double sees = 2.4;     // m: how near a body is before the water swells toward it
};

struct StandingBody {
  uint32_t id = 0;              // the same body's from step to step
  double at[3] = {0, 0, 0};     // its middle, in the sheet's frame
  double half[2] = {0.4, 0.8};  // half its width and height
};

struct StandingDrop {
  float from[3], leaves[3];  // where it left the sheet, and its speed (m/s)
  float to[3], lands[3];
  double born = 0;      // on the water's clock, s; it may lie ahead
  float life = 0.6f;    // s from leaving to landing
  float size = 0.006f;  // m, its radius
  bool landed = false;
};

struct StandingCrown {
  double at[2] = {0, 0};
  double wide = 0.05, high = 0.1;  // m, at its start; its tallest
  double side = 1;                 // the face it stands on
  double born = 0;                 // on the water's clock, s
  StandingTurns points{};          // its height round about, of `high` (crown_points)
};

struct StandingWater {
  StandingSettings settings;
  double half[2] = {0, 0};
  int nx = 0, ny = 0;       // cells
  double cell[2] = {0, 0};  // m
  double speed = 0;
  // Of the world's down, what lies along x and y: 0, 0 on a sheet that lies flat.
  double down[2] = {0, -1};
  bool round = false;  // a column's: its left and right edges are one (set before the first step)
  std::vector<float> h, was;
  struct Held {
    uint32_t id = 0;
    bool here = false;  // met this step
    double at[3] = {0, 0, 0}, half[2] = {0, 0};
    double hold = 0, rate = 0;  // 0: let go .. 1: the arms full out
    double side = 1;            // which face it is before
  };
  std::vector<Held> held;
  std::vector<StandingDrop> drops;
  std::vector<StandingCrown> crowns;
  uint32_t drops_made = 0;  // counts up: a drawer's sign that `drops` changed
  double time = 0;          // s, the steps' own clock
  double left = 0;          // s not yet stepped, under one step
  double next_breath = 0;
  core::Rng rng{};
};

StandingWater make_standing(double half_across, double half_up, const StandingSettings& settings,
                            uint32_t seed);

// A push at (x, y): `push` m/s along z at its middle, falling off over `wide` m.
void stir_standing(StandingWater& w, double x, double y, double push, double wide);

struct StandingSplash {
  double at[2] = {0, 0};
  double way[3] = {0, 0, 1};  // where the drops fly; its z says which face they leave
  double speed = 2.5;         // m/s of the fastest
  double wide = 0.05;         // m: the radius of what broke the surface
  int drops = 24;
  double size = 0.006;  // m, a common drop's radius
  double push = 0;      // m/s along z the blow gives the sheet itself
};
void splash_standing(StandingWater& w, const StandingSplash& splash);

// `dt` s on, with the bodies about it.
void step_standing(StandingWater& w, double dt, std::span<const StandingBody> bodies);

// A crown's points, uneven, turned by `turned` rad.
void crown_points(double turned, StandingTurns& out);

// Four numbers a cell, row by row from the foot: the height (m along z), its slopes along x and y,
// and how far that water leans in toward the body it closes on (0..1).
void standing_field(const StandingWater& w, std::vector<float>& out);

// The body the water leans toward most: its place on the sheet; false when it holds no one.
bool standing_holds(const StandingWater& w, double at[2]);

// Where a drop is at the water's clock `t`, and its speed; false before it leaves and once it
// has landed.
bool drop_at(const StandingDrop& d, double t, double at[3], double speed[3]);

}  // namespace ge::water
