// The bsp plugin's tool, the executable `bsp` that `ge tool bsp` runs: bsp/tool.hpp's
// `bsp_main` on the standard output.
//
// ge:summary The bsp tool executable behind ge tool bsp (info, ents, check)
// ge:keywords brush bsp executable main ge-tool tool
// ge:skill bsp agent-interface
// ge:test tests/bsp_tool_test.cpp
#include <iostream>

#include "bsp/tool.hpp"

int main(int argc, char** argv) { return ge::bsp::bsp_main(argc, argv, std::cout); }
