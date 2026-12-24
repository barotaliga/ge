// MORPH MESHES DRAWN (docs/rendering.md § Morph meshes): a model animated by whole frames (every
// vertex has a position and a normal a frame, as vertex-animated formats store them) drawn in the
// world, any number of instances, each on its own two frames blended by its own share, in its own
// TINTS, lit by the sun and the sky or by the light a game samples where it stands.
//
// - THE MODEL (`MorphModel`): its frames, its triangles, its texture coordinates and its SKIN.
//   Every model a scene draws is uploaded once (`create_morph`): every frame of every model in
//   one storage buffer (16 bytes a vertex: `pack_morph_vertex`), the triangles and the
//   coordinates in two more, and the skins packed into one atlas (`pack_morph_atlas`), so a frame
//   writes nothing but its draws.
// - THE SKIN is a colour a texel (sRGB) and a MARK a texel: plain, GLOW (it lights itself: an
//   eye, a lamp), a HOLE (`kMarkHole`: nothing drawn there, a game's skin with alpha cut through)
//   or TINTED (`kMarkTintA` / `kMarkTintB` and a STEP 0..15 down a ramp). A tinted
//   texel takes its colour from the instance's ramp for that region at that step, so one skin
//   is drawn in any team's colours with its own shading kept: the step is how light or dark the
//   texel was painted, the ramp what colour that is. The ramps are a table of rows of
//   `kTintSteps` linear colours (`TintRamps`) the game fills: a palette's colour rows, or ramps
//   made from any colour (`ramp_from`).
// - THE DRAW (`MorphDraw`): the model, where it stands and how it is turned and scaled, its
//   two frames and the share between them (a frame drawn between two of the model's at any
//   rate: the frames are 10 a second, the picture 60 or more), the same of the LAST frame (its
//   motion for TAA comes from there, so a limb swinging between frames carries its own motion),
//   its two tints, how it is lit, and whether the skin is read SHARP (each texel a square, the
//   classic look) or SMOOTH (bilinear between the texels after each is resolved to its colour,
//   so a tinted texel never bleeds the wrong ramp into its neighbour).
// - THE LIGHT: `outdoor` (0..1) of the frame's sun and sky (render/wgsl/frame.wgsl's), plus the
//   draw's own AMBIENT and a SHADE from one direction: what a game samples from its world where
//   the model stands (an indoor map's light at the model's feet), so a figure in a dark corridor
//   is dark; in the sun's units, or in the scene's white (`light_in_white`), as a lightmap is.
//   Glowing texels add their own colour times `glow`, whatever the light.
// - THE WARP (`MorphWarp`, render/wgsl/warp.wgsl, shared with the view-model pass): a draw coming
//   into being or going out of it (a spawn, a teleport's arrival or departure) as one share,
//   `shown`, 1 whole and 0 gone. A fragment is drawn where a FIELD over the figure lies under the
//   share: value noise fixed to the model's own frame (so the pattern stays on the body as it
//   turns) plus the point's place along a sweep AXIS (the far end first in, the near end first
//   out). The band at the cut turns to ASH (the surface's light, greyed and tinted), so the figure
//   crumbles; a game throws its flakes where the cut passes (`warp_field` on the CPU says where).
//   Knobs for other looks: its EDGE burning in a light of its own, a PINCH into a column stretched
//   up, a SHIMMER of bands that climb it. The fragments it touches are marked reactive, so TAA
//   does not trail the cut.
// - THE BURN (`MorphBurn`, render/body_burn.hpp's skin): CHARRED blackens it in noise patches fixed
//   to the model that spread as the char grows; EMBERS glow in the char's cracks while it is hot;
//   ETCHED bleaches and pits it (an acid). All three 0: the shader skips it.
// - THE BLOOD (`MorphBlood`): wounds as soaked patches with blood run down from them, fixed to the
//   model's rest frame (frame 0), darkening as they dry. No wound: the shader skips it.
// - THE SHADOW (`MorphDraw::flat`): a copy squashed flat onto the floor, black (a blob-shadow).
// - ITS OWN SHADOW (`MorphDraw::self_shadow`): its parts shadow each other from `shade_dir`, by a
//   depth tile of the figure from that light (`encode_morph_shadows`; docs/rendering.md).
// - THE MATERIAL (`MorphSkin::has_material`): lit as the held weapon is (render/viewmodel.hpp).
// - THE PASS: after the opaque world, depth tested and written, back faces culled, one draw each.
// ge:summary Morph meshes drawn: vertex-animated models, frames blended on the GPU, tinted skins
// ge:keywords burn charred embers etched morph_burn scorch-skin blood morph_blood morph_wound
// ge:keywords wound_cover wound-stain blood-run soaked bloodied hole cut-out alpha see-through
// ge:keywords render morph vertex-animation frames blend interpolation skin atlas tint team-colours
// ge:keywords player-colours ramp glow fullbright sharp smooth nearest mark-hole warp morph-warp
// ge:keywords dissolve materialize dematerialize spawn teleport fade-in fade-out warp_vertex
// ge:keywords warp_field warp_cut pack_warp ash dust crumble burning-edge shimmer pinch worn-skin
// ge:keywords create_morph prepare_morph encode_morph pose_morph morph_texel lazy-skin
// ge:keywords pack_morph_atlas pack_morph_models skin-slots set_morph_slot material set_morph_probe
// ge:skill render
// ge:test tests/render_morph_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <span>
#include <vector>

#include "assets/image.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/view.hpp"

namespace ge::render {

inline constexpr uint32_t kTintSteps = 16;       // a ramp's colours
inline constexpr uint32_t kMaxMorphDraws = 256;  // drawn a frame
// The atlas's width and its tallest height: a mission pack's models over the base game's fill more
// than 2048 square (only the height used is allocated).
inline constexpr uint32_t kMorphAtlasSize = 4096;
// THE SLOTS: skins written while the scene runs (a player's own picture, read the first time it
// is worn), each kMorphSlotSize square in a layer of their own, stretched over the coordinates of
// the model that wears it (`MorphDraw::slot`).
inline constexpr uint32_t kMorphSlotSize = 512;
// ITS OWN SHADOW's atlas (`MorphDraw::self_shadow`): tiles of kSelfShadowTile texels a side,
// kSelfShadowAcross a row, so kMaxSelfShadows figures a frame (a figure is 2 m: 1.6 cm a texel).
inline constexpr uint32_t kSelfShadowTile = 128;
inline constexpr uint32_t kSelfShadowAcross = 8;
inline constexpr uint32_t kMaxSelfShadows = kSelfShadowAcross * kSelfShadowAcross;

// A skin texel's mark.
inline constexpr uint8_t kMarkPlain = 0;
inline constexpr uint8_t kMarkGlow = 1;
inline constexpr uint8_t kMarkHole = 2;      // nothing drawn: the skin's alpha cut through
inline constexpr uint8_t kMarkTintA = 0x40;  // | the step, 0..15
inline constexpr uint8_t kMarkTintB = 0x80;  // | the step

struct MorphSkin {
  uint32_t width = 0, height = 0;
  std::vector<uint8_t> rgba;   // sRGB, four a texel, rows from the top (a's ignored)
  std::vector<uint8_t> marks;  // one a texel (empty: all plain)
  // THE MATERIAL, for a skin that has one (any of `normal` and `surface`): viewmodel::Skin's
  // pictures, the same way (the normal's red along u and green up the picture; the surface's red
  // the occlusion, green the roughness, blue the metalness; the emissive sRGB, times
  // `emissive_rgb` and the draw's `glow`). With no emissive picture a glowing texel lights itself
  // by its colour. A hole stays a hole; a tint is not read.
  assets::Image normal = {}, surface = {}, emissive = {};
  float emissive_rgb[3] = {1, 1, 1};
  float rough = 0.5f, metal = 0;  // where there is no `surface` picture
  // How much of the room it reflects, 0..1. A picture painted with its own shine and shade greys
  // under the room's even light: at 0 it keeps its bumps without it, and each lamp's highlight goes
  // by the paint, a dark part gleaming little.
  float reflects = 1;
  bool has_material() const { return !normal.rgba.empty() || !surface.rgba.empty(); }
};

struct MorphModel {
  std::vector<std::vector<float>> positions;  // a frame each: xyz a vertex, the model's frame
  std::vector<std::vector<float>> normals;    // a frame each: xyz a vertex, unit
  std::vector<float> uv;                      // two a vertex: u right, v down, 0..1
  std::vector<uint32_t> indices;              // three a triangle, fronts by the engine's rule
  MorphSkin skin;
  uint32_t vertex_count() const {
    return positions.empty() ? 0 : static_cast<uint32_t>(positions[0].size() / 3);
  }
};

// Rows of kTintSteps linear colours, rgb a colour.
struct TintRamps {
  std::vector<float> rgb;
  uint32_t rows() const { return static_cast<uint32_t>(rgb.size() / (3 * size_t{kTintSteps})); }
};

// A ramp of `colour` (linear): from near black through the colour to a pale tint of it, step 0
// the lightest (as a painted ramp runs), appended to `ramps`; returns its row.
uint32_t ramp_from(TintRamps& ramps, const float colour[3]);

// One instance's pose at one moment.
struct MorphPose {
  double position[3] = {0, 0, 0};    // world, m
  float rotation[4] = {0, 0, 0, 1};  // x, y, z, w: the model's frame to the world's
  float scale = 1;
  uint32_t frame_a = 0, frame_b = 0;
  float blend = 0;  // 0: frame_a, 1: frame_b
};

// A draw coming into being or going out of it (a spawn, a teleport): `shown` 1 is the plain draw.
struct MorphWarp {
  float shown = 1;  // 0: gone, 1: whole
  // The sweep: the world way (unit) along which the far end comes in first and the near end goes
  // out first, and the span along it (m from the draw's position) the figure fills.
  float axis[3] = {0, 1, 0};
  float low = -1, high = 1;
  float ash[3] = {0.3f, 0.27f, 0.24f};  // the band at the cut: its light greyed, times this
  float edge[3] = {0, 0, 0};            // the band's own light, linear, over the scene's white
  float pinch = 0;    // 0..1: drawn into a column round the upright line, stretched up from `low`
  float shimmer = 0;  // 0..1: bands that climb it (pinch and shimmer read the axis as up)
  float seed = 0;     // the noise's offset: two figures differ
  // Over 0: BUILT FROM PIECES (render/assemble.hpp, which fills all of this): irregular chips in
  // place of the noise, glowing in `edge` as they land, the rest seen as sparse specks, and flakes
  // of `ash` flying in, this share of them (0..1).
  float flakes = 0;
  float chips = 34;  // how many of its chips stand along the span, whole
};
inline constexpr float kWarpEdge = 0.08f;   // the band at the cut, a share of the field's 0..1
inline constexpr float kPieceEdge = 0.25f;  // the same for one built from pieces

// A figure's burns, each 0..1 (render/body_burn.hpp's BurnSkin). `embers`: how much it is still
// burning: the glow in a charred skin's cracks, or on one that is only etched the acid still wet.
struct MorphBurn {
  float charred = 0, embers = 0, etched = 0;
  float seed = 0;  // the patches' offset, 0..1
};

// A figure's BLOOD (docs/rendering.md § Morph meshes): up to kMorphWounds wounds, each a soaked
// patch round where it struck and a run of blood down from it, placed in the model's REST frame
// (its frame 0) so the stain rides the skin as the figure animates. Down is the rest frame's -y.
inline constexpr uint32_t kMorphWounds = 6;
struct MorphWound {
  float at[3] = {0, 0, 0};  // the wound in the rest frame times the draw's scale, m
  float size = 0;           // the soaked patch's radius, m (0: no wound)
  float run = 0;            // how far the blood has run down from it, m
  float wet = 1;            // 1 fresh, 0 dried (darker, browner)
  float seed = 0;           // its noise's offset, 0..1
};
struct MorphBlood {
  MorphWound wounds[kMorphWounds];
};
// How much of the skin at `rest` (rest frame times scale, m) the wound `w` covers, 0..1: the CPU
// twin of morph.wgsl's `wound_cover`.
float wound_cover(const MorphWound& w, const float rest[3]);

inline constexpr uint32_t kOwnSkin = ~0u, kNoSlot = ~0u, kNoMaterial = ~0u;

struct MorphDraw {
  uint32_t model = 0;
  MorphPose now, last;        // `last`: where it was the frame before (a cut: the same as now)
  uint32_t tint[2] = {0, 0};  // ramp rows for the A and B regions
  float outdoor = 1;          // the share of the frame's sun and sky
  float ambient[3] = {0, 0, 0};
  float shade[3] = {0, 0, 0};      // light from `shade_dir`, the same units as ambient
  float shade_dir[3] = {0, 1, 0};  // toward the light, world, unit
  // A face turned away from `shade_dir` loses this share of `shade` times how far it is turned (0:
  // it keeps `ambient` alone; 0.3: a face turned straight away gets ambient less 0.3 shade).
  float shade_back = 0;
  float glow = 1;      // a glowing texel's light over the white of the scene
  bool smooth = true;  // bilinear (modern) or sharp (classic)
  // `ambient` and `shade` in the scene's WHITE (1: lights a white face as white as the white the
  // eye is adapted to, as a baked lightmap's 1 does) rather than in the sun's units: what a game
  // whose light is a map's lightmaps samples under a model.
  bool light_in_white = false;
  // How much of it shows: 1 solid; 0 or less: not drawn; between, see-through as the pass's
  // `Morph::see_through` says (a moving dither the temporal resolve blends, or a true blend).
  float alpha = 1;
  MorphWarp warp;
  MorphBurn burn;
  MorphBlood blood;
  // The skin it wears: another model's (a player's own picture on a shared figure, uploaded as a
  // SKIN-ONLY model: a `MorphModel` with a skin and no frames), laid over its own coordinates;
  // `kOwnSkin` (or any index past the models): its own.
  uint32_t skin = kOwnSkin;
  // A slot it wears instead (`set_morph_slot`), over `skin`; kNoSlot: none.
  uint32_t slot = kNoSlot;
  // Lit as the material the skin it wears says it is, where that skin has one (off: by its colour
  // alone, as a classic look draws it). A worn slot, a shell and a shadow never are.
  bool material = true;
  // A SHELL (`shell_push` over 0): the model untextured, each point pushed this far out along its
  // normal (m), one flat colour `shell` (linear 0..1, in the scene's white) that no light changes;
  // drawn over a plain copy of the same model, usually see-through (`alpha`).
  float shell_push = 0;
  float shell[3] = {0, 0, 0};
  // A SHADOW (`flat` set): the model squashed flat onto a level floor at height `flat_y` (world,
  // m), each point moved across by `flat_lean` (x, z) for each m it stood above the floor, drawn in
  // the shell's one flat colour `shell` (black for a shadow) and see-through by `alpha`. Its pose,
  // warp and motion are the plain draw's.
  bool flat = false;
  float flat_y = 0;
  float flat_lean[2] = {0, 0};
  // A LEVEL CUT (`cut` set): every part of it above the height `cut_y` (world, m) left undrawn, as
  // a player's own figure under a first-person eye is drawn without its head and neck
  // (camera/own_body.hpp). A shadow (`flat`) cuts by the heights its points stood at before they
  // were laid on the floor. Each draw cuts only by its own: a figure's shadow or shell drawn
  // beside it keeps its head unless its own draw says too.
  bool cut = false;
  float cut_y = 0;
  // ITS OWN SHADOW (0..1, render/morph.hpp's header): the share of the shade's lit side a part
  // loses where another part of the same figure stands between it and `shade_dir`. 0: none.
  float self_shadow = 0;
  // Under the living light (render/morph_living.hpp): which of the figures handed to
  // prepare_relight this draw is part of; it is lit and casts as that figure. -1: none.
  int32_t figure = -1;
};

// Where each model's skin sits in the atlas, texels.
struct AtlasRect {
  uint32_t x = 0, y = 0, w = 0, h = 0;
};
// Shelf-pack the skins (tallest first) into a kMorphAtlasSize square with a texel of gap. False
// when they do not fit.
bool pack_morph_atlas(std::span<const MorphModel> models, std::vector<AtlasRect>& rects);

// What `create_morph` uploads of `models`, each part at its own place so they are written side by
// side: the vertices (pack_morph_vertex, frame after frame), the coordinates, the triangles and the
// atlas (a skin's colour, its marks in alpha) at `rects`.
struct MorphPacked {
  struct First {
    uint32_t vertex, index, uv;  // a model's first of each
  };
  std::vector<First> first;
  std::unique_ptr<uint32_t[]> vertices;
  size_t vertex_words = 0;
  std::vector<float> uvs;
  std::vector<uint32_t> indices;
  // kMorphAtlasSize texels a row, atlas_h rows, 0 between the skins: from calloc, whose pages are
  // zero without being written, so only a skin's own thread touches them.
  struct Free {
    void operator()(uint8_t* p) const { std::free(p); }
  };
  std::unique_ptr<uint8_t[], Free> atlas;
  size_t atlas_bytes() const { return size_t{kMorphAtlasSize} * atlas_h * 4; }
  uint32_t atlas_h = 1;
};
// The same bytes for any `workers`.
MorphPacked pack_morph_models(std::span<const MorphModel> models, std::span<const AtlasRect> rects,
                              size_t workers);

// The CPU twins. Frames `a` and `b` of `model` blended by `t`: positions and renormalised normals.
void pose_morph(const MorphModel& model, uint32_t a, uint32_t b, float t,
                std::vector<float>& positions, std::vector<float>& normals);
// A unit normal folded onto the octahedron and kept as two snorm16 in one word (x in the low
// half, as WGSL's pack2x16snorm lays them), and the word unfolded again (unit, within 1e-4 of the
// normal it came from). The shader's unfold is morph.wgsl's `unfold_normal`.
uint32_t fold_normal(const float n[3]);
void unfold_normal(uint32_t word, float n[3]);
// One vertex as the vertex buffer holds it: the position's float bits, then the folded normal.
void pack_morph_vertex(const float position[3], const float normal[3], uint32_t out[4]);

// Texel (x, y) of `skin` as drawn: linear rgb, and 1 in `glow` when it lights itself.
void morph_texel(const MorphSkin& skin, const TintRamps& ramps, const uint32_t tint[2], uint32_t x,
                 uint32_t y, float rgb[3], float* glow);

// The warp's move of one point: `v` the point's offset from the draw's position (world axes, m),
// at `time_s` (the frame's clock: the shimmer's phase), into `out`. `shown` 1 leaves it.
void warp_vertex(const MorphWarp& w, float time_s, const float v[3], float out[3]);
// The share at which a point appears: `local` its place in the model's own frame times the scale
// (m), `along` its offset from the draw's position along `w.axis` (m). Drawn while under
// `shown * (1 + kWarpEdge)` (kPieceEdge from pieces).
float warp_field(const MorphWarp& w, const float local[3], float along);
// Whether that point is drawn under `w`, and its burn 0..1 in `edge` (1 at the cut). The specks
// of what is not built yet are not counted as drawn.
bool warp_cut(const MorphWarp& w, const float local[3], float along, float* edge);
// The warp as the shaders read it (render/wgsl/warp.wgsl's Warp): four vec4.
void pack_warp(const MorphWarp& w, float out[16]);

// How a see-through draw (MorphDraw::alpha under 1) is drawn.
enum class MorphSeeThrough : uint8_t {
  // A share of its pixels left out by a 4x4 ordered pattern that moves every frame: no sorting,
  // it keeps its depth and motion, and a temporal resolve averages it into a see-through look.
  // Shows as a moving screen door where no temporal resolve runs.
  dither,
  // Blended over what is behind it by its alpha: drawn after the solid draws, farthest first,
  // writing no depth and no motion. For a look with no temporal resolve.
  blend,
  // `blend` with the alpha in three steps, as an 8-bit look's two translucency tables give:
  // over 2/3 solid, over 1/3 two thirds, else one third.
  thirds,
};
// The alpha a see-through draw is blended at under `mode` (1: drawn solid; 0: not drawn);
// `dither` blends nothing (1 for any draw that is drawn).
float morph_blend_alpha(MorphSeeThrough mode, float alpha);

// The deal of the self-shadow tiles (prepare_morph's): of `draws`, those that ask (`self_shadow`
// over 0, some `shade`, drawn solid under `mode`: a blended draw, a shell or a shadow asks for
// none), nearest the eye first, the first kMaxSelfShadows; `tiles[i]` is draw i's tile, or -1.
void deal_self_shadows(std::span<const MorphDraw> draws, const double eye[3], MorphSeeThrough mode,
                       std::vector<int32_t>& tiles);

struct Morph {
  // How this frame's see-through draws are drawn (the game sets it by its look before
  // `prepare_morph`).
  MorphSeeThrough see_through = MorphSeeThrough::dither;
  wgpu::Buffer models, vertices, uvs, indices, draws, ramps;
  wgpu::Texture atlas, slots;
  uint32_t slot_count = 0;
  wgpu::BindGroupLayout layout;
  wgpu::BindGroup group;
  uint32_t p_draw = 0, p_blend = 0;
  uint32_t p_flakes = 0;                // the flakes of a draw built from pieces
  std::vector<uint32_t> staged_flakes;  // how many a staged draw has
  std::vector<uint8_t> landable;        // a model each: it has triangles for flakes to land on
  // THE MATERIAL LOOK, made when a skin has one: each such skin's pictures and what a draw wearing
  // it binds, its own two pipelines (the plain ones draw every other skin as they always have),
  // and the skin each staged draw is lit by (kNoMaterial: none).
  std::vector<wgpu::Texture> material_maps;
  std::vector<wgpu::TextureView> material_views;
  std::vector<wgpu::BindGroup> materials;  // a model each; null: no material
  wgpu::BindGroupLayout material_layout;
  wgpu::Sampler material_sampler;
  wgpu::Texture no_room;
  wgpu::TextureView no_room_view;
  uint32_t p_material = 0, p_material_blend = 0;
  std::vector<uint32_t> staged_material;
  std::vector<uint32_t> index_counts;  // a model each
  std::vector<uint8_t> staged;         // kMaxMorphDraws GpuDraws
  std::vector<uint32_t> staged_models;
  std::vector<int32_t> staged_figures;  // MorphDraw::figure, a staged draw each
  std::vector<uint64_t> blended;        // this frame's blended draws: distance's bits << 32 | index
  // ITS OWN SHADOW: the depth atlas, the pass's group (the buffers alone: the atlas is the pass's
  // target), its pipeline, every model's bounding sphere over all its frames (centre xyz, radius,
  // the model's frame), and this frame's tiles: the staged draw each tile draws.
  wgpu::Texture self_atlas;
  wgpu::TextureView self_view;
  wgpu::BindGroupLayout self_layout;
  wgpu::BindGroup self_group;
  uint32_t p_self = 0;
  std::vector<float> bounds;
  std::vector<int32_t> self_dealt;   // this frame's deal, a draw handed in each
  std::vector<uint32_t> self_tiles;  // this frame's: the staged draw tile k draws
  uint32_t drawn = 0;
  uint32_t solid = 0;    // of `drawn`, the first ones, drawn solid; the rest blended
  uint32_t dropped = 0;  // past kMaxMorphDraws this frame
};

// Upload `models` and `ramps` (at least one row) once. False when the skins do not fit the atlas,
// or when the vertices or the triangles of every model together pass the device's largest storage
// binding (`maxStorageBufferBindingSize`; said on the error channel): the models are not drawn.
// `slot_count` slots are made for skins worn later (none: one unused).
bool create_morph(gpu::Device& device, gpu::PipelineSet& pipelines, Morph& morph,
                  const wgpu::BindGroupLayout& frame, std::span<const MorphModel> models,
                  const TintRamps& ramps, uint32_t slot_count = 0);
// The two pipelines that draw morph meshes with `module`'s vs_main and fs_main: solid
// ("<label>.draw") and blended over what is behind ("<label>.blend").
void add_morph_draws(gpu::Device& device, gpu::PipelineSet& pipelines, std::string_view label,
                     const wgpu::ShaderModule& module, const wgpu::PipelineLayout& layout,
                     uint32_t* solid, uint32_t* blend);
// The pipeline that draws `module`'s flakes (vs_flake, fs_flake): both faces, over the same
// targets.
uint32_t add_flakes(gpu::Device& device, gpu::PipelineSet& pipelines, const char* label,
                    const wgpu::ShaderModule& module, const wgpu::PipelineLayout& layout);
// The flakes of this frame's draws into the pass draw_morph's groups are bound in.
void draw_morph_flakes(const Morph& morph, const wgpu::RenderPipeline& pipeline, FrameRecorder& rec,
                       wgpu::RenderPassEncoder& pass);
// Writes `skin` into slot `slot`, stretched to the slot by the nearest texel (each keeps its mark).
// False for a slot past the count or an empty skin.
bool set_morph_slot(gpu::Device& device, Morph& morph, uint32_t slot, const MorphSkin& skin);
// The room the materials reflect: a cube made `soft` (render/room_probe.hpp), or null for none. A
// draw into one of that cube's own faces needs `MorphDraw::material` off: no pass reads the cube it
// draws into.
void set_morph_probe(gpu::Device& device, Morph& morph, const wgpu::TextureView* cube);
// The CPU twin of the stretch: `skin` as the slot holds it, RGBA with the mark in alpha.
std::vector<uint8_t> slot_texels(const MorphSkin& skin);
// This frame's draws, relative to `view`'s eye.
void prepare_morph(gpu::Device& device, Morph& morph, std::span<const MorphDraw> draws,
                   const FrameView& view);
// The self-shadow tiles of this frame's draws (MorphDraw::self_shadow), before the draws that read
// them: one depth pass, "morph.shadows", none when no draw asks.
void encode_morph_shadows(const Morph& morph, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                          wgpu::CommandEncoder& encoder, const wgpu::BindGroup& frame);
// The draws over the targets (after the opaque world, before the sky), their self-shadow tiles
// drawn first (encode_morph_shadows).
void encode_morph(const Morph& morph, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                  wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                  const wgpu::BindGroup& frame);
// The same draws into a pass the game opened over the frame's targets (open_over_pass, depth
// written), shared with other kinds' draws; nothing when there is nothing to draw. Their
// self-shadow tiles are drawn before that pass opens (encode_morph_shadows).
void draw_morph(const Morph& morph, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                wgpu::RenderPassEncoder& pass, const wgpu::BindGroup& frame);

}  // namespace ge::render
