// Sprites drawn: the frames' upload (the atlas), each draw turned by its facing rule, the cutouts
// staged first and the blended ones after them far to near, the runs they are drawn in and the
// picture's copies the shadows among them read.
//
// ge:summary Sprites: the atlas, the facing rules, the staged and sorted draws, the pass
// ge:keywords render sprites upload atlas shelf-pack facing billboard sort cutout blend
// ge:keywords sprite_basis pack_sprite_atlas runs shadow copy stage mirrored
// ge:skill render
// ge:test tests/render_sprites_test.cpp
#include "render/sprites.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <numeric>

#include "core/libm/libm.hpp"
#include "render/sprites.wgsl.hpp"

namespace ge::render {

namespace {

using BU = wgpu::BufferUsage;

// sprite_quad.wgsl's Sprite.
struct GpuSprite {
  float centre[4];
  float last[4];
  float right[4];
  float up[4];
  float extent[4];
  float colour[4];
  float light[4];
  float ambient[4];
  uint32_t info[4];
  uint32_t numbers[4];
};
static_assert(sizeof(GpuSprite) == 160, "match sprite_quad.wgsl's Sprite");

// sprite_quad.wgsl's ShadowLook, before its looks.
struct GpuShadow {
  uint32_t count, column_step, row_step;
  float pixel;
  float keep[4];
  uint32_t row[4];
};
static_assert(sizeof(GpuShadow) == 48, "match sprite_quad.wgsl's ShadowLook");

// The flags in GpuSprite::info[3].
constexpr uint32_t kHazed = 1, kMirrored = 2, kStage = 4, kStartShift = 8;

void normalise(double v[3]) {
  const double l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
  if (l < 1e-12) return;
  for (int k = 0; k < 3; ++k) v[k] /= l;
}

// The world's right of a horizontal direction (the engine's right = up x forward).
bool right_of(const double f[3], double r[3]) {
  r[0] = f[2];
  r[1] = 0;
  r[2] = -f[0];
  const double l = std::sqrt(r[0] * r[0] + r[2] * r[2]);
  if (l < 1e-9) return false;
  r[0] /= l;
  r[2] /= l;
  return true;
}

void rotate(const float q[4], const double v[3], double out[3]) {
  // v + 2w (q x v) + 2 q x (q x v)
  const double x = q[0], y = q[1], z = q[2], w = q[3];
  const double t[3] = {2 * (y * v[2] - z * v[1]), 2 * (z * v[0] - x * v[2]),
                       2 * (x * v[1] - y * v[0])};
  out[0] = v[0] + w * t[0] + (y * t[2] - z * t[1]);
  out[1] = v[1] + w * t[1] + (z * t[0] - x * t[2]);
  out[2] = v[2] + w * t[2] + (x * t[1] - y * t[0]);
}

}  // namespace

bool pack_sprite_atlas(std::span<const SpriteFrame> frames, std::vector<SpriteRect>& rects) {
  rects.assign(frames.size(), SpriteRect{});
  std::vector<size_t> order(frames.size());
  std::iota(order.begin(), order.end(), size_t{0});
  std::stable_sort(order.begin(), order.end(),
                   [&](size_t a, size_t b) { return frames[a].height > frames[b].height; });
  uint32_t x = 0, y = 0, shelf = 0, page = 0;
  for (size_t i : order) {
    const SpriteFrame& f = frames[i];
    const uint32_t w = f.width < 1 ? 1 : f.width, h = f.height < 1 ? 1 : f.height;
    if (w > kSpriteAtlasSize || h > kSpriteAtlasSize) return false;
    if (x + w > kSpriteAtlasSize) {
      x = 0;
      y += shelf + 1;
      shelf = 0;
    }
    if (y + h > kSpriteAtlasSize) {
      if (++page == kSpritePages) return false;
      x = y = shelf = 0;
    }
    rects[i] = {x, y, w, h, page};
    x += w + 1;
    shelf = h > shelf ? h : shelf;
  }
  return true;
}

void sprite_basis(const SpriteDraw& d, const double eye[3], const double cam_right[3],
                  const double cam_up[3], const double cam_fwd[3], double right[3], double up[3]) {
  const double world_up[3] = {0, 1, 0};
  switch (d.facing) {
    case SpriteFacing::parallel:
      std::memcpy(right, cam_right, 3 * sizeof(double));
      std::memcpy(up, cam_up, 3 * sizeof(double));
      return;
    case SpriteFacing::upright: {
      const double to[3] = {d.position[0] - eye[0], 0, d.position[2] - eye[2]};
      if (!right_of(to, right)) right_of(cam_fwd, right);
      std::memcpy(up, world_up, sizeof world_up);
      return;
    }
    case SpriteFacing::parallel_upright:
      if (!right_of(cam_fwd, right)) std::memcpy(right, cam_right, 3 * sizeof(double));
      std::memcpy(up, world_up, sizeof world_up);
      return;
    case SpriteFacing::oriented: {
      const double x[3] = {1, 0, 0}, y[3] = {0, 1, 0};
      rotate(d.rotation, x, right);
      rotate(d.rotation, y, up);
      normalise(right);
      normalise(up);
      return;
    }
    case SpriteFacing::parallel_oriented: {
      // Right side down: the right swings toward -up, the up toward +right.
      const double c = core::libm::cos(d.roll), s = core::libm::sin(d.roll);
      for (int k = 0; k < 3; ++k) {
        right[k] = cam_right[k] * c - cam_up[k] * s;
        up[k] = cam_up[k] * c + cam_right[k] * s;
      }
      return;
    }
    case SpriteFacing::stage:
      // Flat in the clip's own units.
      right[0] = up[1] = 1;
      right[1] = right[2] = up[0] = up[2] = 0;
      return;
  }
}

namespace {

// The pass's group, over whatever its parts are now.
void regroup(gpu::Device& device, Sprites& sprites) {
  wgpu::TextureViewDescriptor pages{};
  pages.dimension = wgpu::TextureViewDimension::e2DArray;
  sprites.group = make_group(device, "sprites", sprites.layout,
                             {sprites.frames, sprites.draws, sprites.atlas.CreateView(&pages),
                              sprites.behind.CreateView(), sprites.shadow, sprites.colours});
}

void make_behind(gpu::Device& device, Sprites& sprites, uint32_t width, uint32_t height) {
  sprites.behind = make_texture(device, "sprites.behind", width, height, 1, kHdrFormat,
                                wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst);
}

}  // namespace

bool create_sprites(gpu::Device& device, gpu::PipelineSet& pipelines, Sprites& sprites,
                    const wgpu::BindGroupLayout& frame, std::span<const SpriteFrame> frames) {
  if (frames.empty() || !pack_sprite_atlas(frames, sprites.rects)) return false;
  uint32_t atlas_h = 1, pages = 1;
  std::vector<uint32_t> table;
  table.reserve(frames.size() * 4);
  sprites.sizes.clear();
  for (size_t i = 0; i < frames.size(); ++i) {
    const SpriteRect& r = sprites.rects[i];
    table.insert(table.end(),
                 {r.x, r.y, r.w, r.h | r.page << 16 | (frames[i].numbers ? 1u << 31 : 0u)});
    atlas_h = std::max(atlas_h, r.y + r.h);
    pages = std::max(pages, r.page + 1);
    SpriteFrame size;
    size.width = r.w;
    size.height = r.h;
    size.origin[0] = frames[i].origin[0];
    size.origin[1] = frames[i].origin[1];
    sprites.sizes.push_back(size);
  }
  const size_t page_bytes = size_t{kSpriteAtlasSize} * atlas_h * 4;
  std::vector<uint8_t> atlas(page_bytes * pages, 0);
  for (size_t i = 0; i < frames.size(); ++i) {
    const SpriteFrame& f = frames[i];
    const SpriteRect& r = sprites.rects[i];
    if (f.rgba.size() < size_t{f.width} * f.height * 4) continue;
    for (uint32_t y = 0; y < f.height; ++y) {
      std::memcpy(&atlas[page_bytes * r.page + (size_t{r.y + y} * kSpriteAtlasSize + r.x) * 4],
                  &f.rgba[size_t{y} * f.width * 4], size_t{f.width} * 4);
    }
  }
  sprites.frames =
      make_buffer(device, "sprites.frames", table.size() * sizeof(uint32_t), BU::Storage);
  device.queue.WriteBuffer(sprites.frames, 0, table.data(), table.size() * sizeof(uint32_t));
  sprites.draws =
      make_buffer(device, "sprites.draws", kMaxSprites * sizeof(GpuSprite), BU::Storage);
  wgpu::TextureDescriptor pd{};
  pd.label = "sprites.atlas";
  pd.size = {kSpriteAtlasSize, atlas_h, pages};
  pd.format = wgpu::TextureFormat::RGBA8Unorm;
  pd.usage = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst;
  sprites.atlas = device.device.CreateTexture(&pd);
  wgpu::TexelCopyTextureInfo dst{};
  dst.texture = sprites.atlas;
  wgpu::TexelCopyBufferLayout layout{};
  layout.bytesPerRow = kSpriteAtlasSize * 4;
  layout.rowsPerImage = atlas_h;
  wgpu::Extent3D size{kSpriteAtlasSize, atlas_h, pages};
  device.queue.WriteTexture(&dst, atlas.data(), atlas.size(), &layout, &size);
  sprites.staged.assign(kMaxSprites * sizeof(GpuSprite), 0);
  sprites.since.reserve(kMaxSprites);
  sprites.runs.reserve(kMaxSprites);

  const auto vf = wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment;
  sprites.layout = make_layout(device, "sprites",
                               {Slot::storage_read, Slot::storage_read, Slot::texture_array,
                                Slot::texture, Slot::storage_shade, Slot::storage_shade},
                               vf);
  sprites.shadow =
      make_buffer(device, "sprites.shadow",
                  sizeof(GpuShadow) + kShadowLooks * sizeof(SpriteShadow::Look), BU::Storage);
  // Until the game hands them in: a look that only darkens, and nothing to read it from.
  make_behind(device, sprites, 1, 1);
  sprites.width = sprites.height = 0;
  set_sprite_shadow(device, sprites, SpriteShadow{});
  sprites.colours = nullptr;
  set_sprite_colours(device, sprites, {});
  // Models read again in the same set (a recording, a server adding one) keep the pipelines the
  // first read made: a group layout made from the same descriptor is compatible with them, so
  // only the buffers, the atlas and the group are new, and no shader is compiled mid-level.
  uint32_t* const made[] = {&sprites.p_cutout, &sprites.p_blend, &sprites.p_top, &sprites.p_shadow,
                            &sprites.p_top_shadow};
  const char* const names[] = {"sprites.cutout", "sprites.blend", "sprites.top", "sprites.shadow",
                               "sprites.top-shadow"};
  bool all = true;
  for (size_t i = 0; i < std::size(made); ++i) {
    *made[i] = pipelines.find(names[i]);
    all = all && *made[i] != gpu::PipelineSet::kNone;
  }
  if (all) return true;
  const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::sprites, "sprites");
  const wgpu::PipelineLayout pl = make_pipeline_layout(device, "sprites", {frame, sprites.layout});

  // Cutouts: opaque where kept, depth and motion written.
  {
    wgpu::ColorTargetState colours[2]{};
    colours[0].format = kHdrFormat;
    colours[1].format = kMotionFormat;
    wgpu::FragmentState fragment{};
    fragment.module = module;
    fragment.entryPoint = "fs_cutout";
    fragment.targetCount = 2;
    fragment.targets = colours;
    wgpu::DepthStencilState depth{};
    depth.format = kDepthFormat;
    depth.depthWriteEnabled = true;
    depth.depthCompare = wgpu::CompareFunction::Greater;  // reversed z
    wgpu::RenderPipelineDescriptor desc{};
    desc.label = "sprites.cutout";
    desc.layout = pl;
    desc.vertex.module = module;
    desc.vertex.entryPoint = "vs_main";
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.primitive.cullMode = wgpu::CullMode::None;
    desc.depthStencil = &depth;
    desc.fragment = &fragment;
    sprites.p_cutout = pipelines.add_render(device, desc);
  }
  // Blended: premultiplied over the picture (an added sprite's alpha is 0); into the motion
  // target, the reactive channel's largest.
  {
    wgpu::BlendState over{};
    over.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::One,
                  wgpu::BlendFactor::OneMinusSrcAlpha};
    over.alpha = over.color;
    wgpu::BlendState most{};
    most.color = {wgpu::BlendOperation::Max, wgpu::BlendFactor::One, wgpu::BlendFactor::One};
    most.alpha = most.color;
    wgpu::ColorTargetState colours[2]{};
    colours[0].format = kHdrFormat;
    colours[0].blend = &over;
    colours[1].format = kMotionFormat;
    colours[1].blend = &most;
    colours[1].writeMask = wgpu::ColorWriteMask::Blue;
    wgpu::FragmentState fragment{};
    fragment.module = module;
    fragment.entryPoint = "fs_blend";
    fragment.targetCount = 2;
    fragment.targets = colours;
    wgpu::DepthStencilState depth{};
    depth.format = kDepthFormat;
    depth.depthWriteEnabled = false;
    depth.depthCompare = wgpu::CompareFunction::Greater;
    wgpu::RenderPipelineDescriptor desc{};
    desc.label = "sprites.blend";
    desc.layout = pl;
    desc.vertex.module = module;
    desc.vertex.entryPoint = "vs_main";
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.primitive.cullMode = wgpu::CullMode::None;
    desc.depthStencil = &depth;
    desc.fragment = &fragment;
    sprites.p_blend = pipelines.add_render(device, desc);
    // On top: the same, the depth not asked.
    depth.depthCompare = wgpu::CompareFunction::Always;
    desc.label = "sprites.top";
    sprites.p_top = pipelines.add_render(device, desc);
    // Shadows: the same two, the picture behind in place of the sprite's own colours.
    fragment.entryPoint = "fs_shadow";
    desc.label = "sprites.top-shadow";
    sprites.p_top_shadow = pipelines.add_render(device, desc);
    depth.depthCompare = wgpu::CompareFunction::Greater;
    desc.label = "sprites.shadow";
    sprites.p_shadow = pipelines.add_render(device, desc);
  }
  return true;
}

SpriteFrame number_frame(const vfs::HoledPicture& picture) {
  SpriteFrame f;
  const size_t count = picture.picture.indices.size();
  if (picture.picture.width <= 0 || picture.picture.height <= 0 ||
      size_t(picture.picture.width) * size_t(picture.picture.height) != count ||
      (!picture.there.empty() && picture.there.size() != count)) {
    return f;
  }
  f.width = static_cast<uint32_t>(picture.picture.width);
  f.height = static_cast<uint32_t>(picture.picture.height);
  f.origin[0] = picture.origin[0];
  f.origin[1] = picture.origin[1];
  f.numbers = true;
  f.rgba.assign(count * 4, 0);
  for (size_t i = 0; i < count; ++i) {
    if (!picture.there.empty() && picture.there[i] == 0) continue;
    f.rgba[i * 4] = picture.picture.indices[i];
    f.rgba[i * 4 + 3] = 255;
  }
  return f;
}

void set_sprite_colours(gpu::Device& device, Sprites& sprites, std::span<const uint8_t> palette,
                        std::span<const uint8_t> tables) {
  const size_t count = tables.size() / 256;
  std::vector<uint8_t> bytes((256 + 64 * (count + 1)) * 4);
  for (size_t i = 0; i < 256; ++i) {
    for (size_t k = 0; k < 3; ++k) {
      bytes[i * 4 + k] = palette.size() >= 768 ? palette[i * 3 + k] : static_cast<uint8_t>(i);
    }
    bytes[i * 4 + 3] = 255;
    bytes[1024 + i] = static_cast<uint8_t>(i);
  }
  std::copy_n(tables.begin(), count * 256, bytes.begin() + 1280);
  if (!sprites.colours || sprites.colours.GetSize() != bytes.size()) {
    sprites.colours = make_buffer(device, "sprites.colours", bytes.size(), BU::Storage);
    regroup(device, sprites);
  }
  device.queue.WriteBuffer(sprites.colours, 0, bytes.data(), bytes.size());
}

void set_sprite_shadow(gpu::Device& device, Sprites& sprites, const SpriteShadow& look) {
  const size_t count = std::min<size_t>(look.looks.size(), kShadowLooks);
  const SpriteShadow::Look still{};
  GpuShadow g{};
  g.count = static_cast<uint32_t>(std::max<size_t>(count, 1));
  g.column_step = look.column_step;
  g.row_step = look.row_step;
  g.pixel = std::max(look.pixel, 1.0f);
  std::memcpy(g.keep, look.keep, sizeof look.keep);
  g.row[0] = look.row;
  device.queue.WriteBuffer(sprites.shadow, 0, &g, sizeof g);
  device.queue.WriteBuffer(sprites.shadow, sizeof g, count > 0 ? look.looks.data() : &still,
                           g.count * sizeof still);
  int32_t far = 0;
  for (size_t i = 0; i < count; ++i) {
    far = std::max({far, std::abs(look.looks[i].x), std::abs(look.looks[i].y)});
  }
  sprites.reach = static_cast<float>(far) * g.pixel;
}

void bind_sprite_targets(gpu::Device& device, Sprites& sprites, uint32_t width, uint32_t height) {
  sprites.width = width;
  sprites.height = height;
  make_behind(device, sprites, width, height);
  regroup(device, sprites);
}

namespace {

// The part of the picture a staged sprite covers, and a shadow's reach round it. All of it when a
// corner is behind the eye.
SpriteBox box_of(const Sprites& s, const GpuSprite& g, const Mat4& view_proj) {
  const float w = static_cast<float>(s.width), h = static_cast<float>(s.height);
  SpriteBox b{w, h, 0, 0};
  for (int c = 0; c < 4; ++c) {
    const float along = g.extent[c & 1], over = g.extent[2 + (c >> 1)];
    float x = g.centre[0] + along, y = g.centre[1] + over;
    if (!(g.info[3] & kStage)) {
      float rel[4] = {0, 0, 0, 1}, clip[4];
      for (int k = 0; k < 3; ++k) rel[k] = g.centre[k] + along * g.right[k] + over * g.up[k];
      transform(view_proj, rel, clip);
      if (clip[3] < 1e-3f) return {0, 0, w, h};
      x = clip[0] / clip[3];
      y = clip[1] / clip[3];
    }
    const float px = (x * 0.5f + 0.5f) * w, py = (0.5f - y * 0.5f) * h;
    b.x0 = std::min(b.x0, px);
    b.y0 = std::min(b.y0, py);
    b.x1 = std::max(b.x1, px);
    b.y1 = std::max(b.y1, py);
  }
  const float pad = s.reach + 1;
  return {std::max(std::floor(b.x0 - pad), 0.0f), std::max(std::floor(b.y0 - pad), 0.0f),
          std::min(std::ceil(b.x1 + pad), w), std::min(std::ceil(b.y1 + pad), h)};
}

bool apart(const SpriteBox& a, const SpriteBox& b) {
  return a.x1 <= b.x0 || b.x1 <= a.x0 || a.y1 <= b.y0 || b.y1 <= a.y0;
}

// The staged draws after the cutouts told apart into runs of one pipeline. The picture is copied
// before the first shadow and again before one that lies over anything drawn since; a shadow clear
// of all that reads the copy there is, which is made to hold its part too.
void cut_runs(Sprites& s, bool shadows, const Mat4& view_proj) {
  using Kind = SpriteRun::Kind;
  s.runs.clear();
  s.since.clear();
  if (s.cutouts > 0) s.runs.push_back({.kind = Kind::cutout, .first = 0, .count = s.cutouts});
  SpriteBox held;     // what the last copy holds
  int copies = 0;     // made so far
  size_t copier = 0;  // the run it is made before
  const uint32_t top = s.cutouts + s.blended, end = top + s.tops;
  for (uint32_t k = s.cutouts; k < end; ++k) {
    Kind kind = k < top ? Kind::blend : Kind::top;
    bool copy = false;
    if (shadows) {
      GpuSprite g;
      std::memcpy(&g, &s.staged[size_t{k} * sizeof g], sizeof g);
      const SpriteBox box = box_of(s, g, view_proj);
      const bool seen = box.x1 > box.x0 && box.y1 > box.y0;
      if (g.info[1] == static_cast<uint32_t>(SpriteBlend::shadow)) {
        kind = k < top ? Kind::shadow : Kind::top_shadow;
        if (seen && s.width > 0) {
          copy = copies == 0;
          for (const SpriteBox& b : s.since) copy = copy || !apart(b, box);
          copy = copy && copies < kShadowCopies;
          held = copy ? box
                      : SpriteBox{std::min(held.x0, box.x0), std::min(held.y0, box.y0),
                                  std::max(held.x1, box.x1), std::max(held.y1, box.y1)};
        }
      }
      if (copy) {
        ++copies;
        copier = s.runs.size();
        s.since.clear();
      }
      if (seen) s.since.push_back(box);
    }
    if (copy || s.runs.empty() || s.runs.back().kind != kind) {
      s.runs.push_back({.kind = kind, .first = k, .count = 0, .copies = copy});
    }
    ++s.runs.back().count;
    if (copies > 0) {
      SpriteRun& r = s.runs[copier];
      r.lo[0] = static_cast<uint32_t>(held.x0);
      r.lo[1] = static_cast<uint32_t>(held.y0);
      r.size[0] = static_cast<uint32_t>(held.x1 - held.x0);
      r.size[1] = static_cast<uint32_t>(held.y1 - held.y0);
    }
  }
}

}  // namespace

void prepare_sprites(gpu::Device& device, Sprites& sprites, std::span<const SpriteDraw> draws,
                     const FrameView& view, const SpriteStage& stage) {
  sprites.cutouts = 0;
  sprites.blended = 0;
  sprites.tops = 0;
  sprites.dropped = 0;
  const CameraMatrices m = camera_matrices(view, 1.0);
  double cam_right[3], cam_up[3], cam_fwd[3];
  for (int i = 0; i < 3; ++i) {
    cam_right[i] = m.view.m[i * 4 + 0];
    cam_up[i] = m.view.m[i * 4 + 1];
    cam_fwd[i] = -m.view.m[i * 4 + 2];
  }
  const double stage_w =
      stage.width > 0 ? stage.width : static_cast<float>(std::max(sprites.width, 1u));
  const double stage_h =
      stage.height > 0 ? stage.height : static_cast<float>(std::max(sprites.height, 1u));
  bool shadows = false;
  auto put = [&](const SpriteDraw& d, uint32_t slot) {
    const SpriteFrame& f = sprites.sizes[d.frame];
    double right[3], up[3];
    sprite_basis(d, view.eye, cam_right, cam_up, cam_fwd, right, up);
    GpuSprite g{};
    for (int k = 0; k < 3; ++k) {
      g.centre[k] = static_cast<float>(d.position[k] - view.eye[k]);
      g.last[k] = static_cast<float>(d.last[k] - view.eye[k]);
      g.right[k] = static_cast<float>(right[k]);
      g.up[k] = static_cast<float>(up[k]);
      g.ambient[k] = d.ambient[k];
    }
    // Turned over about the origin, the picture's right edge is its left.
    const float before = f.origin[0], after = static_cast<float>(f.width) - f.origin[0];
    g.extent[0] = -(d.mirrored ? after : before) * d.scale;
    g.extent[1] = (d.mirrored ? before : after) * d.scale;
    g.extent[2] = -(static_cast<float>(f.height) - f.origin[1]) * d.scale;
    g.extent[3] = f.origin[1] * d.scale;
    std::memcpy(g.colour, d.colour, sizeof g.colour);
    g.light[0] = d.glow;
    g.light[1] = d.outdoor;
    g.info[0] = d.frame;
    g.info[1] = static_cast<uint32_t>(d.blend);
    g.info[2] = d.smooth ? 1 : 0;
    g.info[3] =
        (d.hazed ? kHazed : 0) | (d.mirrored ? kMirrored : 0) | (d.shadow_start << kStartShift);
    g.numbers[0] = d.palette.table;
    g.numbers[1] = d.palette.rule;
    g.numbers[2] = d.palette.light;
    g.numbers[3] = static_cast<uint32_t>(d.palette.row + 1);
    if (d.facing == SpriteFacing::stage) {
      // The stage's pixels to clip units, each edge rounded once.
      const double x = d.position[0], y = d.position[1];
      g.centre[0] = g.centre[1] = g.centre[2] = 0;
      g.extent[0] = static_cast<float>((x + g.extent[0]) * 2 / stage_w - 1);
      g.extent[1] = static_cast<float>((x + g.extent[1]) * 2 / stage_w - 1);
      g.extent[2] = static_cast<float>(1 - (y - g.extent[2]) * 2 / stage_h);
      g.extent[3] = static_cast<float>(1 - (y - g.extent[3]) * 2 / stage_h);
      for (int k = 0; k < 3; ++k) g.last[k] = static_cast<float>(cam_fwd[k]);
      g.info[3] = (g.info[3] & ~kHazed) | kStage;
      if (d.blend == SpriteBlend::cutout) g.info[1] = static_cast<uint32_t>(SpriteBlend::painted);
    }
    shadows = shadows || d.blend == SpriteBlend::shadow;
    std::memcpy(&sprites.staged[size_t{slot} * sizeof(GpuSprite)], &g, sizeof g);
  };
  // The cutouts first, then the blended far to near, the stage's last as they came.
  sprites.order.clear();
  sprites.depth.clear();
  uint32_t n = 0;
  for (size_t i = 0; i < draws.size(); ++i) {
    const SpriteDraw& d = draws[i];
    if (d.frame >= sprites.sizes.size()) continue;
    if (n == kMaxSprites) {
      ++sprites.dropped;
      continue;
    }
    ++n;
    if (d.blend == SpriteBlend::cutout && d.facing != SpriteFacing::stage) {
      put(d, sprites.cutouts++);
    } else {
      double dist = 0;
      if (d.facing != SpriteFacing::stage) {
        for (int k = 0; k < 3; ++k) dist += (d.position[k] - view.eye[k]) * cam_fwd[k];
      }
      sprites.order.push_back(static_cast<uint32_t>(i));
      sprites.depth.push_back(static_cast<float>(dist));
    }
  }
  std::vector<uint32_t>& idx = sprites.sorted;
  idx.resize(sprites.order.size());
  std::iota(idx.begin(), idx.end(), 0u);
  // Those on top after the rest and the stage's after them, each far to near, ties in the game's
  // order (std::sort allocates nothing; stable_sort may).
  auto layer = [&](uint32_t k) {
    const SpriteDraw& d = draws[sprites.order[k]];
    return d.facing == SpriteFacing::stage ? 2 : d.on_top ? 1 : 0;
  };
  std::sort(idx.begin(), idx.end(), [&](uint32_t a, uint32_t b) {
    const int la = layer(a), lb = layer(b);
    if (la != lb) return la < lb;
    const float da = sprites.depth[a], db = sprites.depth[b];
    return da > db || (da == db && a < b);
  });
  for (uint32_t k : idx) {
    const SpriteDraw& d = draws[sprites.order[k]];
    put(d, sprites.cutouts + sprites.blended + sprites.tops);
    ++(layer(k) > 0 ? sprites.tops : sprites.blended);
  }
  const double aspect =
      sprites.height > 0 ? static_cast<double>(sprites.width) / sprites.height : 1.0;
  cut_runs(sprites, shadows, shadows ? camera_matrices(view, aspect).view_proj : m.view_proj);
  const uint32_t total = sprites.cutouts + sprites.blended + sprites.tops;
  if (total > 0) {
    device.queue.WriteBuffer(sprites.draws, 0, sprites.staged.data(),
                             size_t{total} * sizeof(GpuSprite));
  }
}

namespace {

void draw_run(const Sprites& s, const SpriteRun& run, const gpu::PipelineSet& pipelines,
              FrameRecorder& rec, wgpu::RenderPassEncoder& pass) {
  const uint32_t by_kind[] = {s.p_cutout, s.p_blend, s.p_top, s.p_shadow, s.p_top_shadow};
  pass.SetPipeline(pipelines.render(by_kind[static_cast<size_t>(run.kind)]));
  pass.Draw(6, run.count, 0, run.first);
  ++rec.current().draws;
}

}  // namespace

void copy_behind(const SpriteRun& run, wgpu::CommandEncoder& encoder, const wgpu::Texture& picture,
                 const wgpu::Texture& copy) {
  wgpu::TexelCopyTextureInfo src{}, dst{};
  src.texture = picture;
  dst.texture = copy;
  src.origin = dst.origin = {run.lo[0], run.lo[1], 0};
  const wgpu::Extent3D size{run.size[0], run.size[1], 1};
  encoder.CopyTextureToTexture(&src, &dst, &size);
}

void encode_sprites(const Sprites& sprites, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                    wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                    const wgpu::BindGroup& frame) {
  // Nothing to draw opens no pass: a tiled GPU would load and store every target for it.
  if (sprites.runs.empty()) return;
  // A copy of the picture ends the pass before it, and the next takes the picture up again.
  int parts = 1;
  for (size_t i = 1; i < sprites.runs.size(); ++i) parts += sprites.runs[i].copies ? 1 : 0;
  wgpu::RenderPassEncoder pass;
  int part = 0;
  for (const SpriteRun& run : sprites.runs) {
    if (run.copies) {
      if (pass) pass.End();
      pass = nullptr;
      copy_behind(run, encoder, targets.hdr, sprites.behind);
    }
    if (!pass) {
      pass = open_over_pass(rec, encoder, targets, "sprites", true, part++, parts);
      pass.SetBindGroup(0, frame);
      pass.SetBindGroup(1, sprites.group);
    }
    draw_run(sprites, run, pipelines, rec, pass);
  }
  pass.End();
}

void draw_sprites(const Sprites& sprites, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                  wgpu::RenderPassEncoder& pass, const wgpu::BindGroup& frame) {
  if (sprites.runs.empty()) return;
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, sprites.group);
  for (const SpriteRun& run : sprites.runs) {
    const bool shadow =
        run.kind == SpriteRun::Kind::shadow || run.kind == SpriteRun::Kind::top_shadow;
    if (!shadow) draw_run(sprites, run, pipelines, rec, pass);
  }
}

}  // namespace ge::render
