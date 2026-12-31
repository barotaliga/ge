// WHERE THE HUB FINDS EACH GAME'S FILES (docs/hub.md § Several games on one hub). The hub's content
// word (`--content`, `hub_content`), handed on unread by the engine:
//
// - `local`: the games loaded in Shooter's Edge on this machine, each from the folder the player
//   picked for it (client/content/kept_games.hpp), so the hub shows what SELECT GAME lists. Read
//   again at each ask: a game added in the window is there for the hub's next start with nothing
//   set twice.
// - `local:<folder>`: the same, and a game not loaded there from `<folder>/<id>`.
// - `<folder>`: a community's hub: every game from `<folder>/<id>` alone.
//
// ge:summary The hub's games found: the ones loaded in Shooter's Edge, or a folder's
// ge:keywords hub hub_content local installs kept-games selected-games hub_install hub_data_folders
// ge:keywords fs_basedir content-word hub_setting
// ge:skill net shooter
// ge:test tests/shooters_edge_hub_plays_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "shooters_edge/client/content/data_folders.hpp"
#include "shooters_edge/client/content/installs.hpp"

namespace shooters_edge::hub {

// The word for this machine's own games.
inline constexpr std::string_view kLocalContent = "local";

// The folder holding the programs, where a game's relative folder starts from (told once, as the
// program starts).
void set_hub_folder(std::string folder);

// The player's data folders, as every program finds them.
client::DataFolders hub_data_folders();
// The games loaded in Shooter's Edge on this machine, each with its folder.
client::BaseGame hub_games_loaded();

// The install of `game` (the folder holding its base folder) by the content word `content`; ""
// when this machine has none.
std::string hub_install(std::string_view content, std::string_view game);
// The same with `loaded` for the games loaded on this machine.
std::string hub_install(std::string_view content, std::string_view game,
                        const client::BaseGame& loaded);

// What the player's settings say `name` is ("" when they do not name it: its default).
std::string hub_setting(std::string_view name);

// The install a game's files were last opened from by this hub, on any thread: what a program it
// starts is told (watch.hpp). "" until they are.
void hub_opened(std::string_view game, std::string folder);
std::string hub_opened(std::string_view game);
// The content word those were opened by, for a hook that is not told it. "" until then.
void hub_content(std::string_view content);
std::string hub_content();

}  // namespace shooters_edge::hub
