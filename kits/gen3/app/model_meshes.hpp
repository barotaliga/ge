// A THIRD-GENERATION MODEL AS MESHES OF THE CLASSIC PICTURE (brush/app/material_draw.hpp's
// `PlacedMesh`): a model that is not the map (a figure's part, a weapon, an item) worked out on
// the CPU each frame the way the generation's own renderer drew it, so the picture matches it to
// the pixel: its vertices between two frames (morph/blend.hpp), lit by the map's light grid where
// the model stands (brush/app/grid_light.hpp), each surface drawn with the material its skin file
// or the model itself names.
//
//   // at load, before the draw is created:
//   gen3::ModelLook look = gen3::model_look(scene, book, pictures, model, &skin);
//   // each frame:
//   list.clear();
//   gen3::add_model_by_eye(list, map.light_grid, scene_look, on, eyes);
//   view.meshes = list.placed();
//
// - **A model's look** (`model_look`): every surface's material found once, at each level of
//   detail, and added to the scene (`add_entity_material`): the skin file's for a surface it
//   names (one it does not name is drawn with the scene's stand-in picture), else the model's own
//   by the skin number; a surface whose every level is kept on the GPU plays there.
// - **A model on a frame** (`add_model`): the level of detail drawn is the caller's (the view
//   picks it, `model_detail_level`; `add_model_by_eye` picks it for the frame's own view and for
//   the view through a portal or a mirror, a mesh each where they differ); the frames asked for
//   are checked against the full model (either outside it: both its first); a model is lit where
//   the caller says, turned into its own axes. The frame's lights that move (`MeshList::lights`,
//   set before the models are added) light it too, and one lying in a fog volume of the map's
//   (`MeshList::fogs`) is drawn in it, and while `MeshList::casts` is set each model casts a
//   shadow. A game builds its figures over these (Quake III Arena's
//   three parts, each a model on its own frames).
//
// ge:summary Third-generation models as CPU-built meshes of the classic picture: blended, lit
// ge:keywords model_look add_model add_model_by_eye placed-mesh mesh-list md3 entity-light
// ge:keywords light-grid detail-level lod skin-file classic-picture quality-0 moving-light
// ge:keywords cast-shadows casts own-body-cut v_body portal-eye model_detail_level append_solid
// ge:skill gen3 brush morph render
// ge:test tests/gen3_model_meshes_test.cpp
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
#include "gen3/lod_model.hpp"
#include "morph/blend.hpp"
#include "morph/model.hpp"
#include "morph/skin_file.hpp"

namespace ge::gen3 {

// A surface that is not drawn.
inline constexpr uint32_t kNoMaterial = ~0u;

// A model's surfaces as rows of a scene's materials: `rows[level][surface]`; and each as the
// scene keeps it to play on the GPU (brush/app/material_morph.hpp), `morphs[level][surface]`, -1
// where it is not (drawn off the CPU).
struct ModelLook {
  std::vector<std::vector<uint32_t>> rows;
  std::vector<std::vector<int32_t>> morphs;
};

// `model`'s look in `scene`: with a skin file, each surface's material by it; with none, the
// model's own by `skin_number`. A surface the skin file does not name is drawn with the scene's
// stand-in. A skin file's material whose definition did not read (a stage's picture is missing,
// say) is the stages read before the fault, and with none not drawn (`kNoMaterial`), as is one
// that is neither a script nor a picture; a model's own material in either state is the scene's
// stand-in. Called before the scene's draw is created (it
// may add pictures).
ModelLook model_look(brush::app::MaterialScene& scene, const brush::MaterialBook& book,
                     const brush::app::PictureSource& pictures, const LodModel& model,
                     const morph::SkinFile* skin, int skin_number = 0);

// A frame's meshes that are not the map: their vertices and indices gathered in one place.
class MeshList {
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
  // A mesh worked out elsewhere, copied in as it is.
  void add(const brush::app::PlacedMesh& mesh, std::span<const brush::app::SceneVertex> vertices,
           std::span<const uint32_t> indices);
  // The meshes of `from` from its `first` on, added as they are (a mesh built once and kept);
  // their vertices as added here.
  std::span<brush::app::SceneVertex> append(const MeshList& from, size_t first = 0);
  // The same without what covers nothing: a triangle with two corners at one place is left out,
  // and a vertex no triangle left names, and a mesh with none (a torn body's piece is its whole
  // figure's mesh with every other part folded to a point).
  void append_solid(const MeshList& from, size_t first = 0);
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
  // Whether the models added from here on cast a shadow (brush/app/cast_shadows.hpp), each a body
  // of its own. The game says which of a figure's parts and of its things do; `clear` leaves it.
  bool casts = false;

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
// held out to the gun, whose hands the held weapon draws), or more than `side` to either side of
// it and over `over_z` (the arms at the torso's sides, which flicker at the view's edges as they
// move); `side` 0: nothing is cut at the sides.
struct OwnCut {
  bool on = false;
  float neck_z = 0;
  float at[2] = {0, 0}, forward[2] = {1, 0};
  float ahead = 0, over_z = 0;
  float side = 0;
};

struct ModelOnFrame {
  const LodModel* model = nullptr;
  const ModelLook* look = nullptr;
  int level = 0;                  // the level of detail drawn (`model_detail_level`)
  int before = 0, frame = 0;      // the two frames it stands between
  float back = 0;                 // how much of `before` shows
  morph::TagPose place;           // where it stands and its axes
  std::array<float, 3> lit_at{};  // where its light is read
  uint8_t colour[4] = {255, 255, 255, 255};
  std::array<float, 3> rise{0, 0, 1};  // the way its fire rises (`PlacedMesh::rise`)
  float clock_from = 0;                // its materials' clock counts from here, seconds
  uint8_t shown = 0;                   // `PlacedMesh::shown`
  int32_t material = -1;  // 0 or more: every surface is drawn with this material instead
  float least_light = 1;  // times the small even light is added (grid_light.hpp); 0: the map alone
  bool keeps_light = false;  // `PlacedMesh::keeps_light`
  // The full model's vertices and their directions as given (three floats each, in `place`'s
  // space), drawn in place of its frames at the full level of detail; null: its frames.
  const float* positions = nullptr;
  const float* directions = nullptr;
  // The viewer's own body seen from its eyes (v_body, `OwnCut`); `on` false: the whole model.
  OwnCut cut;
};

void add_model(MeshList& list, const brush::LightGrid& grid, const brush::app::MaterialLook& look,
               const ModelOnFrame& on);

// The level of detail `eye` draws `model` at when it stands at `origin` on frame `frame`.
// `fov_y`: the view's upright field of view, degrees. `scale` and `bias`: MaterialLook's
// `lod_scale` and `lod_bias`.
int model_detail_level(const LodModel& model, int frame, const std::array<float, 3>& origin,
                       const brush::app::SceneEye& eye, float fov_y, float scale = 5, int bias = 0);

// The eyes a frame is drawn by: its own, and the one of the view through a portal or a mirror
// when the frame draws one first (`material_portal`'s answer; null: it draws none).
struct FrameEyes {
  brush::app::SceneEye eye;
  float fov_y = 73.74f;  // the upright field of view of both, degrees
  const brush::app::SceneEye* through = nullptr;
};

// `on` once for each of the frame's views that shows it (`on.shown`), at the level of detail
// that view's own eye picks (`on.level` is not read): one mesh where the views pick alike or
// only one shows it, else one for the frame's own view and one for the view through the portal.
void add_model_by_eye(MeshList& list, const brush::LightGrid& grid,
                      const brush::app::MaterialLook& look, ModelOnFrame on, const FrameEyes& eyes);

}  // namespace ge::gen3
