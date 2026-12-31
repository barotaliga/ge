// The quakec plugin's tool, the executable `progs` that `ge qc` runs: quakec/tool.hpp's `qc_main`
// on the standard output.
//
// ge:summary The quakec tool executable behind ge qc (disasm, run, trace, profile)
// ge:keywords qc progs executable main ge-qc tool
// ge:skill quakec agent-interface
// ge:test tests/quakec_tool_test.cpp
#include <iostream>

#include "quakec/tool.hpp"

// Only `ge qc` runs this executable, so the next steps it answers name `ge`.
int main(int argc, char** argv) {
  argv[0] = const_cast<char*>("ge");
  return ge::quakec::qc_main(argc, argv, std::cout);
}
