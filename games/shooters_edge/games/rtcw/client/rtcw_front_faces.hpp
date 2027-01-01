// Where the faces of Return to Castle Wolfenstein's heads are, for films (gpu_rtcw_moved.hpp).
//
// ge:summary A Wolfenstein head's face marks by its model file's name
// ge:keywords rtcw front-face rtcw_front_face face-marks head film expression
// ge:skill shooter assets movie
// ge:test tests/rtcw_moved_test.cpp
#pragma once

#include <string_view>

#include "shooters_edge/client/figures/front_face.hpp"

namespace shooters_edge::client {

// The head file's marks (".mdc" or ".md3", with or without its ending); null when its face is not
// marked: a skull, a helmet, a mask.
const FrontFace* rtcw_front_face(std::string_view model);
// Whether a head in `folder` ("infantryss") has one.
bool rtcw_has_front_face(std::string_view folder);

}  // namespace shooters_edge::client
