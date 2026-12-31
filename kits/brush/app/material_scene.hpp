// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// A 46 MAP AS ITS MATERIALS DRAW IT, THE CLASSIC PICTURE: everything a renderer needs to draw a
// 46-family map (Quake III Arena's) the way the game's own renderer did, worked out on the CPU.
// material_draw.hpp draws it; nothing here touches a GPU, so tests hold every number.
//
// - **PICTURES** are kept as the classic renderer kept them (`prepare_picture`): a side that is
//   no power of two is brought DOWN to one (four taps a texel, a quarter and three quarters of
//   the way across each new texel), the player's texture-detail setting halves the sides of a
//   picture whose material allows it (a 2 x 2 box, sums shifted down, never rounded), and the
//   smaller levels are the same box again down to 1 x 1. A picture without levels is drawn from
//   its one level. A game that brightens its pictures rather than its display does it at the kept
//   size, before the smaller levels (`MaterialLook::picture_gamma`).
// - **THE MAP'S LIGHT IS STORED DARK**: lightmap texels and vertex colours are shifted up
//   `MaterialLook::light_bits` (a channel past 255 brings all three down together, so the hue
//   holds). A curved patch's colours are blended from its control points AFTER the shift.
// - **RUNS**: the map's surfaces grouped by texture, lightmap page, fog volume and brush model,
//   each drawn by one material (the script's, the picture drawn plain, or the stand-in), in the
//   order the classic renderer draws: by the material's sort number, then by where in the map a
//   texture and lightmap pair is first used.
// - **A STAGE ON A FRAME** (`fill_stage`): the stage's colour rule, alpha rule and each layer's
//   coordinate moves at a time, as the numbers a vertex shader applies (`StageRecord`). Waves are
//   read off 1024-step tables (the sine's last step closes the circle one step early), a time is
//   a 32-bit float of seconds, and a value becomes a colour byte by dropping its fraction.
//
// - **THE SKY** is no surface: where a sky material's polygons show, a box round the eye is
//   drawn at the far plane, each of its six faces only over the part the polygons cover, in
//   steps of an eighth of a face (`sky_faces`); then the material's stages as cloud layers on the
//   five faces that are not underfoot, their coordinates where each sight line meets a dome
//   `cloud_height` over a world 4096 units in radius (`cloud_coords`).
// - **THE SUN** or moon a sky's material names (`Material::sun_material`): a square facing the
//   eye, `kSunHalf` of its distance to each side, by its own material straight after the frame's
//   last sky, only where the sky shows (`sun_quad`).
// - **FOG** is a volume of the map with a colour and a depth at which it hides everything. A
//   surface lying in one is drawn, then covered by the fog's colour through the fog picture: how
//   deep the eye looks into the fog along its view one way of the picture, how far under the
//   fog's surface the other (`fog_on_frame`, `fog_factor`). A blended stage has no fog over it
//   and fades by the same measure at each vertex.
// - **DEFORMS** move a material's vertices before anything else reads them: along their normals
//   by a wave whose phase runs across the map, all together by a wave along one vector, or in
//   bulges that travel along the texture (`StageDeform`, a vertex shader's). A SPRITE material's
//   four-cornered faces are rebuilt each frame on the CPU: turned whole to face the eye, or
//   pivoted about their long axis (`sprite_quad`).
// - **WHAT IS NOT THE MAP** (a figure, an item, a missile: a game's meshes on a frame,
//   material_draw.hpp's `PlacedMesh`) is drawn by materials added after the map's
//   (`add_entity_material`): a name's script, or its picture lit by the light grid. A stage on
//   such a mesh reads the entity's own colour and takes the light the CPU worked out at each
//   vertex (grid_light.hpp) where its colour rule asks for the grid's (`StageEntity`). On the
//   map itself, which is no entity, those rules give black.
//
// ge:summary A 46 map as its materials draw it: prepared pictures, brightened light, runs, stages
// ge:keywords material scene material-scene quality-0 classic-picture picmip mipmap box-filter
// ge:keywords round-down resample overbright light-bits lightmap vertex-colour run sort stage
// ge:keywords stage-record wave-table tcmod turbulence scroll rotate stretch prepare_picture
// ge:keywords build_material_scene fill_stage wave_value fog fog-pass fog-volume fog_factor deform
// ge:keywords deformvertexes autosprite sprite_quad bulge q3 picture_gamma sun moon sun_quad
// ge:skill brush render
// ge:test tests/brush_material_scene_test.cpp tests/brush_sky_sun_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "assets/image.hpp"
#include "brush/app/material_morph.hpp"
#include "brush/map.hpp"
#include "brush/material.hpp"

namespace ge::brush::app {

// The settings that shape the classic picture's pixels.
struct MaterialLook {
  int picmip = 1;      // a picture's sides halved this many times, where its material allows
  int light_bits = 1;  // the map's stored light shifted up this many bits
  // Plain white as a stage draws it before the display brightens the frame: 1 over 2 to the
  // `display_bits`. A material's "identity light".
  float light_scale = 0.5f;
  int display_bits = 1;       // the finished frame shifted up this many bits, clamped at 255
  uint32_t most_side = 4096;  // no picture side is kept larger
  // A picture's colours brightened as it is made, c to 255 (c / 255)^(1 / picture_gamma), held to
  // 0.5 to 3, its alpha as it was; 1 leaves every byte. Pictures with smaller levels, and one
  // without that was shrunk to its kept size; never the map's light, a vertex's colour, the fog
  // or a video's frame. Apart from the display's own gamma, which grades the whole frame.
  float picture_gamma = 1;
  // A curved patch's column is drawn while its level of detail is at most this over the
  // distance to the patch (`patch_columns`); below 0 only the columns that always stay are.
  float patch_detail = 250;
  // Every surface lit by its vertices' stored colours, no lightmap read (the book's materials
  // folded to one stage: MaterialOptions::vertex_light), and detail stages kept or dropped
  // (MaterialOptions::detail_stages): both as the book is read.
  bool vertex_light = false;
  bool detail_stages = true;
  // Every light grey (`grey_light`): the lightmaps' pages and the vertices'
  // colours as they are read, the light grid's and the moving lights' as they light a frame. A
  // player's setting (r_colored_lights 0).
  bool grey_light = false;
  // A model lit by the light grid takes its light from all round times `ambient_scale` and its
  // one-sided light times `directed_scale` (grid_light.hpp).
  float ambient_scale = 0.6f, directed_scale = 1;
  // A model's level of detail: how fast it falls away with distance (`lod_scale`, at most 20),
  // then `lod_bias` levels coarser (below 0 finer, never past the finest).
  float lod_scale = 5;
  int lod_bias = 0;
  // Over a frame that keeps light, a surface that is one unlit picture laid over what is there by
  // its alpha (a bank of mist, a haze on the horizon) comes to what the classic picture makes of
  // it, in display values (`OverColour::under_blend`). False: its light is blended, and a pale
  // mist over a dark sky comes out far brighter than its author saw it. In a scene behind the sky
  // one added by its alpha (`is_haze`) does too.
  bool mist_as_shown = false;
  // The same for a sky of two layers, the second laid over the first by its alpha (thin clouds over
  // a night sky, `clouds_over_sky`), and for the fog they stand in (`OverColour::two_layers`).
  bool sky_as_shown = false;
};

// One picture as the GPU holds it: RGBA8, level 0 first.
struct ScenePicture {
  std::string name;  // the file asked for; "" a built-in one
  uint32_t width = 0, height = 0;
  bool mipmaps = false;  // minified through its levels (the nearest one), else level 0 alone
  bool clamp = false;    // edges clamped, not repeated
  bool picmip = false;   // the texture-detail setting was let halve it
  std::vector<std::vector<uint8_t>> levels;
};

struct MaterialScene;
// The pictures' texels given back to the heap once a draw has them (material_draw.hpp's
// `create_material_draw`), their sizes and how many levels each has kept.
void free_uploaded(MaterialScene& scene);

// `src` as the classic renderer keeps it (the file's header, PICTURES). `picmip` is the
// material's leave for the texture-detail setting, `mipmaps` whether smaller levels are made.
ScenePicture prepare_picture(const assets::Image& src, bool mipmaps, bool picmip,
                             const MaterialLook& look);

// One stored light colour (three bytes) shifted up `bits`, the hue kept past 255.
void lift_light(const uint8_t in[3], int bits, uint8_t out[3]);

// RGBA8 texels' colours brightened by `gamma` as MaterialLook::picture_gamma says, their alpha as
// it was; 1 leaves every byte.
void brighten_picture(std::span<uint8_t> rgba, float gamma);
// A light's colour made grey in place: each channel its brightest one's level (as bright as the
// software renderers showed a coloured light).
void grey_light(float rgb[3]);
void grey_light(uint8_t rgb[3]);

// The pictures every scene holds first.
inline constexpr uint32_t kWhitePicture = 0;    // 8 x 8 white, one level
inline constexpr uint32_t kStandInPicture = 1;  // 16 x 16 dark grey with a white rim
inline constexpr uint32_t kFogPicture = 2;      // 256 x 32: across, the depth looked into fog
// A layer's picture is the run's own lightmap page (white for a run with none).
inline constexpr uint32_t kRunLightmap = ~0u;

struct SceneVertex {
  float pos[3];  // map units, the map's axes (z up)
  float st[2];
  float lm[2];
  float nrm[3];
  uint8_t rgba[4];  // the compiler's light at the vertex, shifted up
};
static_assert(sizeof(SceneVertex) == 44);

struct SceneMaterial {
  Material material;  // as drawn: the script's, the plain form, or the stand-in
  // Each drawn stage's two layers' frames, as rows of MaterialScene::pictures (or kRunLightmap).
  std::vector<std::array<std::vector<uint32_t>, 2>> pictures;
  // A sky's far box: its six pictures by box face (`sky_direction`'s numbers), when the
  // material names a box and its first picture is in the files.
  bool sky_box = false;
  std::array<uint32_t, 6> sky_pictures{};
  // Its first stage's normals, roughness and metal (material_surface.hpp's `wear_surface`), a row
  // of MaterialScene::pictures; -1 none.
  int32_t surface = -1;
  // A sky's: the row of the material its sun is drawn with (THE SUN above); -1 none.
  int32_t sun = -1;
};

// Surfaces drawn alike: one material, one lightmap page, one fog volume, one brush model.
struct SceneRun {
  uint32_t material = 0;  // MaterialScene::materials
  int32_t lightmap = -1;  // the map's lightmap page; −1 none
  int32_t fog = -1;
  uint32_t model = 0;
  // Its place in the drawing order before the model and the fog count: runs of one material
  // and lightmap share it, whatever model they belong to.
  uint32_t order = 0;
  uint32_t first = 0, count = 0;  // MaterialScene::indices, three a triangle
  // A sprite material's faces, four corners each (MaterialScene::quads): 1 turned to face the
  // eye, 2 pivoted about their long axis; 0 none.
  uint8_t sprites = 0;
  uint32_t first_quad = 0, quad_count = 0;
  uint32_t first_face = 0, face_count = 0;  // its surfaces (MaterialScene::faces)
};

// One of the map's surfaces inside a run, so a frame can leave it out: its triangles, the
// map's number for it (what `potentially_visible` marks), its box in its model's space and its
// curved patch (MaterialScene::patches; −1: none).
struct SceneFace {
  uint32_t first = 0, count = 0;  // MaterialScene::indices
  uint32_t surface = 0;
  int32_t patch = -1;
  float lo[3] = {}, hi[3] = {};
};

// A curved patch of a run, for thinning it by distance: its grid's vertices (rows of `cols`),
// each column's level of detail (MaterialScene::patch_fine from `fine`; 0: the column always
// stays) and the ball of the group it thins with.
struct ScenePatch {
  uint32_t vertex = 0;
  uint16_t cols = 0, rows = 0;
  uint32_t fine = 0;
  float centre[3] = {};
  float radius = 0;
};

// One four-cornered face of a sprite material: its first vertex (the other three follow it) and
// its two triangles' corners as the map's file orders them, each 0 .. 3.
struct SceneQuad {
  uint32_t vertex = 0;
  uint8_t order[6] = {};
};

// Where a brush model stands on a frame: its origin in the map and its own axes there (the way
// it faces, its left, its up). The world's is the default.
struct ScenePlace {
  float origin[3] = {};
  float axis[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
};

// A fog volume as drawn: its colour as a stage's bytes (at the light scale), one over eight
// times the depth at which it hides everything, and its surface as a depth measure (a point's
// dot with `surface`, plus `surface[3]`, is how far under the fog's surface it lies).
struct SceneFog {
  float colour[3] = {};
  float scale = 0;
  bool has_surface = false;
  bool laid = true;  // over the faces and things in it; false: the frame has it as a volume
  float surface[4] = {};
};

// The fog volume a thing that is not the map lies in, by the ball round it (`middle`, `radius`,
// map units): the first of `fogs` (Map::fogs) whose box the ball's own box reaches into, the
// row of it; -1 when it reaches into none.
int32_t fog_around(std::span<const Fog> fogs, const float middle[3], float radius);

// One of the world's surfaces a view may be looked through (material_portal.hpp): a surface of
// a material that sorts as a portal. Its plane is the face's own, or for a mesh the one through
// the first triangle the file names.
struct ScenePortal {
  float plane[4] = {};            // a unit normal, and a point's dot with it on the plane
  float middle[3] = {};           // the mean of its corners
  uint32_t first = 0, count = 0;  // MaterialScene::indices, three a triangle
  uint32_t surface = 0;           // the map's number for it
  float range = 0;                // a camera's view shows from no farther (the material's)
  uint32_t material = 0;          // MaterialScene::materials: the one that draws it
};

// A video a material plays (`videoMap`): its picture row, a frame the game hands in at a time
// (`show_video_frame`). The game's picture source opened it for its first frame.
struct SceneVideo {
  std::string name;  // as the material names it
  uint32_t picture = 0;
};

struct MaterialScene {
  MaterialLook look;
  std::vector<SceneVertex> vertices;  // in step with Map::vertices
  std::vector<uint32_t> indices;      // a front face is counter-clockwise seen from its normal
  // [kWhitePicture], [kStandInPicture], [kFogPicture], then the map's lightmap pages from
  // `first_lightmap`, then the materials' files.
  std::vector<ScenePicture> pictures;
  uint32_t first_lightmap = 3;
  std::vector<SceneFog> fogs;        // in step with Map::fogs
  std::vector<SceneQuad> quads;      // the sprite runs' faces
  std::vector<ScenePortal> portals;  // in the runs' order
  std::vector<SceneFace> faces;      // in the runs' order, a run's in its triangles' order
  std::vector<ScenePatch> patches;   // the faces' curved patches
  std::vector<float> patch_fine;
  std::vector<SceneMaterial> materials;
  std::vector<SceneRun> runs;  // in drawing order
  // Each value of SceneRun::order's material sort number, so what is not the map finds its
  // turn among the runs; and the materials added for it, by the key their names look up.
  std::vector<float> order_sorts;
  std::vector<std::pair<std::string, uint32_t>> entity_materials;
  std::vector<SceneVideo> videos;    // one a video, however many materials play it
  MorphStore morphs;                 // the models played on the GPU (material_morph.hpp)
  float mins[3] = {}, maxs[3] = {};  // the world model's box
  // What a lab says of the build.
  uint32_t scripted = 0, plain = 0, stand_ins = 0;  // materials by how they were found
  uint32_t missing_pictures = 0;                    // files asked for that the source had not
  uint32_t hidden_surfaces = 0;                     // surfaces the map marks as never drawn
};

// The picture a material names (`Picture::name` as the script wrote it), or false.
using PictureSource = std::function<bool(std::string_view name, assets::Image* out)>;

// The scene of `map` (a 46 map), its materials found in `book` (read with the first two stages
// joined only when they multiply: `MaterialOptions::merge_add` off, as the classic renderer runs
// where the display cannot add two layers at once). False, with `why`, for another family.
// `only`: the stages kept of each texture of the map, a bit a stage (empty: every stage of every
// texture). 0 leaves that texture's surfaces out of the scene and its pictures unread, but for
// those lying in a fog volume, kept with no stage so that the fog's own pass is drawn on them
// (where the material takes one); a texture with some stages kept is drawn by those alone, a
// first stage that goes taking its two-layer join with it.
bool build_material_scene(const Map& map, const MaterialBook& book, const PictureSource& pictures,
                          const MaterialLook& look, MaterialScene* out, std::string* why = nullptr,
                          std::span<const uint32_t> only = {});

// The scene of a map of another family, which has no materials of its own: nothing of the map, only
// what is not the map to be added to it (`add_entity_material`), so a game whose things are drawn
// by materials can stand them in any map. Lit by the map's `light_grid` (`floor_light_grid`,
// brush/light_probe.hpp, makes one where the family stores none).
MaterialScene things_scene(const Map& map, const MaterialLook& look);

// The material a mesh that is not the map names (a model's surface, a skin file's pair), added
// to `scene` once and found again after: the script of that name, else the picture of that name
// (".tga" when it has no ending) lit by the light grid, else the stand-in (an empty name is the
// stand-in). Its pictures join the scene's. Call it before `create_material_draw`. The answer is a
// row of `scene.materials`. A script that did not read is the stand-in too, or with
// `Unread::part_read` what the book kept of it (`MaterialBook::find_part_read`; none kept: the
// stand-in still).
enum class Unread : uint8_t { stand_in, part_read };
uint32_t add_entity_material(MaterialScene& scene, const MaterialBook& book,
                             const PictureSource& pictures, std::string_view name,
                             Unread unread = Unread::stand_in);

// A mesh's turn among the runs: the number of SceneRun::order values whose material sorts no
// later than `sort` (a mesh is drawn after the map's surfaces of its own sort).
uint32_t orders_up_to(const MaterialScene& scene, float sort);

// ── Patches by distance ──

// The columns of `patch` a frame keeps, ascending, into `*out`: the first and the last, and each
// between whose level is at most the look's `patch_detail` over the distance. The distance is
// how far the patch's ball lies ahead of (or behind) an eye at `eye` looking along `ahead`, both
// in the patch's model's space, less the ball's radius, and never under 1. Rows are never
// thinned. True when every column is kept.
bool patch_columns(const MaterialScene& scene, const ScenePatch& patch, const float eye[3],
                   const float ahead[3], std::vector<uint16_t>* out);

// ── What of a run a frame draws ──

// What a frame's eye can see of the world: the map's surfaces its place may see (one byte a
// surface, brush/map.hpp's `potentially_visible`; empty: every one) and the planes its picture
// lies within (a point is inside plane p when its dot with p, less p[3], is not negative; a
// surface whose box lies wholly outside one is left out).
struct SceneSight {
  std::span<const uint8_t> seen;
  float planes[5][4] = {};
  int plane_count = 0;
  bool no_patches = false;  // every curved patch left out
};

enum class RunDrawn : uint8_t {
  none,    // nothing of it is in sight
  whole,   // its own triangles, as the scene stores them
  listed,  // the triangles appended to the list
};

// What of `run` a frame draws for an eye at `eye` looking along `ahead` (both in the run's
// model's space). Its surfaces out of `sight` are left out (null: none is; a brush model's run
// is given none, and a run whose material moves its vertices is held to `seen` alone) and its
// curved patches lose the columns `patch_columns` drops. When that leaves the run as stored
// nothing is appended; otherwise what is left is appended to `*out` in the run's own order.
// `*faces_out`, when given, counts the surfaces left out. With `patches_whole` no patch loses a
// column: a draw laid over another frame's surfaces keeps the shapes that frame drew.
RunDrawn run_drawn(const MaterialScene& scene, const SceneRun& run, const SceneSight* sight,
                   const float eye[3], const float ahead[3], std::vector<uint32_t>* out,
                   uint32_t* faces_out = nullptr, bool patches_whole = false);

// ── A stage on a frame ──

// A wave's value at `seconds`: base + amplitude * table(phase + seconds * frequency), the table
// 1024 steps a cycle. `none` and `noise` have no table: the base alone
// (a colour that flickers reads lattice_noise.hpp instead, `fill_stage`).
float wave_value(const Wave& w, float seconds);

// The sine table's step `i` (any integer; it wraps at 1024).
float sine_step(int i);

// ── The sky ──

// The part of one box face a run's polygons cover from an eye: grid lines −4 .. 4 each way
// (eighths of the face), `drawn` false when they cover none of it.
struct SkyFace {
  bool drawn = false;
  int lo[2] = {}, hi[2] = {};
};
// The six faces for `run` (a sky material's) seen from `eye`. Faces: 0 toward +x, 1 −x, 2 +y,
// 3 −y, 4 up, 5 down.
void sky_faces(const MaterialScene& scene, const SceneRun& run, const float eye[3], SkyFace out[6]);
// The sight line through face `face` at (s, t), each −1 .. 1 across it; not unit length.
void sky_direction(int face, float s, float t, float out[3]);
// A cloud layer's coordinates along sight line `dir` (radians round the dome, two ways).
void cloud_coords(const float dir[3], float cloud_height, float out[2]);
// The way to a material's sun from anywhere in the map, unit length.
void sun_direction(const Sun& sun, double out[3]);
// Half a sun's side for a distance of 1.
inline constexpr float kSunHalf = 0.2f;
// The sun's square about the point `away` map units from `eye` along `dir`, its corners round it,
// white, the picture's whole face over it. It stands by the map and not by the eye's roll: the
// picture runs from left to right against the map axis `dir` leans least toward, laid
// square to `dir`. Suns stand midway between two axes (225 and 315 degrees round), where the last
// bits of `dir` choose, so it is kept as doubles.
void sun_quad(const float eye[3], const double dir[3], float away, SceneVertex out[4]);

// One coordinate move as a vertex shader applies it. kind 0: nothing. 1: the pair (s, t)
// becomes (s·m[0] + t·m[2] + shift[0], s·m[1] + t·m[3] + shift[1]). 2: turbulence, m[0] the
// amplitude and m[1] the wave's place now (phase + seconds · frequency): each coordinate gains
// the sine table read at the vertex's place.
struct StageMove {
  float m[4] = {};
  float shift[2] = {};
  uint32_t kind = 0, pad = 0;
};
struct StageLayer {
  StageMove moves[4];
  // CoordsFrom::vector; for a moving light's blob, `s_axis` is the light's place in the model's
  // space and its radius.
  float s_axis[4] = {}, t_axis[4] = {};
  // 0 none (0, 0), 1 texture, 2 lightmap, 3 environment, 4 vector, 5 the fog's, 6 a moving
  // light's blob
  uint32_t coords = 0;
  uint32_t pad[3] = {};
};
// One deform as a vertex shader applies it. kind 0: nothing. 1: along the normal by
// v[0] + v[1] · table((v[2] + (x + y + z) · v[3]) + turn), the table `cycle`'s (Cycle's number).
// 2: by the vector v. 3: along the normal by v[1] · sine table at (s · v[0] + v[2]) radians.
// 4: the normal alone leaned by v[0], drifting with v[1] (what mirrors the eye crawls). 5: by 1's
// value along the record's `rise` (`down` 1: against it), times how far the normal faces that way,
// a vertex the value would send the other way left where it is (shorter the flatter `rise` lies).
struct StageDeform {
  float v[4] = {};
  float turn = 0;
  uint32_t kind = 0, cycle = 0, down = 0;
};
// A run's fog volume on a frame. A vertex's fog coordinates: across, its dot with `distance`
// plus distance[3]; down, from its depth under the fog's surface (its dot with `depth` plus
// depth[3]) and the eye's (`eye_depth`), by whether the eye is `outside` the fog. `fade`: how
// the stage's own colour gives way at each vertex (FogFade's number). `flat`: how the draw's
// colour gives way to the flat fog of a frame it is played over (material_draw_internal.hpp's
// `flat_fade`), or in the classic picture which distance fog it takes; set for each draw whether
// or not it lies in a fog volume.
struct StageFog {
  float distance[4] = {};
  float depth[4] = {};
  float eye_depth = 1;
  uint32_t fade = 0;
  uint32_t outside = 0;
  uint32_t flat = 0;
};
// A stage's colour at a vertex, a byte a channel: floor((add + sign · vertex) · scale), over
// 255. Its alpha modes: 0 as computed, 1 a highlight toward the map's fixed light, 2 fading in
// with distance up to `range`, 3 and 4 by how far the surface faces `rise`: 3 whole midway between
// `range` and `rise[3]`, falling in a straight line to nothing at both, 4 half again at none,
// falling half a whole for a surface facing it (`add[3]` the alpha either is a share of).
struct StageRecord {
  float add[4] = {};
  float sign[4] = {};
  float scale[4] = {1, 1, 1, 1};
  uint32_t alpha_mode = 0;
  uint32_t alpha_test = 0;  // AlphaTest's number
  uint32_t combine = 0;     // Combine's number (how layer 1 joins layer 0), or kCombineSurface
  float range = 0;
  uint32_t at_far = 0;     // 1: drawn at the far plane (the sky)
  uint32_t unfloored = 0;  // 1: the colour's fraction is kept
  uint32_t over = 0;       // OverColour's number: what the colour is to a frame that keeps light
  // 1: a moving light's draw (`fill_light_pass`): the colour is `add` times the light's
  // strength at the vertex's height, and layer 0's coordinates are the light's blob's.
  uint32_t light = 0;
  // The model's place: a vertex (x, y, z, 1) dotted with each row is its place in the map. A
  // stage's own arithmetic stays in the model's space, the eye brought into it (`eye`).
  float place[3][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};
  float eye[4] = {};
  StageFog fog;
  StageDeform deforms[3];
  StageLayer layers[2];
  StageMorph morph;  // a mesh played on the GPU: its blend and light (material_morph.hpp)
  // A mesh coming into being (a figure arriving through a teleporter): render/morph.hpp's
  // `pack_warp` of its warp in the map's axes, `shown` 1 the plain draw. `warp_from` the point its
  // sweep is measured from (map units: the figure's foot), its last word the metres a map unit.
  float warp[16] = {1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0};
  float warp_from[4] = {};
  // A figure's burns (render/morph.hpp's MorphBurn: charred, embers, etched, seed), patches of
  // its skin by the warp's noise in its own frame; all 0: none.
  float burn[4] = {};
  // Alpha modes 3 and 4 and deform 5: the way up in the map (a mesh's its fire's), then the modes'
  // upper bound.
  float rise[4] = {};
};
static_assert(sizeof(StageRecord) == 80 + 64 + 48 + 3 * 32 + 2 * 176 + 80 + 80 + 16 + 16);

// ── A stage over a frame that keeps light ──

// The classic picture blends display values; a frame that keeps light (the modern look's) takes
// a stage's colour as one of three things, by how its blend uses it:
// - `light`: light of its own, added to or laid over what is there: the display value the
//   colour comes to, made light and scaled to the frame's white;
// - `factor`: a factor on what is there (the blend multiplies the frame by it): made light,
//   never scaled;
// - `factor_left`: a factor the blend takes from one (one minus it multiplies the frame): what
//   is left after it is made light;
// - `window`: not a stage's colour at all but the first picture's texel at the pixel, as it is
//   (a portal's surface showing the view looked through it); `unlit`: nothing, black;
// - `lift`, `lift_alpha`: how much brighter what is there becomes under light added to it
//   (`kOverLift` times the display value added, the second by the colour's alpha too). Two
//   display values added come to more light than their two lights added, by a share that
//   grows with what was there and is nothing over black.
// - `under_blend`, `under_add`, `under_add_alpha`: a mesh's stage that lays its colour over
//   what is there by its alpha, or adds it (by its alpha, the third), made exactly as the
//   classic picture makes it in display values: what was there is read off the frame as it
//   stood before the first such draw (`MaterialDraw::under`), the display blend is worked out
//   from it, and the light that comes to it is what the draw gives (one draw). A layer drawn
//   after that read counts in light as it stands. With nothing read (a portal's view), the
//   colour is `light`.
// - `light_to_dim`: `light` that a later stage of the material multiplies (`dimmed_after`), so it
//   is not held to the display's white: a fire twice as bright as white under a lightmap of a half
//   is the fire, and held to white first it lost its red.
// - `hold`: no light at all: what is there held to the frame's white, each colour by itself (the
//   lesser of the two), after a stack of added layers (`held_after`). A display clamps there, so
//   an orange fire laid over itself goes yellow; light past white went pale pink in the tone curve.
// - `mist`: `light` laid over by a fog's cover, the cover brought from display values to light
//   (`kMistOver`): blended in light by the display's share a thin mist hid the floor under it.
// - `two_layers`: a sky's two layers in one draw (`clouds_over_sky`): layer 0 laid by its alpha
//   over layer 1, and the frame's flat fog over both, worked out in display values and made light.
// - `haze`: `under_add_alpha`, its own colour first turned toward the frame's flat fog (`is_haze`):
//   the classic picture adds the fog's colour through a haze that lies deep in it.
enum class OverColour : uint8_t {
  display,
  light,
  factor,
  factor_left,
  window,
  unlit,
  lift,
  lift_alpha,
  under_blend,
  under_add,
  under_add_alpha,
  light_to_dim,
  hold,
  mist,
  two_layers,
  haze
};
// The lift's gain. The whole difference would take 5 over one layer, but layers of light over
// each other each lift what the ones before them left (a beam's, a ball's), and nothing clamps
// a frame that keeps light as a display clamps at white: 2 takes back about half the difference
// over a lit wall and leaves a stack of layers its colour.
inline constexpr float kOverLift = 2;
// What a mist's cover is made right over: a surface this share of the mist's own display value.
inline constexpr float kMistOver = 0.25f;
struct OverPart {
  Factor src = Factor::one, dst = Factor::zero;
  OverColour colour = OverColour::light;
};
// A stage's blend as one or two draws over such a frame, in order. A blend whose source adds
// light while its destination factor reads the source's colour needs the colour as two things
// at once: it is two draws, the frame multiplied first and the light added after. Light added
// to the whole of what is there is two draws too: what is there lifted, then the light. The
// frame keeps no alpha: a factor that reads it reads 1.
int over_parts(const Stage& stage, OverPart out[2]);
// A stage of `m` after `stage` multiplies what is there (its lightmap over a picture).
bool dimmed_after(const Material& m, int stage);
// What `stage` leaves is held to white (`OverColour::hold`): it adds light to that of a stage
// before it, no later stage adds more, and none multiplies them.
bool held_after(const Material& m, int stage);
// `m` is a mist: one picture that no light of the map falls on, laid over what is there by its
// alpha (`MaterialLook::mist_as_shown`).
bool is_mist(const Material& m);
// The same, added by its alpha: the glow on the horizon of a scene behind the sky (`haze`).
bool is_haze(const Material& m);
// `m` is a sky of two layers, one that covers and one laid over it by its alpha, of one picture
// each (`MaterialLook::sky_as_shown`).
bool clouds_over_sky(const Material& m);

// What a stage reads of the entity it is drawn on (a mesh that is not the map): its own colour,
// and the way up a stage fading by its surface's direction measures from.
// Its vertices carry the light the grid gives them, so a stage lit by the grid takes the vertex
// colour as it stands.
struct StageEntity {
  uint8_t colour[4] = {255, 255, 255, 255};
  float rise[3] = {0, 0, 1};  // the way its fire rises, in the map's axes
};

// Stage `stage` of `m` at `seconds` of the material's clock; on a run lying in fog, `fog` is its
// volume on the frame; on a mesh that is not the map, `entity` is what it reads of it. The
// record is the world's, seen from the map's origin: `place_record` sets the eye and a model's
// place.
StageRecord fill_stage(const Material& m, int stage, float seconds, const MaterialLook& look,
                       const StageFog* fog = nullptr, const StageEntity* entity = nullptr);

// The eye of a frame, and where the record's model stands (null: the world, in place).
void place_record(const float eye[3], const ScenePlace* place, StageRecord* record);

// ── Fog ──

// How much of the fog's colour covers a point: 0 none .. 1 all, from the point's fog
// coordinates (the fog picture's texel at them is this, as a byte).
float fog_factor(float across, float down);
// Volume `fog` seen from `eye` looking along `forward` (unit length), for the vertices of a
// model standing at `place` (null: the world's).
StageFog fog_on_frame(const SceneFog& fog, const float eye[3], const float forward[3],
                      const ScenePlace* place = nullptr);
// `m`'s deforms at `seconds` on `record` (a portal's window moved as its stages are, so they
// meet it depth for depth).
void keep_deforms(const Material& m, float seconds, StageRecord* record);
// The fog's own pass over a run of `m`: the fog's colour through kFogPicture, the material's
// deforms kept, blended over what the stages drew.
StageRecord fill_fog_pass(const Material& m, const SceneFog& volume, const StageFog& fog,
                          float seconds);

// ── The lights that move (material_light.hpp) ──

// One light's draw over a run of `m`: the blob through the light's place in the run's model's
// space (`at`) and its radius, times its colour (1 full; past it the byte wraps round, as a
// colour byte does), the material's deforms kept. Across, a vertex's x and y from the light
// over the radius; the strength by its height from the light: whole within half the radius,
// falling to nothing at the radius.
StageRecord fill_light_pass(const Material& m, float seconds, const float at[3], float radius,
                            const float colour[3]);

// ── Sprites ──

// One face of a sprite run on a frame, as four vertices in the face's own order. `sprites` is
// the run's; `forward`, `left` and `up` are the eye's axes (unit length, in the model's own
// space). A face turned to the eye (1) is drawn by the corners 0 3 1, 3 2 1; a pivoted one (2)
// by its own indices.
void sprite_quad(const MaterialScene& scene, const SceneQuad& quad, int sprites,
                 const float forward[3], const float left[3], const float up[3],
                 SceneVertex out[4]);

// The frame of an animated layer shown at `seconds`: 0 for a still one.
int layer_frame(const Layer& layer, float seconds);

}  // namespace ge::brush::app
