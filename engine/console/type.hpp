// TYPE: what a name is, and what it does when it stands for others. `type <name>` answers for every
// kind of name the console knows, in one line first and the detail under it:
//
// - A PRESET (console/preset.hpp, `r_quality`): the grid of settings it writes, a row a setting, a
//   column a level, and the level the settings make now. `type <preset> <level>` answers what that
//   level would change, each setting from its value now to the level's, and nothing is set.
// - A MACRO SETTING (cvar.hpp § META-CVARS, `sv_modern`): each level's members, its includes
// opened;
//   `type <meta> <level>` what that level would change, the same way.
// - AN ALIAS: what it runs, and under it each alias, preset or macro setting it calls, opened in
//   turn (depth kTypeDepth, a loop named once).
// - A SETTING: its value and default, the values it takes and what each does (the one it holds
//   marked), and every preset and macro setting that writes it.
// - A FUNCTION, A COMMAND, ANOTHER NAME (a synonym of a setting or a command): what it is.
//
// The shell's `type` is the model: it says whether a word is an alias, a builtin or a file, and
// shows an alias's value. `help <name>` says what a name is for; `type` what it is and does.
//
// ge:summary type <name>: what a name is; a preset's, meta's or alias's settings and calls
// ge:keywords type which explain what-it-sets macro preset meta meta-cvar alias expand r_quality
// ge:keywords type_answer would-change preset-grid set-by shell-type
// ge:skill console
// ge:test tests/console_type_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace ge::console {

class Console;

inline constexpr int kTypeDepth = 4;  // aliases opened inside an alias's answer

// The answer to `type <name> [<value>]`, one line each (TYPE above). `value` is a level of a
// preset or a macro setting: what it would change; ignored for any other name.
std::vector<std::string> type_answer(const Console& c, std::string_view name,
                                     std::string_view value = {});

// The `type` command on `con`.
void add_type_command(Console& con);

}  // namespace ge::console
