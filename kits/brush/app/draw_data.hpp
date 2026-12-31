// THE CLASSIC MAP EXPERIMENT'S DATA (lab `gpu-classic`): a version 29 map out of a pack file made
// ready to draw on the GPU. Its textures' pixels (every mip the file stores) through the pack's
// palette into one atlas; its lightmaps into another; its surfaces as vertices with each one's
// texture rectangle and kind; its liquids' top surfaces grouped into bodies by kind and level; and
// its light entities as point lights.
//
// ge:summary The classic map experiment's data: atlases, vertices, liquid bodies, point lights
// ge:keywords lab classic bsp pack palette miptex atlas lightmap liquid-body point-light flicker
// ge:keywords surface-atlas relief normal-map height-map roughness
// ge:skill brush labs
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "brush/app/texels.hpp"
#include "brush/light_sources.hpp"
#include "brush/map.hpp"
#include "brush/map_scene.hpp"
#include "brush/pictures.hpp"
#include "brush/read.hpp"
#include "brush/rebake.hpp"

namespace ge::brush::app {

// A pack file: a directory of named files over one block of bytes.
struct Pack {
  struct Entry {
    std::string name;
    uint32_t offset = 0, size = 0;
  };
  std::vector<uint8_t> bytes;
  std::vector<Entry> files;
};
bool read_pack(const std::string& path, Pack* out, std::string* error);
// The file `name`'s bytes, empty when the pack has none of that name.
std::span<const uint8_t> pack_file(const Pack& pack, std::string_view name);

// What a surface is drawn as (the vertex's `kind`).
enum Kind : uint32_t {
  kSolid = 0,
  kSky = 1,
  kWater = 2,
  kSlime = 3,
  kLava = 4,
  kHidden = 5,
  kWarp = 6,
  kTele = 7,       // a teleporter's face (its texture named for one)
  kGlass = 8,      // a face its map draws two thirds opaque (Texture::alpha), unlit: a window
  kGlassThin = 9,  // one third opaque
  // A warped face that is no liquid's (kWarp) but that its map draws see-through
  // (Texture::alpha): warped and painted as kWarp, two thirds (or one third) opaque as kGlass.
  kWarpGlass = 10,
  kWarpGlassThin = 11,
  // A LIQUID'S FACES NO POOL COVERS: those that stand (a curtain of lava, slime behind a window, a
  // waterfall) and a moving model's (a tank that fills, a vat that drains). Draws, no vertex's
  // kind. The modern look leaves a liquid to the engine's pools, which cover the world's level tops
  // alone (kLevelLiquid), so it draws these runs in the liquid's own kind (`fall_of`).
  kWaterFall = 12,
  kSlimeFall = 13,
  kLavaFall = 14
};
inline constexpr int kKinds = 15;
// How near up (or down) a liquid's face is for a pool's top (its normal's upright part).
inline constexpr float kLevelLiquid = 0.95f;
// The liquid whose standing faces draw `k` holds; `k` itself for any other.
inline constexpr Kind fall_of(Kind k) {
  return k >= kWaterFall ? Kind(k - kWaterFall + kWater) : k;
}

// A TELEPORTER'S FACE LIT BY ITS ROOM: the brightest baked light on the floor under the points
// every kTeleLightOut units out from the face's middle, kTeleLightSteps of them, each found within
// kTeleLightReach units down (light_probe.hpp's `light_below`), packed into the face's vertices'
// style word: kTeleLitMark in the top byte, each colour's luxel byte (red low), as the lightmaps
// hold it. The modern look's field is drawn under it (bsp.wgsl's `tele_light`); a word without the
// lit mark mark is lit full.
inline constexpr float kTeleLightOut = 16;
inline constexpr int kTeleLightSteps = 8;
inline constexpr float kTeleLightReach = 512;
inline constexpr uint32_t kTeleLitMark = 0x01000000u;
// A teleporter's face whose field is a glow the room shows through (a 46 map's pad column, as its
// own material draws it), marked in the same word's top byte (bsp.wgsl's fs_over_modern).
inline constexpr uint32_t kTeleGlowMark = 0x02000000u;
// How far down such a field a corner at height `z` lies, as its vertex's second lightmap number
// carries it: -1 at the field's top, -2 at its foot (and all over a level one). The field fades
// out over the top of that way (bsp.wgsl's kTeleFadeShare), so the column has no hard rim.
inline float tele_below_top(float z, float foot, float top) {
  return top > foot ? -1 - (top - z) / (top - foot) : -2;
}
inline uint32_t tele_lit(const float rgb[3]) {
  uint32_t w = kTeleLitMark;
  for (int k = 0; k < 3; ++k) {
    const float c = rgb[k] * 255.0f + 0.5f;
    w |= uint32_t(c < 0 ? 0 : c > 255 ? 255 : c) << (8 * k);
  }
  return w;
}

// One vertex: engine metres, the texture's texels, the lightmap atlas's uv (its first style's
// layer; with none -1 -1, -2 -2 a lit map's plain face left dark, a liquid's face its map marks a
// third or two thirds opaque -1 and that opacity, a glowing teleporter field's -1 and
// `tele_below_top`), the normal, the texture's rectangle in the atlas
// (mip 0 texels: x, y, w, h), its kind, the map vertex it was made from, its place in the rebaked
// atlas (rebake.hpp; −1 when there is none), its face's light styles (four bytes, the first in the
// low byte, 255 past the last; the k-th style's lightmap is layer k of the atlas; a teleporter's
// face, which has no lightmap, carries the room's light there instead: `tele_lit`) and its
// texture's animation (`Scene::frames`: the sequence's first frame in the low 16 bits (the frame
// before it the head naming its alternate cycle), its frame count in the next 7, kAnimFlowing when
// the picture slides along the face (`Texture::flowing`), this texture's own frame in the top 8; 0
// a still texture).
struct DrawVertex {
  float pos[3];
  float st[2];
  float lm[2];
  float nrm[3];
  float rect[4];
  uint32_t kind;
  uint32_t source;
  float lm2[2];
  uint32_t styles;
  uint32_t anim;
};
static_assert(sizeof(DrawVertex) == 80);
// Whether draw `k` holds the face with corner `v`, a moving model's when `moves` (one with no pool
// of its own, Scene::model_pools): its own kind's,
// and a liquid's face no pool covers its fall's too (the classic looks draw the one, the modern
// look the other).
inline bool in_draw(const DrawVertex& v, bool moves, Kind k) {
  if (v.kind != uint32_t(fall_of(k))) return false;
  return fall_of(k) == k || moves || (v.nrm[1] < kLevelLiquid && v.nrm[1] > -kLevelLiquid);
}
// The bits the GPU's copy of a vertex's kind carries (Scene::marks) above the kind itself:
// - kKindFinish: the face's texels' alpha in `textures` is MapPicture::shine's brightness, not a
// glow;
// - kKindShines: the face shines (the material's highlight);
// - kKindReflectLit: its reflection is lit by the map's light;
// - kKindPolished: a hard face (stone, metal: not ground, wood, grass or sand, by its texture's
// name), whose floor the traced reflections polish (bsp.wgsl's `room_in_face`);
// - kKindReflectRuns: that picture is laid along the face and moves (MapPicture::reflection_runs):
// two more rows of `frames` after its rectangle say how (its repeats and its slide; its sway, the
// sway's rate and where it starts);
// - kKindBlends: that picture is mixed over the face's own (MapPicture::reflection_blends) by its
// alpha times the corner's, which each vertex carries in the top byte (kKindBlendShift); one more
// row of `frames` after its rectangle holds its repeats;
// - above kKindReflectShift: its reflection's picture's place in `frames`, plus 1 (0: none), up to
// kKindBlendFrames of them where the corner's alpha is above. One
// laid by the view has the first of those rows too, for its slide.
inline constexpr uint32_t kKindFinish = 1u << 8;
inline constexpr uint32_t kKindShines = 1u << 9;
inline constexpr uint32_t kKindReflectLit = 1u << 10;
inline constexpr uint32_t kKindPolished = 1u << 11;
inline constexpr uint32_t kKindReflectRuns = 1u << 12;
inline constexpr uint32_t kKindBlends = 1u << 13;
inline constexpr uint32_t kKindReflectShift = 14;
inline constexpr uint32_t kKindBlendShift = 24;
inline constexpr uint32_t kKindBlendFrames = (1u << (kKindBlendShift - kKindReflectShift)) - 1;
// DrawVertex::anim's flowing bit: the texture slides toward −s, kFlowWidths of its widths a
// second (kFlowWarpWidths on a warped liquid's face), each whole width seamless.
inline constexpr uint32_t kAnimFlowing = 1u << 23;
inline constexpr double kFlowWidths = 1.6, kFlowWarpWidths = 0.5;

// THE LIGHT STYLES: a map's faces name up to four styles each, numbers 0 .. 63 a game sets to a
// pattern of brightness letters played at ten a second ('a' dark, 'm' the light as baked, 'z' about
// twice it); a face's light is the sum of each style's lightmap times its style's level now.
inline constexpr int kLightStyles = 64;
inline constexpr double kStyleRate = 10;  // letters a second
// The level of `pattern` at time `t` s (1 for an empty pattern: the light as baked).
double style_level(std::string_view pattern, double t);
// The same level glided from each letter to the next (a smoothstep over the tenth of a second), so
// a flickering light wavers as a flame does rather than stepping ten times a second (r_flicker).
double style_level_glided(std::string_view pattern, double t);
// The same level blended linearly from each letter to the next across its tenth of a second.
double style_level_lerped(std::string_view pattern, double t);
// The textures' animation: frames a second (a sequence of "+0" .. "+9" textures).
inline constexpr double kFrameRate = 5;

// A liquid's top drawn by our renderer: its kind, its level (m) and its box over the plan (x0, z0,
// x1, z1, m).
struct LiquidPatch {
  Kind kind = kWater;
  double level = 0;
  double box[4] = {0, 0, 0, 0};
  double area = 0;            // m^2 of the top surfaces in it
  double centre[2] = {0, 0};  // x, z of its largest top surface's middle, m
  double largest = 0;         // that surface's area, m^2
  // How opaque its tops are drawn where the map says (the least of their textures' alpha);
  // -1 where it says nothing. A water patch whose map says 1 is opaque: mud, a dark tank.
  float alpha = -1;
  // The brush model it is of: a pool a map raises or drains (a mover, its offset added to the
  // level and the box), standing where the map was built; 0 the world's.
  int32_t model = 0;
};

// A teleporter's face as one panel: its middle (engine metres), the way it faces (unit, level),
// its width across and height (m). Faces of one panel lie within a metre and face one way.
struct Portal {
  double centre[3] = {0, 0, 0};
  double normal[3] = {0, 0, 1};
  double width = 0, height = 0;
  double area = 0;  // m^2
  // A curved one (a column, its corners' normals apart): its `normal` is only its first corner's,
  // so a view through it faces the eye (tele_view.hpp).
  bool round = false;
};

// How a light entity's brightness moves (our own functions, picked by the entity's style number).
enum class Flicker : uint8_t { steady, candle, pulse, strobe, buzz };

// The fire a light entity's model stands for, drawn as burning gas (bsp_flames.hpp): a wall
// torch; a large flame with room over it (a brazier on the floor, which burns as a bonfire under
// r_bonfires); a large flame with no such room (a lantern's cage round it, or a low roof), which
// burns bigger under r_bonfires; or a small flame, drawn as a large one's. `place_fires` tells
// the large ones apart.
enum class Fire : uint8_t { none, wall_torch, large, flame, lantern };

struct PointLight {
  double pos[3] = {0, 0, 0};  // engine metres
  double value = 300;         // the entity's brightness
  double reach = 7.5;         // m: where its light ends (value / wait map units)
  double colour[3] = {1, 1, 1};
  Flicker flicker = Flicker::steady;
  uint32_t seed = 0;       // the flicker's phase
  bool flame = false;      // a torch or a flame (warmer)
  Fire fire = Fire::none;  // the fire drawn at it (bsp_flames.hpp)
  // Where its fire's base stands, engine metres, when it is not over the light (a 46 map's flame
  // faces' foot, `flame_faces_fires`); else the base is the light's, lowered by its kind.
  bool fire_placed = false;
  // How wide and tall the flame faces it burns in place of are, map units (0: its kind's own size).
  uint8_t fire_box[2] = {0, 0};
  double fire_at[3] = {0, 0, 0};
  float sky = 0;          // the share of open sky over its fire, 0..1 (bsp_flames' place_fires)
  bool physical = false;  // `value` is a luminous intensity, cd (a glowing liquid's light)
  // A light whose source the player can see (`seen_lights`): a flame, a globe, or a lamp beside a
  // face that glows. Only such a light throws a figure's shadow (bsp_draw.hpp); a fill light (an
  // entity alone in the air, standing in for light bounced round the room) lights without one.
  bool seen = false;
  bool globe = false;  // a globe's light (brush/lights.hpp): the game draws its sprite
  // A lamp panel's light (brush/lights.hpp's panel_lights): seen, it throws the figures' shadows
  // where the map's own light comes from its panels; never baked (the panels' faces light a
  // rebake).
  bool panel = false;
  bool fitted = false;  // moved into a lamp hung for it (brush/fittings.hpp)
  // What it shines from, under the modern look's real sources (`sort_scene_lights`,
  // brush/light_sources.hpp): a lamp, the sky, a glowing pool, or nothing seen (a fill light).
  // `home` is where the map placed it; `pos` is moved to its source when the light is handed.
  LightSource source = LightSource::fill;
  double home[3] = {0, 0, 0};
  int32_t model = 0;  // the brush model it stands on (a pool that rises or drains), 0 the world
  // Its fall-off and its cone, as the entity's (brush/lights.hpp's LightEntity).
  double gain = 1;
  double soft_m = 0;
  bool spot = false;
  double dir[3] = {0, -1, 0};
  double cone_cos[2] = {-1, -1};
};
// The light's share of its brightness at time t, s.
double flicker_at(const PointLight& light, double t);

// THE PACE: how fast the fires puff and churn against a real flame's of their size
// (render/flame.hpp § THE MOTION: about 1.5 / sqrt(width) puffs a second, a wall torch's 3.4, a
// bonfire's 1.3), lower slower; a game's setting (r_fire_speed); bsp_flames.hpp's fire_flicker and
// bsp_fires.
inline constexpr double kFirePace = 1.0;
// THE POOLS' PACE: how fast a map's water moves (its swell, chop, stir and gusts) against a real
// water's (render/water.hpp's WaterDraw::pace); a game's setting (r_water_speed). Under 1: a hall's
// pool is metres across, and real waves on it read hurried at the classic rooms' scale.
inline constexpr double kPoolPace = 0.7;

struct Atlas {
  uint32_t width = 0, height = 0, mips = 1;
  std::vector<Texels> levels;  // RGBA8 a level; alpha 255 a fullbright texel
  uint32_t finer = 0;          // this many levels are finer than the map's own largest texels

  // The four bytes at a texel of the finest level, off the finest one still held
  // (free_finer_textures); `levels` holds one.
  const uint8_t* texel(uint32_t x, uint32_t y) const {
    size_t k = 0;
    while (k + 1 < levels.size() && levels[k].empty()) ++k;
    return &levels[k][(size_t(y >> k) * (width >> k) + (x >> k)) * 4];
  }
};

// The classic sky texture's colours, the means of its texels in linear light (0..1): its cloud
// layer (the left half) where it is not see-through, its back layer (the right half), and the
// share of the cloud layer that is cloud. `found` false: the map has no sky texture. `black`
// is the share of the back layer's texels (a sky box's: of every texel read) darker than
// `kSkyBlack` of white: the black between a space sky's stars, which a mean colour hides behind
// one bright planet. A thousandth: a dark smoke's texels (a few thousandths of white, the darkest
// a classic sky texture paints its night with) are not black, and keep their air.
inline constexpr double kSkyBlack = 0.001;
struct SkyColours {
  double cloud[3] = {0, 0, 0};
  double back[3] = {0, 0, 0};
  double cover = 0;
  double black = 0;
  bool found = false;
  bool box = false;  // the six pictures of a sky box, which show the sky as it is meant to look
};

struct Scene {
  std::string name;
  Map map;
  Atlas textures;  // sRGB colours, every mip the file stores
  // Where the atlas keeps the textures a second time as a 3D-card renderer uploaded them
  // (`TextureSource::box_gamma`): the row of mip 0 that copy starts at, half the atlas's height;
  // 0 with none. A texture's place there is its rectangle moved down by this.
  uint32_t box_row = 0;
  // That copy's textures are stretched to powers of two (`TextureSource::box_stretch`): a place
  // there is as large as its rectangle's sides each rounded up to one.
  bool box_stretched = false;
  // The liquids' and the sky's faces are cut on the 3D-card renderers' grid
  // (TextureSource::warp_grid).
  bool warp_grid = false;
  float warp_reach = 8;  // that ripple's most, texels (TextureSource::warp_reach)
  // THE RELIEF (TextureSource::surface): the textures' surfaces in the same places and mips as
  // `textures`, each texel the normal's x and y in tangent space (128 flat; +Y up the picture), the
  // height (255 the top) and the roughness, linear bytes; a texture with none is flat at the top
  // with a roughness of 0.75. Empty (no levels) when no texture has one.
  Atlas surface;
  // THE COVER: how solid each texel is, one byte a texel (255 solid, 0 see-through) in the same
  // places and mips as `textures`; a face is cut where its texel's cover is under a half. From a
  // full-colour picture's alpha (`MapPicture::rgba`) and a fence texture's (a name starting `{`)
  // index 255. Empty (no levels) when every texel is solid.
  Atlas cover;
  // Each texture's holes, off the cover while its pixels are held (`texture_holes`): what the
  // living light asks (LightInput::holes).
  std::vector<TextureHoles> holes;
  // THE PALETTE INDICES (the software look, bsp_draw.hpp's Options::software): each texel's index
  // in the game's palette, one byte a texel, in the same places and mips as `textures`. Empty (no
  // levels) when a texture's pixels are not the map's own indexed ones (a replaced, upscaled or
  // full-colour picture): the software look then falls back to the classic one.
  Atlas palette_indices;
  // THE COLOURMAP (`set_colormap`): kColormapRows rows of 256 colours, sRGB RGBA8, row r the
  // palette's colours at the r-th light level, 0 the brightest, then a row of the palette itself
  // (kPaletteRow: what an unlit texel shows), then the game's blend table where it has one
  // (kBlendRows rows from kBlendRow) and the palette's cells (kCellsRow); empty until a game sets
  // it.
  Atlas colormap;
  // The lightmaps, a luxel's border round each, in `light_layers` layers stacked down the atlas:
  // layer k holds every face's k-th style (a face's place the same in each).
  Atlas light;
  uint32_t light_layers = 1;
  // The animated textures' frames, each one's rectangle in the atlas (x, y, w, h), a sequence's
  // frames together in order (DrawVertex::anim): a head first (its alternate cycle's first frame
  // and count, 0 0 for none, as floats), the main frames, then the alternate's (a brush model
  // whose entity asks, Mover::alternate: a shot button's spent look).
  std::vector<std::array<float, 4>> frames;
  // How many of the atlas's texels one step of the map's own coordinates (Vertex::st) crosses on a
  // face of each texture; one a Map::textures entry, 0 where no face wears it.
  std::vector<std::array<float, 2>> st_texels;
  std::vector<DrawVertex> vertices;
  // Each vertex's marks the GPU's copy of `vertices` ORs into its kind (kKindFinish and the bits
  // beside it): where its face shines or reflects (pictures.hpp's MapPicture::shine). Empty when
  // no face does; shorter than `vertices` when the last ones do not.
  std::vector<uint32_t> marks;
  // The light a stage drawn at its full colour shows at, in the lightmaps' units: twice for each
  // bit a 46 map's light is lifted (TextureSource::light_lift), else 1.
  double full_light = 1;
  std::vector<uint32_t> indices;
  // Each map surface's run of `indices` (first, count; 0 0 a surface not drawn), for the cull.
  // Read the two apart (`run[0]`, `run[1]`), never `const auto [first, count] = face_runs[i]`: MSVC
  // 14.52 loads the copied pair as one 64-bit word and indexes `indices` with all of it.
  std::vector<std::array<uint32_t, 2>> face_runs;
  // Each brush model's run of `vertices` (first, end; 0 0 a model with nothing drawn), [0] the
  // world's: a moving model's faces are moved by their run (bsp_draw.hpp's `set_movers`).
  std::vector<std::array<uint32_t, 2>> model_vertices;
  // 1 for a model whose level liquid is a pool of `liquids`, which the modern look draws there.
  std::vector<uint8_t> model_pools;
  std::vector<LiquidPatch> liquids;
  // A byte a texture of the map, 1 when its faces are seen from both sides
  // (MapPicture::both_sides); empty when none is.
  std::vector<uint8_t> both_sides;
  std::vector<Portal> portals;  // the teleporters' panels, largest first
  // A pad teleporter with no face of its own (Quake II's `misc_teleporter`): a column of kTele
  // faces stands over each pad, drawn only while a teleporter window shows (bsp_draw's main pass),
  // kept out of `vertices` and `indices` so nothing else draws or reads it; its panel apart from
  // `portals` (round), so no light pulses there.
  std::vector<DrawVertex> column_vertices;
  std::vector<uint32_t> column_indices;
  std::vector<Portal> column_portals;
  std::vector<PointLight> lights;
  // The bright details' own small lights (brush/light_sources.hpp's accents; `sort_scene_lights`
  // fills them under r_light_accents): never shadowed, added over the map's light.
  std::vector<AccentLight> accents;
  double mins[3] = {0, 0, 0}, maxs[3] = {0, 0, 0};  // engine metres
  // Where the player starts: engine metres and a heading.
  double start[3] = {0, 0, 0};
  double start_heading = 0;
  uint32_t sky_texture = UINT32_MAX;  // the first sky texture (the classic before's)
  SkyColours sky_colours;             // that texture's colours (bsp_sky.hpp picks our sky by them)
  // THE MAP'S OWN SKY BOX (sky_box.hpp's `build_sky_box`), drawn on the sky faces where the
  // pack's sky is drawn (the classic renderer, or v2 with Options::pack_sky); empty (no levels):
  // the sky texture's two scrolling layers. Six square faces of `sky_box_face` texels in one
  // atlas three faces wide and two high, sRGB, in the engine's order: the faces seen looking
  // along +x, -x, +y, -y, +z, -z (kSkyBoxLook), each with its top edge toward kSkyBoxUp.
  // With `sky_box_flat` (`add_flat_sky`) the atlas is four faces high: the same six again under
  // them in the game's palette, which the software look reads.
  std::string sky_box_name;  // the box asked for, in lower case; empty: none was
  Atlas sky_box;
  uint32_t sky_box_face = 0;
  bool sky_box_flat = false;
  // The box's turn (sky_box.hpp's `sky_box_turn`): its axis (the map's axes) and degrees a second
  // of the level's clock; no turn by default.
  double sky_axis[3] = {0, 0, 0};
  double sky_rotate = 0;
  uint32_t counts[kKinds] = {};  // triangles of each kind
  Rebaked rebaked;               // the map's light rebaked (attach_rebake), or empty
  bool rebake_gain = false;      // `rebaked` carries the sourced bake's gain (fold_source_gain)
};

// THE PIXELS ONLY THE GPU READS once a scene's draw is made (bsp_draw.hpp's `create_bsp`): the
// relief, the cover, the palette indices and the sky box, given back to the heap. Their sizes and
// how many mips each has stay, so what asks whether a scene has one is answered as before. The
// textures and the lightmaps stay whole: the streamed pages and the map from above read them.
void free_uploaded(Scene& scene);

// THE TEXTURES' LEVELS FINER THAN THE MAP'S OWN TEXELS given back too, when no page of them is
// streamed (`BspDraw::pages`): an upscaled map's are hundreds of megabytes, and what still reads
// colours off the atlas (`Atlas::texel`) reads them as the pack painted them.
void free_finer_textures(Scene& scene);

// The sky box's six faces in their order (Scene::sky_box): the way each is looked along from
// inside, and the way its top edge points (engine axes, y up); its right edge points
// cross(up, look). The first three are the atlas's top row, the last three its bottom.
inline constexpr int kSkyBoxLook[6][3] = {{1, 0, 0},  {-1, 0, 0}, {0, 1, 0},
                                          {0, -1, 0}, {0, 0, 1},  {0, 0, -1}};
inline constexpr int kSkyBoxUp[6][3] = {{0, 1, 0}, {0, 1, 0}, {0, 0, 1},
                                        {0, 0, 1}, {0, 1, 0}, {0, 1, 0}};

// The colours of the sky the map's own box shows (Scene::sky_box), in SkyColours' terms: the
// mean of what is above the horizon (the top face and the sides' upper halves) as both layers,
// half covered; `found` false when the scene has no box. A game whose sky is its box (Quake II)
// picks its sky's look by these in place of its sky texture's.
SkyColours sky_box_colours(const Scene& scene);

// THE TEXTURE SOURCE: where a texture's pixels come from. The map's own (its miptex through the
// palette) unless `replace` is set and fills `rgba` (sRGB; alpha 255 a texel that glows) for the
// texture `name` of the map's size w x h, from its own colours `indexed` (palette indices) — a
// procedural texture picked by its likeness, or an upscaled one. `rgba` is w x h x 4 or k times
// as wide and tall, k 2, 4 or 8 (the atlas then keeps more mips and the faces sample it finer); the
// frames of an animated texture ('+' names) share one k, or all keep their own. False keeps the
// map's own.
//
// `surface`, when set, is asked for each texture `replace` filled, at that picture's size w x h:
// it fills `rgba` (w x h x 4) with the texture's relief as `Scene::surface` holds it, or returns
// false for a flat one.
//
// Both are asked for several textures at once, from several threads: what `user` points at is
// only read, or guards itself.
struct TextureSource {
  bool (*replace)(void* user, std::string_view name, uint32_t w, uint32_t h,
                  std::span<const uint8_t> indexed, std::span<const uint8_t> palette,
                  std::vector<uint8_t>* rgba) = nullptr;
  void* user = nullptr;
  bool (*surface)(void* user, std::string_view name, uint32_t w, uint32_t h,
                  std::vector<uint8_t>* rgba) = nullptr;
  // The map's pictures as the game read them (its own reader of its textures, one entry a texture
  // in the map's order, views valid through `load_scene`); null: what the file carries itself
  // (`read_map_pictures`, 29 and BSP2).
  const std::vector<MapPicture>* pictures = nullptr;
  // A lamp's texture (`Texture::lamp`: a face that lights the room, family 38) glows in its bright
  // texels (the atlas's alpha 255, as the palette's fullbright range does in 29 and BSP2).
  bool lamps = false;
  // THE 3D-CARD RENDERERS' MIPS (0: none). Over 0, the atlas also holds every texture as those
  // renderers uploaded it, under the textures themselves (`Scene::box_row`): each texel's colour
  // raised to this power over the palette's 256 steps ((c + 1) / 256 to the power, to the nearest
  // step), and each mip the mean of the four texels above it, a byte at a time, rounded down:
  // never the map's own mips, which are sharper.
  double box_gamma = 0;
  // Those cards held no texture whose sides are not powers of two: with this one is stretched
  // before its mips are made, each side to the next power of two up, a texel there the nearest of
  // the painted ones (across from the texel's middle, down from its top edge).
  bool box_stretch = false;
  // THE 3D-CARD RENDERERS' RIPPLE GRID (0: none), map units: a liquid's face is cut on it
  // (warp_grid.hpp) so the GL look can ripple the liquid at the pieces' corners alone, as those
  // renderers did; `warp_centre`: each piece fanned from a point at its middle. A 29 or BSP2 map's
  // sky is cut the same way, for its clouds were placed at the pieces' corners too. Every other
  // look draws the same face from more triangles.
  double warp_grid = 0;
  bool warp_centre = false;
  double warp_reach = 8;  // the ripple's most, texels
  // A 46 MAP'S STORED LIGHT (its lightmap pages and its vertices' colours) shifted up this many
  // bits as its game shows it, a colour past white scaled back by its largest part
  // (material_scene.hpp's `lift_light`). The atlas then reads as every family's: 255 is twice
  // the painted colour.
  int light_lift = 1;
  // THE PICTURES BRIGHTENED as they go into the atlas, an enhanced copy as the map's own
  // (material_scene.hpp's `brighten_picture`), for a game whose brightness works on its pictures;
  // 1 leaves every byte. Full-colour pictures alone, never their alpha, glow or shine.
  float picture_gamma = 1;
  // THE MOST TEXELS the atlas's textures may ask for in all (0: what a GPU takes). Past it the
  // most upscaled are halved, all of them, until the rest fits or none is larger than the map's:
  // a page in a browser has little memory. A map's own textures are never made smaller.
  uint64_t most_texels = 0;
};
// A texel of `Scene::surface` where a texture has no relief: flat, at the top, fairly rough.
inline constexpr uint8_t kFlatSurface[4] = {128, 128, 255, 191};

// THE COLOURMAP of a game drawn by software: kColormapRows rows of 256 palette indices, the
// colour each palette index takes at a light level (row 0 the brightest, about row 32 the colour as
// painted for Quake, row 63 near black). `set_colormap` resolves its rows through `palette` (768
// bytes) into `Scene::colormap`; false (and the colourmap left empty) when `rows` is shorter than
// kColormapRows * 256 or the palette than 768.
inline constexpr uint32_t kColormapRows = 64;
// The colourmap atlas's row past the light levels: the palette as it is.
inline constexpr uint32_t kPaletteRow = kColormapRows;
// THE BLEND TABLE a game's colourmap may carry after its light levels (kBlendRows more rows of 256
// indices in `rows`): row a, column b the palette index that two thirds of a's colour over a third
// of b's shows as. The software look draws a see-through face through it (bsp.wgsl's
// `soft_blend`); the atlas holds it from kBlendRow, resolved to colours like the rest.
inline constexpr uint32_t kBlendRows = 256;
inline constexpr uint32_t kBlendRow = kPaletteRow + 1;
// Past the blend table: the palette's cells, which say what index a colour is (palette_cells.hpp).
inline constexpr uint32_t kCellsRow = kBlendRow + kBlendRows;
bool set_colormap(Scene& scene, std::span<const uint8_t> rows, std::span<const uint8_t> palette);

// The map `path` in `pack` read and made ready, with `palette` (768 bytes) for its pixels.
// A 46 MAP stores no pictures and its textures are materials: hand `TextureSource::pictures`
// what `material_pictures` makes of them (brush/material_face.hpp). Its texture coordinates
// (whole textures) become texels by each picture's size; its lightmap pages go into the atlas
// once each, lifted (`TextureSource::light_lift`); a face lit by its vertices' colours gets a
// block of luxels a triangle that blends them as a vertex colour would; a face its picture
// hides, makes a window or lights full (`MapPicture`) is drawn so.
// `lit`, when not empty, is the map's coloured light, a `.lit` file's bytes (`read_lit`) found
// beside it, over the light the file carries (grey, or its own RGB lump); one that does not fit
// the map (another compile's, another family) is named in `lit_refused` and the map keeps its own.
// `read` is how the map is read (a 46 map's curves cut finer or coarser: ReadOptions::patch_error).
bool load_scene(const Pack& pack, std::string_view path, std::span<const uint8_t> palette,
                Scene* out, std::string* error, const TextureSource& source = {},
                std::span<const uint8_t> lit = {}, std::string* lit_refused = nullptr,
                const ReadOptions& read = {});

// THE SEEN LIGHTS: a light entity is a source the player can see when the game draws one at it (a
// flame, a torch, a globe) or when a face whose texture glows (kFixtureGlow of its texels or more,
// the atlas's alpha 255; the sky's faces never) comes within kFixtureM of it: the lamp's own
// fitting. Every other entity is a fill light, placed alone in the air to brighten a room the way
// light bounced off its walls would.
inline constexpr double kFixtureM = 1.0;
inline constexpr double kFixtureGlow = 0.03;
// Sets every light's `seen` (above) in `scene`; returns how many are seen.
size_t seen_lights(Scene& scene);

// THE REAL SOURCES (brush/light_sources.hpp), sorted once a map when the modern look asks:
// every light's `source` set, and with `hand` the fill lights that see a source within their reach
// moved there (`pos`; `home` keeps where the map put them); a light is `seen` when it is a lamp
// or was handed one. With `accents` the bright details' lights are made. `glows` reads each
// texture's glowing texels off the atlas (alpha 255). Returns how many lights were handed.
std::vector<TextureGlow> atlas_glows(const Scene& scene);
size_t sort_scene_lights(Scene& scene, bool hand, bool accents);

// Each texture's mean colour in linear light (rebake.hpp's albedo), from the atlas's mip 0.
std::vector<std::array<float, 3>> texture_means(const Scene& scene);
// Each texture's holes as its faces are cut (Scene::cover), at most kHolesMost texels a side; an
// empty one: it is solid. For light that goes through a fence (map_scene.hpp's LightInput).
inline constexpr uint32_t kHolesMost = 128;
std::vector<TextureHoles> texture_holes(const Scene& scene);
// The scene's light entities as a bake's lights: each with the falloff the real-time path gives it
// (bsp_draw.hpp; `strength` its Options::strength), steady, its shadow soft over 0.2 m.
std::vector<bake::Light> bake_lights(const Scene& scene, double strength = 1);
// `baked` kept with the scene and every vertex given its place in it (DrawVertex::lm2).
void attach_rebake(Scene& scene, Rebaked baked);

// The classic's heading (degrees counter-clockwise from +x, from above) as the engine's.
double heading_of(double angle_deg);

}  // namespace ge::brush::app
