// THE CLOUD IN THE PICTURE: the layers of `FrameView::clouds` (render/view.hpp's `Clouds`)
// marched through and laid over the frame, and the shadow each casts, each place its own share
// of the sun.
//
// - THE COLUMN: where a layer stands is one tileable noise, a 64^3 texture made here on the CPU
// (its
//   bytes the same on every machine), read flat at the cell's scale, the third axis its age: where
//   it passes the cut its cover sets (`cloud_cut`, the noise's own quantile, so the cover is a true
//   share of the sky) a column stands, full within kColumnRamp past it; with PATCHES a read at four
//   times the cell must pass its middle too, so the cells gather into islands. The picture and
//   the shadow read the same columns.
// - THE WIND carries each layer along its heading (the drift, kept within the noise's tile in
//   double) and its shape changes as it goes (the age).
// - THE SHADOW on the ground (`frame.wgsl`'s `cloud_shadow`, which every lit surface's
//   `sun_light` reads): each layer's column where the beam toward the key light crosses its
//   middle, taken off the light as exp(-column * the layer's shadow depth).
// - THE PICTURE is the clouds' domes (render/cloud_dome.cpp): each layer marched now and then into
//   a map of every direction, what it does with light and not its colour, and every frame lit by
//   that frame's sun, moon and sky. THE PASSES, after the sky: "clouds.march" (the domes' next
//   rows), "clouds.lit" (every pixel's cloud, at half the picture's size) and "clouds" (laid over
//   the HDR target premultiplied: its light added, what is behind kept by what it lets through).
//   With no layer all three run empty.
//
// ge:summary The clouds: layers, columns, wind, their shadow, and the passes that draw them
// ge:keywords render clouds cloud-layer heap sheet cumulus cirrus raymarch cloud-shadow
// ge:keywords billows worley cellular-noise cauliflower anvil patches halo diffusion corona
// ge:keywords aureole diffraction airy bessel moon-glow
// ge:keywords cloud-noise value-noise fbm cover cut quantile powder beer drift cloud_rows
// ge:keywords cloud_cut cloud_column cloud_thickness cloud_cast optical-depth thickness
// ge:keywords encode_clouds half-resolution upsample depth-aware-upsample cloud-dome key-frames
// ge:skill render
// ge:test tests/render_clouds_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/view.hpp"

namespace ge::render {

struct Sky;

// How far past the cut the noise climbs to a full column (0..1 of the noise).
inline constexpr double kColumnRamp = 0.3;
// The noise's edge in texels, and its base lattice's cells across the tile.
inline constexpr int kCloudNoiseSize = 64;
inline constexpr int kCloudTileCells = 8;
// A WARPED layer (CloudLayer::warp) repeats only every this many tiles: its warp's coarse read
// and its islands' read are at sevenths of the tile's scale, and its drift wraps at this period.
inline constexpr double kWarpTiles = 7;

// The noise, x fastest then y then z, 0..255: made once, the same bytes everywhere.
const std::vector<uint8_t>& cloud_noise();
// The billows beside it (the texture's second channel): cellular noise, 1 at each cell's point
// falling to the boundaries between, at 4, 8 and 16 cells across the tile.
const std::vector<uint8_t>& cloud_detail();
// The noise's value (0..1) at a point of its tile (0..1 a side), trilinear and wrapped, as the
// GPU samples it.
double cloud_noise_at(double x, double y, double z);
// The noise's cut a layer of `cover` stands where it passes (its quantile).
double cloud_cut(double cover);
// How full a layer's column is (0..1) over the world point (x, z): the shader's `column`.
double cloud_column(const CloudLayer& layer, double x, double z);
// How thick it is there (the shader's `cloud_thickness`): the share of a full cell's extinction
// the layer holds over (x, z) where its column is `c`, `thin` .. 1.
double cloud_thickness(const CloudLayer& layer, double x, double z, double c);
// The column times its thickness: the share of the shadow's optical depth (`shadow_tau`) the
// layer takes off the key light over (x, z) (the shader's `cloud_cast`).
double cloud_cast(const CloudLayer& layer, double x, double z);

// The frame block's rows for `clouds` (FrameUniforms::cloud_info and clouds).
void cloud_rows(const Clouds& clouds, float info[4], float rows[][4]);

// The noise as a texture with its wrapping sampler (bound in the frame's group 0).
struct CloudNoise {
  wgpu::Texture texture;
  wgpu::TextureView view;
  wgpu::Sampler sampler;
  // Whether the texels are in: false only for one made with `fill_now` false until
  // `fill_cloud_noise` writes them (the texture reads 0 until then; its view never changes, so
  // the groups made over it stay good).
  bool filled = true;
  wgpu::Queue queue;  // where `fill_cloud_noise` writes them
};
// `fill_now` false makes the texture empty, for a game that would rather not wait for the bake
// (render/bakes.hpp) while it loads: `fill_cloud_noise` fills it later.
CloudNoise create_cloud_noise(gpu::Device& device, bool fill_now = true);
// Writes the noise into a texture made empty, once: at once when `wait` (making the noise here if
// no bake made it), else only when the bake thread has made it. True when the texels are in.
bool fill_cloud_noise(CloudNoise& noise, bool wait);

// A KEY: the sky's cloud as it stood at one moment, marched into the domes from where the eye was,
// toward the light that was up.
struct CloudKey {
  bool set = false;
  double time_s = 0;
  double eye[3] = {0, 0, 0};
  double light[3] = {0, 1, 0};
  bool moon = false;  // lit by the moon, not the sun
  Clouds clouds{};
};
// The keys kept: the two the picture lies between, and the one being made.
inline constexpr int kCloudKeys = 3;
// How long a key takes to make, and to take over from the one before it, s of the view's clock.
inline constexpr double kKeySeconds = 3.0;
// THE SKY OUT OF VIEW. A game draws no cloud while no sky shows, so the clock may step seconds
// between two calls. The keys that stand are carried over the gap while the newest is at most
// kKeyLasts old, and the next one is made at the frame's own pace, as if a gap were a frame of
// kFrameMost, s: a whole key at once is tens of milliseconds on a fast GPU, a hitch each time the
// sky came back into view.
inline constexpr double kKeyLasts = 60.0;
inline constexpr double kFrameMost = 0.25;
// `encode_clouds_ahead` makes a key once the newest is this old, s, over this many frames.
inline constexpr double kKeyRenew = 30.0;
inline constexpr uint32_t kAheadFrames = 96;
// How near a layer (m over or under it) the eye is in it: marched straight, not from its dome.
inline constexpr double kInsideMargin = 60;
struct CloudKeys {
  CloudKey older, newer, making;
  int older_slot = 0, newer_slot = 0, slot = 0;
  uint32_t made = 0;   // of `making`: its groups of rows done
  double owed = 0;     // groups of rows the clock has asked for and no frame has marched
  double shown_s = 0;  // when `newer` was done
  double last_s = 0;   // the last frame's clock
};

struct CloudPass {
  gpu::Device* device = nullptr;
  wgpu::BindGroupLayout shapes_layout, shapes_mip_layout, map_layout, march_layout, lit_layout,
      draw_layout;
  // The lumps every layer is carved with (cloud_shapes.wgsl), made on the first frame with cloud.
  wgpu::Texture shapes;
  wgpu::TextureView shapes_view;
  bool shapes_made = false;
  // Each layer's columns round the eye (cloud_map.wgsl), and the domes: kCloudKeys keys of every
  // layer, `size` texels a side.
  wgpu::Texture columns, domes;
  wgpu::TextureView columns_view, domes_view;
  uint32_t size = 0, layers = 0;
  wgpu::Buffer march_block[kCloudLayers], draw_block;
  wgpu::BindGroup map_group[kCloudLayers], march_group[kCloudLayers], lit_group, draw_group;
  // The frame's depth, and its height (the domes' size follows it).
  wgpu::TextureView depth;
  uint32_t height = 0;
  // The cloud lit at half the frame's size, its transmittance in alpha.
  wgpu::Texture lit;
  wgpu::TextureView lit_view;
  CloudKeys keys;
  // The frame's first half is encoded (`encode_clouds_before_sky`), and the layer the eye is in as
  // it found it (-1 none).
  bool before = false;
  int inside = -1;
  uint32_t p_shapes = 0, p_shapes_mip = 0, p_map = 0, p_march = 0;
  // The lit cloud of every direction over the horizon, kCloudSeenSide a side
  // (`encode_clouds_seen`).
  wgpu::Texture seen;
  wgpu::TextureView seen_view;
  uint32_t p_lit = 0, p_draw = 0, p_inside = 0, p_seen = 0;
};
// The domes' texels a side for a frame `height` pixels high at the quality's share of the steps.
uint32_t dome_size(uint32_t height, double steps);
// The cloud's pipelines (drawn into an HDR target), added to the manifest. `device` must outlive
// the pass: its textures are made on the first frame that has cloud.
void create_clouds(gpu::Device& device, gpu::PipelineSet& pipelines, CloudPass& clouds,
                   const wgpu::BindGroupLayout& frame);
// The frame's depth and height (again when the targets are made again).
void bind_cloud_targets(gpu::Device& device, CloudPass& clouds, const FrameTargets& targets);
// The passes ("clouds.march", "clouds.lit", then "clouds"): empty when `view` has no layer. `block`
// is the frame block `frame` holds. Call it once a frame: it moves the keys on by the view's clock.
void encode_clouds(CloudPass& clouds, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                   wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                   const wgpu::BindGroup& frame, const FrameView& view, const FrameUniforms& block);
// THE CLOUD BEFORE THE SKY: "clouds.march" and "clouds.lit" encoded now, before `encode_sky`, which
// then works out no star, no galaxy and no air where the cloud lets nothing through;
// `encode_clouds`, called after the sky as ever, then only lays it over the frame. The picture is
// the same. The depth must be drawn. With no layer, or the eye in one, it leaves all to
// `encode_clouds`' own order.
void encode_clouds_before_sky(CloudPass& clouds, Sky& sky, const gpu::PipelineSet& pipelines,
                              FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                              const wgpu::BindGroup& frame, const FrameView& view,
                              const FrameUniforms& block);
// The same for a frame that shows no cloud, in a level that has a sky: the shapes, and a key kept
// at most kKeyRenew old, a slice of it a frame ("clouds.ahead", no pass when nothing is due), so
// the frame the sky comes into view has its domes. Call one of the two a frame.
void encode_clouds_ahead(CloudPass& clouds, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                         wgpu::CommandEncoder& encoder, const wgpu::BindGroup& frame,
                         const FrameView& view, const FrameUniforms& block);
// THE CLOUD FOR WHAT MIRRORS THE SKY ("clouds.seen"): the cloud `encode_clouds` just drew, lit, on
// a small square of every direction over the horizon, copied into the sky's light buffer
// (`Sky::light`), where wgsl/clouded_sky.wgsl reads it. A game that draws water calls it every such
// frame, after `encode_clouds` and before `encode_water`; one that never does has water mirroring
// the sky's model without its cloud. A frame that shows water but no sky calls `encode_clouds` too,
// not `encode_clouds_ahead`: the mirror shows what the keys drew. `view` with no layer: none.
void encode_clouds_seen(CloudPass& clouds, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                        wgpu::CommandEncoder& encoder, const wgpu::BindGroup& frame,
                        const FrameView& view, const wgpu::Buffer& sky_light);

}  // namespace ge::render
