// A SMALL PIECE OF A BODY THAT STICKS where it strikes a wall or the ceiling hard (r_blood_gibs):
// whether it sticks, how long it holds, how it slides down the face and when it lets go. Kept
// apart from gib_blood.hpp so the games' pieces (no GPU) can carry it; its body is in
// gib_blood.cpp.
//
// ge:summary A burst body's small piece stuck to a wall or ceiling: hold, slide down, let go
// ge:keywords gib_stick sticky-gib stuck-piece slide smear wall ceiling r_blood_gibs
// ge:skill render shooter detail
// ge:test tests/shooters_edge_gib_blood_test.cpp
#pragma once

#include <cstdint>

namespace shooters_edge::effects {

// A small piece that strikes a wall or the ceiling hard sticks there on its own wet flesh
// (`gib_stick`): one no wider than kStickMaxM, striking the face at kStickSpeed or more, most of
// the time. On a wall it holds a moment, then slides down the face, slow at first and up to a crawl
// as the film under it thins (a speed the slope's share of gravity sets), smearing its trail, and
// lets go after a short way; on the ceiling it holds, then drops.
inline constexpr double kStickMaxM = 0.3;    // the widest piece (its radius) that sticks, m
inline constexpr double kStickSpeed = 3.0;   // m/s into the face, at least
inline constexpr double kStickChance = 0.8;  // the share of those that stick
inline constexpr double kSlideTauS = 0.4;    // s to come up to its crawl
struct GibStick {
  bool sticks = false;
  bool ceiling = false;
  double hold_s = 0;   // s it holds still before it slides (a ceiling's: before it drops)
  double crawl = 0;    // m/s it slides at, at most
  double slide_m = 0;  // m it slides before it lets go
};
// Whether a piece of radius `size_m` striking a face of normal `n` (unit, facing it) at `v` (m/s)
// sticks, and how it holds and slides, by `seed`.
GibStick gib_stick(double size_m, const double v[3], const double n[3], uint32_t seed);
// Where a stuck piece is `s` s after it struck: how far down the face it has slid (m) and whether
// it has let go (falling from there).
struct GibStuck {
  double down_m = 0;
  bool gone = false;
};
GibStuck gib_stuck_at(const GibStick& k, double s);
// The way down a face of normal `n` (gravity laid on it, unit; zero on a floor or a ceiling).
void gib_down_face(const double n[3], double out[3]);

}  // namespace shooters_edge::effects
