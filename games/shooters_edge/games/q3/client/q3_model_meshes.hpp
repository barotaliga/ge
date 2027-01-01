// QUAKE III ARENA'S FIGURE AS MESHES OF THE CLASSIC PICTURE, over the generation's model meshes
// (gen3/app/model_meshes.hpp: a model's look, the mesh list, a model on a frame by its eyes, whose
// Quake III names are kept here as aliases).
//
//   // at load, before the draw is created:
//   app::Q3FigureLook look = app::q3_figure_look(scene, book, pictures, figure);
//   // each frame:
//   list.clear();
//   app::add_q3_figure(list, map.light_grid, scene_look, figure, look, pose, origin, on_frame);
//   view.meshes = list.placed();
//
// - **A figure** (`add_q3_figure`): legs, torso and head where the pose's places put them
//   (shooters_edge/games/q3/defs/q3_figure.hpp's `q3_place_figure`), every part lit at the figure's
//   own origin; with a shell (`Q3FigureOnFrame::shell`, a power-up's glow) each part is added once
//   more right after itself, every surface drawn with the shell's material, and once more for each
//   of `more_shells`. With `material` set every part is drawn with that material alone.
//   `q3_figure_points` gives its points at full detail as the animation stands it: what a body
//   that falls is made of (q3_fallen.hpp).
//
// ge:summary Quake III's figure as CPU-built meshes of the classic picture: parts, shells, points
// ge:keywords q3 q3-figure q3_model_look add_q3_model add_q3_figure placed-mesh mesh-list md3
// ge:keywords power-up-shell shell q3_figure_points q3_figure_look
// ge:skill classic bsp morph render
// ge:test tests/shooters_edge_q3_model_meshes_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "gen3/app/model_meshes.hpp"
#include "shooters_edge/games/q3/defs/q3_figure.hpp"
#include "shooters_edge/games/q3/defs/q3_figure_files.hpp"

namespace ge::classic::app {

inline constexpr uint32_t kQ3NoMaterial = ge::gen3::kNoMaterial;
using Q3ModelLook = ge::gen3::ModelLook;
using Q3MeshList = ge::gen3::MeshList;
using Q3OwnCut = ge::gen3::OwnCut;
using Q3ModelOnFrame = ge::gen3::ModelOnFrame;
using Q3FrameEyes = ge::gen3::FrameEyes;

inline Q3ModelLook q3_model_look(bsp::app::MaterialScene& scene, const bsp::MaterialBook& book,
                                 const bsp::app::PictureSource& pictures,
                                 const content::Q3Model& model, const morph::SkinFile* skin,
                                 int skin_number = 0) {
  return ge::gen3::model_look(scene, book, pictures, model, skin, skin_number);
}
inline void add_q3_model(Q3MeshList& list, const bsp::LightGrid& grid,
                         const bsp::app::MaterialLook& look, const Q3ModelOnFrame& on) {
  ge::gen3::add_model(list, grid, look, on);
}
inline int q3_detail_level(const content::Q3Model& model, int frame,
                           const std::array<float, 3>& origin, const bsp::app::SceneEye& eye,
                           float fov_y, float scale = 5, int bias = 0) {
  return ge::gen3::model_detail_level(model, frame, origin, eye, fov_y, scale, bias);
}
inline void add_q3_model_by_eye(Q3MeshList& list, const bsp::LightGrid& grid,
                                const bsp::app::MaterialLook& look, Q3ModelOnFrame on,
                                const Q3FrameEyes& eyes) {
  ge::gen3::add_model_by_eye(list, grid, look, on, eyes);
}

struct Q3FigureLook {
  Q3ModelLook legs, torso, head;
};

Q3FigureLook q3_figure_look(bsp::app::MaterialScene& scene, const bsp::MaterialBook& book,
                            const bsp::app::PictureSource& pictures,
                            const content::Q3FigureFiles& figure);

// A figure's parts as a film has them (q3_moved.hpp): the legs', the torso's and the head's
// vertices and their directions, three floats each in the part's own space, drawn in place of its
// frames at full detail (null: its frames); and the head cut fine for its face to move, with its
// look (null: the head as it is).
struct Q3PartsMoved {
  const float* at[3] = {nullptr, nullptr, nullptr};
  const float* directions[3] = {nullptr, nullptr, nullptr};
  const content::Q3Model* head = nullptr;
  const Q3ModelLook* head_look = nullptr;
};

// How a figure is drawn this frame: by which eyes (its parts' levels of detail, each view its
// own), and in which views.
struct Q3FigureOnFrame : Q3FrameEyes {
  uint8_t shown = 0;  // `PlacedMesh::shown`
  float clock_from = 0;
  int32_t shell = -1;  // 0 or more: each part once more, drawn with this material over it
  // Two more shells over that one, each part's drawn in this order (-1: none): a figure may
  // carry several powers at once.
  std::array<int32_t, 2> more_shells{-1, -1};
  // 0 or more: every surface of every part is drawn with this material in place of its own
  // (a figure all but unseen), and no shell over it.
  int32_t material = -1;
  // The head left out: the viewer's own body seen from its own eyes (v_body), and the rest cut
  // as `cut` says.
  bool headless = false;
  Q3OwnCut cut;
  Q3PartsMoved moved;  // a film's
};

// The figure posed as `pose` says, standing at `origin`. Returns where its parts stand, for
// what hangs on them (a weapon on the torso's tag).
Q3FigurePlaces add_q3_figure(Q3MeshList& list, const bsp::LightGrid& grid,
                             const bsp::app::MaterialLook& look,
                             const content::Q3FigureFiles& figure, const Q3FigureLook& figure_look,
                             const Q3FigurePose& pose, const std::array<float, 3>& origin,
                             const Q3FigureOnFrame& on);

// The figure's full-detail vertices in the world (map units, three floats each) as `pose` stands
// it at `origin`: the legs', the torso's, then the head's, and its triangles into them, counter-
// clockwise seen from outside. Empty when a part has no model.
void q3_figure_points(const content::Q3FigureFiles& figure, const Q3FigurePose& pose,
                      const std::array<float, 3>& origin, std::vector<float>& positions,
                      std::vector<uint32_t>& tris, morph::Blended& scratch);

}  // namespace ge::classic::app
