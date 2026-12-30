// WHAT A PROGRAM SAVES WITHOUT BEING ASKED: `cfg_save_auto`, the player's choice, and where a save
// goes by it. The program still does the saving (it knows its files and its games); it asks here
// first, at each moment it saves on its own: a menu closed, another game about to load, the quit.
//
//   0  nothing: only `cfg_save` and the other save commands write.
//   1  the config in force (the default): the series' `config.cfg`, or the loaded game's own config
//      while it has one.
//   2  the loaded game's own config, made when it has none, so each game keeps its settings to
//      itself; the series' config is left as it is. With no game loaded there is none, so
//      `config.cfg`.
//
// THE CHOICE ITSELF is about the program, not a game, and must outlive a program that saves
// nothing: `cfg_save_auto 0` would else be forgotten by the quit it applies to. So a change the
// player makes is written to `config.cfg` alone, that one line of it (`cfg_edit.hpp`): at once when
// typed, by the next `auto_save` when a menu made it. One the command line or a config gave is
// not: it holds for the session. It is `kProgramWide`, so a game's own config, saved with
// `SaveScope::program_wide` false, never holds a copy that would stand over it.
//
// The exit hook (`run_exit_hook`) is the player's own and runs whatever this says.
//
// ge:summary cfg_save_auto: whether a program saves its config on its own, and to which file
// ge:keywords cfg_save_auto auto-save autosave save-on-exit save-on-quit save-on-game-change
// ge:keywords remember-setting game-config series-config
// ge:skill console
// ge:test tests/console_auto_save_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "console/console.hpp"

namespace ge::console {

inline constexpr std::string_view kAutoSaveName = "cfg_save_auto";

enum class SaveTo : uint8_t {
  nothing,
  config,       // the config in force, as the program has always saved
  game_config,  // the loaded game's own config
};

// `cfg_save_auto` on `c`, for a program that saves on its own. `c` outlives its settings.
void add_auto_save(Console& c);

// Where to save now. Writes the player's own change of `cfg_save_auto` first, if it is not kept
// yet.
SaveTo auto_save(Console& c);

// The setting `name`'s value kept in `config.cfg` now, every other line of it as it was (a value at
// its default takes the line out). False, with a problem said, when the file could not be written.
bool keep_setting(Console& c, std::string_view name);

}  // namespace ge::console
