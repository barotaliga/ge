// QUAKE III ARENA'S HUD FIGURES TURNED AS MODELS: the player's head, the ammunition's box, the
// armour and a flag carried, each a model of the packs turned in its square of the HUD
// (hud/q3_hud.hpp's figure ops), drawn small on the CPU (engine/overview/mesh_picture.hpp) and
// put on the 2D layer as a picture, so the HUD needs no pass of the world's drawer.
//
// - **The mesh** (`q3_figure_mesh`): a model's first frame, every surface with its material's
//   stages painted into one picture (`q3_paint_material`), the pictures stacked into one. A head
//   wears the skin file beside it
//   (`head_<skin>.skin`, the skin read off the op's flat picture `icon_<skin>`).
// - **The view** (`q3_figure_view`): the model turned by the op's pitch and yaw as the game turns
//   it, stood `away` units in front of an eye that sees 30 degrees up and down, `lift` above the
//   eye line; with no `away`, set as far as fits it, its middle on the eye line: a head so that
//   it fills seven tenths of the square's height, anything else so that half of it does. The
//   eye's perspective is worked into the points, so the flat drawer shows it as the eye would.
// - **The pictures** (`q3_hud_figure`): one a figure of a frame, by its place in the list, drawn
//   again only when its model, its turn or its size changed, so a still head costs nothing.
//
// A surface whose material only adds light (every stage added to what is under it) is left out of
// the mesh: the drawer has no blending. A hosted module's view draws those surfaces apart, as
// light, by `q3_figure_glow`.
//
// A model the files lack, or one with no surface that has a picture, answers null: the caller
// draws the op's flat picture, as it did before.
//
// ge:summary Quake III Arena's HUD figures as models turned on the CPU into 2D pictures
// ge:keywords q3 hud figure turned-model head ammo-box armour flag q3_hud_figure q3_figure_mesh
// ge:keywords q3_figure_view icons-3d cpu-raster skin-file perspective overview-mesh
// ge:keywords q3_figure_built q3_figure_glow additive-glow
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

#include "brush/material.hpp"
#include "morph/model.hpp"
#include "morph/skin_file.hpp"
#include "overview/mesh_picture.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/q3/client/q3_hud_draw.hpp"
#include "shooters_edge/q3/hud/q3_hud.hpp"
#include "shooters_edge/q3/menu/q3_banner.hpp"
#include "ui/image.hpp"

namespace shooters_edge::client {

inline constexpr float kQ3FigureHalfTan = 0.268F;  // the eye sees 15 degrees each way

// The picture a material is drawn with, or null when there is none.
using Q3FigurePicture = std::function<const ge::ui::Image*(std::string_view material)>;

// A material's stages painted into one picture the size of its first picture laid by the
// surface's own coordinates: each stage blended over the ones before as its script says, a
// picture laid by what the surface mirrors standing as its mean colour. Opaque unless the first
// stage is cut by its alpha. Empty when no stage has a picture.
ge::ui::Image q3_paint_material(const ge::brush::Material& m, const Q3FigurePicture& picture);

// `model`'s first frame as one mesh in the model's own axes, its surfaces' pictures stacked in
// one; a surface with no picture is left out. Empty when nothing is left.
ge::overview::Mesh q3_figure_mesh(const ge::morph::Model& model, const ge::morph::SkinFile* skin,
                                  const Q3FigurePicture& picture);

// A mesh's box: its least and its greatest corner.
struct Q3FigureBox {
  float lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};
};
Q3FigureBox q3_figure_box(const ge::overview::Mesh& mesh);

// `mesh`'s points as the eye sees them for `op` (above), written to `seen` for a drawer that
// looks along +y with +x to the right and +z up at a picture `size` pixels tall whose middle is
// the eye line; a point at or behind the eye is put far outside it. `head`: fitted as a head.
// Returns the pixels a unit of `seen` takes.
double q3_figure_view(const ge::overview::Mesh& mesh, const Q3FigureBox& box,
                      const hud::Q3HudOp& op, bool head, int size, std::vector<float>& seen);

// The models read so far and the pictures on show.
struct Q3HudFigures {
  struct Built {
    ge::overview::Mesh mesh;
    Q3FigureBox box;
  };
  struct Shown {
    std::string key;
    float yaw = 0, pitch = 0, away = 0, lift = 0;
    int size = 0;
    ge::ui::Image image;
  };
  std::map<std::string, Built, std::less<>> built;  // by model and skin; an empty mesh: none
  std::map<std::string, ge::ui::Image, std::less<>> painted;  // a material's stages as one
  std::map<std::string, menu::Q3Banner, std::less<>> glows;   // by model: its light-only parts
  std::deque<Shown> shown;  // by a figure's place in the frame's list
  int drawn = 0;            // pictures drawn anew so far (a test's count)
};

// `model`'s mesh (with a head's skin read off `flat`, above), read once and kept; null when it
// cannot be turned.
const Q3HudFigures::Built* q3_figure_built(Q3HudFigures& figures, Q3HudArt& art,
                                           std::string_view model, std::string_view flat);

// `model`'s box from its mesh, as a hosted module asks for it (q3_screen_module.hpp's `bounds`):
// false when it cannot be turned.
bool q3_figure_bounds(Q3HudFigures& figures, Q3HudArt& art, std::string_view model,
                      ge::shooter::Vec3f& lo, ge::shooter::Vec3f& hi);

// `model`'s surfaces that only add light (left out of its mesh, above), read once and kept, for
// the banner's drawer (q3_banner.hpp); null when it has none.
const menu::Q3Banner* q3_figure_glow(Q3HudFigures& figures, Q3HudArt& art, std::string_view model);

// The picture of `op` (a figure) `size` pixels tall, the `place`th figure of its list, turned as
// the op says; null when its model cannot be turned (above). The picture stays where it is
// until the next call for the same place.
const ge::ui::Image* q3_hud_figure(Q3HudFigures& figures, Q3HudArt& art, const hud::Q3HudOp& op,
                                   int place, int size);

}  // namespace shooters_edge::client
