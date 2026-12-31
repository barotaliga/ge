// THE CAMPAIGN'S WORDS IN THE WINDOW: what starts a level, saves it and loads it. The campaign runs
// on a server of its own inside the window (net/rtcw_dedicated.hpp), so each word asks for that
// server or is said to it (client/listen/host_dedicated.hpp's `hostspmap` and `hostline`).
//
// - `spmap <level>`, `spdevmap <level>` (cheats on): the level on a fresh server, as hard as
//   `g_gameskill` says; `newgame` is the first one.
// - `save` and `savegame <name>`: said to the server while a level is played.
// - `load` and `loadgame <name>`: said to it too, so a name it does not know changes nothing; with
//   no level played, a fresh server starts from the save.
//
// ge:summary The campaign's words in the window: spmap, newgame, savegame, loadgame, g_gameskill
// ge:keywords rtcw spmap spdevmap newgame savegame loadgame quicksave quickload g_gameskill
// ge:keywords add_rtcw_play_words single-player-start
// ge:skill console shooter
// ge:test tests/rtcw_play_words_test.cpp
#pragma once

namespace ge::console {
class Console;
}  // namespace ge::console

namespace shooters_edge::client {

// Registers them on the game's layer. `playing` (kept, read when a word runs): whether the window
// is in a level of the campaign.
void add_rtcw_play_words(ge::console::Console& c, const bool& playing);

}  // namespace shooters_edge::client
