// THE `pmove` ROW: a recorded movement scenario's trajectory as a table and a chart, against the
// recording, for an agent changing how a first-person character moves:
//
//   pmove [<scenario>] [--recording=<file>] [--every=<n>] [--chart=<prefix>]
//
// With no scenario it lists the recording's scenarios (scene, commands, whether the engine's row
// carries them). With one, each kept line's recorded origin and velocity beside the classic
// move's and the engine row's errors, the worst of each, and with --chart the path from above and
// from the side and the errors by command, drawn as SVG and PNG. The body is the shooter plugin's
// `shooter` tool (genres/shooter/pmove_tool.hpp), which the engine does not link: the row names
// the tool "shooter" and runs it through `Call::tool`. The tool answers one JSON object;
// `pmove_answer` turns it into the Outcome a front door prints.
//
// ge:summary The pmove row: a recorded scenario's path and errors against its recording
// ge:keywords toolkit pmove trajectory recording scenario parity chart table pmove_answer
// ge:keywords pmove_rows tool shooter movement
// ge:skill agent-interface shooter
// ge:test tests/toolkit_pmove_test.cpp
#pragma once

#include <span>
#include <string_view>

#include "cli/toolkit/call.hpp"

namespace ge::toolkit {

// The tool's one JSON object as an Outcome: the table as text, the summary, a refusal as a
// finding with its next step.
Outcome pmove_answer(const Call& call, const ToolRun& run);

std::span<const Row> pmove_rows();

}  // namespace ge::toolkit
