// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later): the table of directions.
// Changed for gameengine2: kept as data in this engine's own tables; every routine is ours.
//
// A direction in one byte, as Quake III Arena's events carry one (where a shot struck: the
// wall's normal): the byte is a row of a table of 162 unit vectors spread over the sphere, which
// the wire fixes. `q3_dir_of` reads a byte back (a number outside the table reads as no
// direction); `q3_dir_byte` picks the row nearest a direction, the first of equals.
//
// ge:summary Quake III Arena's direction byte: the 162 unit vectors and the two ways across
// ge:keywords q3 direction-byte dir-byte normal unit-vectors event-parm q3_dir_of q3_dir_byte
// ge:skill classic shooter
// ge:test tests/shooters_edge_q3_effects_test.cpp
#pragma once

#include <array>
#include <cstdint>

namespace ge::classic {

inline constexpr int32_t kQ3Dirs = 162;

// Row `byte` of the table; {0, 0, 0} outside it.
std::array<float, 3> q3_dir_of(int32_t byte);
// The row whose vector lies nearest `dir` (the largest dot product; the first of equals).
int32_t q3_dir_byte(const std::array<float, 3>& dir);

}  // namespace ge::classic
