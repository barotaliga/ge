// THE GAME'S OWN COMMANDS FROM THE WINDOW'S CONSOLE: the words a player types (or binds a key to)
// that go to the game's rules as the player's command, on the server joined or the window's own.
//
// - `cmd <line>`: the line as it is, to whichever game is played (a mod's own commands).
// - Quake II's screens and inventory (games/q2/server/q2_screens.hpp): `score`, `inven`, `putaway`,
//   `invnext`, `invprev`, `invnextw`, `invprevw`, `invnextp`, `invprevp`, `invuse` and `invdrop`.
//   They go to Quake II's rules only, the server joined's or the window's own game's; in another
//   game they do nothing, so a key Quake II's own config binds to one (TAB to `inven`) costs
//   Quake nothing.
// - The weapon steps `weapnext` and `weapprev` in every game: Quake II's rules take them as they
//   are; in Quake and QuakeWorld they are `impulse 10` and `impulse 12`, so one key steps the
//   weapons in the whole series.
// - `help` alone in a Quake II game is the help computer, sent to its rules; `help <name>`
//   explains the console's words.
//
// - `sb_favourite`: the server joined kept among the player's favourites (`sb_servers`, the
//   servers JOIN A GAME always asks), in every game; the window's own server is never one. SERVER
//   SETTINGS' ADD TO FAVORITES says it.
//
// `add_server_commands` adds these and the administrator's words (qw_admin.hpp).
//
// ge:summary The game's own commands from the window's console: cmd, Quake II's screen words
// ge:keywords cmd client-command forward score inven putaway invnext invprev invuse invdrop
// ge:keywords weapnext weapprev sb_favourite favourites add-to-favorites
// ge:keywords q2 game-commands console-words
// ge:skill shooter console
// ge:test tests/shooters_edge_game_commands_test.cpp
#pragma once

#include <string>

namespace ge::console {
class Console;
}
namespace shooters_edge::client {
struct Listen;
}

namespace shooters_edge::net {

struct Remote;

// `sb_favourite` on `r`: the joined server's address added to `con`'s `sb_servers` when it is
// not there yet; the line the console says.
std::string keep_favourite(ge::console::Console& con, const Remote& r);

// Quake II's words (above), in the order `add_server_commands` adds them.
inline constexpr const char* kQ2Words[] = {
    "score",    "inven",    "putaway", "invnext", "invprev",  "invnextw", "invprevw",
    "invnextp", "invprevp", "invuse",  "invdrop", "weapnext", "weapprev"};

// `line` to the game played as the player's command: to the server `r` joined, else to the match
// `l` hosts; false when there is neither.
bool send_game_command(client::Listen& l, Remote& r, const std::string& line);

// `cmd`, Quake II's words and the administrator's (qw_admin.hpp) on `con`.
void add_server_commands(ge::console::Console& con, client::Listen& l, Remote& r);

}  // namespace shooters_edge::net
