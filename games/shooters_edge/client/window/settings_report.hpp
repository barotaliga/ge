// The window asked for its settings (`-report <file>`, `secli config` and `settings trace`), and
// the mark a playing window holds so a config it writes as it quits is not changed under it.
//
// ge:summary The window's settings report (-report) and the mark that a window is running
// ge:keywords settings-report -report report_main running-mark hold_running_mark config trace
// ge:skill shooter console
// ge:test tests/shooters_edge_settings_report_test.cpp
#pragma once

#include <filesystem>
#include <span>
#include <string>
#include <vector>

#include "console/console.hpp"
#include "core/running_mark.hpp"

namespace shooters_edge::client {

// Runs the lines of the ask `file` on a console whose start is over and writes the catalog of every
// setting beside the game's config; no config is saved. The program's exit code.
int report_main(ge::console::Console& con, const std::string& file);

// The command line's words `plus` without those that say which game is played and where it lies: the
// asker's, which the folders are read by, and no setting the player gave.
std::vector<std::string> without_game_words(const std::vector<std::string>& plus);

// Where a window that reads and saves the configs in `series` (client/window/settings.hpp: the last
// one is the player's) holds its mark; "" when there is none.
std::filesystem::path running_mark_file(std::span<const std::filesystem::path> series);

// The mark held, its folder made when missing; holding nothing for a session with its own config.
ge::core::RunningMark hold_running_mark(const ge::console::Console& con,
                                        std::span<const std::filesystem::path> series);

}  // namespace shooters_edge::client
