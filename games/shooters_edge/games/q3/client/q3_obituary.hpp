// QUAKE III ARENA'S DEATH LINES: the line every player reads in the console when someone dies,
// worded by how (an obituary's means), whose doing (a player's, the victim's own, or none) and,
// for a death by one's own weapon, the figure's voice ("herself", "itself", "himself"); and the
// line centred for the killer ("You fragged anna", with the killer's place and score under it
// when every player plays for himself).
//
// - **A cause of the level** (a fall, a crush, water, slime, lava, a laser, a hurt trigger, the
//   `kill` command) is said the same whoever was blamed: "<victim> cratered.".
// - **One's own doing** with a weapon: "<victim> blew himself up.", by the voice its figure's
//   table gives (`q3_figure_voice`).
// - **Another player's**: "<victim> ate <killer>'s rocket", the weapon's words round the killer.
// - **Anything else**: "<victim> died.".
//
// The same words, the victim as %1 and the killer as %2, are the frag feed's templates
// (`q3_obituaries`), so the feed turns each line back into its killer, weapon and victim.
//
// ge:summary Quake III Arena's death lines and the killer's centred line, and the feed's templates
// ge:keywords q3 obituary obituaries death-line death-message means-of-death you-fragged
// ge:keywords q3_death_line q3_fragged_line q3_obituaries frag-feed centre-print suicide
// ge:keywords q3_figure_voice figure-sex gender self-kill
// ge:skill shooter ui
// ge:test tests/shooters_edge_q3_obituary_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "shooter/obituaries.hpp"
#include "shooters_edge/games/q3/defs/q3_figure.hpp"
#include "shooters_edge/games/q3/defs/q3_figure_files.hpp"

namespace shooters_edge::server {
struct Q3Wear;
}

namespace shooters_edge::client {

// The console's line for a death (no line end): `means` an obituary's number (q3_arms.hpp's
// Q3Means), `killer` "" when no player did it, `own` true when the victim did it himself.
std::string q3_death_line(int32_t means, std::string_view victim, std::string_view killer, bool own,
                          ge::classic::Q3Voice voice);

// The line of a death by a weapon another game lends in the slot `means` names under `wear`
// (classic/lent_deaths.hpp); "" when it is none.
std::string q3_lent_death_line(const server::Q3Wear* wear, int32_t means, std::string_view victim,
                               std::string_view killer, bool own);

// The line centred for the killer: "You fragged <victim>", and when no teams play a second line
// with the killer's place (`rank` from 0, `tied`) and score.
std::string q3_fragged_line(std::string_view victim, bool teams, int rank, bool tied, int score);

// Every death line as the frag feed's templates.
void q3_obituaries(ge::shooter::ObituaryBook& book);

// The voice a figure's table gives it (its `sex` line), read once a figure from the files
// `q3_read_voices_from` was last handed; male when no files are handed or the figure has no table.
ge::classic::Q3Voice q3_figure_voice(std::string_view figure);
// Where figures' tables are read from (the game screen's files; null: none). What was read before
// is forgotten.
void q3_read_voices_from(const ge::classic::content::SearchPath* files);

}  // namespace shooters_edge::client
