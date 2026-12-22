// The 2D pass's pipeline, atlas, images, instances and draw.
//
// ge:summary The 2D pass defined: the draw list to instances and paints, atlas packing, the draw
// ge:keywords render ui instances paints atlas shelf-packing glyph-upload image-upload ranges
// ge:keywords blend-state blend-mode pipelines
// ge:skill render ui
// ge:test tests/render_ui_pass_test.cpp
#include "render/ui_pass.hpp"

#include <algorithm>
#include <cstring>
#include <string>

#include "core/output.hpp"

#include "render/ui_pass.wgsl.hpp"

namespace ge::render {

namespace {

constexpr uint32_t kKindBox = 0, kKindGlyph = 1, kKindSampled = 2, kKindSegment = 3, kKindArc = 4,
                   kKindPolygon = 5;
// A box's info[3] bits (ui_pass.wgsl's kBoxNearest, kBoxTile) and its blend mode above them.
constexpr uint32_t kBoxNearest = 1, kBoxTile = 4, kBlendShift = 8;
constexpr uint32_t kPad = 1;  // texels between glyphs in the atlas, so no filter reads a neighbour

bool srgb_format(wgpu::TextureFormat f) {
  return f == wgpu::TextureFormat::RGBA8UnormSrgb || f == wgpu::TextureFormat::BGRA8UnormSrgb;
}

void make_main_group(gpu::Device& device, UiPass& pass) {
  pass.group = make_group(
      device, "ui", pass.layout,
      {pass.uniforms, pass.items, pass.paints, pass.atlas_view, pass.sampler, pass.points});
}

// Room for `n` of `size`-byte elements in `buffer`, growing it to the next power of two.
bool grow(gpu::Device& device, wgpu::Buffer& buffer, uint32_t& room, uint32_t n, uint64_t size,
          const char* label) {
  if (n <= room && buffer) return false;
  uint32_t want = std::max<uint32_t>(room, 64);
  while (want < n) want *= 2;
  buffer = make_buffer(device, label, want * size, wgpu::BufferUsage::Storage);
  room = want;
  return true;
}

UiPass::Picture make_picture(gpu::Device& device, const UiPass& pass, uint32_t width,
                             uint32_t height, const wgpu::TextureView* view) {
  UiPass::Picture p;
  p.width = width, p.height = height;
  if (view) {
    p.view = *view;
  } else {
    p.texture = make_texture(device, "ui.image", width, height, 1, wgpu::TextureFormat::RGBA8Unorm,
                             wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst);
    p.view = p.texture.CreateView();
  }
  p.group = make_group(device, "ui.image", pass.image_layout, {p.view});
  return p;
}

void write_pixels(gpu::Device& device, const wgpu::Texture& texture, const uint8_t* rgba,
                  uint32_t width, uint32_t height) {
  wgpu::TexelCopyTextureInfo dst{};
  dst.texture = texture;
  wgpu::TexelCopyBufferLayout layout{};
  layout.bytesPerRow = width * 4;
  layout.rowsPerImage = height;
  const wgpu::Extent3D size{width, height, 1};
  device.queue.WriteTexture(&dst, rgba, size_t{width} * height * 4, &layout, &size);
}

void reset_atlas(UiPass& pass) {
  pass.glyphs.clear();
  pass.shelf_x = pass.shelf_y = pass.shelf_h = 0;
}

// Where `m` sits in the atlas, copying it in when it is new; false when the atlas is full.
bool place_in_atlas(gpu::Device& device, UiPass& pass, const ui::GlyphMask& m, uint32_t& at) {
  if (const auto hit = pass.glyphs.find(&m); hit != pass.glyphs.end()) {
    if (hit->second.serial == m.serial) {
      at = hit->second.at;
      return true;
    }
    pass.glyphs.erase(hit);  // a mask of a font made again at an old mask's address: copied in
  }
  const auto w = static_cast<uint32_t>(m.w), h = static_cast<uint32_t>(m.h);
  if (w + kPad > kUiAtlasSize || h + kPad > kUiAtlasSize) return false;
  if (pass.shelf_x + w + kPad > kUiAtlasSize) {
    pass.shelf_y += pass.shelf_h;
    pass.shelf_x = 0, pass.shelf_h = 0;
  }
  if (pass.shelf_y + h + kPad > kUiAtlasSize) return false;
  const uint32_t x = pass.shelf_x, y = pass.shelf_y;
  pass.shelf_x += w + kPad;
  pass.shelf_h = std::max(pass.shelf_h, h + kPad);
  wgpu::TexelCopyTextureInfo dst{};
  dst.texture = pass.atlas;
  dst.origin = {x, y, 0};
  wgpu::TexelCopyBufferLayout layout{};
  layout.bytesPerRow = w;
  layout.rowsPerImage = h;
  const wgpu::Extent3D size{w, h, 1};
  device.queue.WriteTexture(&dst, m.alpha.data(), m.alpha.size(), &layout, &size);
  ++pass.glyphs_uploaded;
  at = x | (y << 16);
  pass.glyphs.emplace(&m, UiPass::Placed{at, m.serial});
  return true;
}

void set4(float (&dst)[4], float a, float b, float c, float d) {
  dst[0] = a, dst[1] = b, dst[2] = c, dst[3] = d;
}

void set_clip(UiItem& it, const ui::Rect& clip) {
  set4(it.clip, clip.x, clip.y, clip.right(), clip.bottom());
}

void set_bounds(UiItem& it, const ui::Rect& r) { set4(it.bounds, r.x, r.y, r.right(), r.bottom()); }

UiPaint to_paint(const ui::Paint& p) {
  UiPaint g{};
  set4(g.line, p.from_x, p.from_y, p.to_x, p.to_y);
  const float kind = p.kind == ui::PaintKind::linear   ? 1.0f
                     : p.kind == ui::PaintKind::radial ? 2.0f
                                                       : 0.0f;
  const int n = std::clamp(p.count, 1, ui::kMaxStops);
  set4(g.form, p.radius, p.aspect, kind, static_cast<float>(n));
  for (int i = 0; i < n; ++i) {
    const ui::Stop& s = p.stops[static_cast<size_t>(i)];
    g.at[i] = s.at;
    set4(g.colors[i], s.color.r, s.color.g, s.color.b, s.color.a);
  }
  return g;
}

// One attempt at the list's instances; false when the atlas filled up on the way.
bool stage(gpu::Device& device, UiPass& pass, const ui::DrawList& list) {
  pass.staged_items.clear();
  pass.staged_paints.clear();
  pass.staged_points.clear();
  pass.ranges.clear();
  const wgpu::BindGroup* current = &pass.blank;
  bool fits = true;
  auto open_range = [&](const wgpu::BindGroup* image, uint32_t pipe) {
    if (!pass.ranges.empty() && pass.ranges.back().image == image &&
        pass.ranges.back().pipe == pipe) {
      return;
    }
    const auto first = static_cast<uint32_t>(pass.staged_items.size());
    if (!pass.ranges.empty() && pass.ranges.back().count == 0) {
      pass.ranges.back().image = image;  // an empty range takes the new image and blend
      pass.ranges.back().pipe = pipe;
      return;
    }
    pass.ranges.push_back({first, 0, image, pipe});
  };
  open_range(current, 0);
  auto add_shape = [&](UiItem& it, const ui::Paint* fill) {
    open_range(current, 0);
    if (fill) {
      it.info[1] = static_cast<uint32_t>(pass.staged_paints.size());
      pass.staged_paints.push_back(to_paint(*fill));
    }
    pass.staged_items.push_back(it);
    ++pass.ranges.back().count;
  };
  for (const ui::Cmd& c : list.cmds()) {
    if (c.kind == ui::CmdKind::segment) {
      const ui::Segment& g = c.segment;
      const float grow = g.half + std::max(g.feather, 0.5f);
      UiItem it{};
      set4(it.rect, g.a.x, g.a.y, g.b.x, g.b.y);
      set_clip(it, c.clip);
      set4(it.ink, g.color.r, g.color.g, g.color.b, g.color.a);
      set4(it.shape, g.half, g.feather, 0, g.opacity);
      set4(it.bounds, std::min(g.a.x, g.b.x) - grow, std::min(g.a.y, g.b.y) - grow,
           std::max(g.a.x, g.b.x) + grow, std::max(g.a.y, g.b.y) + grow);
      it.info[0] = kKindSegment;
      add_shape(it, nullptr);
      continue;
    }
    if (c.kind == ui::CmdKind::arc) {
      const ui::Arc& a = c.arc;
      const float out = a.radius + a.half;
      const ui::Rect frame{a.centre.x - out, a.centre.y - out, 2 * out, 2 * out};
      UiItem it{};
      set4(it.rect, a.centre.x, a.centre.y, a.radius, a.half);
      set_clip(it, c.clip);
      set4(it.uv, a.dir_from.x, a.dir_from.y, a.dir_to.x, a.dir_to.y);
      set4(it.turn, a.dir_mid.x, a.dir_mid.y, a.cos_half, a.round ? 1.0f : 0.0f);
      set4(it.shape, 0, a.feather, 0, a.opacity);
      set4(it.src, frame.x, frame.y, 0, 0);
      set_bounds(it, ui::inset(frame, std::max(a.feather, 0.5f)));
      it.info[0] = kKindArc;
      add_shape(it, &a.fill);
      continue;
    }
    if (c.kind == ui::CmdKind::polygon) {
      const ui::Polygon& g = c.polygon;
      if (g.first + g.count > list.points().size()) continue;
      UiItem it{};
      set_clip(it, c.clip);
      set4(it.shape, 0, g.feather, 0, g.opacity);
      set4(it.src, g.bounds.x, g.bounds.y, 0, 0);
      set_bounds(it, ui::inset(g.bounds, std::max(g.feather, 0.5f)));
      it.info[0] = kKindPolygon;
      it.info[2] = static_cast<uint32_t>(pass.staged_points.size() / 4);
      it.info[3] = g.count;
      for (uint32_t k = 0; k < g.count; ++k) {
        const ui::PolyPoint& p = list.points()[g.first + k];
        pass.staged_points.insert(pass.staged_points.end(),
                                  {p.at.x, p.at.y, p.normal.x, p.normal.y});
      }
      add_shape(it, &g.fill);
      continue;
    }
    if (c.kind == ui::CmdKind::box) {
      const ui::Box& b = c.box;
      if (b.rect.w <= 0 || b.rect.h <= 0 || b.opacity <= 0) continue;
      UiItem it{};
      set4(it.rect, b.rect.x, b.rect.y, b.rect.w, b.rect.h);
      set_clip(it, c.clip);
      set4(it.ink, b.border_color.r, b.border_color.g, b.border_color.b, b.border_color.a);
      set4(it.shape, b.radius, b.feather, b.border, b.opacity);
      const ui::Turn turn = ui::turn_of(b);
      // Unturned, the pivot is the origin, so the shader's frame is exactly p - rect's corner.
      if (turn.turned) {
        set4(it.turn, turn.cos, turn.sin, turn.pivot.x, turn.pivot.y);
      } else {
        set4(it.turn, 1, 0, 0, 0);
      }
      set_bounds(it, ui::turned_bounds(turn, b, std::max(b.feather, 0.5f)));
      it.info[0] = kKindBox;
      it.info[3] |= static_cast<uint32_t>(b.blend) << kBlendShift;
      const uint32_t pipe = ui_blend_pipeline(b.blend);
      it.info[1] = static_cast<uint32_t>(pass.staged_paints.size());
      auto found = b.image ? pass.pictures.find(b.image) : pass.pictures.end();
      if (b.image != nullptr && !b.image->empty() &&
          (found == pass.pictures.end() || ((found->second.revision != b.image->revision ||
                                             found->second.serial != b.image->serial) &&
                                            !found->second.external))) {
        ui_image(device, pass, *b.image);
        found = pass.pictures.find(b.image);
      }
      if (found != pass.pictures.end()) {
        UiPass::Picture& pic = found->second;
        pic.used = pass.lists;
        const float iw = static_cast<float>(pic.width), ih = static_cast<float>(pic.height);
        if (b.slice.empty()) {
          set4(it.uv, b.uv.x / iw, b.uv.y / ih, b.uv.w / b.rect.w / iw, b.uv.h / b.rect.h / ih);
        } else {
          const ui::Insets& to = b.slice_to.empty() ? b.slice : b.slice_to;
          set4(it.uv, b.uv.x / iw, b.uv.y / ih, b.uv.w / iw, b.uv.h / ih);
          set4(it.src, b.slice.left / iw, b.slice.top / ih, b.slice.right / iw,
               b.slice.bottom / ih);
          set4(it.dst, to.left, to.top, to.right, to.bottom);
          it.info[2] = 1;
        }
        it.info[0] = kKindSampled;
        it.info[3] |= b.nearest ? kBoxNearest : 0u;
        it.info[3] |= b.tile && b.slice.empty() ? kBoxTile : 0u;
        current = &pic.group;
      }
      open_range(current, pipe);
      pass.staged_paints.push_back(to_paint(b.fill));
      pass.staged_items.push_back(it);
      ++pass.ranges.back().count;
    } else {
      const ui::TextRun& t = c.text;
      if (t.font == nullptr || !t.font->loaded() || t.color.a <= 0) continue;
      open_range(current, 0);
      ui::place_glyphs(*t.font, t.text, t.size, t.x, t.baseline, t.tracking,
                       [&](const ui::GlyphMask& m, int left, int top) {
                         if (m.w <= 0 || m.h <= 0 || !fits) return;
                         uint32_t at = 0;
                         if (!place_in_atlas(device, pass, m, at)) {
                           fits = false;
                           return;
                         }
                         UiItem it{};
                         set4(it.rect, static_cast<float>(left), static_cast<float>(top),
                              static_cast<float>(m.w), static_cast<float>(m.h));
                         set_clip(it, c.clip);
                         set4(it.uv, static_cast<float>(at & 0xffff), static_cast<float>(at >> 16),
                              0, 0);
                         set4(it.ink, t.color.r, t.color.g, t.color.b, t.color.a);
                         set4(it.bounds, static_cast<float>(left), static_cast<float>(top),
                              static_cast<float>(left + m.w), static_cast<float>(top + m.h));
                         it.info[0] = kKindGlyph;
                         pass.staged_items.push_back(it);
                         ++pass.ranges.back().count;
                       });
    }
  }
  return fits;
}

}  // namespace

void create_ui_pass(gpu::Device& device, gpu::PipelineSet& pipelines, UiPass& pass,
                    wgpu::TextureFormat format) {
  if (srgb_format(format)) {
    core::output::error(
        "render: create_ui_pass was handed an sRGB output format; the 2D pass blends "
        "sRGB-encoded colours and needs a UNORM target. next: draw into an RGBA8Unorm or "
        "BGRA8Unorm view of the output (render/ui_pass.hpp); skill: render.");
  }
  pass.output = format;
  const auto both = wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment;
  pass.layout = make_layout(device, "ui",
                            {Slot::uniform, Slot::storage_read, Slot::storage_read, Slot::texture,
                             Slot::sampler, Slot::storage_read},
                            both);
  pass.image_layout = make_layout(device, "ui.image", {Slot::texture}, wgpu::ShaderStage::Fragment);
  wgpu::SamplerDescriptor sd{};
  sd.label = "ui.linear";
  sd.addressModeU = sd.addressModeV = sd.addressModeW = wgpu::AddressMode::ClampToEdge;
  sd.magFilter = sd.minFilter = wgpu::FilterMode::Linear;
  pass.sampler = device.device.CreateSampler(&sd);
  pass.uniforms = make_buffer(device, "ui.screen", 32, wgpu::BufferUsage::Uniform);
  pass.atlas =
      make_texture(device, "ui.atlas", kUiAtlasSize, kUiAtlasSize, 1, wgpu::TextureFormat::R8Unorm,
                   wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst);
  pass.atlas_view = pass.atlas.CreateView();
  grow(device, pass.items, pass.item_room, 1, sizeof(UiItem), "ui.items");
  grow(device, pass.paints, pass.paint_room, 1, sizeof(UiPaint), "ui.paints");
  grow(device, pass.points, pass.point_room, 1, 16, "ui.points");
  make_main_group(device, pass);
  const uint8_t white[4] = {255, 255, 255, 255};
  UiPass::Picture blank = make_picture(device, pass, 1, 1, nullptr);
  write_pixels(device, blank.texture, white, 1, 1);
  pass.blank = blank.group;

  const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::ui_pass, "ui");
  // The four blend states (ui_blend_pipeline), each a pipeline of the one shader.
  using F = wgpu::BlendFactor;
  const wgpu::BlendComponent keep_alpha{wgpu::BlendOperation::Add, F::Zero, F::One};
  const wgpu::BlendComponent colours[4] = {
      {wgpu::BlendOperation::Add, F::One, F::OneMinusSrcAlpha},
      {wgpu::BlendOperation::Add, F::Zero, F::Src},
      {wgpu::BlendOperation::Add, F::Dst, F::Src},
      {wgpu::BlendOperation::Add, F::OneMinusDst, F::One},
  };
  const char* labels[4] = {"ui.draw", "ui.draw.multiply", "ui.draw.modulate2x", "ui.draw.screen"};
  const wgpu::PipelineLayout layout =
      make_pipeline_layout(device, "ui.draw", {pass.layout, pass.image_layout});
  for (int i = 0; i < 4; ++i) {
    wgpu::BlendState blend{};
    blend.color = colours[i];
    blend.alpha = i == 0 ? colours[0] : keep_alpha;
    wgpu::ColorTargetState colour{};
    colour.format = format;
    colour.blend = &blend;
    wgpu::FragmentState fragment{};
    fragment.module = module;
    fragment.entryPoint = "fs_main";
    fragment.targetCount = 1;
    fragment.targets = &colour;
    wgpu::RenderPipelineDescriptor desc{};
    desc.label = labels[i];
    desc.layout = layout;
    desc.vertex.module = module;
    desc.vertex.entryPoint = "vs_main";
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.fragment = &fragment;
    pass.p_blend[i] = pipelines.add_render(device, desc);
  }
}

uint32_t ui_blend_pipeline(ui::Blend b) {
  switch (b) {
    case ui::Blend::multiply:
    case ui::Blend::multiply_inverse:
      return 1;
    case ui::Blend::modulate2x:
      return 2;
    case ui::Blend::screen:
      return 3;
    default:
      return 0;
  }
}

void ui_image(gpu::Device& device, UiPass& pass, const ui::Image& image) {
  if (image.empty()) return;
  const auto w = static_cast<uint32_t>(image.width), h = static_cast<uint32_t>(image.height);
  auto found = pass.pictures.find(&image);
  if (found == pass.pictures.end() || !found->second.texture || found->second.width != w ||
      found->second.height != h) {
    pass.pictures[&image] = make_picture(device, pass, w, h, nullptr);
    found = pass.pictures.find(&image);
  }
  write_pixels(device, found->second.texture, image.rgba.data(), w, h);
  found->second.revision = image.revision;
  found->second.serial = image.serial;
  found->second.used = pass.lists;
}

void ui_texture(gpu::Device& device, UiPass& pass, const ui::Image* key,
                const wgpu::TextureView& view, uint32_t width, uint32_t height) {
  pass.pictures[key] = make_picture(device, pass, width, height, &view);
  pass.pictures[key].external = true;
}

void prepare_ui(gpu::Device& device, UiPass& pass, const ui::DrawList& list, uint32_t width,
                uint32_t height) {
  pass.width = width, pass.height = height;
  // Before the list is staged: its ranges point at the pictures' groups. Looked over now and then.
  if (++pass.lists % 256 == 0) {
    std::erase_if(pass.pictures, [&](const auto& p) {
      return !p.second.external && pass.lists - p.second.used > kUiPictureKeep;
    });
  }
  if (!stage(device, pass, list)) {
    // Full: empty the atlas and set the whole list again from it.
    reset_atlas(pass);
    ++pass.atlas_resets;
    if (!stage(device, pass, list)) {
      core::output::error(
          "render: the 2D pass's glyph atlas (" + std::to_string(kUiAtlasSize) +
          " px a side) "
          "cannot hold one frame's glyphs; the glyphs past it are not drawn. next: draw fewer "
          "sizes of text a frame, or raise kUiAtlasSize (render/ui_pass.hpp); skill: render.");
    }
  }
  const float screen[8] = {static_cast<float>(width),
                           static_cast<float>(height),
                           1.0f / static_cast<float>(std::max<uint32_t>(width, 1)),
                           1.0f / static_cast<float>(std::max<uint32_t>(height, 1)),
                           pass.hdr_white,
                           0.0f,
                           0.0f,
                           0.0f};
  device.queue.WriteBuffer(pass.uniforms, 0, screen, sizeof screen);
  const auto items = static_cast<uint32_t>(pass.staged_items.size());
  const auto paints = static_cast<uint32_t>(pass.staged_paints.size());
  const bool more_items =
      grow(device, pass.items, pass.item_room, items, sizeof(UiItem), "ui.items");
  const bool more_paints =
      grow(device, pass.paints, pass.paint_room, paints, sizeof(UiPaint), "ui.paints");
  const auto points = static_cast<uint32_t>(pass.staged_points.size() / 4);
  const bool more_points = grow(device, pass.points, pass.point_room, points, 16, "ui.points");
  if (more_items || more_paints || more_points) make_main_group(device, pass);
  if (items) {
    device.queue.WriteBuffer(pass.items, 0, pass.staged_items.data(), items * sizeof(UiItem));
  }
  if (paints) {
    device.queue.WriteBuffer(pass.paints, 0, pass.staged_paints.data(), paints * sizeof(UiPaint));
  }
  if (points) {
    device.queue.WriteBuffer(pass.points, 0, pass.staged_points.data(),
                             pass.staged_points.size() * sizeof(float));
  }
}

void encode_ui(const UiPass& pass, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
               wgpu::CommandEncoder& encoder, const wgpu::TextureView& output) {
  wgpu::RenderPassColorAttachment colour{};
  colour.view = output;
  colour.loadOp = wgpu::LoadOp::Load;
  colour.storeOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &colour;
  wgpu::RenderPassEncoder enc = rec.render(encoder, desc, "ui");
  draw_ui(pass, pipelines, rec, enc);
  enc.End();
}

void draw_ui(const UiPass& pass, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
             wgpu::RenderPassEncoder& enc) {
  enc.SetBindGroup(0, pass.group);
  uint32_t bound = ~0u;
  for (const UiPass::Range& r : pass.ranges) {
    if (r.count == 0) continue;
    if (r.pipe != bound) {
      enc.SetPipeline(pipelines.render(pass.p_blend[r.pipe]));
      bound = r.pipe;
    }
    enc.SetBindGroup(1, *r.image);
    enc.Draw(6, r.count, 0, r.first);
    ++rec.current().draws;
  }
}

}  // namespace ge::render
