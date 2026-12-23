// MARKS: the small text file that says what a creature's body is. One line a part, with its
// joint and its bone's far end as points in one pose of the creature's mesh, what kind of joint
// it is, and what it is made of, so a gun is never taken for an arm and a robot does not bleed:
//
//     ragdoll-marks 1
//     name soldier                  # any word
//     pose stand1                   # the frame of the mesh the points are in; - for its first
//     height 49.4                   # the mesh's height in that pose, in the points' units
//     forward 1 0 0                 # the way it faces; y is up
//     stands yes                    # no: angles count from the marked pose, not a man's stance
//     #    name     parent  kind      side tissue  from          to
//     part pelvis   -       pelvis    -    flesh   0 1 0         0 5 0
//     part thigh.l  pelvis  thigh     l    flesh   1 1 -4        2 -11 -5
//     part gun      hand.r  gear      -    gear    8 6 2         20 6 0
//     part tail1    pelvis  tail      -    flesh   -9 4 0        -20 5 0   flex -20 40 side -30 30
//
// After the points a part may add: `thick R` (its radius, else measured), `flex LO HI`,
// `side LO HI`, `twist LO HI` (degrees; else its kind's), `strong X` (its joint's strength times
// the kind's), `stance DEG`, `marked` (its angles count from the marked pose), `piece X Y Z` (the
// loose piece of the mesh whose middle is nearest there is all its own; may be said more than
// once). A `#` starts a comment. A parent comes before its children.
//
// The points are not tied to a mesh's units or its vertices: `height` scales them to whatever
// the game loaded, and a remade model in the same pose takes the same file.
//
// ge:summary The marks file: a creature's bones, flesh, machine parts and gear as lines of text
// ge:keywords ragdoll marks file format parse skeleton part tissue gear flesh machine model
// ge:skill assets
// ge:test tests/ragdoll_marks_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "ragdoll/skeleton.hpp"

namespace ge::ragdoll {

struct MarksRead {
  bool ok = false;
  std::string error;  // "marks:<line>: <what>; next: <what to do>"
  Skeleton skeleton;
};

MarksRead read_marks(std::string_view text);
std::string write_marks(const Skeleton& skeleton);

}  // namespace ge::ragdoll
