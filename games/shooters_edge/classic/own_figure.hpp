// A PLAYER FIGURE OF OUR OWN IN THE CLASSIC FIGURE'S PLACE (`r_player_model`): a built, skinned
// model (content/players/<name>/<name>.glb, `ge asset`) posed into the frames Quake's player
// animation is numbered by, so whatever draws the game's figure draws ours: the frame an entity
// names, the blend between two, the carried weapons, the limp bodies, your own body in your eyes.
// What such a model must hold is content/players/SPEC.md; nothing of the game's own figure is in it.
//
// - **The frames** (`kOwnFamilies`): one clip a family of frames, named after it, a pose every
//   1 / kOwnFps seconds, laid out in the order the game numbers them (143 lone frames, `axrun1` to
//   `axattd6`). A clip missing, or of another length, is a fault that names it.
// - **The space**: the file's metres become the game's units (kOwnUnitsAMetre), the soles on the
//   hull's floor (24 under the origin), the front along +x.
// - **The parts**: the meshes `gun` and `axe` are what its hands hold, every other mesh the body;
//   `hand_r` holds the grip and `hand_l` steadies the front, so the pack's pickup models and the
//   visible weapons (vweps.hpp) go in its hands as they do in the game's figure's.
// - **The picture** keeps each texel's mark in its alpha (render/morph.hpp's marks, kept here
//   without the renderer): 255 plain, 254 glowing, 64 + step the shirt's colour and 128 + step the
//   pants', step 0 the ramp's darkest.
// - **The models it stands in for** (`own_figure_model`): the figure itself, `progs/vwplayer.mdl`,
//   `progs/w_*.mdl` and the head a gibbed player leaves (`progs/h_player.mdl`). Each wears the one
//   picture but a pickup's stand-in, which wears the pack's own skin.
//
// ge:summary A built player figure of our own posed into the classic frames, parts, dyes, stand-ins
// ge:keywords own-figure player-model r_player_model warden read_own_figure own_figure_model
// ge:keywords skinned glb frames families vwplayer h_player dye marks shirt pants v_body unarmed
// ge:skill classic morph assets
// ge:test tests/classic_own_figure_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "assets/image.hpp"
#include "assets/model.hpp"
#include "morph/model.hpp"
#include "shooters_edge/classic/vweps.hpp"

namespace ge::classic {

// The families of frames in the game's order, and how many frames each has.
struct FrameFamily {
  std::string_view name;
  int count;
};
inline constexpr std::array<FrameFamily, 20> kOwnFamilies = {{
    {"axrun", 6},   {"rockrun", 6}, {"stand", 5},   {"axstnd", 12}, {"axpain", 6},
    {"pain", 6},    {"axdeth", 9},  {"deatha", 11}, {"deathb", 9},  {"deathc", 15},
    {"deathd", 9},  {"deathe", 9},  {"nailatt", 2}, {"light", 2},   {"rockatt", 6},
    {"shotatt", 6}, {"axatt", 6},   {"axattb", 6},  {"axattc", 6},  {"axattd", 6},
}};
constexpr int own_frame_count() {
  int n = 0;
  for (const FrameFamily& f : kOwnFamilies) n += f.count;
  return n;
}
inline constexpr double kOwnFps = 10;             // poses a second through a clip
inline constexpr double kOwnUnitsAMetre = 28.7;   // a 1.88 m man 54 units tall
inline constexpr double kOwnFloor = -24;          // the soles, from the origin
// The figure's own picture marks (render/morph.hpp's values).
inline constexpr uint8_t kOwnPlain = 0, kOwnGlow = 1, kOwnShirt = 0x40, kOwnPants = 0x80;

struct OwnFigure {
  std::string name;
  morph::Model body;     // the whole figure, armed: the gun and the axe are parts of it
  morph::Model unarmed;  // without its arms and what they hold (your own body in your eyes)
  morph::Model head;     // its head alone, lying on the floor (one frame)
  FigureParts parts;     // body 0, gun 1, axe 2; the hands by their bones
  assets::Image picture;       // sRGB; alpha 255
  std::vector<uint8_t> marks;  // one a texel
};

// `model` (read with its textures kept) made a figure; false with what is wrong with it.
bool make_own_figure(const assets::Model& model, std::string_view name, OwnFigure* out,
                     std::string* error);
// The figure `name` read from the content folder once and kept for the run; null for "classic" or
// "", and for one that does not read (`error` set, said again each time asked).
const OwnFigure* own_figure(std::string_view name, std::string* error);

// The model `path` names in the game's files as this figure stands in for it (above); false for a
// name it does not. `wears_own`: it is drawn in the figure's picture (else in its own skin).
bool own_figure_model(const OwnFigure& figure, std::string_view path, const OpenModel& open,
                      morph::Model& out, bool* wears_own);

// The picture dyed for one player: the texels marked for the shirt and the pants in the palette's
// rows `top` and `bottom` (0..13), RGBA. The renderer dyes by the marks itself; this is for a
// picture drawn on the CPU (the player page).
std::vector<uint8_t> dyed_picture(const OwnFigure& figure, std::span<const uint8_t> palette,
                                  int top, int bottom);
// `picture` and its marks halved a side (a crowded atlas): a texel's colour the four's mean, its
// mark the first's.
void halve_own_picture(assets::Image& picture, std::vector<uint8_t>& marks);

}  // namespace ge::classic
