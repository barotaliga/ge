// `secli bots train` in a build without Quake (bots_train.hpp): the trainer reads recordings
// through Quake's server game, so a build that leaves Quake out has no such command. The
// standalone bot program takes the bots out of the games (docs/goals/M100.md).
//
// ge:summary secli's bot trainer where the build has no Quake: no commands
// ge:keywords bots-train no-quake se-games
// ge:skill agent-interface shooter
#include <vector>

#include "shooters_edge/cli/bots_train.hpp"

namespace shooters_edge::cli {

std::vector<ge::gamecli::Command> bots_train_commands() { return {}; }
std::vector<ge::gamecli::CommandFlags> bots_train_flags() { return {}; }

}  // namespace shooters_edge::cli
