// QUAKE III ARENA'S HUD FIGURES TURNED AS MODELS: the player's head, the ammunition's box, the
// armour and a flag carried, each a model of the packs turned in its square of the HUD
// (hud/q3_hud.hpp's figure ops), drawn small on the CPU (engine/overview/mesh_picture.hpp) and
// put on the 2D layer as a picture, so the HUD needs no pass of the world's drawer.
//
// - **The model** (`q3_figure_built`): a model's first frame, every surface with its material's
//   stages as its script lays them, read once for the drawer of the menu's models
//   (menu/q3_banner.hpp), which draws them all in one go: what the light falls on, what shows its
//   own colours, what mirrors the room and what only adds light. A head wears the skin file
//   beside it (`head_<skin>.skin`, the skin read off the op's flat picture `icon_<skin>`). A
//   thing of ours in its place (`Q3HudArt::own_things`) is a plain mesh instead.
// - **The view** (`q3_figure_view`): the model turned by the op's pitch and yaw as the game turns
//   it, stood `away` units in front of an eye that sees 30 degrees up and down, `lift` above the
//   eye line; with no `away`, set as far as fits it, its middle on the eye line: a head so that
//   it fills seven tenths of the square's height, anything else so that half of it does.
// - **The light**: a view with no world in it is lit evenly and by the sun of the map being
//   played (`q3_figure_sun`: its sky material's, or the renderer's own direction where no material
//   sets one), brighter together than the texture's own colours, so a side turned to the sun
//   burns out as the game's does.
// - **The pictures** (`q3_hud_figure`): one a figure of a frame, by its place in the list, drawn
//   again only when its model, its turn or its size changed or a stage of it moves with the
//   clock, so a still head costs nothing.
//
// A model the files lack, or one with no surface that has a picture, answers null: the caller
// draws the op's flat picture, as it did before.
//
// ge:summary Quake III Arena's HUD figures as models turned on the CPU into 2D pictures
// ge:keywords q3 hud figure turned-model head ammo-box armour flag q3_hud_figure q3_figure_pose
// ge:keywords icons-3d cpu-raster skin-file perspective q3_figure_built q3_draw_figure
// ge:keywords q3_figure_sun sun-direction figure-light
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_hud_figures_test.cpp
#pragma once

#include <deque>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/material.hpp"
#include "overview/mesh_picture.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/games/q3/client/q3_hud_draw.hpp"
#include "shooters_edge/games/q3/hud/q3_hud.hpp"
#include "shooters_edge/games/q3/menu/q3_banner.hpp"
#include "ui/image.hpp"

namespace shooters_edge::client {

inline constexpr float kQ3FigureHalfTan = 0.268F;  // the eye sees 15 degrees each way

// A box in a model's axes: its least and its greatest corner.
struct Q3FigureBox {
  float lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};
};
// The box of the points `idx` names in `pos` (three a point).
Q3FigureBox q3_figure_box(std::span<const float> pos, std::span<const uint32_t> idx);

// Where a figure of `op` (above) stands before the eye that sees `kQ3FigureHalfTan` each way;
// `head`: fitted as a head.
menu::Q3BannerPose q3_figure_pose(const Q3FigureBox& box, const hud::Q3HudOp& op, bool head);

// The way to the sun while the map whose surfaces wear `textures` is played: the last sun its
// materials in `book` set, as each is read in turn; the renderer's own where none does.
inline constexpr ge::shooter::Vec3f kQ3NoSun{0.45F, 0.3F, 0.9F};
ge::shooter::Vec3f q3_figure_sun(const ge::bsp::MaterialBook& book,
                                 std::span<const ge::bsp::Texture> textures);

// The models read so far and the pictures on show.
struct Q3HudFigures {
  struct Built {
    menu::Q3Banner model;     // the packs' model as its scripts dress it
    ge::overview::Mesh mesh;  // or a thing of ours in its place
    Q3FigureBox box;
    bool ready() const { return model.ready() || !mesh.idx.empty(); }
  };
  struct Shown {
    std::string key;
    float yaw = 0, pitch = 0, away = 0, lift = 0;
    int size = 0;
    double seconds = 0;  // the clock it was drawn at, for a model that moves with it
    ge::shooter::Vec3f to_sun{0, 0, 0};
    ge::ui::Image image;
  };
  ge::shooter::Vec3f to_sun = kQ3NoSun;             // the map's (`q3_figure_sun`); any length
  std::map<std::string, Built, std::less<>> built;  // by model and skin; one not ready: none
  std::deque<Shown> shown;                          // by a figure's place in the frame's list
  int drawn = 0;                                    // pictures drawn anew so far (a test's count)
};

// `built` at `pose` in a picture of `width` by `height` at the clock `seconds`, lit as a view with
// no world is, `to_sun` in the eye's axes (ahead, left, up); clear where there is none of it.
ge::ui::Image q3_draw_figure(const Q3HudFigures::Built& built, menu::Q3BannerPose pose,
                             const ge::shooter::Vec3f& to_sun, int width, int height,
                             double seconds);

// `model` read (with a head's skin read off `flat`, above), read once and kept; null when it
// cannot be turned.
const Q3HudFigures::Built* q3_figure_built(Q3HudFigures& figures, Q3HudArt& art,
                                           std::string_view model, std::string_view flat);

// `model`'s box, as a hosted module asks for it (q3_screen_module.hpp's `bounds`):
// false when it cannot be turned.
bool q3_figure_bounds(Q3HudFigures& figures, Q3HudArt& art, std::string_view model,
                      ge::shooter::Vec3f& lo, ge::shooter::Vec3f& hi);

// The picture of `op` (a figure) `size` pixels tall, the `place`th figure of its list, turned as
// the op says; null when its model cannot be turned (above). The picture stays where it is
// until the next call for the same place.
const ge::ui::Image* q3_hud_figure(Q3HudFigures& figures, Q3HudArt& art, const hud::Q3HudOp& op,
                                   int place, int size);

}  // namespace shooters_edge::client
