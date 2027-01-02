// The side tests and the crossing (sides.hpp). They share the rule for lines along an axis and
// differ in how many bits of a slanting line's numbers go into the two products.
//
// ge:summary The products behind each side-of-a-line test, and the crossing's quotient
// ge:keywords side products axis signs overflow crossing quotient box corners
// ge:skill gen1
// ge:test tests/gen1_sides_test.cpp
#include "gen1/sides.hpp"

namespace ge::gen1 {

namespace {

constexpr int kPathBits = 8;
constexpr Fixed without(Fixed a, int bits) { return {a.raw >> bits}; }

// A line along an axis: a place at or below it is on the left when the line runs one way, a place
// past it when it runs the other.
bool left_of_axis(Fixed place, Fixed line, bool low_is_left, bool high_is_left) {
  return place <= line ? low_is_left : high_is_left;
}

// True when the line lies along an axis, with its answer in `left`.
bool axis_answers(const Ray& line, Fixed x, Fixed y, bool* left) {
  if (line.dx.raw == 0) {
    *left = left_of_axis(x, line.x, line.dy.raw > 0, line.dy.raw < 0);
  } else if (line.dy.raw == 0) {
    *left = left_of_axis(y, line.y, line.dx.raw < 0, line.dx.raw > 0);
  } else {
    return false;
  }
  return true;
}

// True when the two products would have different signs, which settles it without them.
bool signs_answer(const Ray& line, Fixed right, Fixed up, bool* left) {
  const bool climb_negative = (line.dy.raw < 0) != (right.raw < 0);
  const bool reach_negative = (line.dx.raw < 0) != (up.raw < 0);
  *left = climb_negative;
  return climb_negative != reach_negative;
}

// The products themselves: on the line is left.
bool products_left(Fixed dx, Fixed dy, Fixed right, Fixed up) {
  return product(up, dx) >= product(dy, right);
}

Seen seen(bool left) { return left ? Seen::left : Seen::right; }

}  // namespace

bool left_of(const Ray& line, Fixed x, Fixed y) {
  bool left = false;
  if (axis_answers(line, x, y, &left)) return left;
  return products_left(without(line.dx, core::kFixedBits), without(line.dy, core::kFixedBits),
                       x - line.x, y - line.y);
}

bool left_of_by_signs(const Ray& line, Fixed x, Fixed y) {
  bool left = false;
  if (axis_answers(line, x, y, &left)) return left;
  if (signs_answer(line, x - line.x, y - line.y, &left)) return left;
  return left_of(line, x, y);
}

bool left_of_path(const Ray& path, Fixed x, Fixed y) {
  bool left = false;
  if (axis_answers(path, x, y, &left)) return left;
  const Fixed right = x - path.x, up = y - path.y;
  if (signs_answer(path, right, up, &left)) return left;
  return products_left(without(path.dx, kPathBits), without(path.dy, kPathBits),
                       without(right, kPathBits), without(up, kPathBits));
}

Seen side_seen(const Ray& line, Fixed x, Fixed y) {
  if (line.dx.raw == 0 && x == line.x) return Seen::on;
  if (line.dx.raw != 0 && line.dy.raw == 0 && x == line.y) return Seen::on;
  bool left = false;
  if (axis_answers(line, x, y, &left)) return seen(left);
  const auto whole = [](Fixed a) { return static_cast<uint32_t>(core::floor_of(a)); };
  const auto climb = static_cast<int32_t>(whole(line.dy) * whole(x - line.x));
  const auto reach = static_cast<int32_t>(whole(y - line.y) * whole(line.dx));
  return reach == climb ? Seen::on : seen(reach > climb);
}

Fixed crossing_at(const Ray& path, const Ray& line) {
  const Fixed dx = without(line.dx, kPathBits), dy = without(line.dy, kPathBits);
  const Fixed under = product(dy, path.dx) - product(dx, path.dy);
  if (under.raw == 0) return {};
  const Fixed over = product(without(line.x - path.x, kPathBits), line.dy) +
                     product(without(path.y - line.y, kPathBits), line.dx);
  return quotient(over, under);
}

bool box_crosses(const sectors::Form& form, const Line& line, const Box& box) {
  if (box.right <= line.box.left || box.left >= line.box.right || box.top <= line.box.bottom ||
      box.bottom >= line.box.top) {
    return false;
  }
  const Ray ray = ray_of(form, line);
  switch (line.slant) {
    case sectors::Slant::along_x:
      return (box.top > ray.y) != (box.bottom > ray.y);
    case sectors::Slant::along_y:
      return (box.right < ray.x) != (box.left < ray.x);
    case sectors::Slant::rising:
      return left_of(ray, box.left, box.top) != left_of(ray, box.right, box.bottom);
    case sectors::Slant::falling:
      break;
  }
  return left_of(ray, box.right, box.top) != left_of(ray, box.left, box.bottom);
}

}  // namespace ge::gen1
