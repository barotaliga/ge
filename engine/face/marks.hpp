// WHERE A FACE IS, AS A LINE OF TEXT: what somebody reads off a picture of a model's head seen from
// straight in front, one line a model. The places are across (to HIS left) and up, in the
// model's own units; how far out the surface is there is found on the model itself.
//
//     face male eyes 0.9 24.1 -0.9 24.1 mouth 0.7 21.6 -0.7 21.6 chin 0 20.2
//     face hooded eyes ... mouth ... chin ... eye 0.3 0.16 brow 0.4 lip 0.05 turned 20
//     face visor eyes ... mouth ... chin ... shut
//
// Each pair is his left first. `eye` is half an eye's width and height as painted, `brow` how
// high the brow is over its middle and `lip` how far the painted mouth's middle lies over the
// line between its corners, all shares of the distance between the eyes; `turned` the degrees the
// head is turned from the way the model faces, toward his left, in the pose the marks are for;
// `shut` a mouth that is never cut open. A `#` starts a comment.
//
// ge:summary A face's marks as a line of text read off a front view, and laid on the model
// ge:keywords face marks landmarks file format parse front view pick surface eyes mouth chin
// ge:skill movie
// ge:test tests/face_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "face/face.hpp"

namespace ge::face {

struct FrontMarks {
  std::string name;
  double eye[2][2]{}, mouth[2][2]{}, chin[2]{};  // across, up
  double turned = 0;                             // degrees
  Marks rest;                                    // the shares; its places are not set
};

// One whole word as a number; false on anything else, `out` untouched.
bool read_number(std::string_view word, double& out);

// False with `error` naming the line and what may stand there.
bool read_marks(std::string_view text, std::vector<FrontMarks>& out, std::string& error);

// The way a model stands: unit, in its own axes.
struct Stance {
  Vec3 left{1, 0, 0}, up{0, 1, 0}, out{0, 0, 1};
};
// The places on the model's own surface, the nearest one to somebody in front of it. False when a
// mark is beside the model.
bool lay_marks(const Skin& skin, const Stance& stance, const FrontMarks& front, Marks& out,
               std::string& error);

}  // namespace ge::face
