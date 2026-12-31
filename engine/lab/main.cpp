// The `labs` executable's entry point: every `*_lab.cpp` under engine/, genres/, kits/ and
// games/ is compiled into the same binary and registers itself, so this is one call. A smoke run
// keeps its caches in the build (own_caches.hpp); a lab run by hand uses the player's, as a game
// does.
//
// ge:summary The labs executable's main: hands the command line to the runner
// ge:keywords lab labs main executable entry
// ge:skill labs
#include <string_view>

#include "lab/own_caches.hpp"
#include "lab/runner.hpp"

int main(int argc, char** argv) {
  for (int i = 1; i < argc; ++i)
    if (std::string_view(argv[i]) == "--smoke") ge::lab::own_caches(GE_TEST_CACHE_DIR);
  return ge::lab::run_labs(argc, argv);
}
