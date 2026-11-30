// THE `pmove` COMMAND of the shooter plugin's tool, run as `ge pmove [<scenario>]`: a recorded
// movement scenario's trajectory as a table and a chart, against the recording. Every command
// prints one JSON object and exits 0 when it answered, 1 when the recording or the scenario was
// refused or missing (the object's "error" says why and what to do), 2 on a usage error.
//
//   pmove [--recording=<file>]                  every scenario in the recording: its scene, its
//                                               commands, whether the engine's row carries it
//   pmove <scenario> [--recording=<file>] [--every=<n>] [--chart=<prefix>]
//                                               the scenario run through the classic move and the
//                                               engine's mover on the classic row (row.hpp), each
//                                               line's recorded origin and velocity with both
//                                               errors; the worst of each and whether every line is
//                                               within the recording's tolerance; the path drawn
//                                               from above and from the side, and both errors by
//                                               command, as SVG and PNG at <prefix>-top,
//                                               <prefix>-side and <prefix>-error
//
// The recording is the text format of recording.hpp; by default the one this repository holds
// its move to (tests/golden/shooter_recording.txt, read from the working folder). --every keeps
// one line in n in the table (the worst lines always stay); the charts carry every line.
//
// ge:summary The pmove command: a recorded scenario's path and errors as a table and charts
// ge:keywords pmove tool trajectory recording scenario parity chart table classic-row
// ge:keywords engine-mover json ge-pmove top-view side-view error
// ge:skill shooter agent-interface
// ge:test tests/shooter_pmove_tool_test.cpp
#pragma once

#include <ostream>

namespace ge::shooter {

// The `shooter` executable's main: argv[1] the command ("pmove"), then its words and flags.
int shooter_tool_main(int argc, const char* const* argv, std::ostream& out);

}  // namespace ge::shooter
