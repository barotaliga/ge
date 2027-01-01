// WHAT A FACE DOES: how far each part of it is from rest. A word (`smiles`, `squints`) is a mix of
// these at full strength; words add up, so someone can smile, raise one eyebrow and speak at once.
//
// ge:summary A face's expression: each part's amount, the words for them and how they add up
// ge:keywords expression face smile frown squint blink eyebrow gaze wink sneer angry sad scared
// ge:keywords surprised named_expression blend parts
// ge:skill movie
// ge:test tests/face_test.cpp
#pragma once

#include <span>
#include <string_view>

namespace ge::face {

// 0 is at rest. Pairs are HIS left, then his right.
struct Expression {
  double corner[2] = {0, 0};  // a mouth's corner: up (1) .. down (-1)
  double wide = 0;            // the mouth drawn wide (1) .. small (-1)
  double open = 0;            // the jaw down, 0 .. 1
  double lip = 0;             // the upper lip up over the teeth, 0 .. 1
  double lid[2] = {0, 0};     // shut (1) .. wide open (-1)
  double brow[2] = {0, 0};    // up (1) .. down (-1)
  double knit = 0;            // the brows' inner ends: down and together (1) .. up (-1)
  double look = 0, lift = 0;  // where the eyes turn: to his left (1), up (1)
  double puff = 0;            // the cheeks full (1) .. hollow (-1)
};

// One part by its name, as a film moves it directly.
struct Part {
  std::string_view name;
  double least;                                       // -1 or 0; the most is always 1
  double* (*of)(Expression& e, int which) = nullptr;  // which: 0, 1; null past the last
  bool pair = false;
};
std::span<const Part> parts();

// The ready ones, by name.
struct Named {
  std::string_view name;
  std::string_view what;  // one line for whoever picks
  Expression full;
};
std::span<const Named> expressions();
const Named* expression(std::string_view name);

// a + b * share, every part.
Expression add(const Expression& a, const Expression& b, double share = 1);
// Every part held to what a face can do.
Expression held(const Expression& e);
bool still(const Expression& e);

}  // namespace ge::face
