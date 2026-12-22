// THE 2D PASS (docs/rendering.md § The 2D pass): the 2D layer's draw list (ui/draw.hpp) drawn
// by the GPU over a finished frame, the twin of the CPU raster (ui/raster.hpp) the labs and
// tests picture with. A menu, the HUD and the console are drawn this way in a game.
//
// ONE INSTANCED DRAW PER PICTURE. `prepare_ui` turns the list into instances: each box is one
// quad with its rounded rectangle (turned, when it is), paint, image (nine-sliced, when it is)
// and border worked out in the fragment shader; each glyph of a text run is one quad reading the
// glyph atlas; a segment, an arc and a convex polygon are one quad each over their bounds, their
// signed distance worked per pixel. Every instance lives in one storage buffer, every paint in a
// second and every polygon point in a third, so the whole list is one draw, split only where a
// box's image changes (each image is a texture with its own small bind group) or its blend mode
// needs another of the four blend states (`ui_blend_pipeline`).
//
// BLEND MODES (ui/draw.hpp's `Blend`). The fragment folds the box's colour, alpha, opacity and
// coverage into what one fixed blend state turns into the mode exactly: over, add, plus,
// premultiplied, replace and darken all leave premultiplied for (one, one minus source alpha);
// multiply and multiply_inverse hand (zero, source colour) the factor D is multiplied by, faded
// toward 1; modulate2x hands half its factor to (destination colour, source colour), which
// doubles it; screen hands S·a to (one minus destination colour, one). The three layer states
// keep the target's alpha.
//
// THE SAME PIXELS AS THE CPU RASTER, within a level or two: coverage comes from the same signed
// distance at the pixel's centre, the clip keeps the same centres, text is set by the same
// `place_glyphs` from the same cached masks, an image is sampled bilinearly with its texel
// centres where `ui::sample` puts them, and colours blend as straight sRGB-encoded values, the
// way `blend_over` blends bytes. That is why the output must be a UNORM target (RGBA8Unorm or
// BGRA8Unorm): an *Srgb one would blend in linear light. A fill with a gradient adds a dither of
// half a level against banding, which the CPU raster does not. tests/render_ui_pass_test.cpp
// and the `menu-gpu` lab hold the two together.
//
// THE GLYPH ATLAS is one R8 texture filled on demand: a glyph mask is copied in the first time a
// list draws it and kept, keyed by the font's cached mask. When it is full it is emptied and
// refilled from the list being prepared (`atlas_resets` counts that; a list that needs more than
// the whole atlas loses the glyphs past it, with an error line).
//
// IMAGES. A box's `ui::Image` is uploaded the first time a list draws it and kept, keyed by its
// address; it is uploaded again when its `revision` moves (or by `ui_image`) after its pixels
// change, and dropped once no list has drawn it for `kUiPictureKeep` lists, so the pictures of a
// game or a page long closed do not stay on the GPU. A picture the GPU already has
// (the live frame under a menu) is bound to a key with `ui_texture`, and a box that names that
// key draws it.
//
// Drawn last, after post: the pass loads the output and blends over it.
//
// ge:summary The 2D pass: the ui draw list as instanced quads over the frame, glyph atlas, images
// ge:keywords render ui 2d draw-list overlay menu hud instanced quad rounded-rect sdf glyph
// ge:keywords atlas glyph-atlas text image texture gradient dither premultiplied blend
// ge:keywords create_ui_pass prepare_ui encode_ui ui_image ui_texture blend-mode multiply screen
// ge:keywords modulate2x blend-state ui_blend_pipeline tile
// ge:skill render ui
// ge:test tests/render_ui_pass_test.cpp
#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "ui/draw.hpp"
#include "ui/font.hpp"

namespace ge::render {

inline constexpr uint32_t kUiAtlasSize = 1024;  // the glyph atlas, a side (R8)

// render/ui_pass.wgsl's `Item`, field for field: one box, glyph, segment, arc or polygon (the
// shader's header says what each field holds for each kind).
struct UiItem {
  float rect[4];
  float clip[4];  // x0, y0, x1, y1 (px)
  float uv[4];
  float ink[4];
  float shape[4];  // radius, feather, border, opacity
  // kind, paint index, a box: sliced, its bits (nearest, tile) and blend mode << 8 / a polygon:
  // first point, its count
  uint32_t info[4];
  float turn[4];
  float src[4];
  float dst[4];
  float bounds[4];  // x0, y0, x1, y1: what the quad covers (px)
};
static_assert(sizeof(UiItem) == 160, "match ui_pass.wgsl");

// render/ui_pass.wgsl's `Paint`: a ui::Paint's stops and shape.
struct UiPaint {
  float line[4];  // linear: from x, y, to x, y; radial: centre x, y
  float form[4];  // radius, aspect, kind (0 solid, 1 linear, 2 radial), stop count
  float at[8];    // each stop's place along the paint
  float colors[8][4];
};
static_assert(sizeof(UiPaint) == 192, "match ui_pass.wgsl");

struct UiPass {
  wgpu::TextureFormat output = wgpu::TextureFormat::RGBA8Unorm;
  // On a float HDR target: the display's SDR white the 2D leaves at, linear (0: an 8-bit target,
  // colours leave sRGB-encoded). A game sets it each frame beside render::set_post_hdr.
  float hdr_white = 0.0f;
  wgpu::BindGroupLayout layout;        // the uniforms, the items, the paints, the atlas, sampler
  wgpu::BindGroupLayout image_layout;  // one image
  wgpu::Sampler sampler;
  wgpu::Buffer uniforms;
  wgpu::Buffer items, paints, points;
  uint32_t item_room = 0, paint_room = 0, point_room = 0;
  wgpu::BindGroup group;  // made again when a buffer grows
  // The draw's pipeline by blend state: over (also add, plus, premultiplied, replace, darken),
  // multiply (also multiply_inverse), modulate2x, screen (`ui_blend_pipeline`).
  uint32_t p_blend[4] = {};

  // The glyph atlas and its shelves.
  wgpu::Texture atlas;
  wgpu::TextureView atlas_view;
  struct Placed {
    uint32_t at = 0;      // packed x | y << 16
    uint64_t serial = 0;  // the mask's (ui/font.hpp): another mask at its address is not it
  };
  std::unordered_map<const ui::GlyphMask*, Placed> glyphs;
  uint32_t shelf_x = 0, shelf_y = 0, shelf_h = 0;
  uint32_t atlas_resets = 0;
  uint32_t glyphs_uploaded = 0;

  // The images a box may name, and a white one for a list's boxes before the first image.
  struct Picture {
    wgpu::Texture texture;
    wgpu::TextureView view;
    wgpu::BindGroup group;
    uint32_t width = 0, height = 0;
    uint64_t revision = 0;  // the image's when it was uploaded
    uint64_t serial = 0;    // the image's (ui/image.hpp): another image at its address is not it
    bool external = false;  // bound by ui_texture: never uploaded from the image, never dropped
    uint64_t used = 0;      // the last list that drew it (`lists`)
  };
  std::unordered_map<const ui::Image*, Picture> pictures;
  uint64_t lists = 0;  // the lists prepared
  wgpu::BindGroup blank;

  // The prepared list: its instances and paints (kept for their capacity) and its draws.
  struct Range {
    uint32_t first = 0, count = 0;
    const wgpu::BindGroup* image = nullptr;
    uint32_t pipe = 0;  // the p_blend it draws with
  };
  std::vector<UiItem> staged_items;
  std::vector<UiPaint> staged_paints;
  std::vector<float> staged_points;  // x, y, normal x, normal y a polygon point
  std::vector<Range> ranges;
  uint32_t width = 0, height = 0;
};

// The lists prepared without a picture before its texture is dropped (it is uploaded again if a
// list draws it after): over five minutes of frames at 60 a second, over one at 300.
inline constexpr uint64_t kUiPictureKeep = 20000;

// Which of the pass's four blend states (UiPass::p_blend) a box in mode `b` draws with.
uint32_t ui_blend_pipeline(ui::Blend b);

// Add the pass's pipelines (one per blend state) for an output of `format` (a UNORM format;
// above) to the manifest and make its atlas and buffers.
void create_ui_pass(gpu::Device& device, gpu::PipelineSet& pipelines, UiPass& pass,
                    wgpu::TextureFormat format = wgpu::TextureFormat::RGBA8Unorm);

// Upload `image`'s pixels as the texture boxes naming it draw (again, after they change).
void ui_image(gpu::Device& device, UiPass& pass, const ui::Image& image);
// Bind a texture the GPU already has to `key`: a box whose image is `key` draws `view` (a
// filterable 2D texture, its colours sRGB-encoded) instead of the key's own pixels.
void ui_texture(gpu::Device& device, UiPass& pass, const ui::Image* key,
                const wgpu::TextureView& view, uint32_t width, uint32_t height);

// Turn `list` into the pass's instances for an output of width x height and upload them, with
// any glyph or image the GPU does not have yet. Once a frame, before `encode_ui`.
void prepare_ui(gpu::Device& device, UiPass& pass, const ui::DrawList& list, uint32_t width,
                uint32_t height);
// The pass ("ui"): the prepared list blended over `output` (loaded, not cleared).
void encode_ui(const UiPass& pass, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
               wgpu::CommandEncoder& encoder, const wgpu::TextureView& output);
// The prepared list's draws into a pass already open over the output (`encode_post`'s `ui`).
void draw_ui(const UiPass& pass, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
             wgpu::RenderPassEncoder& enc);

}  // namespace ge::render
