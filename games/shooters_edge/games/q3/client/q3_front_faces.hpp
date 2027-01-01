// Where the faces of Quake III Arena's heads are (client/figures/moved_face.hpp), for a film to
// have them smile, wink and speak.
//
// ge:summary Quake III Arena's heads' face marks by head model file
// ge:keywords q3 front-face q3_front_face face-marks head sarge major grunt film expression
// ge:skill shooter assets movie
// ge:test tests/shooters_edge_moved_face_test.cpp
#pragma once

#include <string_view>

namespace shooters_edge::client {

struct FrontFace;  // client/figures/front_face.hpp

// The face of the head in `model` ("models/players/sarge/head.md3"); null: none marked.
const FrontFace* q3_front_face(std::string_view model);

}  // namespace shooters_edge::client
