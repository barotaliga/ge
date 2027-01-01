// WHERE QUAKE II'S FACES ARE PAINTED: each figure's eyes, mouth and chin, as lines of
// engine/face/marks.hpp, for a film to move them (client/figures/moved_face.hpp).
//
// ge:summary Quake II's figures with a painted face a film can move, by model file
// ge:keywords q2 front-face q2_front_face face-marks film expression smile
// ge:skill shooter assets movie
// ge:test tests/shooters_edge_moved_face_test.cpp
#pragma once

#include <string_view>

namespace shooters_edge::client {

struct FrontFace;  // client/figures/front_face.hpp

// The marks of `model` (its file as the game lists it); null: none, its face stays as painted.
const FrontFace* q2_front_face(std::string_view model);

}  // namespace shooters_edge::client
