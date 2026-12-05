// QUAKE III ARENA'S BOT ROSTER: the bots its files describe (`scripts/bots.txt`, or the list
// `g_botsFile` names, then every `scripts/*.bot`), each a name, the name it plays under, its model
// and head, its colours and its character's file, and the player info a bot of a skill joins with:
// its name (the given name in place of it, when one is asked for), the skill with two places, a
// handicap below skill 4 (50 at 1, 70 at 2, 90 at 3), the model and head on both sides, the sex and
// both colours, each the game's default when the list gives none. `botlist` prints the roster as a
// table.
//
// ge:summary Quake III Arena's bot roster from the packs and the player info a bot joins with
// ge:keywords q3 bots bots-txt g_botsfile botlist addbot handicap funname roster q3_bot_roster
// ge:keywords q3_bot_named q3_bot_info
// ge:skill shooter bots
// ge:test tests/shooters_edge_q3_bots_test.cpp
#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace shooters_edge::server {

struct Q3BotInfo {
  std::string name, funname, model, headmodel, gender, color1, color2, aifile;
};

using Q3InfoPairs = std::vector<std::pair<std::string, std::string>>;  // a player's info, in order
using Q3FileRead = std::function<bool(std::string_view path, std::string& bytes)>;
// The game's files in one folder with one ending, by their paths (`scripts/`, `.bot`).
using Q3FileList =
    std::function<std::vector<std::string>(std::string_view dir, std::string_view ext)>;

// The bots `bots_file` lists (empty: `scripts/bots.txt`), then those of each `scripts/*.bot` that
// `list` names (none when it is empty), read through `read`.
std::vector<Q3BotInfo> q3_bot_roster(const Q3FileRead& read, std::string_view bots_file,
                                     const Q3FileList& list = {});
// The bot named `name` in any letters' size, or null.
const Q3BotInfo* q3_bot_named(const std::vector<Q3BotInfo>& roster, std::string_view name);
// The player info a bot of `skill` (1 to 5) joins with, `altname` its name when not empty.
Q3InfoPairs q3_bot_info(const Q3BotInfo& bot, float skill, std::string_view altname);
// The roster as `botlist` prints it: a heading, then a line a bot.
std::vector<std::string> q3_bot_list(const std::vector<Q3BotInfo>& roster);

}  // namespace shooters_edge::server
