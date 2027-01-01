// ge:summary Where the faces of Quake's figures are, for a film to have them speak and look about
// ge:keywords face-marks q1_face_marks talking-face player chthon boss mouth film
// ge:skill shooter assets movie
// ge:test tests/shooters_edge_talking_face_test.cpp
#pragma once

#include <string_view>

#include "shooters_edge/client/figures/talking_face.hpp"

namespace shooters_edge::client {

// The marks of `model` (its file as the game lists it); null: none, and its mouth stays painted.
const FaceMarks* q1_face_marks(std::string_view model);

}  // namespace shooters_edge::client
