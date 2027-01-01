// The controls group's rows over a demo (input/controls_demo.hpp), for a game's own CLI, which
// hands in what reads its demos (`Call::controls_readers`, `Spec::controls_readers`).
//
//   controls cut <demo> <out> --player=<who> --from=<s> --to=<s>    his controls of that stretch
//   controls find <demo> --start=<place> --end=<place>              who went that way, and when
//
// ge:summary Toolkit rows: a player's way cut out of a demo as a file to play, and such ways found
// ge:keywords toolkit controls cut find demo movement-script way-from-demo extract pov
// ge:skill agent-interface input move-scripts
// ge:test tests/toolkit_controls_demo_test.cpp
#pragma once

#include <span>

#include "cli/toolkit/call.hpp"

namespace ge::toolkit {

std::span<const Row> controls_demo_rows();

}  // namespace ge::toolkit
