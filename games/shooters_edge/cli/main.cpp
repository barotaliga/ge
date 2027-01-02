// `secli`: Shooter's Edge's player CLI, the engine's game CLI (engine/cli/game) over the
// game's Spec (cli/spec.hpp). `secli help` lists the commands; `skill` prints the
// SKILL.md an agent installs to drive the game.
//
// ge:summary The secli executable: the engine's game CLI over the game's Spec
// ge:keywords secli main gamecli player-cli
// ge:skill shooter agent-interface
// ge:test tests/gamecli_cli_test.cpp
#include "cli/game/gamecli.hpp"
#include "server/process.hpp"
#include "shooters_edge/cli/no_boxes.hpp"
#include "shooters_edge/cli/spec.hpp"

int main(int argc, char** argv) {
  shooters_edge::cli::no_program_boxes();
  shooters_edge::cli::prepare_recordings({argv + 1, argv + argc},
                                         ge::server::self_dir(argc > 0 ? argv[0] : nullptr));
  return ge::gamecli::main(argc, argv, shooters_edge::cli::spec());
}
