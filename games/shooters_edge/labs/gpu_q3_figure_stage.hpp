// A QUAKE III FIGURE STOOD IN A MAP FOR A LAB'S CLASSIC PICTURE: a player's figure from the
// game's files (shooters_edge/classic/content/q3_figure_files.hpp) with the weapon it holds, posed
// standing (shooters_edge/q3/defs/q3_figure.hpp), built as lit meshes each frame
// (shooters_edge/classic/app/q3_model_meshes.hpp) and seen from the eye the game itself puts behind
// a figure.
//
//   lm::FigureStage stage;
//   lm::open_figure_stage(files, "sarge/default", held, scene, book, pictures, stage, error);
//   ... create the draw with stage.room() ...
//   lm::third_person_view(origin, pitch, yaw, 40, 0, nullptr, &view);   // or the game's own eye
//   view.meshes = lm::stage_figure(stage, map.light_grid, look, origin, pitch, yaw, view);
//
// The figure stands as one that came down from a hop looking this way: every part turned to
// the view's yaw, the torso swung to the pitch (one that has only stood keeps it level within
// its slack), and both parts on their tables' first frame (the game's own picture is taken with its
// figures' animations held there, so the two can be compared whatever the clock). A barrel hangs as
// one long at rest.
//
// ge:summary Lab helper: a Quake III figure and its weapon stood in a map, the third-person eye
// ge:keywords lab q3 q3-figure figure-stage third-person third_person_view stage_figure held-weapon
// ge:skill classic brush morph labs
#pragma once

#include <array>
#include <span>
#include <string>
#include <string_view>

#include "brush/app/material_draw.hpp"
#include "brush/app/material_scene.hpp"
#include "brush/map.hpp"
#include "brush/material.hpp"
#include "shooters_edge/classic/app/q3_model_meshes.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/q3_figure_files.hpp"
#include "shooters_edge/q3/defs/q3_figure.hpp"

namespace ge::classic::labs {

struct FigureStage {
  content::Q3FigureFiles figure;
  app::Q3FigureLook look;
  bool stood_in = false;  // the figure asked for did not open: the game's default instead
  // What it holds: the weapon's model and the barrel hung on it (either may be missing).
  content::Q3Model held, barrel;
  app::Q3ModelLook held_look, barrel_look;
  // A power-up's shell over the figure and over what it holds: a material each, -1 none.
  int32_t shell = -1, held_shell = -1;
  app::Q3MeshList list;
  // What a frame came to, for a lab's table.
  int levels[3] = {};                    // the level of detail of legs, torso, head
  int through_levels[3] = {-1, -1, -1};  // and in the view through a portal or a mirror (-1: none)
  // The most a frame's meshes come to (`create_material_draw`).
  brush::app::MeshRoom room() const;
};

// The figure `name` ("sarge", or "sarge/red" with a skin) and the weapon model `held` (empty:
// none), their materials added to `scene`. Before the scene's draw is created. `shell` and
// `held_shell`: the materials of a power-up's shell over the figure and over what it holds
// (empty: none).
bool open_figure_stage(const content::SearchPath& files, std::string_view name,
                       const std::string& held, brush::app::MaterialScene& scene,
                       const brush::MaterialBook& book, const brush::app::PictureSource& pictures,
                       FigureStage& out, std::string& error, std::string_view shell = {},
                       std::string_view held_shell = {});

// The eye the game puts behind a figure standing at `origin` and looking by `pitch` and `yaw`:
// `range` units back and 8 up from its own eye, swung `angle` degrees round it, looking at the
// point 512 units ahead of the figure. `known_eye`: where the game's own frame had the eye (it
// pulls the eye in from walls); null: worked out here, walls or not.
void third_person_view(const std::array<float, 3>& origin, float pitch, float yaw, float range,
                       float angle, const float* known_eye, brush::app::MaterialView* view);

// The figure's meshes for a frame seen by `view`, good until the stage is next staged, lit by
// the frame's `lights` that move as well and drawn in the one of the map's `fogs` it stands in
// (both must outlive the meshes' use). `through`: the eye of the view through a portal or a
// mirror that the frame draws first (`material_portal`; null: none), which picks its own levels
// of detail.
std::span<const brush::app::PlacedMesh> stage_figure(
    FigureStage& stage, const brush::LightGrid& grid, const brush::app::MaterialLook& look,
    const std::array<float, 3>& origin, float pitch, float yaw,
    const brush::app::MaterialView& view, std::span<const brush::app::MovingLight> lights = {},
    std::span<const brush::Fog> fogs = {}, const brush::app::SceneEye* through = nullptr);

}  // namespace ge::classic::labs
