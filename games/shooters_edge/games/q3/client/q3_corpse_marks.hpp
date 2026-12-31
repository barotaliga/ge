// The figures of Quake III Arena whose bones are marked by hand (q3_corpse_marks.cpp): the few not
// built enough like a man for their shape to say where they are.
//
// ge:summary Quake III Arena's figures' corpse marks by body model: which bones each falls by
// ge:keywords corpse-marks q3_corpse_marks ragdoll marks orbb xaero
// ge:skill assets shooter
// ge:test tests/shooters_edge_fallen_test.cpp
#pragma once

#include <string_view>

namespace shooters_edge::client {

// The marks of the figure whose body is `model` ("orbb"); kHumanMarks (client_module.hpp) for one
// whose bones its shape gives.
std::string_view q3_corpse_marks(std::string_view model);

}  // namespace shooters_edge::client
