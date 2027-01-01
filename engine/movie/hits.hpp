// WHETHER A SHOT HIT WHOM IT KILLED. A film says `sarge fires at sky` and, lines later, `bones dies
// from sarge`: both are drawn as told, and a viewer sees a man fall to a shot that went past him.
// Here every death that names who did it is held against what that one shot just before.
//
// ge:summary Deaths `from` someone whose shots all miss, or who never shot: named with the distance
// ge:keywords movie hit miss shot fires dies from killer aim blast check
// ge:skill movie
// ge:test tests/movie_hits_test.cpp
#pragma once

#include <string>
#include <vector>

#include "movie/plan.hpp"

namespace ge::movie {

struct Miss {
  double at_s = 0;  // the death's
  int line = 0;
  std::string who, says;  // "bones", "dies from sarge, but ..."
};
std::vector<Miss> misses(const Plan& plan);

}  // namespace ge::movie
