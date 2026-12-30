// A 46 MAP DRAWN BY ITS MATERIALS, THE CLASSIC PICTURE (quality 0): material_scene.hpp's scene
// on the GPU, a draw a stage, the way the game's own renderer drew it: in display space, eight
// bits a channel, every stage blended into the frame as its material says. Nothing of the modern
// frame is in it (no sky model, no tone curve, no real-time light): the target it fills IS the
// picture, before the display's brightening (`display_frame`).
//
//   MaterialDraw draw;
//   create_material_draw(device, pipelines, draw, scene, 640, 480);   // at load
//   pipelines.finish(device);
//   prepare_material_draw(device, draw, view);                        // a frame
//   encode_material_draw(draw, pipelines, encoder);
//   gpu::Image picture = gpu::read_now(device, draw.colour);
//   display_frame(picture.rgba, scene.look.display_bits);
//
// - **One texture a picture**, with the levels the scene prepared; four samplers (repeated or
//   clamped, through the levels or the first level only), linear within a level and the nearest
//   level between them.
// - **One pipeline a state**: the blend's two factors, whether depth is written, the depth test,
//   the side culled and the depth offset of a decal. Every state a scene's materials use is
//   built at load.
// - **A frame** walks the scene's runs in their order; each drawn stage is one draw whose record
//   (`fill_stage`) is its instance number. The frame has no alpha of its own: a blend that reads
//   the frame's alpha reads 1.
// - **The eye** is the game's: an origin in map units, pitch, yaw and roll in degrees (pitch
//   down, yaw from +x toward +y), the two fields of view in degrees.
// - **The sky** is drawn first, at the far plane: for each sky run the box faces its polygons
//   cover (`sky_faces`), with the box's pictures at the light scale, then the material's stages
//   as cloud layers; both from a small vertex buffer written each frame.
// - **Fog**: a run lying in a fog volume is covered, after its stages, by one more draw of the
//   fog's colour through the fog picture (where its material takes one); its blended stages fade
//   at their vertices.
// - **The fog that grows with distance** (distance_fog.hpp) turns each stage's own colour.
// - **Deforms** are the vertex shader's; a sprite material's faces are rebuilt each frame.
// - **Out of sight, not drawn** (`run_drawn`): the world's surfaces the eye's place cannot see
//   (`MaterialView::sight`) and those wholly off the picture are left out, and curved patches
//   lose columns by distance (`patch_columns`). A run changed by either is drawn by indices
//   written for the frame, over the scene's own vertices; a run with nothing left is skipped.
//   A portal's view has its own sight, from the camera or the mirror's place.
// - **A brush model** (a door, a lift) is drawn where the view places it (`PlacedModel`), its
//   stages worked out in its own space; one the view does not place is not drawn.
// - **A portal or a mirror** the view stands something at (`MaterialView::portals`) shows its
//   view (material_portal.hpp): that view's draws come first, into the cleared target, and the
//   frame's own follow over them with the depth cleared again. A mirror's draws cull the other
//   face.
// - **The lights that move** (`MaterialView::lights`, material_light.hpp): after a run's stages
//   and before its fog, one more draw for each light its surfaces hold, at the surface's own
//   depth. What they hold is remembered from frame to frame (`MaterialDraw::light_memory`;
//   `forget()` it for a frame that stands alone).
// - **What is not the map** (`MaterialView::meshes`): a game's meshes on a frame, each with a
//   material added to the scene for it (`add_entity_material`), its vertices in its own space
//   with the light on each worked out by the game (grid_light.hpp), and where it stands. Drawn
//   in its turn among the map's (after the map's surfaces of its material's sort, an earlier
//   mesh before a later one), from the frame's own buffers, as large as `MeshRoom` asked for.
// - **The shadows they cast** (`MaterialView::cast`, cast_shadows.hpp): off unless a game asks.
//
// ge:summary A 46 map drawn by its materials on the GPU: a draw a stage, display space, 8 bits
// ge:keywords material draw material-draw quality-0 classic-picture stage blend pipeline sampler
// ge:keywords create_material_draw prepare_material_draw encode_material_draw display_frame
// ge:keywords material-view eye fov portal mirror visibility pvs frustum cull sight q3 moving-light
// ge:skill brush render
// ge:test tests/brush_material_scene_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <span>
#include <tuple>
#include <vector>

#include "brush/app/cast_shadows.hpp"
#include "brush/app/distance_fog.hpp"
#include "brush/app/material_light.hpp"
#include "brush/app/material_lines.hpp"
#include "brush/app/material_living.hpp"
#include "brush/app/material_morph_draw.hpp"
#include "brush/app/material_portal.hpp"
#include "brush/app/material_scene.hpp"
#include "brush/app/material_sheet.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/target.hpp"
#include "render/morph.hpp"

namespace ge::brush::app {

// One of the map's brush models where a game has it this frame.
struct PlacedModel {
  uint32_t model = 0;  // Map::models; 0 (the world) is always drawn in place
  float origin[3] = {};
  float pitch = 0, yaw = 0, roll = 0;  // degrees
};

// A mesh that is not the map, on a frame: a part of a figure, an item, a missile.
struct PlacedMesh {
  uint32_t material = 0;                     // `add_entity_material`'s answer
  std::span<const SceneVertex> vertices;     // in its own space; `rgba` the light on each vertex
  std::span<const uint32_t> indices;         // a front face counter-clockwise seen from outside
  ScenePlace place;                          // where it stands and how it is turned
  uint8_t colour[4] = {255, 255, 255, 255};  // its own colour, for the stages that read one
  float rise[3] = {0, 0, 1};                 // the way its fire rises, in the map's axes
  float clock_from = 0;                      // its materials' clock counts from here, seconds
  int32_t fog = -1;                          // the fog volume it lies in (MaterialScene::fogs)
  // 0: in every view; 1: in the frame's own view alone (what the eye itself holds); 2: only
  // through a portal or a mirror (the figure the eye looks out of).
  uint8_t shown = 0;
  // The light it brings is the game's own doing (a night sight's even light, an item that shines
  // or is looked at): it is drawn by that under the living light too (material_living.hpp).
  bool keeps_light = false;
  // The even light the game added to it, times the small one (grid_light.hpp's entity_light): the
  // living light leaves it no less.
  float least_light = 1;
  // The body it belongs to, whose meshes stand together in the list: it casts a shadow
  // (cast_shadows.hpp); 0: it casts none. `light_from`: the unit way to its light, in its own axes.
  uint32_t cast = 0;
  float light_from[3] = {0, 0, 1};
  // Played on the GPU (material_morph.hpp): the surface, frames and light the vertex stage
  // blends and lights it by; its own `vertices` are then read only by what the CPU does with
  // it (a shadow), never drawn.
  MeshMorph morph;
  EntityLight light;
  // `light` is the light its vertices were given too, where the CPU posed and lit them: a
  // material with a surface of its own (material_surface.hpp) is then lit by it a pixel.
  bool lit = false;
  // Coming into being (`warp.shown` under 1): it dissolves in by render/morph.hpp's warp, its
  // sweep's axis in the map's axes and its span (`low`, `high`, m) measured from `warp_from` (map
  // units), the same for every mesh of one figure.
  ge::render::MorphWarp warp;
  float warp_from[3] = {};
  // Burning (r_burning): its skin charred, its embers glowing, etched by acid; all 0: none.
  ge::render::MorphBurn burn;
};

// The most a frame's meshes come to, in all, and the most lights that move it holds (0: their
// draws are never built): asked for at load.
struct MeshRoom {
  uint32_t meshes = 0, vertices = 0, indices = 0;
  uint32_t lights = 0;
  bool casts = false;  // a frame may ask for shadows (MaterialView::cast)
};

// A material drawn in another's place while the map plays (a game's swap of one map texture for
// another): the runs of scene row `from` are drawn by row `to` (added by `add_entity_material`
// before the draw was made), keeping their own place in the drawing order, the stages played on
// `to`'s clock counted from `clock_from` seconds.
struct MaterialSwap {
  uint32_t from = 0, to = 0;
  float clock_from = 0;
};

struct MaterialView {
  float eye[3] = {};
  float pitch = 0, yaw = 0, roll = 0;  // degrees
  float fov_x = 90, fov_y = 73.74f;    // degrees
  // The picture moved up by this share of half its height, its lens the same: a view whose middle
  // is over a status bar (0: none).
  float shift_y = 0;
  float seconds = 0;  // the materials' clock
  // The materials swapped now (a row twice: the first holds). A swap to or from a sky is not
  // drawn: the run keeps its own.
  std::span<const MaterialSwap> swaps;
  float near_units = 4;
  // The brush models to draw, in the game's entity order: of two models' surfaces of one
  // material, the earlier one's are drawn first, the world's last.
  std::span<const PlacedModel> models;
  // The meshes that are not the map, in the game's entity order.
  std::span<const PlacedMesh> meshes;
  // Which figure of the living light each of them is (`relight_body`'s number), in step with them;
  // −1, or past the end: none, so it keeps the light it brings. Read by a draw made for it
  // (material_living.hpp's `add_material_living`).
  std::span<const int32_t> figures;
  // What a game stands at the map's portal surfaces: mirrors and cameras (material_portal.hpp).
  std::span<const PortalPlace> portals;
  // The lights that move (material_light.hpp), in the game's order: the first
  // kMostMovingLights with a radius are drawn, on a draw made with room for them
  // (`MeshRoom::lights`) and given the map (`sight`). A draw over another frame draws none:
  // that frame has its own.
  std::span<const MovingLight> lights;
  // The shadows its bodies cast (cast_shadows.hpp), on a draw made to (`MeshRoom::casts`). A draw
  // over another frame casts none: that frame has its own.
  CastRules cast;
  // The scene's map, asked what each eye may see (brush/map.hpp's `potentially_visible`): the
  // world's surfaces out of sight are not drawn. Null: only the picture's edges leave any out.
  // `areas`: the areas shown (one bit an area; empty: every area).
  const Map* sight = nullptr;
  std::span<const uint8_t> areas;
  // A flag a surface of that map: 1 is not drawn, since the frame draws something of its own there
  // (a window's real glass, bsp_glass.hpp). Empty: every surface is.
  std::span<const uint8_t> left_out;
  // Every surface drawn, in sight or not (a lab's measure of what sight saves); curved patches
  // still thin.
  bool whole = false;
  // A view's debugging switches: `no_vis` the map's own visibility unread (the picture's edges
  // still leave surfaces out); `no_cull` the edges leave none out (visibility still does);
  // `sight_at`, when set, the point the map's visibility is read from in place of the eye (a
  // view kept as it was); `no_world` the world's own surfaces and its sky not drawn (brush
  // models, meshes and the rest still are); `no_curves` no curved patch drawn.
  bool no_vis = false, no_cull = false, no_world = false, no_curves = false;
  bool no_sky = false;  // no sky drawn: another stands behind the frame
  // The map without the light laid on it: a layer that asks for the surface's lightmap reads
  // white, no moving light is laid and no fog volume covers what lies in it. Vertex colours, the
  // meshes' own light and the fog that grows with distance stay. Over another frame too.
  bool unlit = false;
  bool no_sun = false;  // a sky's sun or moon left out (material_scene.hpp, THE SUN)
  const float* sight_at = nullptr;
  // How the frame is made, shown over it (material_lines.hpp): every drawn triangle's edges,
  // each drawn vertex's normal, and the frame's overdraw counted (`MaterialDraw::overdraw`).
  bool show_tris = false, show_normals = false, measure_overdraw = false;
  // Every picture the draw holds laid out as a sheet in place of the frame (material_sheet.hpp):
  // 0 none, 1 each in its cell, 2 each by its own size.
  int show_images = 0;
  // For a draw made over another frame (`MaterialOver`): that frame's own rows from map units
  // to its clip space, in place of the eye's (the angles and fields of view still say what is
  // in the picture), and the share of its white a display value of 1 stands for.
  const float (*clip)[4] = nullptr;
  float white_share = 1;
  // And the rows of the view through a portal, when that frame drew one (`material_portal`
  // says which; its picture is `MaterialOver::window`). Null: no view is looked through.
  const float (*portal_clip)[4] = nullptr;
  // THE MESHES ALONE AS A PANE OF GLASS MIRRORS THEM (bsp_glass.hpp): the rows of that picture, its
  // eye behind the pane and the plane before which a thing is mirrored. It takes the place of the
  // view through a portal, so a frame that looks through one mirrors no meshes. Null: none.
  const float (*mirror_clip)[4] = nullptr;
  SceneEye mirror_eye;
  float mirror_keep[4] = {0, 0, 0, -1};
  // And that frame's flat fog (render/frame.hpp's `FrameUniforms::flat_fog`: its colour at the
  // white and its density a metre; its share over the sky, its alpha, its bias), laid over each
  // stage as the stage's blend takes it (`flat_fade`), so a mark, a glow or a figure stands in
  // the same fog as the surfaces under it. Zero: none.
  float flat_fog[2][4] = {};
  // And the rows and the flat fog of the sky scene's view (`distance.scene`), when that frame drew
  // one (sky_behind.hpp): its stages, its sky's among them, are then played over that view and
  // the frame's own calls draw no sky. Null: no scene is drawn.
  const float (*scene_clip)[4] = nullptr;
  float scene_fog[2][4] = {};
  // And its fog in areas (render/frame.hpp's `FrameUniforms::fog`: the froxel volume's range in
  // metres, 0 none, its slices, and 1 over the volume's), read from the volume
  // `material_fog_volume` bound and laid
  // over each stage as its blend takes it, as the flat fog is; and 1 over that frame's width and
  // height, the volume's column read at a pixel's place on it.
  float area_fog[3] = {};
  float area_screen[2] = {};
  // And its meshes whose material has a surface (material_surface.hpp) lit as what they are made
  // of.
  bool surfaces = false;
  // The fog that grows with distance and the scene behind the sky (distance_fog.hpp), of the
  // classic picture alone: a draw played over another frame stands in that frame's own.
  FrameFog distance;
};

// A DRAW OVER ANOTHER FRAME (material_over.hpp): made with this, a draw fills no picture of its
// own. Its stages are built for that frame's targets (their formats; a depth that is 1 at the
// near plane and 0 far away, which the frame's own surfaces wrote) and blend light into them
// (`over_parts`): `white` is a 1 x 1 picture whose red is the frame's white.
//
// A PORTAL'S SURFACE is a window in such a draw, drawn before everything else and taking the
// surface's depth: the one the frame looks through shows `window` texel for pixel (that view's
// own picture, the frame's size, drawn by the frame's renderer from `material_portal`'s eye
// and played over by `encode_material_portal_calls`), every other one nothing; the material's
// stages are then played over it. With no `window` no view is looked through.
struct MaterialOver {
  wgpu::TextureFormat colour = wgpu::TextureFormat::RGBA16Float;
  wgpu::TextureFormat depth = wgpu::TextureFormat::Depth32Float;
  wgpu::TextureView white;
  wgpu::TextureView window;
};

// A view's eye: where it stands and its axes from its angles.
SceneEye eye_of(const MaterialView& view);
// An eye's rows, with `view`'s field of view and near plane: map units to clip space (depth 0
// at the near plane, 1 at `far_units`). A mirror's eye gives a mirrored picture.
void eye_clip_rows(const SceneEye& eye, const MaterialView& view, float far_units,
                   float rows[4][4]);

// The view's rows: map units to clip space (depth 0 at the near plane, 1 at `far_units`).
void material_clip_rows(const MaterialView& view, float far_units, float rows[4][4]);

// How far off the clouds hang in `view` seen from `from` (null: its own eye), by the map it is
// given
// (`sight`), or 0 with none (`cloud_distance` of its `view_reach`, view_reach.hpp).
float clouds_away(const MaterialView& view, const float* from = nullptr);

// The finished frame brightened as the display does it: every colour byte shifted up `bits`,
// clamped at 255; alpha left.
void display_frame(std::span<uint8_t> rgba, int bits);

struct MaterialDraw {
  const MaterialScene* scene = nullptr;
  uint32_t width = 0, height = 0;
  bool over = false;       // made over another frame: no targets of its own
  MaterialOver over_made;  // what it was made with
  gpu::Target colour;      // RGBA8Unorm: the picture before `display_frame`
  wgpu::Texture depth;
  wgpu::TextureView depth_view;
  wgpu::Buffer vertices, indices, records;
  // [0] the frame's own view, [1] the view through a portal, [2] the sky scene's
  wgpu::Buffer frames[3];
  // A frame's own geometry: the sky's box faces and cloud layers, sprites turned to the eye.
  wgpu::Buffer own_vertices, own_indices;
  MorphDraw morph;  // the scene's models played on the GPU (a call `from` 3)
  std::vector<SceneVertex> own_staged;
  std::vector<uint32_t> own_index_staged;
  MeshRoom mesh_room;                   // meshes the buffers hold a view
  uint32_t sky_room = 0;                // sky runs the buffers hold
  uint32_t sprite_room = 0;             // and sprite faces
  uint64_t own_vertex_room = 0;         // vertices the frame's own buffers hold
  uint64_t own_index_room = 0;          // and indices
  std::vector<wgpu::Texture> textures;  // in step with the scene's pictures
  std::vector<wgpu::TextureView> views;
  uint32_t window_picture = ~0u;  // of `views`: `MaterialOver::window`, after the scene's; none
  // The lights that move: the room asked for, their blob (of `views`, after the scene's), what
  // the walk needs of each surface (built on the first lit frame), each scene vertex's face,
  // what the surfaces hold from frame to frame, each view's turns, and the frame's lights.
  uint32_t light_room = 0;
  uint32_t light_view = ~0u;
  wgpu::Texture light_texture;
  std::vector<LightSurface> light_surfaces;
  std::vector<uint32_t> vertex_face;
  LightMemory light_memory;
  std::vector<LightTurn> light_turns[3];  // the sky scene's stays empty
  std::vector<MovingLight> lights;
  CastShadows cast;
  wgpu::Sampler samplers[2][2];  // [clamped][through its levels]
  wgpu::BindGroupLayout frame_layout, pair_layout;
  wgpu::Buffer noise;               // lattice_noise.hpp's tables
  wgpu::BindGroup frame_groups[3];  // in step with `frames`
  // The fog in areas of the frame played over (`material_fog_volume`), or a 1 x 1 x 1 stand-in
  // never read; and the sampler it is read with.
  wgpu::Texture fog_none;
  wgpu::TextureView fog_view, fog_none_view;
  wgpu::Sampler fog_sampler;
  // Over another frame, a copy of it as it stood before the first call that reads it, its
  // size (0 none yet: the frame's group binds the 1 x 1 white there, read as nothing).
  wgpu::Texture under;
  wgpu::TextureView under_view;
  uint32_t under_width = 0, under_height = 0;
  uint32_t under_pipeline = ~0u;
  std::map<std::pair<uint32_t, uint32_t>, wgpu::BindGroup> pairs;  // by the two pictures bound
  // A state's pipeline: source factor, destination factor, depth written, depth test (0 off,
  // 1 not behind, 2 equal), cull (Cull's number), decal offset.
  using State = std::tuple<uint8_t, uint8_t, bool, uint8_t, uint8_t, bool>;
  std::map<State, uint32_t> pipelines;
  MaterialLiving living;  // the meshes' lit stages under the living light (material_living.hpp)
  // A frame's draws, in order.
  struct Call {
    uint32_t pipeline = 0;
    uint32_t first_picture = 0, second_picture = 0;
    uint32_t first = 0, count = 0;  // indices
    uint32_t base = 0;              // added to each index: a mesh's place in the frame's own
    // 0: the scene's buffers; 1: the frame's own; 2: the scene's vertices by the frame's own
    // indices (a run with surfaces out of sight or patches thinned by distance); 3: the models
    // played on the GPU (MaterialDraw::morph).
    uint8_t from = 0;
    // What the eye itself holds (a mesh `shown` 1): drawn in the nearest part of the depth
    // alone (kHeldDepth), so it never reaches into a wall the eye stands against.
    bool held = false;
    // It reads the frame under it (`under`): the frame is read before the first such call.
    bool under = false;
  };
  std::vector<Call> calls;
  // The first of them are the view through a portal or a mirror, drawn before the frame's own
  // and under it; `portal_drawn` is that surface (MaterialScene::portals), −1 none.
  uint32_t portal_calls = 0;
  // And of those the first are the sky scene's view (FrameFog::scene), under all else.
  uint32_t scene_calls = 0;
  // And up to here the frame's own are its solid surfaces and things (materials that sort no later
  // than opaque): the rest lie on them (a decal) or are seen through.
  uint32_t solid_calls = 0;
  int32_t portal_drawn = -1;
  bool mirrors = false;  // those calls are the meshes a pane mirrors (`mirror_clip`), no portal's
  // What a frame draws before it is ordered: a run, for the world (`placed` −1) or a placed
  // model; or a mesh that is not the map (`mesh` its row in the view's, `run` unused), in its
  // turn after the runs of its sort: `order` is twice a run's own plus two, or twice the count
  // of orders that sort no later plus one.
  struct Item {
    uint32_t order = 0;
    float sort = 0;  // a mesh's material's
    uint32_t rank = 0;
    int32_t fog = -1;
    uint32_t run = 0;
    int32_t placed = -1;
    int32_t mesh = -1;
  };
  std::vector<Item> items;
  std::vector<ScenePlace> places;                 // in step with the view's models
  std::vector<std::vector<uint32_t>> model_runs;  // by model, the scene's runs
  std::vector<StageRecord> staged;
  uint32_t record_room = 0;
  // The most one view stages, and how many views the frame's buffers have room for (a sky scene
  // makes room for its own on its first frame).
  uint64_t view_records = 0, view_vertices = 0, view_indices = 0;
  uint32_t views_room = 0;
  uint32_t sky_faces_drawn = 0;  // of the last frame prepared
  float far_units = 0;           // the last frame's own view's far plane (its depth is 1 there)
  float clear[3] = {};           // what the last frame prepared starts as (a linear fog's colour)
  uint32_t fog_passes = 0, sprites_drawn = 0;
  uint32_t meshes_drawn = 0;  // meshes that are not the map
  uint32_t light_draws = 0;   // draws of a moving light over a run
  uint32_t runs_listed = 0;   // runs drawn by the frame's own indices
  uint32_t runs_hidden = 0;   // runs with nothing in sight
  uint32_t faces_hidden = 0;  // surfaces left out of the runs drawn
  // What each view sees of the map from the leaf it stands in, by view, in step with `frames`:
  // kept while the view stays in that leaf and no area opens or shuts.
  struct MapSight {
    const Map* map = nullptr;
    uint32_t leaf = 0;
    std::vector<uint8_t> areas;
    std::vector<uint8_t> left_out;  // MaterialView's
    std::vector<uint8_t> surfaces;  // a byte a surface of the map, 1 when it may be seen
    std::vector<uint32_t> leaves;   // view_reach.hpp's `leaves_in_sight`
  };
  MapSight seen[3];
  // The frame shown as it is made (material_lines.hpp): its lines, and the times its pixels
  // were painted on average when the view asked (`MaterialView::measure_overdraw`), else 0.
  MaterialLines lines;
  MaterialSheet sheet;
  std::vector<float> line_points;
  double overdraw = 0;
};

// The frame's own draws (after a portal's) as lines and cover, when `view` asks
// (material_lines.hpp): each triangle's edges and each vertex's normal into `points` (three
// floats a line end, map units), the screens covered into `overdraw`; `rows` from map units to
// the frame's clip space. Either may be null.
void gather_material_lines(const MaterialDraw& draw, const MaterialView& view,
                           const float rows[4][4], std::vector<float>* points, double* overdraw);

// Everything built at load; `pipelines.finish` after it.
// `over`: the draw is made over another frame (above) and `width` and `height` are unread.
void create_material_draw(gpu::Device& device, gpu::PipelineSet& pipelines, MaterialDraw& draw,
                          const MaterialScene& scene, uint32_t width, uint32_t height,
                          const MeshRoom& meshes = {}, const MaterialOver* over = nullptr);
// A draw's own picture and depth made anew at another size (a window resized); not for a draw
// made over another frame.
void size_material_draw(gpu::Device& device, MaterialDraw& draw, uint32_t width, uint32_t height);
// The view through a portal or a mirror a frame for `view` draws first (the frame's own choice,
// material_portal.hpp's `portal_view` with the eye's sight of the map), or false.
bool material_portal(MaterialDraw& draw, const MaterialView& view, PortalView* out);
// A frame's records and draws for `view`.
void prepare_material_draw(gpu::Device& device, MaterialDraw& draw, const MaterialView& view);
// A video's next frame (`SceneVideo::picture`), made as its first was (`prepare_picture`, no
// smaller levels), written over its picture; a frame of another size is passed over.
void show_video_frame(gpu::Device& device, MaterialDraw& draw, uint32_t picture,
                      const ScenePicture& frame);
// The frame drawn into `draw.colour`.
void encode_material_draw(gpu::Device& device, MaterialDraw& draw,
                          const gpu::PipelineSet& pipelines, wgpu::CommandEncoder& encoder);
// The frame's own draws into a pass the caller opened: a draw made over another frame, in a
// pass over that frame's colour and depth, `width` by `height`.
void encode_material_calls(gpu::Device& device, MaterialDraw& draw,
                           const gpu::PipelineSet& pipelines, wgpu::RenderPassEncoder& pass,
                           uint32_t width, uint32_t height);
// The same for the calls [from, to) of the frame's own (`portal_calls` and up).
void encode_material_calls(gpu::Device& device, MaterialDraw& draw,
                           const gpu::PipelineSet& pipelines, wgpu::RenderPassEncoder& pass,
                           uint32_t width, uint32_t height, size_t from, size_t to);
// The froxel volume of the fog in areas of the frame a draw is played over (render/fog.hpp's
// `Fog::volume_view`), bound for its stages; null: none (`MaterialView::area_fog` then 0).
void material_fog_volume(gpu::Device& device, MaterialDraw& draw, const wgpu::TextureView& volume);

// THAT FRAME'S LIVING FOG (render/living_fog.hpp), once the frame's own block has it: its first
// view's stages take the fog's light along each pixel's ray from the same volume, in place of its
// one colour. After `prepare_material_draw` in the same frame, which leaves the one colour (as
// every other view keeps).
void material_living_fog(gpu::Device& device, MaterialDraw& draw,
                         const render::FrameUniforms& frame);
// The copy of the frame under a draw over it made `width` by `height` (the frame's), and bound.
void size_material_under(gpu::Device& device, MaterialDraw& draw, uint32_t width, uint32_t height);
// The first of the calls `from` up to `to` that reads the frame under it, or `to`.
size_t first_under_call(const MaterialDraw& draw, size_t from, size_t to);
// The draws of the view through a portal (none when the frame looks through none) into a pass
// the caller opened over that view's own colour and depth.
void encode_material_portal_calls(gpu::Device& device, MaterialDraw& draw,
                                  const gpu::PipelineSet& pipelines, wgpu::RenderPassEncoder& pass);
// And those of the sky scene's view, `from` up to `to` of its `scene_calls`.
void encode_material_scene_calls(gpu::Device& device, MaterialDraw& draw,
                                 const gpu::PipelineSet& pipelines, wgpu::RenderPassEncoder& pass,
                                 size_t from, size_t to);

}  // namespace ge::brush::app
