// THE VIEW-MODEL PASS (docs/rendering.md § The view model): the first-person held weapon
// (engine/viewmodel's `HeldModel`) drawn on the GPU after the world, through its own lens and in
// its own depth range, lit per pixel by the same light as `viewmodel::shade_held`, the CPU
// reference it is held to.
//
// - THE MODELS are uploaded once (`create_viewmodel`): every frame of every held model in one
//   storage buffer (kHeldVertexBytes a vertex: the position, the normal in one word), the
//   triangles, the texture coordinates or the colours, each triangle's flags (the model's own
//   muzzle flash, `HeldModel::flame`, 1; the hands holding it, `HeldModel::hand`, 2), and the skins
//   packed into one atlas, each texel's glow in its alpha. A frame writes its draws alone.
// - THE DRAW (`HeldDraw`): the model, its two frames and the share between them, its PLACEMENT
//   (`viewmodel::Placement`, the held frame into the view's) now and a frame ago (the motion the
//   TAA reads comes from there), the gun's own vertical lens, and its LIGHT: a
//   `viewmodel::Lighting` in the view's frame (the probe the game sampled at the player, the
//   lights it kept with `light_held`, the floor, the gloss), the share of the frame's sun and sky
//   it stands in (`outdoor`: the sun through the sun's shadow maps, render/shadows.hpp, at the
//   gun's place), and the frame's own LAMPS (render/lights.hpp's clusters, read at the gun's
//   pixel) when `lamps` is set. Its WARP (render/morph.hpp's MorphWarp) dissolves it in or out
//   along an axis of the held frame, as a spawn assembles the gun in the player's hands.
// - THE UNITS: the held light's 1 is a white surface lit white. On the frame's HDR target that is
//   `white_lux` on a white face (the frame's lux, as the sun's 128 000), or, at 0, the white the
//   frame's eye adapted to (`white_luminance` in wgsl/frame.wgsl), so a gun in a dim corridor is
//   seen as dim as the corridor. A lamp's candela and a held light's intensity are one light
//   when `held_candela` says so.
// - THE LENS AND THE DEPTH: the gun is projected by its own field of view (the view's when 0) at
//   the frame's aspect and jitter, and its depth is squeezed into [`held_depth_floor`, 1] of the
//   reversed-z buffer: nearer than anything of the world farther than `guard_m`, so it is never cut
//   by a wall the player stands against (the world's near plane and a player's own size keep the
//   world farther than that), and the passes after it (an effect, the fog, the TAA) find it in the
//   depth. Back faces are culled as the CPU reference culls them. A MIRRORED placement
//   (`Placement::mirror`, a left-handed player's gun) flips the lens and the view's right, so the
//   whole right-handed picture is drawn flipped and the world's light finds it where it is seen.
// - THE PASS ("viewmodel") draws into the HDR and motion targets with the frame's depth, after
//   the world and its transparent effects, before the TAA and the post pass; the HUD draws over
//   the post pass. `encode_viewmodel_resolved` draws the same into an RGBA8 target already
//   resolved as `viewmodel::resolve` does (exposure 1, the same roll-off, sRGB): the CPU
//   reference's twin, for the `gpu-viewmodel` lab and its comparison.
// - THE MATERIAL LOOK: a model whose skin has a normal or a surface picture
//   (`viewmodel::Skin::has_material`) is lit per pixel as a material: its fine normals in a frame
//   worked out at the pixel, GGX by its roughness and metalness, its occlusion on the even light
//   and on the reflections, its own light past white (the bloom's), and the room round the eye
//   reflected (`set_viewmodel_probe`). Its pictures are one texture array with mips
//   (render/material_maps.hpp) and its pipelines are cut apart from the plain ones, so a model
//   without one, or a draw with `HeldDraw::material` off, is drawn by the shader it always was.
// - THROUGH A LIQUID'S SURFACE (`HeldDraw::liquid`): a gun held half under the water a player
//   wades in goes through a second pipeline ("viewmodel.wet"), which lifts its depth in front of
//   the surface's and shows what is under the level through the water; `HeldLiquid` says more.
// - CLOAKED (`HeldDraw::cloak`): an unseen player's gun as clear, rippling glass over a copy of the
//   finished world, made and taken only in a frame that draws one ("viewmodel.cloak" pipelines).
// Every pipeline and buffer is made by `create_viewmodel`; a frame makes nothing.
//
// ge:summary The view-model pass: the held weapon on the GPU, its own lens and depth, its light
// ge:keywords render viewmodel view-model held-model first-person weapon gun pass own-lens
// ge:keywords depth-range guard reversed-z shade_held lamps clustered-lights sun-shadow outdoor
// ge:keywords white-lux held_candela held_depth_floor create_viewmodel prepare_viewmodel
// ge:keywords encode_viewmodel encode_viewmodel_resolved cpu-reference flame-hidden warp dissolve
// ge:keywords material pbr normal-map roughness metalness occlusion reflection set_viewmodel_probe
// ge:keywords liquid water wading under-water waterline held-liquid wet held-warp anchor
// ge:keywords cloak invisible invisibility see-through transparent translucent glass refraction
// ge:skill render
// ge:test tests/render_viewmodel_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/lights.hpp"
#include "render/morph.hpp"
#include "render/view.hpp"
#include "viewmodel/held.hpp"
#include "viewmodel/light.hpp"
#include "viewmodel/place.hpp"

namespace ge::render {

inline constexpr uint32_t kMaxHeldDraws = 4;  // drawn a frame (a gun, a second hand)
// A vertex a frame in the one buffer that holds every held model. A set must stay under the
// device's `maxStorageBufferBindingSize` (128 MiB on a small card and on the software adapter):
// 8.3 million vertices, its models' vertices times their frames summed.
inline constexpr uint32_t kHeldVertexBytes = 16;
inline constexpr double kHeldNearM = 0.01;  // the gun's near plane, m (the stage's)

struct HeldSettings {
  double guard_m = 0.25;  // the world nearer than this may cover the gun; farther never does
  bool resolved = false;  // also build the resolved pipeline (the reference's twin: a lab's)
};

// THE LIQUID UNDER THE EYE that a held gun dips into (a player wading): its surface and what the
// water does to light, as water::Optics has it. The colours are in the held unit. On every pixel
// whose ray crosses the surface the gun's depth becomes depth + s (1 - depth), s the surface's
// own depth there: the gun keeps its own order and the world nearer than the surface still
// covers it. Under the level, the eye over it, the gun's light is lost down to its depth (`kd`)
// and along the sight's way up through the water (`c`), the veil in its place. With the eye
// under the level too only the depth is lifted. The resolved twin never draws the liquid.
struct HeldLiquid {
  bool on = false;
  double level = 0;                       // the surface's height, m (the world's y)
  double rise_m = 0.03;                   // how far its waves may lift it over that
  float c[3] = {0.4f, 0.12f, 0.1f};       // the beam's attenuation, /m (water::Optics::c)
  float kd[3] = {0.35f, 0.08f, 0.06f};    // daylight's, by depth, /m (water::Optics::kd)
  float veil[3] = {0.02f, 0.05f, 0.06f};  // the water's own light where the gun's is lost
  // The share of the gun's light, a colour each, that comes back out through the surface (the
  // surface's own reflection and the water's colour over it)
  float through[3] = {0.6f, 0.8f, 0.86f};
  float shimmer = 0.3f;  // how strongly the ripples' light plays over what is under them (0: none)
  // The share of the surface's own picture (its glitter, the sky in it) kept over what is under it
  float surface = 0.08f;
  float bend = 0.25f;       // the share of its depth a point under the level is lifted by
  float ripple_m = 0.003f;  // how far the ripples waver what is under them, m
  float line = 0.6f;        // the waterline's brightness (0: none)
};

struct HeldDraw {
  uint32_t model = 0;
  int frame_a = 0, frame_b = 0;
  float blend = 0;                 // 0: frame_a, 1: frame_b
  viewmodel::Placement now, last;  // `last`: a frame ago (a cut: the same as now)
  double fov_y = 0;                // the gun's lens, rad (0: the placement's, then the view's)
  viewmodel::Lighting light;       // in the view's frame, the held unit
  float outdoor = 0;               // the share of the frame's sun and sky
  bool lamps = true;               // the frame's local lights (render/lights.hpp)
  double white_lux = 0;            // lx on white that the held unit's 1 is (0: the eye's white)
  bool hide_flame = true;          // leave out the model's own flash (`HeldModel::flame`)
  bool hide_hands = false;         // leave out the hands holding it (`HeldModel::hand`)
  // Light a skin that has a material (viewmodel::Skin::has_material) as one: its fine normals,
  // roughness, metalness and occlusion, reflecting the room (`set_viewmodel_probe`). False: by its
  // colour, glow and shine alone, as a skin without one always is (a classic look).
  bool material = true;
  bool smooth = false;  // its skin read between the four nearest texels (false: the texel hit)
  // The share of the gun drawn: below 1 a see-through ghost, its pixels screen-door dithered by a
  // pattern that moves frame to frame, so the frame's TAA-U averages it to a see-through gun in an
  // opaque pass (a game's preview of a weapon not yet in hand); a ghost also takes a faint cool
  // light of its own, so it reads in a dark room.
  float opacity = 1;
  // Coming into being or going out of it (render/morph.hpp's MorphWarp): its axis and span in the
  // held frame; pinch and shimmer are not drawn here. From pieces: render/assemble.hpp's
  // `assemble_held`; a gun that dips into a liquid or is cloaked gets its pieces and
  // no flakes.
  MorphWarp warp;
  HeldLiquid liquid;  // the liquid it dips into (off: none)
  // CLOAKED: how far the gun and its hands have turned to clear glass, as an unseen player's do
  // (0: not at all, the pipelines and the picture of a draw that never heard of it; 1: whole).
  // Glass is the world behind the gun, bent toward the gun's edges and by slow ripples, about a
  // quarter of the gun's own colours and most of its highlights and glow over it (so it still says
  // which gun it is), and the room mirrored in its edges. The nearest surface alone shows, and it
  // does not shimmer as `opacity` does. Between 0 and 1 the change sweeps from the arms to the
  // muzzle. `cloak_falter` 0..1: patches of the gun that show for a moment, as the power runs
  // out. viewmodel/cloak.hpp times both. The resolved twin draws the gun solid.
  float cloak = 0;
  float cloak_falter = 0;
};

// The reversed-z depth the gun's nearest point may take least: what the world at `guard_m` has
// under a near plane of `near_m` (near / guard, at most 0.9).
double held_depth_floor(double near_m, double guard_m);

// The candela a frame lamp has to light a white face as a held point light of `intensity` (the
// held unit at 1 m) does, where the held unit's 1 is `white_lux` on white: the same light in the
// renderer's units.
float held_candela(float intensity, double white_lux);
// A held point light (viewmodel/light.hpp) as a steady frame lamp of the same light.
LocalLight lamp_of(const viewmodel::PointLight& light, double white_lux);

// wgsl's HeldDraw, packed: what the shader reads of a draw (the tests read it back).
struct GpuHeldDraw {
  float now[12];   // the placement's three rows
  float last[12];  // a frame ago
  float lens[4];   // 1 / tan(x / 2), 1 / tan(y / 2), the gun's near plane (m), the depth floor
  // frame a, frame b, model, flags (1: lamps, 2: hide the flame, 4: the hands, 8: a liquid,
  // 16: the skin smooth)
  uint32_t info[4];
  float mix[4];      // the share between the frames, outdoor, white (lx; 0: the eye's), floor
  float ambient[4];  // rgb; gloss
  float direct[4];   // rgb; shininess
  float toward[4];   // view, unit; the held lights' count
  float right[4];    // the view's right in the world (camera-relative); the lens ratio
  float up[4];       // and its up; the view's shift in NDC (FrameView::shift_y)
  float forward[4];  // and its forward; 1 - the opacity
  float tone[4];  // the light's roll-off: knee, most (viewmodel::tone_held); the cloak, its falter
  float lights[viewmodel::kHeldLights][8];  // at (view, m), range; rgb, radius
  float warp[16];                           // render/wgsl/warp.wgsl's Warp
  // The liquid (HeldLiquid): its level over the eye (m; under it: below 0), its rise, the
  // ripples' reach, the view's near plane (m)
  float liquid[4];
  float liquid_c[4];        // c, /m; the share of the surface's picture kept over the gun
  float liquid_kd[4];       // kd, /m; the waterline
  float liquid_veil[4];     // the veil; the bend
  float liquid_through[4];  // the share let through, a colour each; the shimmer
  // The eye's x and z within a metre (the shimmer stays put); the model's reach along the held z, m
  float liquid_at[4];
  // The placement's set move (viewmodel::Placement::moved_m), which each vertex stays out of by its
  // anchor's share (viewmodel::HeldModel::anchor), so an arm reaches from a shoulder left in place.
  float moved[4];
  float last_moved[4];  // a frame ago
};
static_assert(sizeof(GpuHeldDraw) == 704, "match viewmodel.wgsl's HeldDraw");

// One draw packed for a frame seen through `view` on a `width` x `height` render.
GpuHeldDraw pack_held_draw(const HeldDraw& d, const FrameView& view, uint32_t width,
                           uint32_t height, double guard_m);

// A look's pipelines: the pass, a draw that dips into a liquid, the two cloaked, the reference's
// twin.
struct HeldPipelines {
  uint32_t draw = 0, wet = 0, cloak = 0, cloak_wet = 0, resolved = 0;
  uint32_t flakes = 0;  // the plain look's, for either: of a gun built from pieces
};

struct HeldModels {
  wgpu::Buffer models, vertices, attrs, indices, flags, draws;
  wgpu::Texture atlas;
  wgpu::BindGroupLayout layout;
  wgpu::BindGroup group, shadows;
  HeldPipelines plain, material;  // `material`: the plain ones where no model has one
  bool has_resolved = false, has_material = false;
  // A model each (null: no material): its pictures (render/material_maps.hpp) and its bind group.
  std::vector<wgpu::Texture> material_maps;
  std::vector<wgpu::TextureView> material_views;
  std::vector<wgpu::BindGroup> materials;
  wgpu::BindGroupLayout material_layout;
  wgpu::Sampler material_sampler;
  wgpu::Texture no_room;  // the blank cube a material reflects until a probe is set
  wgpu::TextureView no_room_view;
  HeldSettings settings;
  std::vector<uint32_t> index_counts;  // a model each
  std::vector<uint32_t> frame_counts;
  std::vector<GpuHeldDraw> staged;  // kMaxHeldDraws
  std::vector<uint32_t> staged_models;
  std::vector<uint32_t> staged_flakes;      // how many flakes a staged draw has
  std::vector<uint8_t> landable;            // a model each: it has triangles for them to land on
  std::vector<uint8_t> staged_wet;          // a draw with a liquid: the wet pipeline's
  std::vector<uint8_t> staged_material;     // a draw lit as a material
  std::vector<uint8_t> staged_cloak;        // a cloaked draw: the cloak's pipelines and group
  std::vector<std::array<float, 2>> reach;  // a model each: its least and most z (no flame), m
  // The finished world a cloaked gun shows: made by the first frame that draws one (30 MB at
  // 2560 x 1440) and copied in the frames that do.
  wgpu::Texture behind;
  wgpu::BindGroupLayout cloak_layout;
  wgpu::BindGroup cloak_group;
  bool cloaked = false;  // this frame draws one
  uint32_t drawn = 0;
  uint32_t dropped = 0;  // past kMaxHeldDraws this frame
  float depth_floor = 0.4f;
};

// Upload `models` once and build the pipelines. False when there is none or the skins do not fit
// the atlas.
bool create_viewmodel(gpu::Device& device, gpu::PipelineSet& pipelines, HeldModels& held,
                      const wgpu::BindGroupLayout& frame,
                      std::span<const viewmodel::HeldModel> models,
                      const HeldSettings& settings = {});
// The sun's shadows the gun receives (render/shadows.hpp's `SunShadows::group`); until bound, none.
void bind_viewmodel_shadows(HeldModels& held, const wgpu::BindGroup& shadows);
// The room round the eye the materials reflect (render/room_probe.hpp's cube, centred on the
// frame's eye); null: none, they reflect the light the draw stands in. Bind it once a cube is made
// or let go, not every frame.
void set_viewmodel_probe(gpu::Device& device, HeldModels& held, const wgpu::TextureView* cube);
// This frame's draws, seen through `view` on the targets' size.
void prepare_viewmodel(gpu::Device& device, HeldModels& held, std::span<const HeldDraw> draws,
                       const FrameView& view, uint32_t width, uint32_t height);
// The pass ("viewmodel"): the draws over the HDR and motion targets and into the depth. A cloaked
// draw shows the HDR target as it stands when this is called.
void encode_viewmodel(const HeldModels& held, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                      wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                      const wgpu::BindGroup& frame);
// The same resolved into `colour` (RGBA8Unorm) over `depth` (kDepthFormat), both cleared first
// ("viewmodel.resolved"); built only with `HeldSettings::resolved`.
void encode_viewmodel_resolved(const HeldModels& held, const gpu::PipelineSet& pipelines,
                               FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                               const wgpu::TextureView& colour, const wgpu::TextureView& depth,
                               uint32_t width, uint32_t height, const wgpu::BindGroup& frame);

}  // namespace ge::render
