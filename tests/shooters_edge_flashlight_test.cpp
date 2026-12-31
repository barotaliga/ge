// games/shooters_edge/client/view/flashlight.hpp: the chest lamp comes on in the dark and goes out
// in the light with no flicker between, hangs on the right of the chest whichever way he faces,
// follows a turn softly (stiff at an inertia of 0, never far behind), sways with his steps only as
// far as the movement says, and starts over where he was carried.
//
// ge:summary Test: the chest flashlight: its switch in the dark, its place, its spring, its sway
// ge:keywords test flashlight r_flashlight chest-lamp dark hysteresis inertia sway movement
// ge:skill testing shooter
#include "shooters_edge/client/view/flashlight.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "check.hpp"

namespace {

using namespace shooters_edge::client;
constexpr double kDeg = std::numbers::pi / 180;
constexpr double kDt = 1.0 / 60;
constexpr double kBright = 4 * kFlashlightLit, kBlack = kFlashlightDark / 10;

// The frames in `seconds`.
int frames(double seconds) { return static_cast<int>(std::lround(seconds / kDt)); }

FlashlightIn standing(double t = 0) {
  FlashlightIn in;
  in.eye[1] = 1.6;
  in.t = t;
  in.worn = true;
  return in;
}

// Runs the switch in `light` for `seconds` and says how often it turned.
int turned(Flashlight& f, double& t, double light, double seconds) {
  int n = 0;
  for (int i = 0; i < frames(seconds); ++i, t += kDt) {
    const FlashlightIn in = standing(t);
    const bool was = f.on;
    if (flashlight_asks(f, {.mode = 1}, in)) flashlight_dark(f, light, t);
    step_flashlight(f, {.mode = 1}, in);
    n += f.on != was;
  }
  return n;
}

double heading_of(const FlashlightBeam& b) { return std::atan2(b.dir[0], b.dir[2]); }

// The beam after a turn of 90 degrees in a tenth of a second, `after` s from its end.
double behind_after(double inertia, double after) {
  Flashlight f;
  const FlashlightSet set{.mode = 2, .inertia = inertia, .movement = 0};
  FlashlightIn in = standing();
  const double rest = heading_of(step_flashlight(f, set, in));
  double heading = 0;
  for (int i = 1; i <= frames(0.1 + after); ++i) {
    const double t = in.t = i * kDt;
    in.heading = std::min(t / 0.1, 1.0) * 90 * kDeg;
    heading = heading_of(step_flashlight(f, set, in));
  }
  return 90 * kDeg + rest - heading;
}

// How far the beam swings to either side over 3 s of running straight ahead.
double swing(double inertia, double movement) {
  Flashlight f;
  FlashlightIn in = standing();
  double least = 1e9, most = -1e9;
  for (int i = 0; i < frames(4); ++i) {
    const double t = in.t = i * kDt;
    in.eye[2] = 8 * t;
    const double h = heading_of(step_flashlight(f, {2, inertia, movement}, in));
    if (t < 1) continue;
    least = std::min(least, h);
    most = std::max(most, h);
  }
  return most - least;
}

}  // namespace

TEST(comes_on_in_the_dark_and_out_in_the_light) {
  Flashlight f;
  double t = 1;
  CHECK(turned(f, t, kBright, 2) == 0);
  CHECK(!f.on);
  CHECK(turned(f, t, kBlack, 2) == 1);
  CHECK(f.on);
  CHECK(f.level == 1);
  CHECK(turned(f, t, kBright, 2) == 1);
  CHECK(f.level == 0);
}

// A torch or a lit doorway in the picture is not a lit room, and one dark arch is not a dark one.
TEST(the_most_of_what_is_seen_says) {
  for (const bool dark : {true, false}) {
    Flashlight f;
    double t = 1;
    for (int i = 0; i < 100; ++i, t += 0.05)
      flashlight_dark(f, (i % 3 == 0) == dark ? kBright : kBlack, t);
    CHECK(f.on == dark);
  }
}

// A round of looks covers the view he has: every way once, none of them behind him.
TEST(looks_go_over_the_view) {
  Flashlight f;
  FlashlightIn in = standing();
  in.heading = 90 * kDeg;
  double seen[Flashlight::kLooks][3];
  for (int i = 0; i < Flashlight::kLooks; ++i) {
    flashlight_look(f, in, seen[i]);
    CHECK(seen[i][0] > 0.7);  // he faces +x
    for (int j = 0; j < i; ++j) {
      double same = 0;
      for (int k = 0; k < 3; ++k) same += seen[i][k] * seen[j][k];
      CHECK(same < 0.98);
    }
    flashlight_dark(f, kBright, i * 0.05);
  }
}

// Between the two marks it stays as it is, and a moment's dark or light is not taken up.
TEST(does_not_flicker) {
  for (const double from : {kBlack, kBright}) {
    Flashlight f;
    double t = 1;
    turned(f, t, from, 2);
    CHECK(turned(f, t, (kFlashlightDark + kFlashlightLit) / 2, 3) == 0);
    for (int i = 0; i < 10; ++i) {
      CHECK(turned(f, t, kBright, 0.15) == 0);
      CHECK(turned(f, t, kBlack, 0.15) == 0);
      CHECK(turned(f, t, from, 0.3) == 0);
    }
  }
}

// A map's first frames may read black before their light is worked out: no flash of the lamp.
TEST(one_black_answer_at_the_start_is_not_the_dark) {
  Flashlight f;
  flashlight_dark(f, 0, 5);
  CHECK(step_flashlight(f, {.mode = 1}, standing(5)).level == 0);
  double t = 5.1;
  CHECK(turned(f, t, kBright, 1) == 0);
  CHECK(!f.on);
}

TEST(off_or_unworn_is_dark) {
  Flashlight f;
  FlashlightIn in = standing();
  CHECK(step_flashlight(f, {.mode = 0}, in).level == 0);
  CHECK(step_flashlight(f, {.mode = 2}, in).level == 1);
  in.worn = false;
  CHECK(step_flashlight(f, {.mode = 2}, in).level == 0);
}

// Heading 0 faces +z with +x on his right; a quarter turn on he faces +x with -z on his right.
TEST(hangs_on_the_right_of_the_chest) {
  for (const double heading : {0.0, 90 * kDeg}) {
    Flashlight f;
    FlashlightIn in = standing();
    in.heading = heading;
    in.pitch = 60 * kDeg;  // looking up moves no chest
    const FlashlightBeam b = step_flashlight(f, {.mode = 2, .movement = 0}, in);
    const double right = heading == 0 ? b.pos[0] : -b.pos[2];
    const double ahead = heading == 0 ? b.pos[2] : b.pos[0];
    CHECK(right > 0.1 && right < 0.2);
    CHECK(ahead > 0 && ahead < 0.3);
    CHECK(b.pos[1] < 1.6 - 0.2 && b.pos[1] > 1.6 - 0.4);
  }
}

TEST(inertia_sets_how_far_behind_it_turns) {
  CHECK(std::fabs(behind_after(0, 0.05)) < 1e-9);
  const double soft = behind_after(1, 0.05), softer = behind_after(3, 0.05);
  CHECK(soft > 3 * kDeg);
  CHECK(softer >= soft);
  CHECK(softer <= 24.01 * kDeg);
  CHECK(std::fabs(behind_after(1, 1.5)) < 0.5 * kDeg);
}

TEST(movement_sets_how_far_it_sways) {
  CHECK(swing(1, 0) < 1e-9);
  CHECK(swing(0, 0) < 1e-9);
  const double one = swing(1, 1);
  CHECK(one > 3 * kDeg && one < 7 * kDeg);
  CHECK(std::fabs(swing(1, 2) - 2 * one) < 0.2 * one);
  CHECK(std::fabs(swing(0, 1) - one) < 0.05 * one);  // a stiff lamp sways as far
}

TEST(a_teleport_starts_it_over) {
  Flashlight f;
  FlashlightIn in = standing();
  step_flashlight(f, {.mode = 2, .movement = 0}, in);
  in.t = kDt;
  in.eye[0] = 40;
  in.heading = 120 * kDeg;
  const FlashlightBeam b = step_flashlight(f, {.mode = 2, .movement = 0}, in);
  CHECK(std::fabs(heading_of(b) - in.heading) < 2 * kDeg);
}

// A landing after a fall tips it down for a moment and it comes back.
TEST(dips_at_a_landing) {
  Flashlight f;
  FlashlightIn in = standing();
  in.eye[1] = 8;
  const FlashlightSet set{.mode = 2};
  const double rest = step_flashlight(f, set, in).dir[1];
  double low = rest, last = rest;
  for (int i = 1; i < frames(4); ++i) {
    const double t = in.t = i * kDt;
    in.eye[1] = std::max(8 - 10 * t * t, 1.6);
    last = step_flashlight(f, set, in).dir[1];
    low = std::min(low, last);
  }
  CHECK(low < rest - 3 * kDeg);
  CHECK(low > rest - 25 * kDeg);
  CHECK(std::fabs(last - rest) < 1 * kDeg);
}
