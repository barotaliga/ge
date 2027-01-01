// WHAT IS SHOT, ON ITS WAY: a rocket an `effect ... from ... to` line sends off, or one found in a
// recording. Its way is worked out once, as the film is read: straight, thrown in an arc, bent
// through marks (`via`), or homing in on someone who moves. After that where it is, and which way
// its nose points, is a function of how long it has flown (`Flight`, plan.hpp), so a camera that
// follows it, its trail and its light all agree at any time of the film.
//
// Here too: how a camera that follows swings about behind what it follows (`swing_at`), which a
// film asks for with `lively`: slow waves that never repeat together, no shake in them.
//
// ge:summary A projectile's way in a film: bent, thrown, homing, or out of a recording; the swing
// ge:keywords movie projectile rocket flight path bend curve homing via spline missile lands
// ge:keywords shot_in lively swing follow camera chase
// ge:skill movie
// ge:test tests/movie_flights_test.cpp
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "movie/plan.hpp"

namespace ge::movie {

// Through every point at one speed, its corners rounded.
Flight bent(const std::vector<Vec3>& points, double speed);
// From the last of `points` (one, or a way bent through them first) after `target`, asked where it
// is so many seconds after the launch.
Flight homing(const std::vector<Vec3>& points, double speed,
              const std::function<Vec3(double)>& target);
// Thrown: a move through the air, as a flight.
Flight tossed(const Move& move);

// The flight in a recording that is meant by `kind` ("": any), who fired it (-1: anyone) and a
// time it flew at or near; false when there is none, `wrong` with those that are near.
bool shot_in(const Footage& footage, std::string_view kind, int by, double at_s, Flight& out,
             std::string& wrong);

// How long `f` has flown at the film's `t`, in its own world's seconds; below 0: not yet.
double flown(const Plan& plan, const Flight& f, double t);

// A following camera's swing, `t` seconds into its shot, at `lively` 1: turned round what it
// follows, lifted, leaning into it, and its distance's share. `seed`: each camera its own.
struct Swing {
  double round = 0, lift = 0, lean = 0;  // rad
  double far = 1;
};
Swing swing_at(double t, double lively, int seed);

}  // namespace ge::movie
