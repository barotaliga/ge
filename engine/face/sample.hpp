// A MADE-UP HEAD for the face's tests and lab, where no game's model is at hand: about a hundred
// and fifty triangles, its eyes, brows and mouth painted on a small picture, the front and the back
// each on a half of it with a seam between, and a pipe stuck in the corner of its mouth, a piece of
// its own. It faces +z, y is up, his left is +x, or -x as the engine's models stand. A second frame
// has it turned and leant.
//
// ge:summary A made-up painted head with a pipe, its picture and marks, for the face tests and lab
// ge:keywords face sample test-model head painted texture marks mannequin
// ge:skill movie
// ge:test tests/face_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "face/face.hpp"

namespace ge::face {

struct SampleHead {
  std::vector<float> positions, normals;  // xyz a vertex
  std::vector<float> turned, turned_normals;
  std::vector<float> uv;
  std::vector<uint32_t> indices;
  uint32_t pipe = 0;  // the first vertex of the pipe
  int width = 0, height = 0;
  std::vector<uint8_t> rgb;
  Marks marks;

  Skin skin() const { return {positions, uv, indices}; }
};
SampleHead make_sample_head(double left = 1);

// Its marks as the line of text they were read from.
const char* sample_marks();

}  // namespace ge::face
