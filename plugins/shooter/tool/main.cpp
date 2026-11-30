// The shooter plugin's tool, the executable `shooter` that `ge pmove` runs: pmove_tool.hpp's
// `shooter_tool_main` on the standard output.
//
// ge:summary The shooter tool executable behind ge pmove
// ge:keywords shooter pmove executable main ge-tool tool
// ge:skill shooter agent-interface
// ge:test tests/shooter_pmove_tool_test.cpp
#include <iostream>

#include "shooter/pmove_tool.hpp"

int main(int argc, char** argv) { return ge::shooter::shooter_tool_main(argc, argv, std::cout); }
