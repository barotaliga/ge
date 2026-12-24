// A FIGURE ON BONES BAKED INTO ONE MODEL OF WHOLE-BODY RUNS, for a window that draws a player as
// one model stepping through its frames (classic remix's `cr_player rtcw`): Return to Castle
// Wolfenstein's soldier, whose body is one mesh on a skeleton (`body.mds`), with the head, the
// helmet, the pack on his back and the gun in his hands each a model of its own on a tag of the
// body's. The same runs as the three-part figure's (figure_parts.hpp), so a window's frame map
// and its drawing know nothing of which kind it was.
//
//   content::OpenedModel joined;
//   if (ge::classic::figure_bones(files, "models/players/multi/", "bluesoldier1", joined, error))
//
// - **The runs** (`stand`, `run`, `attack`, `jump`, `deatha` .. `deathc`): each one clip of the
//   figure's own table (`wolfanim.cfg`), legs and torso together, for a man with a submachine gun
//   in both hands; at most `kMostRunFrames` frames, a longer clip sampled evenly.
// - **What he carries**: the head and the pack his body's skin file names (`md3_part`,
//   `md3_back`), the hat the head's skin file names (`md3_hat`), and a submachine gun on
//   `tag_weapon`, since the figures of the older games carry a gun of their own too. A dead man
//   has let go of it. A part whose file is missing is left off.
// - **The pictures**: the skin files' (`body_<skin>.skin`, `head_<skin>.skin`), joined into one.
//
// ge:summary A figure on bones (a soldier's body, head, helmet, pack, gun) baked to whole-body runs
// ge:keywords figure_bones rtcw-figure soldier mds skeletal cr_player remix wolfanim bake runs
// ge:keywords tag_weapon tag_back md3_hat md3_part figure_bones_at read_clip_table
// ge:skill classic morph
// ge:test tests/classic_figure_bones_test.cpp
#pragma once

#include <map>
#include <string>
#include <string_view>

#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/open.hpp"

namespace ge::classic {

// A clip of a figure's table: its first frame and how many.
struct FigureClip {
  int first = 0, count = 0;
};
// The clips of a figure's animation table by name in lower case: a name and two numbers a line, the
// first line of a name standing.
std::map<std::string, FigureClip, std::less<>> read_clip_table(std::string_view text);

// Whether `folder` ("models/players/multi/") holds a figure on bones.
bool figure_bones_at(const content::SearchPath& files, std::string_view folder);

// The figure of `folder` in its skin `skin`, baked into `out` (form morph, `skins[0]` the one
// picture). False with `error` empty when the files do not hold it, else with why it was not baked.
bool figure_bones(const content::SearchPath& files, std::string_view folder, std::string_view skin,
                  content::OpenedModel& out, std::string& error);

}  // namespace ge::classic
