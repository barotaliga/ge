// The window's bot client in a build without Quake (bot_client.hpp): the bot team joins Quake's
// servers alone (q1/net/qw_bot_team.hpp), so a build that leaves Quake out says so and stops. The
// standalone bot program takes the bots out of the games (docs/goals/M100.md).
//
// ge:summary The window's bot client where the build has no Quake: says so and stops
// ge:keywords bot-client bots no-quake se-games
// ge:skill shooter
#include <cstdio>

#include "shooters_edge/client/bot_client.hpp"

namespace shooters_edge::client {

int run_bot_client(BotClientRun&) {
  std::fprintf(stderr, "This build has no bots: they come with Quake.\n");
  return 2;
}

}  // namespace shooters_edge::client
