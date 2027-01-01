// Where a game says a model's painted face is (moved_face.hpp wears it).
//
// ge:summary One model's face marks: its file, the frame they are read in, the marks' line
// ge:keywords front-face face-marks marks model frame film expression
// ge:skill shooter assets movie
// ge:test tests/shooters_edge_moved_face_test.cpp
#pragma once

#include <string_view>

namespace shooters_edge::client {

// `marks`: one `face` line of engine/face/marks.hpp, in the model file's own units, read in its
// frame `frame`.
struct FrontFace {
  std::string_view model;
  int frame = 0;
  std::string_view marks;
};

}  // namespace shooters_edge::client
