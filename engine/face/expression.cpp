// The parts, the ready expressions and their sum (face/expression.hpp).
//
// ge:summary The ready expressions as mixes of a face's parts, and how mixes add up
// ge:keywords expression face smile frown squint angry sad scared surprised table
// ge:skill movie
// ge:test tests/face_test.cpp
#include "face/expression.hpp"

#include <array>

#include "core/math.hpp"

namespace ge::face {

namespace {

constexpr std::array kParts{
    Part{"corner", -1, [](Expression& e, int i) { return i < 2 ? &e.corner[i] : nullptr; }, true},
    Part{"lid", -1, [](Expression& e, int i) { return i < 2 ? &e.lid[i] : nullptr; }, true},
    Part{"brow", -1, [](Expression& e, int i) { return i < 2 ? &e.brow[i] : nullptr; }, true},
    Part{"wide", -1, [](Expression& e, int i) { return i < 1 ? &e.wide : nullptr; }},
    Part{"jaw", 0, [](Expression& e, int i) { return i < 1 ? &e.open : nullptr; }},
    Part{"lip", 0, [](Expression& e, int i) { return i < 1 ? &e.lip : nullptr; }},
    Part{"knit", -1, [](Expression& e, int i) { return i < 1 ? &e.knit : nullptr; }},
    Part{"look", -1, [](Expression& e, int i) { return i < 1 ? &e.look : nullptr; }},
    Part{"lift", -1, [](Expression& e, int i) { return i < 1 ? &e.lift : nullptr; }},
    Part{"puff", -1, [](Expression& e, int i) { return i < 1 ? &e.puff : nullptr; }},
};

constexpr std::array kNamed{
    Named{"smile",
          "the corners of the mouth up, the cheeks with them, the eyes a little narrow",
          {.corner = {1, 1}, .wide = 0.5, .lid = {0.2, 0.2}, .brow = {0.1, 0.1}}},
    Named{"grin",
          "a smile that shows the teeth",
          {.corner = {1, 1}, .wide = 0.8, .open = 0.2, .lip = 0.6, .lid = {0.3, 0.3}}},
    Named{"smirk",
          "one corner up",
          {.corner = {1, -0.1}, .wide = 0.2, .lid = {0.2, 0.1}, .brow = {0.35, 0}}},
    Named{"frown",
          "the corners down, the brows together",
          {.corner = {-1, -1}, .wide = -0.1, .brow = {-0.3, -0.3}, .knit = 0.7}},
    Named{"squint",
          "the eyes narrow",
          {.corner = {0.1, 0.1}, .lid = {0.62, 0.62}, .brow = {-0.35, -0.35}, .knit = 0.3}},
    Named{"angry",
          "the brows down and together, the teeth showing",
          {.corner = {-0.6, -0.6},
           .wide = 0.3,
           .open = 0.12,
           .lip = 0.5,
           .lid = {0.25, 0.25},
           .brow = {-0.5, -0.5},
           .knit = 1}},
    Named{"sad",
          "the corners down, the brows' inner ends up, the lids heavy",
          {.corner = {-0.9, -0.9}, .wide = -0.2, .lid = {0.35, 0.35}, .knit = -1}},
    Named{"scared",
          "the eyes wide, the brows up, the mouth open and drawn",
          {.corner = {-0.5, -0.5},
           .wide = 0.4,
           .open = 0.35,
           .lid = {-1, -1},
           .brow = {0.7, 0.7},
           .knit = -0.7}},
    Named{"surprised",
          "the eyes wide, the brows up, the jaw down",
          {.wide = -0.6, .open = 0.85, .lid = {-1, -1}, .brow = {1, 1}, .knit = -0.8}},
    Named{"doubtful",
          "one brow high, the other eye narrow under its own, the mouth drawn aside",
          {.corner = {-0.15, -0.5},
           .wide = -0.15,
           .lid = {-0.45, 0.45},
           .brow = {1, -0.55},
           .knit = 0.3}},
    Named{"disgusted",
          "the upper lip up, the eyes narrow",
          {.corner = {-0.5, -0.3},
           .lip = 0.8,
           .lid = {0.45, 0.45},
           .brow = {-0.5, -0.5},
           .knit = 0.5}},
    Named{"sleepy", "the lids nearly shut", {.lid = {0.75, 0.75}, .brow = {0.15, 0.15}}},
};

}  // namespace

std::span<const Part> parts() { return kParts; }
std::span<const Named> expressions() { return kNamed; }

const Named* expression(std::string_view name) {
  for (const Named& n : kNamed)
    if (n.name == name) return &n;
  return nullptr;
}

Expression add(const Expression& a, const Expression& b, double share) {
  Expression out = a, more = b;
  for (const Part& p : kParts)
    for (int i = 0; double* to = p.of(out, i); i++) *to += *p.of(more, i) * share;
  return out;
}

Expression held(const Expression& e) {
  Expression out = e;
  for (const Part& p : kParts)
    for (int i = 0; double* to = p.of(out, i); i++) *to = core::clamp(*to, p.least, 1);
  return out;
}

bool still(const Expression& e) {
  Expression out = e;
  for (const Part& p : kParts)
    for (int i = 0; const double* v = p.of(out, i); i++)
      if (*v != 0) return false;
  return true;
}

}  // namespace ge::face
