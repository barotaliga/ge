// THE GAME MODULE'S TWO CONSOLE WORDS, at any served match: `vminfo` lists the game module
// the match runs (a mod's compiled rules on the interpreter, with their sizes, or the server's own
// rules built in), and `vmprofile` measures where a hosted module spends its time: the first word
// starts counting every instruction under its function, the next prints each function's share,
// heaviest first, and stops. A function is named from the module's symbol file beside it
// (`vm/<module>.map`: one "segment address name" line a symbol, code at segment 0 by instruction
// index) when the mod ships one, else by its instruction index.
//
// ge:summary vminfo and vmprofile: the game module and its time by function
// ge:keywords vminfo vmprofile vm_line module-profile symbol-map qagame-map game-module interpreted
// ge:skill gen3 quakec
// ge:test tests/gen3_vm_words_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/module_core.hpp"

namespace ge::gen3 {

// The code symbols of a module's symbol file, by instruction index (lines of other segments and
// lines that do not read are skipped).
std::map<int32_t, std::string> vm_symbols(std::string_view map_text);

// `vminfo`'s lines for the module named `name` ("qagame"); `m` null: the server's own rules.
std::vector<std::string> vm_info(std::string_view name, const ModuleCore* m);

// `vmprofile` on the module: starts the count when it is off; prints the shares (at most `most`
// rows, the rest summed on one line) and stops when it is on. Reads `vm/<name>.map` through the
// module's reader for the names. `m` null: there is nothing to measure.
std::vector<std::string> vm_profile(std::string_view name, ModuleCore* m, size_t most = 30);

// A console line of the two words at a served match, on the module it runs (`m` null: the server's
// own rules): answered in `said`. False when it is neither.
bool vm_line(const std::vector<std::string>& words, std::string_view name, ModuleCore* m,
             std::vector<std::string>& said);

// The window's `vminfo`: its two modules, each a mod's own (`cgame`, `ui` non-null: hosted) or
// ours built in, and the game module named as the server's.
std::vector<std::string> window_vm_info(const ModuleCore* cgame, const ModuleCore* ui);

// The window's `vmprofile [cgame|ui]` on the module named (none named: the client game when the
// mod's runs, else the menus).
std::vector<std::string> window_vm_profile(std::string_view which, ModuleCore* cgame,
                                           ModuleCore* ui, size_t most = 30);

}  // namespace ge::gen3
