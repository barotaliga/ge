// A FILE SHOWN IN THE SYSTEM'S FILE MANAGER, selected: the steps capture/reveal.hpp names for this
// desktop, run as processes in turn until one works (Finder on macOS, Explorer on Windows, the
// desktop's file manager or the folder on Linux). For any game with a window: the screenshots
// page's SHOW IN FINDER key runs the console's `reveal`, which a player may also bind or type.
//
// `reveal <path>` shows that file in its folder; a folder's path opens the folder. It runs only
// from this machine's console or its cfgs, never from a line a server sent. What did not work
// says why on the console.
//
// THE CONFIG OPENED (`add_config_open_commands`), so a player can read it or paste it to whoever
// helps: `cfg_open [name]` opens the config in the program the system gives a .cfg (`open_file`),
// `cfg_open_dir [name]` shows it selected in its folder. Without a name, the config the game saves
// the player's settings to; with one, `<name>.cfg` as cfg_save <name> wrote it. Which file that
// is the game says (`ConfigFiles`: the places to look, in order, the first that exists opened); by
// default the console's own (its config file, else config.cfg in its first folder). The path is
// printed either way, and a config not written yet is said so.
//
// ge:summary A file shown in its folder or opened in its program: `reveal`, `cfg_open`,
// ge:summary `cfg_open_dir`
// ge:keywords reveal show-in-finder show-in-explorer file-manager open-folder add_reveal_command
// ge:keywords sdl-process create-process screenshots-folder cfg_open cfg_open_dir open_file
// ge:keywords open-config add_config_open_commands config_files
// ge:skill platform replay
#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"

namespace ge::platform {

// Shows `path` selected in its folder (`folder`: opens that folder). False, with `why`, when no
// step could start or every judged one failed.
bool reveal(std::string_view path, bool folder, std::string* why = nullptr);

// The console's `reveal <path>`.
void add_reveal_command(console::Console& console);

// Opens `path` in the program the system gives its kind. False, with `why`, when no step could
// start or every judged one failed.
bool open_file(std::string_view path, std::string* why = nullptr);

// Where the config named `name` ("" the player's own) may be, in order.
using ConfigFiles = std::function<std::vector<std::filesystem::path>(std::string_view name)>;
// The console's own: its config file (or config.cfg) in its first folder, `<name>.cfg` there.
std::vector<std::filesystem::path> console_config_files(const console::Console& console,
                                                        std::string_view name);
// The console's `cfg_open` and `cfg_open_dir` over `where` (null: `console_config_files`).
void add_config_open_commands(console::Console& console, ConfigFiles where = {});

}  // namespace ge::platform
