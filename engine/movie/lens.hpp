// What a film's lens takes in and how soft it leaves the rest: a field of view as the film says it,
// turned for an upright picture (capture/phone.hpp); everyone a shot is about kept inside it.
//
// ge:summary A film's field of view wide and upright, and how wide a shot of several must be
// ge:keywords movie lens fov upright wide_enough across lens_blur
// ge:skill movie camera
// ge:test tests/movie_upright_test.cpp
#pragma once

#include <vector>

#include "movie/moment.hpp"

namespace ge::movie {

// The film's vertical field of view for `across` degrees of a 4:3 picture, upright too.
double fov_y_across(const Script& s, double across);

// Somebody's middle as the lens sees it: to the side (right is more) and ahead, units.
struct InLens {
  double side = 0, deep = 0;
};
InLens seen_by(const camera::Pose& pose, const Vec3& at);

// The tangent of half the height an upright picture must have for all of `points` to be in it.
double tan_half_for(const camera::Pose& pose, const std::vector<Vec3>& points, double unit_m);

}  // namespace ge::movie
