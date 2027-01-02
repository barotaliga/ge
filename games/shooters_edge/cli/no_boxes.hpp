// WINDOWS' OWN BOXES TURNED OFF for a program nobody may be sitting at. Asked to start a file that
// is no program (a download cut short, a build for another machine), Windows puts up a box and the
// caller waits for a click: an agent's `secli`, and a test, would stop there for good. Turned off,
// the start fails at once and `secli` says what did not start. Nothing to turn off elsewhere.
//
// ge:summary no_program_boxes: a damaged program's start fails on Windows, with no box to click
// ge:keywords secli windows hang message-box critical-error bad-exe not-a-program
// ge:skill agent-interface
// ge:test tests/shooters_edge_cli_demos_views_test.cpp
#pragma once

namespace shooters_edge::cli {

// For the whole process, and what it starts from then on; once, at its start.
void no_program_boxes();

}  // namespace shooters_edge::cli
