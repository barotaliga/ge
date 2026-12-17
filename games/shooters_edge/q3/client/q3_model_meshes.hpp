// QUAKE III ARENA'S MODELS AS MESHES OF THE CLASSIC PICTURE (brush/app/material_draw.hpp's
// `PlacedMesh`): a model that is not the map (a figure's part, a weapon, an item) worked out
// on the CPU each frame the way the game's own renderer drew it, so the picture matches it to
// the pixel: its vertices between two frames (morph/blend.hpp), lit by the map's light grid
// where the model stands (brush/app/grid_light.hpp), each surface drawn with the material its
// skin file or the model itself names.
//
//   // at load, before the draw is created:
//   app::Q3FigureLook look = app::q3_figure_look(scene, book, pictures, figure);
//   // each frame:
//   list.clear();
//   app::add_q3_figure(list, map.light_grid, scene_look, figure, look, pose, origin, on_frame);
//   view.meshes = list.placed();
//
// - **A model's look** (`q3_model_look`): every surface's material found once, at each level
//   of detail, and added to the scene (`add_entity_material`): the skin file's for a surface it
//   names (one it does not name is drawn with the scene's stand-in picture), else the model's
//   own by the skin number.
// - **A model on a frame** (`add_q3_model`): the level of detail drawn is the caller's (the
//   view picks it, `q3_detail_level`; `add_q3_model_by_eye` picks it for the frame's own view
//   and for the view through a portal or a mirror, a mesh each where they differ); the frames asked
//   for are checked against the full model (either outside it: both its first); every part of a
//   figure is lit at the figure's own origin, turned into the part's own axes. The frame's lights
//   that move (`Q3MeshList::lights`, set before the models are added) light it too
//   (grid_light.hpp), and one lying in a fog volume of the map's (`Q3MeshList::fogs`) is drawn
//   in it.
// - **A figure** (`add_q3_figure`): legs, torso and head where the pose's places put them
//   (shooters_edge/q3/defs/q3_figure.hpp's `q3_place_figure`); with a shell
//   (`Q3FigureOnFrame::shell`, a power-up's glow) each part is added once more right after itself,
//   every surface drawn with the shell's material, and once more for each of `more_shells`. With
//   `material` set every part is drawn with that material alone. A limp body
//   (`Q3FigureOnFrame::limp_positions`, v_ragdoll) is drawn from its points at full detail,
//   `q3_figure_points` giving them as the animation stands the figure.
//
// ge:summary Quake III models as CPU-built meshes of the classic picture: blended, lit, skinned
// ge:keywords q3 q3-figure q3_model_look add_q3_model add_q3_figure placed-mesh mesh-list md3
// ge:keywords entity-light light-grid detail-level lod skin-file classic-picture quality-0
// ge:keywords moving-light power-up-shell shell q3_figure_points limp-body ragdoll
// ge:skill classic brush morph render
// ge:test tests/shooters_edge_q3_model_meshes_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "brush/app/material_draw.hpp"
#include "brush/app/material_portal.hpp"
#include "brush/app/material_scene.hpp"
#include "brush/map.hpp"
#include "brush/material.hpp"
#include "morph/blend.hpp"
#include "morph/model.hpp"
#include "morph/skin_file.hpp"
#include "shooters_edge/q3/defs/q3_figure.hpp"
#include "shooters_edge/q3/defs/q3_figure_files.hpp"

namespace ge::classic::app {

// A surface that is not drawn.
inline constexpr uint32_t kQ3NoMaterial = ~0u;

// A model's surfaces as rows of a scene's materials: `rows[level][surface]`; and each as the
// scene keeps it to play on the GPU (brush/app/material_morph.hpp), `morphs[level][surface]`, -1
// where it is not (drawn off the CPU).
struct Q3ModelLook {
  std::vector<std::vector<uint32_t>> rows;
  std::vector<std::vector<int32_t>> morphs;
};

// `model`'s look in `scene`: with a skin file, each surface's material by it; with none, the
// model's own by `skin_number`. A surface the skin file does not name is drawn with the scene's
// stand-in. A skin file's material whose definition did not read (a stage's picture is missing,
// say) is the stages read before the fault, and with none not drawn (`kQ3NoMaterial`), as is one
// that is neither a script nor a picture; a model's own material in either state is the scene's
// stand-in. Called before the scene's draw is created (it
// may add pictures).
Q3ModelLook q3_model_look(brush::app::MaterialScene& scene, const brush::MaterialBook& book,
                          const brush::app::PictureSource& pictures, const content::Q3Model& model,
                          const morph::SkinFile* skin, int skin_number = 0);

// A frame's meshes that are not the map: their vertices and indices gathered in one place.
class Q3MeshList {
 public:
  void clear();
  // The meshes for a view (`MaterialView::meshes`), in the order they were added; good until
  // the list next changes.
  std::span<const brush::app::PlacedMesh> placed();
  // What a draw must have room for to take this list (`create_material_draw`).
  brush::app::MeshRoom room() const;
  // How many meshes it holds so far.
  size_t size() const { return meshes_.size(); }

  // A mesh opened for `vertex_count` vertices and `index_count` indices, which the caller
  // fills through the two spans.
  struct Open {
    std::span<brush::app::SceneVertex> vertices;
    std::span<uint32_t> indices;
  };
  Open add(const brush::app::PlacedMesh& mesh, uint32_t vertex_count, uint32_t index_count);
  // The meshes of `from` from its `first` on, added as they are (a mesh built once and kept);
  // their vertices as added here.
  std::span<brush::app::SceneVertex> append(const Q3MeshList& from, size_t first = 0);
  // Meshes [first, first + count) come into being by `warp` (PlacedMesh::warp: its axis in the
  // map's axes), its sweep measured from `from` (map units).
  void warp(size_t first, size_t count, const ge::render::MorphWarp& warp, const float from[3]);
  // Meshes [first, first + count) burn by `burn` (PlacedMesh::burn).
  void burn(size_t first, size_t count, const ge::render::MorphBurn& burn);
  morph::Blended scratch;  // a model between its frames, kept from one model to the next
  // The frame's lights that move, as the view is given them: every model added while they are
  // set is lit by them too. `clear` leaves them as they are.
  std::span<const brush::app::MovingLight> lights;
  // The map's fog volumes (Map::fogs): every model added while they are set is drawn in the
  // one it lies in (`fog_around` the ball its frame's file gives it, set at the model's place
  // unturned). `clear` leaves them as they are.
  std::span<const brush::Fog> fogs;

 private:
  struct Range {
    uint32_t first_vertex, vertex_count, first_index, index_count;
  };
  std::vector<brush::app::SceneVertex> vertices_;
  std::vector<uint32_t> indices_;
  std::vector<brush::app::PlacedMesh> meshes_;
  std::vector<Range> ranges_;
};

// One model as a frame shows it.
// THE VIEWER'S OWN BODY CUT (v_body), in the world's map units: a triangle with a corner over
// `neck_z` is left out (the shoulders round the eye), and so is one whose middle is more than
// `ahead` in front of `at` along `forward` (the figure's facing, flat) and over `over_z` (the arms
// held out to the gun, whose hands the held weapon draws).
struct Q3OwnCut {
  bool on = false;
  float neck_z = 0;
  float at[2] = {0, 0}, forward[2] = {1, 0};
  float ahead = 0, over_z = 0;
};

struct Q3ModelOnFrame {
  const content::Q3Model* model = nullptr;
  const Q3ModelLook* look = nullptr;
  int level = 0;                  // the level of detail drawn (`q3_detail_level`)
  int before = 0, frame = 0;      // the two frames it stands between
  float back = 0;                 // how much of `before` shows
  morph::TagPose place;           // where it stands and its axes
  std::array<float, 3> lit_at{};  // where its light is read
  uint8_t colour[4] = {255, 255, 255, 255};
  float clock_from = 0;   // its materials' clock counts from here, seconds
  uint8_t shown = 0;      // `PlacedMesh::shown`
  int32_t material = -1;  // 0 or more: every surface is drawn with this material instead
  // The full model's vertices and their directions as given (three floats each, in `place`'s
  // space), drawn in place of its frames at the full level of detail; null: its frames.
  const float* positions = nullptr;
  const float* directions = nullptr;
  // The viewer's own body seen from its eyes (v_body, `Q3OwnCut`); `on` false: the whole model.
  Q3OwnCut cut;
};

void add_q3_model(Q3MeshList& list, const brush::LightGrid& grid,
                  const brush::app::MaterialLook& look, const Q3ModelOnFrame& on);

// The level of detail `eye` draws `model` at when it stands at `origin` on frame `frame`.
// `fov_y`: the view's upright field of view, degrees. `scale` and `bias`: MaterialLook's
// `lod_scale` and `lod_bias`.
int q3_detail_level(const content::Q3Model& model, int frame, const std::array<float, 3>& origin,
                    const brush::app::SceneEye& eye, float fov_y, float scale = 5, int bias = 0);

struct Q3FigureLook {
  Q3ModelLook legs, torso, head;
};

Q3FigureLook q3_figure_look(brush::app::MaterialScene& scene, const brush::MaterialBook& book,
                            const brush::app::PictureSource& pictures,
                            const content::Q3FigureFiles& figure);

// The eyes a frame is drawn by: its own, and the one of the view through a portal or a mirror
// when the frame draws one first (`material_portal`'s answer; null: it draws none).
struct Q3FrameEyes {
  brush::app::SceneEye eye;
  float fov_y = 73.74f;  // the upright field of view of both, degrees
  const brush::app::SceneEye* through = nullptr;
};

// `on` once for each of the frame's views that shows it (`on.shown`), at the level of detail
// that view's own eye picks (`on.level` is not read): one mesh where the views pick alike or
// only one shows it, else one for the frame's own view and one for the view through the portal.
void add_q3_model_by_eye(Q3MeshList& list, const brush::LightGrid& grid,
                         const brush::app::MaterialLook& look, Q3ModelOnFrame on,
                         const Q3FrameEyes& eyes);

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
  // A limp body (v_ragdoll): every part's full-detail vertices where they lie in the world, map
  // units, in `q3_figure_points`' order, and their directions; empty: posed by the animation.
  std::span<const float> limp_positions, limp_directions;
  // The head left out: the viewer's own body seen from its own eyes (v_body), and the rest cut
  // as `cut` says.
  bool headless = false;
  Q3OwnCut cut;
};

// The figure posed as `pose` says, standing at `origin`. Returns where its parts stand, for
// what hangs on them (a weapon on the torso's tag).
Q3FigurePlaces add_q3_figure(Q3MeshList& list, const brush::LightGrid& grid,
                             const brush::app::MaterialLook& look,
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
