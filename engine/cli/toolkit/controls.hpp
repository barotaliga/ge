// The controls group: a recording of a player's controls (input/controls_file.hpp) looked at and
// cleaned from the command line, by whoever looks for the fault in it.
//
//   controls show <file>          where it starts, what was pressed when, and its longest pictures
//   controls tidy <file> <out>    without its noise; --from and --to (s) keep one stretch of it
//
// ge:summary Toolkit rows: a controls recording summed up, and tidied or cut to a stretch
// ge:keywords toolkit controls controls-recording show tidy trim cut stretch longest-frame freeze
// ge:skill agent-interface input
// ge:test tests/toolkit_controls_test.cpp
#pragma once

#include <span>

#include "cli/toolkit/call.hpp"

namespace ge::toolkit {

std::span<const Row> controls_rows();

}  // namespace ge::toolkit
