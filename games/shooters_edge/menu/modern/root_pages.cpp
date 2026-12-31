// THE MODERN MENU: the main menu, ESCAPE's page in a match, Single Player, Multiplayer and Host.
//
// ge:summary The modern menu's rows: main menu, in-game page, single player, multiplayer, ranked,
// ge:summary host
// ge:keywords modern-menu menu_modern main-menu in-game resume leave single-player multiplayer
// ge:keywords join host ranked
// ge:skill ui console
// ge:test tests/shooters_edge_menu_modern_test.cpp
#include "shooters_edge/menu/modern/modern_rows.hpp"

namespace shooters_edge::menu::modern {

namespace {

constexpr std::string_view kSettingsHint = "You, the picture, the sound, your keys and the game.";

constexpr Entry kRows[] = {
    // The main menu.
    {.page = "main",
     .id = "single",
     .text = "Single Player",
     .hint = "Play on your own.",
     .opens = "single",
     .needs_game = true},
    {.page = "main",
     .id = "multi",
     .text = "Multiplayer",
     .hint = "Join a match, or host one.",
     .opens = "multi",
     .needs_game = true},
    {.page = "main",
     .id = "demos",
     .text = "Demos",
     .hint = "Watch a recorded match.",
     .needs = "playdemo"},
    door("main", "films", "Films", "films",
         "Play a film made of recordings and staged scenes, or save it as a video.", "movie_play"),
    door("main", "remix", "Remix", "remix", "Weapons, monsters and looks from the other games.",
         "cr_enabled"),
    door("main", "options", "Settings", "options", kSettingsHint),
    {.page = "main",
     .id = "games",
     .text = "Change Game",
     .hint = "Another game, a mission pack or a mod."},
    door("main", "quit", "Quit", "quit", "Leave the game."),

    // ESCAPE in a match.
    leave("game", "Resume"),
    door("game", "server", "Server", "server", "This server's rules and settings.", "sv"),
    door("game", "save", "Save", "save", "Keep the game as it stands.", "save"),
    door("game", "load", "Load", "load", "Go back to a saved game.", "load"),
    door("game", "remix", "Remix", "remix", "Weapons, monsters and looks from the other games.",
         "cr_enabled"),
    door("game", "options", "Settings", "options", kSettingsHint),
    order("game", "disconnect", "Leave", "disconnect", "disconnect", "Back to the main menu."),
    door("game", "quit", "Quit", "quit", "Leave the game."),

    // Single Player.
    {.page = "single",
     .id = "new",
     .text = "New Game",
     .hint = "The campaign from its start.",
     .line = "newgame",
     .needs = "newgame",
     .closes = true},
    door("single", "load", "Load", "load", "Go back to a saved game.", "load"),
    door("single", "save", "Save", "save", "Keep the game as it stands.", "save"),
    leave("single"),

    // Multiplayer.
    {.page = "multi",
     .id = "join",
     .text = "Join",
     .hint = "Find a server on the internet or your network.",
     .needs = "connect"},
    door("multi", "host", "Host", "host", "Start a match on this computer.", "sv"),
    door("multi", "ranked", "Ranked", "ranked", "Be matched with players of your strength.",
         "ranked"),
    leave("multi"),
    order("ranked", "duel", "1on1", "ranked 1on1", "ranked",
          "Look for a duel; the game joins it once found."),
    order("ranked", "pairs", "2on2", "toggleconsole", "ranked",
          "Type \"ranked 2on2\" and your partner's name in the console."),
    order("ranked", "leave", "Stop Looking", "ranked leave", "ranked", "Leave the queue."),
    leave("ranked"),

    // Quit.
    heading("quit", "ask", "Quit the game?"),
    order("quit", "yes", "Yes", "quit", "quit", "Quit the game."),
    leave("quit", "No"),
};

}  // namespace

std::span<const Entry> root_rows() { return kRows; }

}  // namespace shooters_edge::menu::modern
