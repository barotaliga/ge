// WHAT THE GAME ENDS UP WITH, asked of the game itself: its window started with no window shown,
// making the start the player's own start makes (`Spec::report_words`), writes its settings report
// (console/report.hpp) before and after the console lines a command hands it. A game without that,
// or whose program is not there, is answered for by the CLI: the configs run in order on a console
// of its own, and the answer says so (`Asked::note`).
//
// ge:summary Asks the game what its settings end up as, by a report from its real start
// ge:keywords gamecli ask_game have_catalog_written asked settings-report report_words
// ge:keywords game_commands
// ge:keywords effective-config
// ge:skill agent-interface console
// ge:test tests/gamecli_config_test.cpp
#pragma once

#include <string>
#include <vector>

#include "cli/game/gamecli.hpp"
#include "console/report.hpp"

namespace ge::gamecli {

struct Asked {
  console::Report now;    // after the start
  console::Report then;   // after `lines`, when there were any
  bool from_game = true;  // else worked out by the CLI (`note` why)
  std::string note;
};

// `lines`: console lines run between the two reports (none: `then` is left empty). `only_game`:
// refused rather than worked out by the CLI (the lines write the game's files). The exit code of a
// refusal already made, or 0.
int ask_game(Ctx& ctx, const std::vector<std::string>& lines, bool only_game, Asked& out);

// Every command the game `ctx` names has (`settings search`): kept in `Places::state` from the last
// report the game gave, asked for when there is none or the program is newer. None where the game
// cannot be asked.
std::vector<console::ReportCommand> game_commands(Ctx& ctx);

// The game asked once so that it writes its catalog (console/catalog.hpp), where a player's
// commands find none: before its first start the CLI would know only the settings it links itself.
// Says nothing when it cannot be.
void have_catalog_written(Ctx& ctx);

// `name` in quotes as a console line takes it.
std::string quoted(const std::string& name);

}  // namespace ge::gamecli
