// A QUAKE III ARENA FIGURE FROM A GAME'S FILES: the three models a player is built of (legs,
// torso, head), the skin file that dresses each, and the figure's animation table
// (shooters_edge/q3/defs/q3_figure.hpp), found under `models/players/` by the names a player asks
// for.
//
//   content::Q3FigureAsk ask;                    // sarge, in the default skin
//   content::Q3FigureFiles figure;
//   bool stood_in = false;
//   content::open_q3_figure_or_default(files, ask, figure, &stood_in, error);
//
// - **A model and its coarser levels** (`open_q3_model`): `<name>.md3` at full detail, then
//   `<name>_1.md3` and `<name>_2.md3`, each coarser, as far as the files hold them in a row.
// - **The body**: `models/players/<model>/lower.md3` and `upper.md3`, else the same under
//   `models/players/characters/`.
// - **The head**: the body's own (`models/players/<model>/head.md3`) unless another is asked
//   for; a name that starts with `*` is one of the shared heads
//   (`models/players/heads/<name>/<name>.md3`), which a plain name falls back to as well.
// - **The skin files** (`q3_skin_file_names`, `q3_head_file_names`): a part's file is the first
//   the files hold of a short list, which a team game ends in the side's colour instead of the
//   skin's name, and which looks in the team's own folder (`Stroggs/`) first when the game names
//   teams; a team whose folder dresses no part is dressed as the side's default team. A skin file
//   that pairs no surface with a material is no skin.
// - **The table**: `animation.cfg` beside the body.
// - **The icon**: the head's small picture for a scoreboard, found as the head's skin is.
// - **All or nothing**: a figure missing any of these is not opened; the game then draws its
//   default figure instead (`open_q3_figure_or_default`): sarge, in the default skin; in a team
//   game the team figure (Team Arena's james when its files are there, else sarge) in the skin
//   asked for, dressed as the side's default team.
//
// A load-time call: a figure's files are read whole, a few hundred kilobytes.
//
// ge:summary A Quake III figure opened from a game's files: models, skin files, animation table
// ge:keywords q3 q3-figure open_q3_figure open_q3_model player-model lower upper head skin-file
// ge:keywords animation-config lod coarser-levels default-figure team-skin icon content-layer
// ge:keywords team-name team-folder figure-key q3_figure_key team-figure g_redteam g_blueteam
// ge:skill classic morph
// ge:test tests/shooters_edge_q3_figure_files_test.cpp
#pragma once

#include "shooters_edge/q3/defs/q3_built.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "morph/model.hpp"
#include "morph/skin_file.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/q3/defs/q3_figure.hpp"

namespace ge::classic::content {

// A model at each level of detail: `levels[0]` is the full model, each next one coarser. Tags
// and frame counts are read off the full model whatever level is drawn.
struct Q3Model {
  std::vector<morph::Model> levels;
};

// The model `name` ("models/weapons2/railgun/railgun.md3") with its coarser levels. False with
// `error` empty when the files do not hold it, else with why it did not read.
bool open_q3_model(const SearchPath& files, const std::string& name, Q3Model& out,
                   std::string& error);

enum class Q3Side : uint8_t { none, red, blue };

struct Q3FigureAsk {
  std::string model = "sarge", skin = "default";
  std::string head_model;  // empty: the body's own; "*<name>": one of the shared heads
  std::string head_skin = "default";
  Q3Side side = Q3Side::none;  // a team game's side; none: every figure for itself
  // A team game's team name ("Stroggs"): a figure may keep a skin file for each team in a folder
  // of that name, looked for before its own. Empty: none.
  std::string team;
};

// An ask as one line ("sarge/default", or with a head, a side and a team
// "james/default|*james/default|red|Stroggs"), so the figures a match shows can be listed, kept
// and compared as names; `q3_figure_ask_of` reads it back, a line of the short form with the
// rest at its defaults.
std::string q3_figure_key(const Q3FigureAsk& ask);
Q3FigureAsk q3_figure_ask_of(std::string_view key);

struct Q3FigureFiles {
  Q3Model legs, torso, head;
  morph::SkinFile legs_skin, torso_skin, head_skin;
  Q3AnimTable table;
  std::string icon;         // the head's picture for a scoreboard, a material's name
  bool flag_clips = false;  // the torso carries a flag's tag
};

// The names a body part's skin file is looked for under, in order; `part` is "lower" or "upper".
std::vector<std::string> q3_skin_file_names(const Q3FigureAsk& ask, std::string_view part);
// The same for a file of the head's: `what` "head" with `ending` "skin", or "icon" with "skin"
// or "tga".
std::vector<std::string> q3_head_file_names(const Q3FigureAsk& ask, std::string_view what,
                                            std::string_view ending);

// A figure's table of clips and settings alone (its `animation.cfg`), for `model` ("visor").
// False with `error` when no file holds one that reads.
bool open_q3_anim_table(const SearchPath& files, std::string_view model, Q3AnimTable& out,
                        std::string& error);

// The figure asked for. False with what is missing or did not read.
bool open_q3_figure(const SearchPath& files, const Q3FigureAsk& ask, Q3FigureFiles& out,
                    std::string& error);

// The figure asked for, else the game's default figure with `*stood_in` set. False when the
// default's files fail too, with why.
bool open_q3_figure_or_default(const SearchPath& files, const Q3FigureAsk& ask, Q3FigureFiles& out,
                               bool* stood_in, std::string& error);

}  // namespace ge::classic::content
