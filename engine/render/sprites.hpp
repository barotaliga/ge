// SPRITES DRAWN (docs/rendering.md § Sprites): flat pictures stood in the world, any number of
// them, each one frame of a set of images, turned to the eye by one of five rules, cut out against
// the depth or blended over the picture, lit by the sky or by themselves.
//
// - THE FRAMES (`SpriteFrame`): an image (sRGB colour, alpha its coverage) and its ORIGIN, the
//   texel that stands at the sprite's position (a flame's foot, a ball's middle). Every frame a
//   scene draws is uploaded once (`create_sprites`), packed into an atlas of as many pages
//   as they fill (`pack_sprite_atlas`), so a frame of the game writes nothing but its draws. An
//   animation is a run of frames; which one shows is the game's.
// - HOW A SPRITE TURNS (`SpriteFacing`), the five ways flat pictures are stood:
//   - `parallel`: in the screen's plane, turning with the camera (a ball of fire, a glow).
//   - `upright`: standing on the world's up, turned about it to face the eye's point (a torch's
//     flame, a bush): it never leans, however high the eye.
//   - `parallel_upright`: standing on the world's up, turned with the camera's heading.
//   - `oriented`: fixed in the world by the draw's own rotation (a sign, a mark on a wall).
//   - `parallel_oriented`: in the screen's plane, turned about the view by the draw's `roll`.
// - BEFORE THE EYE (`SpriteFacing::stage`): flat in the view, over everything in the world, at a
//   place in the pixels of a STAGE laid over the whole picture (`SpriteStage`: the screen's own
//   size, or the small size a game is drawn for): a held weapon and its flash, or a 2D game's
//   figures with no world behind them. Drawn last, in the order given.
// - MIRRORED (`SpriteDraw::mirrored`): turned over about its origin. render/sprite_set.hpp picks a
//   figure's picture, and whether it is mirrored, by the side it is seen from.
// - HOW IT IS LAID (`SpriteBlend`): `cutout` (alpha tested at a half, depth written, its own
//   motion for TAA, drawn first), `over` (premultiplied over the picture) or `add` (light added).
//   The blended two are drawn after, sorted far to near in one run, with no depth written and the
//   motion target's reactive channel set as particles do, so TAA does not smear them.
//   Two more are drawn in that same run, so each lies over every sprite farther than it, equally
//   far ones in the order given:
//   - `painted`: kept or cut at a half as a cutout is, but hiding what is behind it by the order
//     it is painted in, never by the depth. For figures that stand in one plane or cross it.
//   - `shadow`: the picture BEHIND it, darkened and unsteady, in the sprite's own outline
//     (`SpriteShadow`, handed in once by `set_sprite_shadow`): each pixel shows one a little off
//     in a pattern of looks, and the draw's `shadow_start` moves the pattern from frame to frame.
//     It reads a copy of the picture, so the game calls `bind_sprite_targets` when it makes its
//     targets and draws with `encode_sprites` (`draw_sprites`, inside the game's own pass, can
//     copy nothing and leaves shadows out).
// - ON TOP (`SpriteDraw::on_top`, blended ones only): the depth is not asked, so the picture lies
//   whole over whatever stands before it. For what the eye itself makes of a light (a lamp's glow,
//   render/glows.hpp, which weighs what hides the lamp); drawn last, far to near.
// - THE LIGHT: `glow` times the scene's white (fullbright: a flame, an explosion) plus `outdoor`
//   of the frame's sky and sun on the face turned to the eye plus the draw's own `ambient`, all
//   times the texel's colour and the draw's `colour`. The haze is applied, an added sprite's only
//   its fading (the air adds nothing to light it adds).
// - PALETTE NUMBERS: a frame may hold numbers in place of colours (`number_frame`), coloured as it
// is
//   drawn by the palette and the recolouring table `set_sprite_colours` hands in
//   (`PaletteLook::table`: a team's colours). The same frames and the same draws go into a palette
//   frame as numbers (render/palette_frame.hpp), dark by its light table (`PaletteLook`'s light,
//   rule and row).
// - SHARP or SMOOTH per draw: the texel the point falls in (the classic look), or bilinear over
//   premultiplied texels so a cutout's edge never darkens.
//
// The CPU twin `sprite_basis` is what the shader's corners are made from (the shader does no
// turning: each draw's right and up are staged), for the tests and the CPU pictures.
//
// ge:summary Sprites drawn: facing the camera, oriented or before the eye; cut, blended, shadows
// ge:keywords render sprite sprites billboard quad facing parallel upright oriented atlas
// ge:keywords on-top no-depth-test hazed mirrored flip pages painter-order painted shadow spectre
// ge:keywords number_frame set_sprite_colours palette-numbers recolour translation
// ge:keywords invisible held-weapon stage 2d layer set_sprite_shadow bind_sprite_targets
// ge:keywords cutout alpha-test additive premultiplied glow fullbright frames animation
// ge:keywords create_sprites prepare_sprites encode_sprites sprite_basis pack_sprite_atlas
// ge:skill render
// ge:test tests/render_sprites_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/view.hpp"
#include "vfs/holed_picture.hpp"

namespace ge::render {

inline constexpr uint32_t kMaxSprites = 4096;  // drawn a frame
inline constexpr uint32_t kSpriteAtlasSize = 2048;
inline constexpr uint32_t kSpritePages = 16;   // the most an atlas takes
inline constexpr uint32_t kShadowLooks = 256;  // the longest pattern of a shadow's looks
// The most times a frame copies the picture for its shadows: a shadow needs a new copy only when
// it lies over a sprite drawn since the last one. Past this many it shows the picture without that
// sprite.
inline constexpr int kShadowCopies = 8;

struct SpriteFrame {
  uint32_t width = 0, height = 0;
  std::vector<uint8_t> rgba;  // sRGB colour, alpha coverage, four a texel, rows from the top
  float origin[2] = {0, 0};   // the texel at the sprite's position: x right, y down
  bool numbers = false;       // red is a palette number (number_frame)
};
// A picture of palette numbers as a frame; an empty one when a list is not the picture's size.
SpriteFrame number_frame(const vfs::HoledPicture& picture);

// How a frame of palette numbers is drawn.
struct PaletteLook {
  uint32_t table = 0;  // the recolouring table, 0 none
  // In a palette frame: the rule (palette_light.hpp) and the level of light it takes, or one row of
  // the light table whatever the distance (-1: by the rule).
  uint32_t rule = 0, light = 0;
  int32_t row = -1;
};

enum class SpriteFacing : uint8_t {
  parallel,
  upright,
  parallel_upright,
  oriented,
  parallel_oriented,
  stage,  // flat in the view: position x right, y down in the stage's pixels
};
enum class SpriteBlend : uint8_t { cutout, over, add, painted, shadow };

struct SpriteDraw {
  uint32_t frame = 0;
  double position[3] = {0, 0, 0};  // world, m (`stage`: its pixels)
  double last[3] = {0, 0, 0};      // where it was the frame before (cutouts' motion)
  SpriteFacing facing = SpriteFacing::parallel;
  float rotation[4] = {0, 0, 0, 1};  // x, y, z, w: `oriented`'s frame (the picture's right
                                     // along x, its up along y, its face toward -z)
  float roll = 0;                    // rad, `parallel_oriented`'s turn, right side down
  float scale = 0.01f;               // m a texel (`stage`: its pixels a texel)
  SpriteBlend blend = SpriteBlend::cutout;
  float colour[4] = {1, 1, 1, 1};  // linear rgb times the texels; a: the opacity
  float glow = 0;                  // its own light over the white of the scene
  float outdoor = 1;               // the share of the frame's sun and sky
  float ambient[3] = {0, 0, 0};    // a game's light where it stands
  bool smooth = true;
  bool on_top = false;    // a blended one's: laid over what is nearer too (the depth is not asked)
  bool hazed = true;      // the air between fades it; false: drawn as if there were none
  bool mirrored = false;  // turned over about the origin
  uint32_t shadow_start = 0;  // `shadow`: where its pattern starts, below 2^24
  PaletteLook palette{};      // a frame of palette numbers'
};

// THE SHADOW LOOK. Pixel (x, y) of the screen, counted in squares of `pixel` from the top left,
// shows the picture `looks[(x * column_step + y * row_step + the draw's shadow_start) % count]`
// squares away (x right, y down), times `keep`.
struct SpriteShadow {
  struct Look {
    int32_t x = 0, y = 0;
  };
  std::vector<Look> looks;  // at most kShadowLooks
  uint32_t column_step = 0, row_step = 1;
  float pixel = 1;                  // the screen's pixels along a square's side
  float keep[3] = {0.5, 0.5, 0.5};  // linear
  uint32_t row = 0;                 // a palette frame's: the light table's row instead of `keep`
};

// The grid `SpriteFacing::stage` draws are placed on: it covers the whole picture.
struct SpriteStage {
  float width = 0, height = 0;  // 0: the size given to bind_sprite_targets, pixel for pixel
};

// Where each frame sits in the atlas: its page, and texels on it.
struct SpriteRect {
  uint32_t x = 0, y = 0, w = 0, h = 0, page = 0;
};
// Shelf-pack the frames (tallest first) into kSpriteAtlasSize squares, a texel apart, a new page
// begun when one is full. False when a frame is larger than a page or kSpritePages are full.
bool pack_sprite_atlas(std::span<const SpriteFrame> frames, std::vector<SpriteRect>& rects);

// The CPU twin: the world directions of a sprite's right and up (unit) for a camera whose own
// right, up and forward are given (camera_matrices' rows), the eye at `eye`.
void sprite_basis(const SpriteDraw& d, const double eye[3], const double cam_right[3],
                  const double cam_up[3], const double cam_fwd[3], double right[3], double up[3]);

// Draws that share a pipeline, in the order they are laid.
struct SpriteRun {
  enum class Kind : uint8_t { cutout, blend, top, shadow, top_shadow };
  Kind kind = Kind::cutout;
  uint32_t first = 0, count = 0;
  bool copies = false;      // the picture is copied before it,
  uint32_t lo[2] = {0, 0};  // this part of it, px
  uint32_t size[2] = {0, 0};
};

struct SpriteBox {
  float x0 = 0, y0 = 0, x1 = 0, y1 = 0;  // px
};

struct Sprites {
  wgpu::Buffer frames, draws, shadow, colours;
  wgpu::Texture atlas;
  wgpu::Texture behind;  // the picture's copy a shadow reads; a texel until the targets are bound
  wgpu::BindGroupLayout layout;
  wgpu::BindGroup group;
  uint32_t p_cutout = 0, p_blend = 0, p_top = 0, p_shadow = 0, p_top_shadow = 0;
  std::vector<SpriteRect> rects;
  std::vector<SpriteFrame> sizes;               // each frame's size and origin, no texels
  std::vector<uint8_t> staged;                  // kMaxSprites GpuSprites
  std::vector<uint32_t> order;                  // scratch: the blended draws, far to near
  std::vector<float> depth;                     // scratch: their distances
  std::vector<uint32_t> sorted;                 // scratch: the order of `order`, far to near
  std::vector<SpriteRun> runs;                  // what is staged, in order
  std::vector<SpriteBox> since;                 // scratch: what was drawn since the last copy
  uint32_t cutouts = 0, blended = 0, tops = 0;  // staged in this order (the stage's with the tops)
  float reach = 0;                              // px: the farthest a shadow's pixel looks
  uint32_t width = 0, height = 0;               // the bound targets', 0 until then
  uint32_t dropped = 0;                         // past kMaxSprites this frame
};

// Upload `frames` once. False when they do not fit the atlas's pages.
bool create_sprites(gpu::Device& device, gpu::PipelineSet& pipelines, Sprites& sprites,
                    const wgpu::BindGroupLayout& frame, std::span<const SpriteFrame> frames);
// The palette (256 colours of red, green and blue) frames of numbers are coloured by, and the
// recolouring tables, 256 numbers each, table 1 first (0 changes nothing). Again at any time: a
// palette of another tint costs its upload. With as many tables as before nothing is made anew.
void set_sprite_colours(gpu::Device& device, Sprites& sprites, std::span<const uint8_t> palette,
                        std::span<const uint8_t> tables = {});
// What shadows need, both at a load: the look, and a copy of a `width` x `height` picture (again
// when the targets are made again).
void set_sprite_shadow(gpu::Device& device, Sprites& sprites, const SpriteShadow& look);
void bind_sprite_targets(gpu::Device& device, Sprites& sprites, uint32_t width, uint32_t height);
// This frame's draws: turned, sorted and staged relative to `view`'s eye.
void prepare_sprites(gpu::Device& device, Sprites& sprites, std::span<const SpriteDraw> draws,
                     const FrameView& view, const SpriteStage& stage = {});
// The copy a run asks for, `picture`'s part into `copy`'s, for a pass that draws the runs itself.
void copy_behind(const SpriteRun& run, wgpu::CommandEncoder& encoder, const wgpu::Texture& picture,
                 const wgpu::Texture& copy);
// The draws over the targets: after the sky and the clouds, where the particles are drawn (the
// blended ones lie over what is behind them, the sky included).
void encode_sprites(const Sprites& sprites, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                    wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                    const wgpu::BindGroup& frame);
// The same draws into a pass the game opened over the frame's targets (open_over_pass, depth
// written), shared with other kinds' draws, all but the shadows; nothing when there is nothing to
// draw.
void draw_sprites(const Sprites& sprites, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                  wgpu::RenderPassEncoder& pass, const wgpu::BindGroup& frame);

}  // namespace ge::render
