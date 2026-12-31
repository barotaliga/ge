// THE FIGURES OF LENT MONSTERS (classic remix's `cr_monsters rtcw`) as the window's list of models
// names them: `lent/<game>/<monster>`, no file but a row of that game's module
// (classic/lent_monsters.hpp), whose figure on bones is baked into one model of the row's runs, ten
// frames a second, in its own pictures (classic/figure_bones.hpp).
//
//   if (names_lent(name)) ok = open_lent(files, name, model, error);
//
// ge:summary A listed `lent/rtcw/ai_soldier` opened: the lender's row baked into one model
// ge:keywords lent-monsters cr_monsters figure_bones open_lent names_lent bake world-models
// ge:skill classic morph
// ge:test tests/shooters_edge_lent_monsters_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/open.hpp"

namespace shooters_edge::client {

inline constexpr std::string_view kLentModels = "lent/";
constexpr bool names_lent(std::string_view name) { return name.starts_with(kLentModels); }

// The model `name` names, baked. False with `error` saying why, the files not holding the figure
// too; empty when no module lends it here.
bool open_lent(const ge::classic::content::SearchPath& files, std::string_view name,
               ge::classic::content::OpenedModel& out, std::string& error);

}  // namespace shooters_edge::client
