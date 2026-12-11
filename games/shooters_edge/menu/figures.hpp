// THE PLAYER PAGE'S FIGURES (Quake II's player setup): every folder under `players/` that holds
// `tris.md2` and at least one usable skin, a `.pcx` that is not an icon and has its icon
// `<skin>_i.pcx` beside it (names compared ignoring case). `male` first, `female` second, the rest
// by name ignoring case; each figure's skins by name, without the extension. The `skin` setting
// names one as `<model>/<skin>` (or `\`); with neither, `male` and `grunt`.
//
// ge:summary The player page's figures and skins read off the game's files, and the skin setting
// ge:keywords player-setup figures models skins players tris-md2 icon skin-setting split_look
// ge:keywords player_figures figure-book look_value players_folder_book
// ge:skill ui shooter
// ge:test tests/shooters_edge_menu_figures_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "overview/mesh_picture.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::menu {

struct Figure {
  std::string model;               // its folder's name, lower case
  std::vector<std::string> skins;  // lower case, no extension, by name
};

std::vector<Figure> player_figures(const ge::vfs::SearchPath& files);

// The model and skin a `skin` setting names (`male`, `grunt` when it names neither).
std::pair<std::string, std::string> split_look(std::string_view skin);

// A GAME'S OWN FIGURES for the player page's MODEL and SKIN rows (`MenuTable::figures`): how its
// files are read, the setting the rows write as `<model>/<skin>`, and the look that setting means
// when it names none. `bare_model`: a value with no skin names a model in its first skin, and the
// first skin is written as the model alone. `picture`: the file (no extension) of the still
// picture a model in a skin is shown by on the page, for a game whose figures the page does not
// draw live. `also`: the other settings a pick writes the same words to (a game that keeps the
// head and the team's figure apart, picked together on this page). A table with no book reads
// `player_figures` into `skin`. `mesh`: a game whose figures are built of parts draws them live
// on the player page's turntable (player_view.hpp) by this, its still `picture` standing in where
// the files lack the figure; `stands`: the other pages the figure stands on beside the player
// page (null: none).
//
// A FIGURE BUILT LIVE (`FigureMesh`): `model` in `skin` at `time_s` seconds of its standing, as one
// mesh facing +x with its origin where it stands; false when the files cannot build it.
using FigureMesh = bool (*)(const ge::vfs::SearchPath& files, std::string_view model,
                            std::string_view skin, double time_s, ge::overview::Mesh& out);
struct FigureBook {
  std::vector<Figure> (*read)(const ge::vfs::SearchPath& files) = nullptr;
  std::string_view setting;
  std::string_view model, skin;
  bool bare_model = false;
  std::string (*picture)(std::string_view model, std::string_view skin) = nullptr;
  std::span<const std::string_view> also = {};
  FigureMesh mesh = nullptr;
  bool (*stands)(std::string_view page) = nullptr;
};
const FigureBook& players_folder_book();
// The model and skin `value` names by `book`'s rules.
std::pair<std::string, std::string> split_look(std::string_view value, const FigureBook& book);
// The words `book`'s setting takes for `model` in `skin`, `first` that model's first skin.
std::string look_value(const FigureBook& book, std::string_view model, std::string_view skin,
                       std::string_view first);

}  // namespace shooters_edge::menu
