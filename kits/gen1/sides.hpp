// WHICH SIDE OF A LINE A PLACE IS ON, and where two lines cross. The generation asks the side in
// four ways that part only on the line itself and where a product loses its fraction, and each
// asker keeps its own, because a body that slides, a shot that grazes a corner and a monster that
// looks past a pillar are decided there:
//
//   left_of_cut        the map's tree (tree.hpp)
//   left_of            a body against a line of the map
//   left_of_path       a line's end or a body's corner against the way of a shot
//   side_seen          sight, in whole units, with a third answer for a place on the line
//
// Left is the back of a line of the map: its front is on its right hand.
//
// ge:summary The side-of-a-line tests of movement, shots and sight, and where two lines cross
// ge:keywords side line-side point-on-line-side ray intersect intercept crossing fraction left
// ge:keywords left_of left_of_path side_seen crossing_at box_crosses slip whole-units
// ge:skill gen1
// ge:test tests/gen1_sides_test.cpp
#pragma once

#include <cstdint>

#include "gen1/map.hpp"
#include "gen1/numbers.hpp"

namespace ge::gen1 {

using sectors::Corner;
using sectors::Line;

// A line from a place, by its two steps.
struct Ray {
  Fixed x, y, dx, dy;
};
inline Ray ray_of(const sectors::Form& form, const Line& line) {
  const Corner& at = form.corners[size_t(line.from)];
  return {at.x, at.y, line.dx, line.dy};
}
inline Ray ray_of(const Branch& cut) { return {cut.x, cut.y, cut.dx, cut.dy}; }

// The line's steps are cut to whole units in the products.
bool left_of(const Ray& line, Fixed x, Fixed y);
// The tree's: `left_of` with the answer taken from the signs alone where they give it.
bool left_of_by_signs(const Ray& line, Fixed x, Fixed y);
// All four numbers lose their last 8 bits in the products.
bool left_of_path(const Ray& path, Fixed x, Fixed y);

enum class Seen : uint8_t { right, left, on };
// A level line is `on` for a place whose x is the line's y: a slip that recordings depend on.
Seen side_seen(const Ray& line, Fixed x, Fixed y);

// How far along `path` the endless `line` crosses it, as a part of the path's length. 0 for lines
// that run the same way; it may be negative or past 1.
Fixed crossing_at(const Ray& path, const Ray& line);

// Whether a square lies over a line of the map. Touching its box is not enough.
bool box_crosses(const sectors::Form& form, const Line& line, const Box& box);

}  // namespace ge::gen1
