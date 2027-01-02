// A 46-FAMILY GAME'S MATERIALS: the scripts under `scripts/` that say how a named surface is
// drawn (Quake III Arena's `.shader` files), read into one table a renderer walks. A map's
// texture names, a model's skins and the 2D pictures all name a material; the name finds a
// script's definition, or, with none, the picture of that name drawn one of five plain ways.
//
// - **THE TEXT.** Every script is cut at its first zero byte and cleaned: `//` to the line's end
//   and `/* */` are taken out wherever they stand outside quotes (so `a/**/b` is the word `ab`),
//   runs of spaces and tabs become one space, runs of line ends one line end, a quoted run is
//   kept as it is. The files are then joined, the LAST one listed first. A word is read off
//   that text: a byte of 32 or less, or 128 and over, parts words; `"` opens a word that runs to
//   the next `"`; a word of 1024 bytes or more reads as nothing.
// - **WHICH DEFINITION A NAME FINDS.** Names compare without case, the whole word, and a name is
//   cut at its first `.` before it is looked up (a definition named with a dot is never found).
//   The first definition of every file but the last listed is tried first, in the listing's
//   order; then every definition of the joined text in its order. The first that carries the
//   name wins; the others are `shadowed`.
// - **A DEFINITION** is a name, `{`, general words and stages (each `{ ... }`), `}`. A word the
//   reader does not know, a stage picture that is not in the files, or a definition with no
//   stage that is neither a sky nor fog REFUSES the material: `fault` says why, and whatever
//   names it is drawn as `default_material()`. A word with a bad or missing value is most often
//   only noted (`notes`) and left at its default; each case is the word's own (material.cpp).
// - **FINISHED.** After its words, a material is settled the same way for every use: a sky sorts
//   as the sky, a polygon-offset one as a decal; a stage with no picture ends the stages drawn;
//   texture coordinates default by the layer's kind; blended stages over a blended first stage
//   set how fog fades them and the sort (see-through when one writes depth, else blended);
//   anything unsorted is opaque; and the first two stages become ONE stage of two layers when
//   their blends fit and their colours match (`MaterialOptions`).
// - **THE LIGHTMAP IS THE USE'S.** A layer of kind `lightmap` names "this surface's lightmap":
//   whoever draws the surface binds it, or plain white for a surface with none.
//
// Numbers are read as C reads them (`strtod`: a leading number, 0 for none) and kept as 32-bit
// floats. Runs at load, never on a frame.
//
// ge:summary A 46-family game's materials: shader scripts read into stages, layers, deforms, sort
// ge:keywords material shader script shader-script stage layer blend blendfunc rgbgen alphagen
// ge:keywords tcgen tcmod deform deformvertexes skyparms fogparms surfaceparm sort cull animmap
// ge:keywords read_materials material_book plain_material default_material material_text q3
// ge:keywords material_rules rtcw shader-index surface-words fogvars nofog
// ge:skill bsp
// ge:test tests/bsp_material_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ge::bsp {

// A repeating function of time: `base + amplitude * cycle(phase + time * frequency)`.
enum class Cycle : uint8_t { none, sine, square, triangle, saw, inverse_saw, noise };
struct Wave {
  Cycle cycle = Cycle::none;
  float base = 0, amplitude = 0, phase = 0, frequency = 0;
  bool operator==(const Wave&) const = default;
};

// One side of a blend: what the new colour (`src`) or the colour already there (`dst`) is
// multiplied by. `unset` on both sides is no blending.
enum class Factor : uint8_t {
  unset,
  zero,
  one,
  dst_colour,
  one_minus_dst_colour,
  src_colour,
  one_minus_src_colour,
  src_alpha,
  one_minus_src_alpha,
  dst_alpha,
  one_minus_dst_alpha,
  src_alpha_saturate,
};

enum class AlphaTest : uint8_t { none, above_0, below_128, from_128 };
enum class DepthTest : uint8_t { not_behind, equal };

// Where a stage's colour comes from. `unset` is only ever seen on the default material.
enum class ColourFrom : uint8_t {
  unset,
  identity_lighting,  // white times the renderer's light scale
  identity,           // white
  entity,
  one_minus_entity,
  exact_vertex,  // the vertex colour as stored
  vertex,        // the vertex colour times the light scale
  one_minus_vertex,
  wave,
  diffuse_light,  // the entity lit by the light grid
  constant,
};

// Where a stage's alpha comes from. `as_colour` leaves the alpha the colour's source wrote.
enum class AlphaFrom : uint8_t {
  identity,
  as_colour,
  entity,
  one_minus_entity,
  vertex,
  one_minus_vertex,
  specular_light,
  wave,
  portal,  // fades with distance: the material's `portal_range`
  constant,
  // By how far the vertex normal points along the entity's rise direction (straight up; a
  // model's own up): the stage's `fade_alpha` at the middle of `fade_low .. fade_high`, falling to
  // 0 at both ends, times the entity's alpha on a model.
  normal_z_fade,
};

enum class CoordsFrom : uint8_t {
  unset,
  lightmap,
  texture,
  environment,
  vector,
  fire_rise_environment,  // an environment map seen from along the entity's rise direction
};

// One step of a layer's texture-coordinate animation, applied in the order written.
enum class MoveKind : uint8_t {
  none,  // a word that did not read: the step is kept (it counts toward the four) and does nothing
  transform,
  turbulence,
  scroll,
  scale,
  stretch,
  rotate,
  entity_translate,
  swap,  // the axes swapped: s becomes t, t becomes 1 - s
};
struct CoordMove {
  MoveKind kind = MoveKind::none;
  Wave wave;                // turbulence (no cycle) and stretch
  float matrix[2][2] = {};  // transform
  float translate[2] = {};  // transform
  float scale[2] = {};
  float scroll[2] = {};    // texture widths a second
  float rotate_speed = 0;  // degrees a second
};

enum class PictureKind : uint8_t {
  file,           // `name`, found as the game finds a picture (a .tga name may be a .jpg file)
  white,          // plain white
  lightmap,       // the surface's own lightmap (white where it has none)
  video,          // `name` is a video that plays into the layer
  stand_in,       // the picture drawn for a missing one
  dynamic_light,  // the renderer's own picture of a dynamic light's falloff
};
struct Picture {
  PictureKind kind = PictureKind::file;
  std::string name;      // as the script wrote it
  bool clamp = false;    // edges clamped, not repeated
  bool mipmaps = true;   // as the material stood when the word was read
  bool picmip = true;    // the player's texture-detail setting may shrink it
  bool picmip2 = false;  // shrunk by the second texture-detail setting instead (character skins)
};

// One texture of a stage: its picture or frames, where its coordinates come from, their moves.
struct Layer {
  std::vector<Picture> frames;  // empty: the stage has no picture
  int animated = 0;             // frames of an animation: 2 and over cycle frames[0 .. animated)
  float frames_per_second = 0;
  bool lightmap = false;  // read as the lightmap layer (its coordinates default to the lightmap's)
  CoordsFrom coords = CoordsFrom::unset;
  float vectors[2][3] = {};  // CoordsFrom::vector: s and t as dot products with the position
  std::vector<CoordMove> moves;
};

// How fog fades a blended stage so that it vanishes with the surface under it.
enum class FogFade : uint8_t { none, colour, colour_and_alpha, alpha };

// How a stage's second layer joins its first.
enum class Combine : uint8_t { none, modulate, add };

struct Stage {
  bool active = true;  // false: no picture; this stage and every one after it is not drawn
  Layer layers[2];     // layers[1] only on a material with `combine` set, stage 0
  Factor src = Factor::unset, dst = Factor::unset;
  bool depth_write = true;
  bool depth_test = true;  // only the plain 2D form turns it off
  DepthTest depth = DepthTest::not_behind;
  AlphaTest alpha_test = AlphaTest::none;
  bool detail = false;
  ColourFrom colour = ColourFrom::unset;
  AlphaFrom alpha = AlphaFrom::identity;
  Wave colour_wave, alpha_wave;
  uint8_t constant[4] = {};  // ColourFrom::constant (r g b) and AlphaFrom::constant (a)
  FogFade fog_fade = FogFade::none;
  bool fog_on = false;  // drawn fogged on a material with `no_fog` (`fog on`)
  float fade_alpha = 1, fade_low = -1, fade_high = 1;  // AlphaFrom::normal_z_fade

  bool blended() const { return src != Factor::unset || dst != Factor::unset; }
};

enum class DeformKind : uint8_t {
  none,  // a word that did not read: kept (it counts toward the three) and does nothing
  wave,
  normals,
  bulge,
  move,
  projection_shadow,
  autosprite,
  autosprite2,
  text,  // `text_slot` 0..7: the text a game sets drawn along the surface
};
struct Deform {
  DeformKind kind = DeformKind::none;
  // wave: 0 along the vertex's normal; 1 along the way the entity's fire rises (straight up for a
  // map), as far as the normal faces that way and only then (flames that lick upward off what
  // burns); -1 the same vertices as far down (drips). Second generation's rules: written as a
  // negative frequency.
  int8_t along_rise = 0;
  float move[3] = {};
  Wave wave;         // wave, move; normals keeps its amplitude and frequency here
  float spread = 0;  // wave: phase per unit of x + y + z
  float bulge_width = 0, bulge_height = 0, bulge_speed = 0;
  int text_slot = 0;
};

enum class Cull : uint8_t { front, back, none };

// Whether a fog volume draws its own pass over the material's surfaces, and with which depth test.
enum class FogPass : uint8_t { none, equal, not_behind };

// The sort classes a material's `sort` is compared with; the number itself is kept, since a
// script may give any.
namespace sort_class {
inline constexpr float kPortal = 1, kSky = 2, kOpaque = 3, kDecal = 4, kSeeThrough = 5;
inline constexpr float kBanner = 6, kFog = 7, kUnderwater = 8, kBlend = 9, kAdditive = 10;
inline constexpr float kNearest = 16;
}  // namespace sort_class

// The sun a sky material names for its map: the numbers as written (the colour is not
// normalised, the angles are degrees).
struct Sun {
  bool set = false;
  float colour[3] = {};
  float intensity = 0, degrees = 0, elevation = 0;
};

// A colour and a number a material sets for the whole map: the sky's fog (`value` its density),
// the map's fog and the fog under water (`value` a far distance when `linear`, else a density).
struct FogVars {
  bool set = false;
  float colour[3] = {};
  float value = 0;
  bool linear = false;
};

// Whether a material's pictures may be stored compressed when the player's setting asks it.
enum class Compress : uint8_t { as_set, allow, never };

struct Material {
  std::string name;       // as looked up: lower case, no extension
  std::string file;       // the script that defines it; "" for a plain or the default material
  int line = 0;           // of its name in that script
  bool scripted = false;  // read from a definition, and not refused
  std::string fault;      // not empty: refused, and drawn as the default material
  std::vector<std::string> notes;  // words that were set aside, each with its place

  std::vector<Stage> stages;  // in drawing order, after the first two were joined (if they were)
  int passes = 0;             // stages counted, drawn or not; 0 is a material only fog draws
  Combine combine = Combine::none;  // how stages[0].layers[1] joins layers[0]
  std::vector<Deform> deforms;
  float sort = 0;
  Cull cull = Cull::front;
  FogPass fog_pass = FogPass::none;
  bool polygon_offset = false;
  bool entity_mergable = false;
  bool no_mipmaps = false, no_picmip = false;
  float portal_range = 0;  // AlphaFrom::portal fades to nothing at this distance
  float clamp_time = 0;    // seconds after which the material's own clock stops; 0 never
  // How fast the material's own clock runs against the one it is drawn by (1: as its script
  // has it). A game's look may hurry or slow a material that moves too slowly or too fast for it
  // (MaterialOptions::pace_of); `material_seconds` applies it with `clamp_time`.
  float pace = 1;
  // Folded to one stage lit by its vertices (MaterialOptions::vertex_light); a thing lit by the
  // light grid takes ColourFrom::diffuse_light for that stage's colour instead.
  bool vertex_lit = false;

  bool sky = false;
  std::string sky_outer, sky_inner;  // base names of the six far and the six near pictures; "" none
  float cloud_height = 0;
  float fog_colour[3] = {};
  float fog_depth = 0;  // map units at which the fog is opaque

  uint32_t surface_flags = 0;  // the 46 family's surface flags its words set
  uint32_t contents = 0;       // and its contents
  Sun sun;
  // Its faces light the map when the map is compiled: the strength (`q3map_surfacelight`; 0:
  // they light nothing), the largest piece a face is cut into for it in map units
  // (`q3map_lightsubdivide`; 0: whole), and the picture whose mean colour the light takes
  // (`q3map_lightimage`, lower case as written; "": the material's own picture).
  float surface_light = 0;
  float light_subdivide = 0;
  std::string light_image;
  // The picture an editor shows for it (`qer_editorimage`, lower case as written; ""), whose
  // mean colour the compile's light also takes when no light picture is named.
  std::string editor_image;

  // Words of the second third-family generation (MaterialRules::rtcw_single and rtcw_multi).
  bool no_fog = false;   // its stages drawn unfogged, but those with Stage::fog_on
  bool picmip2 = false;  // its pictures shrunk by the second texture-detail setting
  Compress compress = Compress::as_set;
  FogVars sky_fog, map_fog, water_fog;
  std::string sun_material;  // the material the map's sun is drawn with ("": none named)
  // The light grid's ambient and directed parts scaled by these for the map; 0: not given.
  float light_grid_ambient = 0, light_grid_directed = 0;

  bool refused() const { return !fault.empty(); }
  // The stages a renderer draws: the leading run of active ones.
  int drawn() const;
};

// The side pictures a sky's base name stands for, in the order right, back, left, front, up,
// down: "<base>_rt.tga" and so on. A side that is not in the files is the stand-in picture.
std::string sky_side(std::string_view base, int side);

struct ScriptFile {
  std::string name;  // "scripts/sky.shader"
  std::string text;
};

// A word of `surfaceparm` and the surface flags and contents it sets: a game's own numbers.
struct SurfaceWord {
  std::string_view word;  // lower case
  uint32_t surface, contents;
};
// Quake III Arena's surface words: the table a material reads when its options name none.
std::span<const SurfaceWord> q3_surface_words();

// Which game's rules read the scripts: which definition a name finds, and which words a
// definition may hold.
// - `q3`: as the file comment above says.
// - `rtcw_single` and `rtcw_multi` (Return to Castle Wolfenstein's two programs): every word of
//   the joined text is put in an index of 4096 buckets, but those a lone `{` skips (it skips one
//   more word, or a whole braced run when that word is `{`); a bucket's words are walked first
//   recorded first, then latest first; the first word equal to the name (no case) wins, and a
//   winner not followed by `{` is refused. Brace faults hide no later name. A name is found
//   as it is written, `\` and `/` apart: `a\b` by `A\B.tga`, never by `a/b`; a path the index holds
//   that no definition carries (a sky's picture) is a refused material of that name. They add the
//   general words `nofog`, `skyfogvars`, `fogvars`, `waterfogvars`, `sunshader`, `lightgridmulamb`,
//   `lightgridmuldir`, `allowcompress`, `nocompress` (and `picmip2` single player, `nomipmap`
//   multiplayer), the stage words `map16`, `map32`, `mapcomp`, `mapnocomp`, `animmapcomp`,
//   `animmapnocomp`, `fog`, `map $dlight`, `map *white`, `alphaGen normalzfade`, `tcGen
//   firerisenv`, `tcMod swap`.
enum class MaterialRules : uint8_t { q3, rtcw_single, rtcw_multi };

// What the reader asks of the game's files.
struct MaterialFiles {
  std::function<bool(std::string_view)> has_picture;  // null: every picture is there
  std::function<bool(std::string_view)> has_video;    // null: no video plays
};

struct MaterialOptions {
  bool merge_layers = true;  // join the first two stages into one of two layers when they fit
  bool merge_add = true;     // and when the fit is an add (off: only a modulate joins)
  // Detail stages (`detail`) are dropped as they are read when off.
  bool detail_stages = true;
  // Every material of more than one stage drawn as one, lit by its vertices' stored colours and
  // never by a lightmap (`vertex_collapse`): the picture that best stands for it kept, blending
  // off. Materials of one stage are left as they are.
  bool vertex_light = false;
  // A game's pace for each material read (Material::pace); null: every material at its own.
  std::function<float(const Material&)> pace_of = nullptr;
  MaterialRules rules = MaterialRules::q3;
  std::span<const SurfaceWord> surface_words = {};  // empty: q3_surface_words()
  // What `map16`/`map32` and `mapcomp`/`mapnocomp` (and their animated forms) choose by: the
  // frame's colour depth, whether the driver offers compressed pictures, the player's setting.
  int colour_bits = 32;
  bool compression_offered = false;
  int compressed_textures = 0;
};

// The material's own clock when the clock it is drawn by reads `seconds`: run at its pace, and
// stopped at its `clamp_time`.
inline float material_seconds(const Material& m, float seconds) {
  const float paced = seconds * m.pace;
  return m.clamp_time != 0 && paced >= m.clamp_time ? m.clamp_time : paced;
}

constexpr uint32_t kSkyFlag = 0x4;  // the surface flag a sky's faces carry (`surfaceparm sky`)

class MaterialBook {
 public:
  // The material a name finds: null when no script defines it (`plain_material` is next), a
  // refused one (`refused()`) when its definition did not read.
  const Material* find(std::string_view name) const;
  // A refused definition as far as it read: its general words and the whole stages before the
  // fault, finished as if the definition closed there (not `refused()`). Null when `name` finds
  // no refused definition, or one that read no stage. A skin file's material is drawn so; a
  // map's surface and a model's own material are drawn as the default material.
  const Material* find_part_read(std::string_view name) const;

  // Every definition of `under` whose name this book has none of, taken over with its notes: a
  // second game's scripts under the first's, each game's read alone.
  void fill_in(MaterialBook under);

  // Another sky over every map of the book: the far box of each sky material, and of each that is
  // only marked as sky (a plain black one), is the six pictures of base name `box` (`sky_side`),
  // with no clouds, no near box and no sun to be seen on it. What its script says of the map's
  // light stays.
  void stand_sky(std::string_view box);

  const std::vector<Material>& materials() const { return materials_; }
  int files = 0;        // scripts read
  int definitions = 0;  // names followed by a block, over every script
  int shadowed = 0;     // definitions an earlier one of the same name hides
  int unreachable = 0;  // definitions no lookup can name (a dot in the name, 64 bytes or more)
  std::vector<std::string> notes;  // about the text as a whole

 private:
  friend MaterialBook read_materials(std::span<const ScriptFile>, const MaterialFiles&,
                                     const MaterialOptions&);
  std::vector<Material> materials_;  // every definition a lookup can reach, sorted by name
  std::vector<Material> part_read_;  // the refused ones that read a stage, as far as they read
};

// Every definition in `scripts`, given in the game's listing order (the source searched first
// first; `files_in` of the content layer answers it), read and finished. More than 4096 scripts:
// the rest are not read.
MaterialBook read_materials(std::span<const ScriptFile> scripts, const MaterialFiles& files = {},
                            const MaterialOptions& options = {});

// How a name with no definition is drawn.
enum class Lit : uint8_t {
  by_light_grid,  // a model: the picture lit by the light grid
  by_vertex,      // a map surface with no lightmap: the picture times the vertex colour as stored
  flat_2d,        // the HUD and menus: vertex colour and alpha, blended, no depth test
  white,          // the picture at full light
  by_lightmap,    // a map surface: its lightmap, then the picture multiplied in
};

// The plain material of a picture: `name` as given, ".tga" added when it has no extension.
// Nothing when the picture is not in the files (the name is then drawn as the default material).
// `mipmaps` off also clamps the picture and keeps it out of the texture-detail setting.
std::optional<Material> plain_material(std::string_view name, Lit lit, bool mipmaps,
                                       const MaterialFiles& files = {},
                                       const MaterialOptions& options = {});

// What a refused or missing material is drawn as: the stand-in picture, opaque.
Material default_material();

// The file a material's picture name is read from, as a 46-family game finds one: the name
// itself when it ends `.tga`, `.jpg`, `.pcx` or `.bmp` (any case) and `exists` says the file is
// there; a `.tga` that is not, as the `.jpg` of the same name. "" when neither: a name with
// another ending, or none, is no picture. What `MaterialFiles::has_picture` is built on.
std::string picture_file(std::string_view name,
                         const std::function<bool(std::string_view)>& exists);

// The name a lookup compares: lower case, cut at the first '.'.
std::string material_key(std::string_view name);

// A material as text, every field on fixed lines: what tests, labs and the bsp tool print.
std::string material_text(const Material& m);

}  // namespace ge::bsp
