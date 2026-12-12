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
// figures' animations held there, so the two can be compared whatever the clock); with a
// `FigureMotion` it plays the clips that names instead, each as far in as that says. A barrel
// hangs as one long at rest.
//
// ge:summary Lab helper: a Quake III figure and its weapon stood in a map, the third-person eye
// ge:keywords lab q3 q3-figure figure-stage third-person third_person_view stage_figure held-weapon
// ge:keywords figure-motion clip legs torso phase clip_named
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
// pulls the eye in from walls); null: worked out here, walls or not. `eye_height`: its own eye
// over its origin (26 standing, 12 crouched, under it when dead). `dead`: its look is not its
// view any more (level, toward what killed it) and is found from where the game's eye stands.
void third_person_view(const std::array<float, 3>& origin, float pitch, float yaw, float range,
                       float angle, const float* known_eye, brush::app::MaterialView* view,
                       float eye_height = 26, bool dead = false);

// A figure in motion at the frame: the clips its legs and its torso play (a state's numbers)
// and how long ago each began (the lead into its first frame counted), the way it moves (one
// of eight, 0 ahead), how fast, and whether it has died. It stood looking the same way for
// seconds before, so its parts have turned.
struct FigureMotion {
  int32_t legs_anim = kQ3LegsIdle, torso_anim = kQ3TorsoStand;
  int32_t legs_ms = 0, torso_ms = 0;
  int32_t move_dir = 0;
  std::array<float, 3> velocity{};
  bool dead = false;
};

// A clip by the word a lab's flag names it with (idle, run, back, walk, crouch, crawl, swim,
// jump, land, jumpback, landback, turn; stand, stand2, gesture, attack, attack2, drop, raise;
// death1 to dead3); -1: no such clip.
int32_t clip_named(std::string_view word);

// The figure's meshes for a frame seen by `view`, good until the stage is next staged, lit by
// the frame's `lights` that move as well and drawn in the one of the map's `fogs` it stands in
// (both must outlive the meshes' use). `through`: the eye of the view through a portal or a
// mirror that the frame draws first (`material_portal`; null: none), which picks its own levels
// of detail. `motion` (null: none): the figure plays its clips as that says; without, both parts
// are held on their tables' first frame.
std::span<const brush::app::PlacedMesh> stage_figure(
    FigureStage& stage, const brush::LightGrid& grid, const brush::app::MaterialLook& look,
    const std::array<float, 3>& origin, float pitch, float yaw,
    const brush::app::MaterialView& view, std::span<const brush::app::MovingLight> lights = {},
    std::span<const brush::Fog> fogs = {}, const brush::app::SceneEye* through = nullptr,
    const FigureMotion* motion = nullptr);

}  // namespace ge::classic::labs
