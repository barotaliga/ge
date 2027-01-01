// THE WAY A MISSILE FLIES, read off the places it is drawn at. Two pictures' places alone are a few
// hundredths of a unit apart in slow motion, and whatever a place is rounded to would turn the way
// between them: it is read over a stretch long enough, and held while the missile stands still. Its
// flame and its motor's light lie along it.
//
// ge:summary MissileWay: a missile's direction, steady in slow motion, from the places
// ge:summary it is drawn at
// ge:keywords missile rocket way direction flame exhaust slow-motion trail fly
// ge:skill shooter render
// ge:test tests/shooters_edge_trails_test.cpp
#pragma once

#include "shooter/vec.hpp"

namespace shooters_edge::client {

struct MissileWay {
  ge::shooter::Vec3f dir{};   // zero: not known yet
  ge::shooter::Vec3f from{};  // where it was when `dir` was last read

  bool known() const { return dir.x != 0 || dir.y != 0 || dir.z != 0; }
  void fly(const ge::shooter::Vec3f& at) {
    constexpr float kStretch = 4, kFirst = 0.5f;  // units; the first to know a way at all
    const ge::shooter::Vec3f flown = at - from;
    const float far = ge::shooter::length(flown);
    if (far <= (known() ? kStretch : kFirst)) return;
    dir = flown * (1 / far);
    from = at;
  }
};

}  // namespace shooters_edge::client
