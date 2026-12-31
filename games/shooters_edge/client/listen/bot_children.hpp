// THE WINDOW'S BOTS ARE SEBOT'S (docs/sebot.md § How a game starts bots, M100g): in a deathmatch
// of Quake or Quake II, hosted in the window or joined elsewhere, `addbot` starts `sebot` (the
// standalone bots' program, installed beside the game) as a child process that joins the same
// server as a player, and `removebot` ends the newest one. Each child is told the window's process
// (`--parent`), so it ends when the window does, however the window ends; the window also stops
// them itself when it quits or switches games (`bot_children_stop`).
//
// WHERE THE SERVER'S OWN BOTS STAY: a Quake III Arena server's `addbot` seats its own bots, and a
// campaign's or a coop game's companions are the rules' own; those words go to the server as
// before (`bot_place` answers with no server for them).
//
//   addbot [N] [novice|average|expert|perfect] [team]   N more bots (1 to 16, one sebot each)
//   removebot [all]     (`delbot`) the newest bot this window started ended, or every one of them
//
// WHATEVER SERVER THE WINDOW HAS JOINED: a server of ours, a hosted one, or any community
// QuakeWorld or Quake II server: the bots join it as players beside you, read the map from your
// own files (the ones the window downloaded too) and leave when you remove them or quit.
//
// Without `sebot` beside the game, `addbot` in a deathmatch says so in a player's words.
//
// ge:summary The window's bots: addbot starts sebot as a child process, removebot ends it
// ge:keywords addbot removebot delbot sebot child-process bots-beside-game parent-pid bot_children
// ge:skill bots net
// ge:test tests/shooters_edge_bot_children_test.cpp
#pragma once

#include <string>
#include <vector>

namespace shooters_edge::client {

// Where a bot of the window's would play: the server's address ("host:port") and its game's id
// ("q1", "q2"). An empty server: the server seats its own (Quake III Arena, a campaign) or none
// is played.
struct BotPlace {
  std::string server;
  std::string game;
  std::string coop;  // "escort" or "helper": a co-op campaign's companion (sebot's --coop)
};

struct BotChildren {
  std::string program;  // sebot's path ("": beside the running window)
  std::string basedir;  // the folder holding the game's folders, handed to sebot
  std::string logs;     // where each child's output goes ("": the system's temporary folder)
  std::vector<long> pids;
  int started = 0;  // bots started so far: each child's seed and name differ by it
};

// sebot's path beside the running window.
std::string sebot_program(const BotChildren& b);
bool sebot_installed(const BotChildren& b);
// What the player is told when a bot is asked for and sebot is not there.
inline constexpr const char* kSebotMissing =
    "Bots are a program of their own, sebot, and it is not installed beside the game.";

// The arguments a bot started for `place` at `skill` on `team` is given (argv[0] sebot's path).
std::vector<std::string> bot_child_args(const BotChildren& b, const BotPlace& place,
                                        const std::string& skill, const std::string& team,
                                        long parent);

// `addbot ...` or `removebot` for a bot of the window's at `place` (a companion's role, `escort`
// or `helper`, among the words where the place is a campaign's): true when taken (with what
// to say in `said`, "" nothing), false when the line is not one, or the place has no server (the
// server's own words).
bool bot_children_word(BotChildren& b, const BotPlace& place, const std::string& line,
                       std::string& said);

// Every child still running ended; true when any was.
bool bot_children_stop(BotChildren& b);

}  // namespace shooters_edge::client
