// WHOSE SETTINGS a command is about: `--side=<client|server|tv|proxy|hub|forward>` and
// `--game=<word>`, which every `settings` and `config` command takes.
//
// - client (the default): the player's own, in the configs the game's window reads;
// - server: a server's, in server.cfg, a port's own file (`--port=27500`: servers/27500.cfg) and a
//   mod's, worked out by the server's own code (engine/server/config.hpp);
// - hub: a hub's, in hub.cfg, by the hub's own code (engine/hub/config.hpp);
// - tv, proxy, forward: words on those programs' command lines (`Spec::programs`): they keep no
//   config file, so their settings are found and listed, and given where the program is started;
// - all: every one of them, for `settings search` and `settings list`.
//
// A name on both the client's and the server's side is on both (`Setting::sides`).
//
// ge:summary The game CLI's --side and --game: whose settings a command reads, finds and changes
// ge:keywords gamecli side client server hub tv proxy forward scope take_scope load_side gather
// ge:keywords settings-search game-filter both-sides per-game
// ge:skill agent-interface console
// ge:test tests/gamecli_sides_test.cpp
#pragma once

#include <string>
#include <vector>

#include "cli/game/gamecli.hpp"
#include "cli/game/player_config.hpp"
#include "server/config.hpp"

namespace ge::gamecli {

const char* side_name(Side side);
// " --side=server --game=quake" for a command named as a next step: the scope as it was given.
std::string side_flag(const Ctx& ctx);
// Who reads the configs of the side `ctx` names, for a sentence: "the game", "a server", "the hub".
const char* side_reader(const Ctx& ctx);
// When a line changed in a config of that side is taken, for a sentence.
std::string side_takes(const Ctx& ctx, const std::string& line);

// `--side` and `--game` read into `ctx` before a command runs: 0, or a refusal's exit code.
int take_scope(Ctx& ctx);
// `load_player` (player_config.hpp) for the server's and the hub's side: every setting of theirs
// registered by their own code and, with `run_config`, the files read in their order.
bool load_side(Ctx& ctx, Player& p, bool run_config);
// The folder a side's named configs are in, the first the one a new one is written to.
std::vector<std::filesystem::path> side_folders(const Ctx& ctx);

// One setting as it is found, in the games and on the sides that have it.
struct Setting {
  std::string name;  // a program's word as it is written: "--delay"
  std::string fallback, kind, range, values, help;
  std::vector<std::string> names;  // other names it goes by
  std::vector<std::string> sides;  // side_name's words
  std::vector<std::string> games;  // the games' words, for a CLI of several
};
inline constexpr const char* kCommandKind = "command";  // `Setting::kind` of one that is no setting
// Every setting of the game `ctx` names (or with `--game=all` of each), on every side; for
// `settings search` the commands too.
bool gather(Ctx& ctx, std::vector<Setting>& out, std::string& note);
// A row of an answer, and its line.
std::string found_json(const Ctx& ctx, const Setting& s);
std::string found_text(const Ctx& ctx, const Setting& s);
// A server's settings with where each was set, for a `Player` loaded on the server's side.
const server::ServerCfg* server_cfg_of(const Player& p);
bool on_side(const Setting& s, Side side);
// "client", "server", "client and server", "hub".
std::string sides_text(const Setting& s);

}  // namespace ge::gamecli
