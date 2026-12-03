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
// The figure stands as one whose player looked level this way and then tipped the view: every
// part turned to the view's yaw, the torso following the pitch only past its slack, and both
// parts on their tables' first frame (the game's own picture is taken with its figures'
// animations held there, so the two can be compared whatever the clock). A barrel hangs as one
// long at rest.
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
  app::Q3MeshList list;
  // What a frame came to, for a lab's table.
  int levels[3] = {};  // the level of detail of legs, torso, head
  // The most a frame's meshes come to (`create_material_draw`).
  brush::app::MeshRoom room() const;
};

// The figure `name` ("sarge", or "sarge/red" with a skin) and the weapon model `held` (empty:
// none), their materials added to `scene`. Before the scene's draw is created.
bool open_figure_stage(const content::SearchPath& files, std::string_view name,
                       const std::string& held, brush::app::MaterialScene& scene,
                       const brush::MaterialBook& book, const brush::app::PictureSource& pictures,
                       FigureStage& out, std::string& error);

// The eye the game puts behind a figure standing at `origin` and looking by `pitch` and `yaw`:
// `range` units back and 8 up from its own eye, swung `angle` degrees round it, looking at the
// point 512 units ahead of the figure. `known_eye`: where the game's own frame had the eye (it
// pulls the eye in from walls); null: worked out here, walls or not.
void third_person_view(const std::array<float, 3>& origin, float pitch, float yaw, float range,
                       float angle, const float* known_eye, brush::app::MaterialView* view);

// The figure's meshes for a frame seen by `view`, good until the stage is next staged.
std::span<const brush::app::PlacedMesh> stage_figure(FigureStage& stage,
                                                     const brush::LightGrid& grid,
                                                     const brush::app::MaterialLook& look,
                                                     const std::array<float, 3>& origin,
                                                     float pitch, float yaw,
                                                     const brush::app::MaterialView& view);

}  // namespace ge::classic::labs
