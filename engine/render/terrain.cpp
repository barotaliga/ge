// The clipmap's levels, the min/max pyramid, the terrain's textures, buffers and pipelines, and
// its cull and draw passes.
//
// ge:summary The clipmap's level placement, pyramid bake, resources and passes
// ge:keywords render terrain clipmap pyramid upload indirect cull draw
// ge:skill render
// ge:test tests/render_terrain_test.cpp
#include "render/terrain.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

#include "render/shadows.hpp"
#include "render/terrain.wgsl.hpp"
#include "render/terrain_cull.wgsl.hpp"
#include "render/terrain_normals.wgsl.hpp"

namespace ge::render {

namespace {

using TU = wgpu::TextureUsage;
using BU = wgpu::BufferUsage;

// How far down a covered coarse vertex sinks, in its level's spacings: below the finer surface
// on any slope up to 63 degrees.
constexpr float kSink = 2.0f;
// Where the morph starts, as a share of a level's half side.
constexpr float kMorphStart = 0.8f;

constexpr uint32_t kTilesPerLevel = kLevelTiles * kLevelTiles;
constexpr uint32_t kIndexCount = kTileQuads * kTileQuads * 6;

}  // namespace

void clipmap_levels(double x, double z, double base_spacing, int levels, ClipLevel* out) {
  const double half_quads = kLevelTiles * kTileQuads / 2.0;
  for (int i = 0; i < levels; ++i) {
    const double s = base_spacing * std::ldexp(1.0, i);
    const double cx = std::round(x / (2 * s)) * 2 * s;
    const double cz = std::round(z / (2 * s)) * 2 * s;
    out[i] = ClipLevel{cx - half_quads * s, cz - half_quads * s, s};
  }
}

double clipmap_reach(double base_spacing, int levels) {
  const double half_quads = kLevelTiles * kTileQuads / 2.0;
  return (half_quads - 1) * base_spacing * std::ldexp(1.0, levels - 1);
}

int clipmap_levels_to(double reach_m, double base_spacing, int levels) {
  if (reach_m <= 0) return levels;
  int n = 1;
  while (n < levels && clipmap_reach(base_spacing, n) < reach_m) ++n;
  return n;
}

std::vector<float> min_max_pyramid(const core::Heightfield& field,
                                   std::vector<std::pair<int, int>>& sizes) {
  sizes.clear();
  std::vector<float> out;
  int w = std::max(field.cols - 1, 1), h = std::max(field.rows - 1, 1);
  const auto at = [&](int c, int r) {
    c = std::clamp(c, 0, field.cols - 1);
    r = std::clamp(r, 0, field.rows - 1);
    return field
        .data[static_cast<size_t>(r) * static_cast<size_t>(field.cols) + static_cast<size_t>(c)];
  };
  sizes.emplace_back(w, h);
  size_t base = 0;
  for (int r = 0; r < h; ++r) {
    for (int c = 0; c < w; ++c) {
      const float a = at(c, r), b = at(c + 1, r), d = at(c, r + 1), e = at(c + 1, r + 1);
      out.push_back(std::min(std::min(a, b), std::min(d, e)));
      out.push_back(std::max(std::max(a, b), std::max(d, e)));
    }
  }
  while (w > 1 || h > 1) {
    const int pw = w, ph = h;
    // Halved as a texture's mips are (rounding down); the last texel of an odd row or column
    // also takes the one left over, so every texel of the mip before is in one of this mip's.
    w = std::max(w / 2, 1);
    h = std::max(h / 2, 1);
    const size_t next = out.size();
    for (int r = 0; r < h; ++r) {
      const int rows = r == h - 1 ? ph - r * 2 : 2;
      for (int c = 0; c < w; ++c) {
        const int cols = c == w - 1 ? pw - c * 2 : 2;
        float lo = 1e30f, hi = -1e30f;
        for (int dr = 0; dr < rows; ++dr) {
          for (int dc = 0; dc < cols; ++dc) {
            const int sc = c * 2 + dc, sr = r * 2 + dr;
            const size_t i =
                base +
                (static_cast<size_t>(sr) * static_cast<size_t>(pw) + static_cast<size_t>(sc)) * 2;
            lo = std::min(lo, out[i]);
            hi = std::max(hi, out[i + 1]);
          }
        }
        out.push_back(lo);
        out.push_back(hi);
      }
    }
    base = next;
    sizes.emplace_back(w, h);
  }
  return out;
}

void create_terrain(gpu::Device& device, gpu::PipelineSet& pipelines, Terrain& t,
                    const TerrainSource& source, const wgpu::BindGroupLayout& frame) {
  const core::Heightfield& f = *source.height;
  t.levels = std::clamp(source.levels, 1, kMaxLevels);
  t.base_spacing = source.base_spacing;
  t.cols = f.cols;
  t.rows = f.rows;
  t.origin_x = f.origin_x;
  t.origin_z = f.origin_z;
  t.cell = f.cell;
  const uint32_t w = static_cast<uint32_t>(f.cols), h = static_cast<uint32_t>(f.rows);

  auto upload = [&](const wgpu::Texture& tex, uint32_t mip, const void* data, uint32_t tw,
                    uint32_t th, uint32_t texel_bytes) {
    wgpu::TexelCopyTextureInfo dst{};
    dst.texture = tex;
    dst.mipLevel = mip;
    wgpu::TexelCopyBufferLayout layout{};
    layout.bytesPerRow = tw * texel_bytes;
    layout.rowsPerImage = th;
    const wgpu::Extent3D size{tw, th, 1};
    device.queue.WriteTexture(&dst, data, size_t{tw} * th * texel_bytes, &layout, &size);
  };

  t.height = make_texture(device, "terrain.height", w, h, 1, wgpu::TextureFormat::R32Float,
                          TU::TextureBinding | TU::CopyDst);
  upload(t.height, 0, f.data.data(), w, h, 4);
  t.albedo = make_texture(device, "terrain.albedo", w, h, 1, wgpu::TextureFormat::RGBA8UnormSrgb,
                          TU::TextureBinding | TU::CopyDst);
  upload(t.albedo, 0, source.albedo->data(), w, h, 4);
  t.normals = make_texture(device, "terrain.normals", w, h, 1, wgpu::TextureFormat::RGBA16Float,
                           TU::TextureBinding | TU::StorageBinding);

  std::vector<std::pair<int, int>> sizes;
  const std::vector<float> pyramid = min_max_pyramid(f, sizes);
  t.pyramid_mips = static_cast<int>(sizes.size());
  t.pyramid =
      make_texture(device, "terrain.pyramid", static_cast<uint32_t>(sizes[0].first),
                   static_cast<uint32_t>(sizes[0].second), 1, wgpu::TextureFormat::RG32Float,
                   TU::TextureBinding | TU::CopyDst, static_cast<uint32_t>(sizes.size()));
  size_t at = 0;
  for (size_t m = 0; m < sizes.size(); ++m) {
    const int mw = sizes[m].first, mh = sizes[m].second;
    upload(t.pyramid, static_cast<uint32_t>(m), &pyramid[at], static_cast<uint32_t>(mw),
           static_cast<uint32_t>(mh), 8);
    at += static_cast<size_t>(mw) * static_cast<size_t>(mh) * 2;
  }

  // One tile's triangles over (kTileQuads + 1)^2 pulled vertices, every quad split the same way
  // (so a morphed fine quad shares its coarse neighbour's diagonal).
  std::vector<uint16_t> idx;
  idx.reserve(kIndexCount);
  const uint16_t n = kTileQuads + 1;
  for (uint16_t r = 0; r < kTileQuads; ++r) {
    for (uint16_t c = 0; c < kTileQuads; ++c) {
      const uint16_t a = static_cast<uint16_t>(r * n + c), b = static_cast<uint16_t>(a + 1);
      const uint16_t d = static_cast<uint16_t>(a + n), e = static_cast<uint16_t>(d + 1);
      for (uint16_t v : {a, d, e, a, e, b}) idx.push_back(v);
    }
  }
  t.indices = make_buffer(device, "terrain.indices", idx.size() * 2, BU::Index);
  device.queue.WriteBuffer(t.indices, 0, idx.data(), idx.size() * 2);
  t.wire = source.wire_probe;
  if (t.wire) {
    // The same quads' edges as lines: each quad's top, left and diagonal (the triangles' shared
    // a-e), and the tile's last row's bottoms and last column's rights.
    std::vector<uint16_t> lines;
    for (uint16_t r = 0; r < kTileQuads; ++r) {
      for (uint16_t c = 0; c < kTileQuads; ++c) {
        const uint16_t a = static_cast<uint16_t>(r * n + c), b = static_cast<uint16_t>(a + 1);
        const uint16_t d = static_cast<uint16_t>(a + n), e = static_cast<uint16_t>(d + 1);
        for (uint16_t v : {a, b, a, d, a, e}) lines.push_back(v);
        if (r + 1 == kTileQuads) lines.insert(lines.end(), {d, e});
        if (c + 1 == kTileQuads) lines.insert(lines.end(), {b, e});
      }
    }
    t.wire_indices = make_buffer(device, "terrain.wire.indices", lines.size() * 2, BU::Index);
    device.queue.WriteBuffer(t.wire_indices, 0, lines.data(), lines.size() * 2);
    t.wire_args = make_buffer(device, "terrain.wire.args", 20, BU::Indirect);
    const uint32_t args[5] = {static_cast<uint32_t>(lines.size()), 0, 0, 0, 0};
    device.queue.WriteBuffer(t.wire_args, 0, args, sizeof args);
  }
  t.params = make_buffer(device, "terrain.params", sizeof(Terrain::Params), BU::Uniform);
  t.tiles =
      make_buffer(device, "terrain.tiles", uint64_t{kMaxLevels} * kTilesPerLevel * 4, BU::Storage);
  t.indirect =
      make_buffer(device, "terrain.indirect", 20, BU::Storage | BU::Indirect | BU::CopySrc);

  create_horizon(device, pipelines, t.horizon, f, source.horizon, t.params, t.height.CreateView());

  const auto vf = wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment;
  t.layout = make_layout(device, "terrain.draw",
                         {Slot::uniform, Slot::texture_raw, Slot::texture, Slot::texture,
                          Slot::storage_read, Slot::texture, Slot::texture},
                         vf);
  t.cull_layout = make_layout(device, "terrain.cull",
                              {Slot::uniform, Slot::texture_raw, Slot::storage, Slot::storage},
                              wgpu::ShaderStage::Compute);
  t.normals_layout =
      make_layout(device, "terrain.normals", {Slot::uniform, Slot::texture_raw, Slot::store_2d},
                  wgpu::ShaderStage::Compute);
  t.group = make_group(device, "terrain.draw", t.layout,
                       {t.params, t.height.CreateView(), t.normals.CreateView(),
                        t.albedo.CreateView(), t.tiles, t.horizon.views[0], t.horizon.views[1]});
  t.cull_group = make_group(device, "terrain.cull", t.cull_layout,
                            {t.params, t.pyramid.CreateView(), t.tiles, t.indirect});
  t.normals_group = make_group(device, "terrain.normals", t.normals_layout,
                               {t.params, t.height.CreateView(), t.normals.CreateView()});

  const wgpu::ShaderModule cull = gpu::create_shader(device, wgsl::terrain_cull, "terrain_cull");
  wgpu::ComputePipelineDescriptor cd{};
  cd.label = "terrain.cull";
  cd.layout = make_pipeline_layout(device, "terrain.cull", {frame, t.cull_layout});
  cd.compute.module = cull;
  cd.compute.entryPoint = "cull";
  t.p_cull = pipelines.add_compute(device, cd);

  const wgpu::ShaderModule normals =
      gpu::create_shader(device, wgsl::terrain_normals, "terrain_normals");
  wgpu::ComputePipelineDescriptor nd{};
  nd.label = "terrain.normals";
  nd.layout = make_pipeline_layout(device, "terrain.normals", {t.normals_layout});
  nd.compute.module = normals;
  nd.compute.entryPoint = "bake";
  t.p_normals = pipelines.add_compute(device, nd);

  // One vertex stage for every terrain pipeline (the prepass, the colour pass and the probe),
  // so the depths they compute are the same bits.
  const wgpu::ShaderModule draw = gpu::create_shader(
      device, source.shader.empty() ? wgsl::terrain : source.shader, source.shader_label);
  t.shadows = no_sun_shadows(device);
  t.has_material = source.material != nullptr;
  // Group 0 as the ground reads it (kFrameGround): the plain ground fits a browser's 16 sampled
  // textures a stage.
  const wgpu::BindGroupLayout ground = frame_layout(device, kFrameGround);
  const wgpu::PipelineLayout draw_layout =
      t.has_material
          ? make_pipeline_layout(device, "terrain.draw",
                                 {ground, t.layout, sun_shadow_layout(device), source.material})
          : make_pipeline_layout(device, "terrain.draw",
                                 {ground, t.layout, sun_shadow_layout(device)});
  wgpu::ConstantEntry tile{};
  tile.key = "kTile";
  tile.value = kTileQuads;
  auto pipeline_of = [&](const wgpu::ShaderModule& shader, const wgpu::PipelineLayout& layout_of,
                         const char* label, const char* entry,
                         std::initializer_list<wgpu::TextureFormat> targets, bool write_depth,
                         wgpu::CompareFunction compare, bool add,
                         wgpu::PrimitiveTopology topology = wgpu::PrimitiveTopology::TriangleList) {
    wgpu::BlendState blend{};
    blend.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::One, wgpu::BlendFactor::One};
    blend.alpha = blend.color;
    std::vector<wgpu::ColorTargetState> colours;
    for (wgpu::TextureFormat format : targets) {
      wgpu::ColorTargetState c{};
      c.format = format;
      if (add) c.blend = &blend;
      colours.push_back(c);
    }
    wgpu::FragmentState fragment{};
    fragment.module = shader;
    fragment.entryPoint = entry;
    fragment.targetCount = colours.size();
    fragment.targets = colours.data();
    wgpu::DepthStencilState depth{};
    depth.format = kDepthFormat;
    depth.depthWriteEnabled = write_depth;
    depth.depthCompare = compare;
    wgpu::RenderPipelineDescriptor desc{};
    desc.label = label;
    desc.layout = layout_of;
    desc.vertex.module = shader;
    desc.vertex.entryPoint = "vs_main";
    desc.vertex.constantCount = 1;
    desc.vertex.constants = &tile;
    desc.primitive.topology = topology;
    desc.primitive.cullMode = wgpu::CullMode::None;
    desc.depthStencil = &depth;
    desc.fragment = entry ? &fragment : nullptr;
    return pipelines.add_render(device, desc);
  };
  auto pipeline = [&](const char* label, const char* entry,
                      std::initializer_list<wgpu::TextureFormat> targets, bool write_depth,
                      wgpu::CompareFunction compare, bool add,
                      wgpu::PrimitiveTopology topology = wgpu::PrimitiveTopology::TriangleList) {
    return pipeline_of(draw, draw_layout, label, entry, targets, write_depth, compare, add,
                       topology);
  };
  using CF = wgpu::CompareFunction;
  t.p_depth = pipeline("terrain.depth", nullptr, {}, true, CF::Greater, false);
  t.p_draw =
      pipeline("terrain.draw", "fs_main", {kHdrFormat, kMotionFormat}, false, CF::Equal, false);
  // The default material's pair, each from its own module (the prepass and the colour pass of
  // one material share a vertex stage, so their depths are the same bits).
  t.has_plain = t.has_material && source.plain_too;
  t.plain = false;
  if (t.has_plain) {
    const wgpu::ShaderModule plain = gpu::create_shader(device, wgsl::terrain, "terrain.plain");
    const wgpu::PipelineLayout plain_layout = make_pipeline_layout(
        device, "terrain.plain", {ground, t.layout, sun_shadow_layout(device)});
    t.p_depth_plain = pipeline_of(plain, plain_layout, "terrain.depth.plain", nullptr, {}, true,
                                  CF::Greater, false);
    t.p_draw_plain = pipeline_of(plain, plain_layout, "terrain.draw.plain", "fs_main",
                                 {kHdrFormat, kMotionFormat}, false, CF::Equal, false);
  }
  if (source.overdraw_probe) {
    const auto r16 = wgpu::TextureFormat::R16Float;
    t.p_count_equal = pipeline("terrain.count.equal", "fs_count", {r16}, false, CF::Equal, true);
    t.p_count_greater =
        pipeline("terrain.count.greater", "fs_count", {r16}, true, CF::Greater, true);
  }
  if (t.wire) {
    t.p_wire = pipeline("terrain.wire", "fs_wire", {kWireFormat}, false, CF::GreaterEqual, false,
                        wgpu::PrimitiveTopology::LineList);
  }

  // The grid's half of the params never moves; prepare fills the levels.
  t.staged.info[1] = static_cast<float>(kTileQuads);
  t.staged.info[2] = kSink;
  t.staged.info[3] = kMorphStart;
  t.staged.field[0] = static_cast<float>(f.origin_x);
  t.staged.field[1] = static_cast<float>(f.origin_z);
  t.staged.field[2] = static_cast<float>(f.cell);
  t.staged.field_size[0] = w;
  t.staged.field_size[1] = h;
  t.staged.field_size[2] = static_cast<uint32_t>(t.pyramid_mips);
  t.staged.horizon_grid[0] = static_cast<float>(t.horizon.origin_x);
  t.staged.horizon_grid[1] = static_cast<float>(t.horizon.origin_z);
  t.staged.horizon_grid[2] = static_cast<float>(t.horizon.cell);
  t.staged.horizon_size[0] = static_cast<uint32_t>(t.horizon.width);
  t.staged.horizon_size[1] = static_cast<uint32_t>(t.horizon.height);
}

void prepare_terrain(gpu::Device& device, Terrain& t, const FrameView& view) {
  ClipLevel levels[kMaxLevels];
  clipmap_levels(view.eye[0], view.eye[2], t.base_spacing, t.levels, levels);
  for (int i = 0; i < t.levels; ++i) {
    t.staged.levels[i][0] = static_cast<float>(levels[i].origin_x);
    t.staged.levels[i][1] = static_cast<float>(levels[i].origin_z);
    t.staged.levels[i][2] = static_cast<float>(levels[i].spacing);
    t.staged.levels[i][3] = 0;
  }
  // The cull and the draw read the levels drawn; a level past them culls every tile.
  t.staged.info[0] = static_cast<float>(clipmap_levels_to(view.reach_m, t.base_spacing, t.levels));
  prepare_horizon(&device, t.horizon, view);
  std::memcpy(t.staged.horizon, t.horizon.blend, sizeof t.staged.horizon);
  device.queue.WriteBuffer(t.params, 0, &t.staged, sizeof t.staged);
  const uint32_t args[5] = {kIndexCount, 0, 0, 0, 0};
  device.queue.WriteBuffer(t.indirect, 0, args, sizeof args);
}

void encode_terrain_cull(Terrain& t, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                         wgpu::CommandEncoder& encoder, const wgpu::BindGroup& frame) {
  wgpu::ComputePassEncoder pass = rec.compute(encoder, "terrain.cull");
  PassStat& stat = rec.current();
  if (!t.normals_built) {
    pass.SetPipeline(pipelines.compute(t.p_normals));
    pass.SetBindGroup(0, t.normals_group);
    pass.DispatchWorkgroups((static_cast<uint32_t>(t.cols) + 7) / 8,
                            (static_cast<uint32_t>(t.rows) + 7) / 8);
    ++stat.dispatches;
    t.normals_built = true;
  }
  pass.SetPipeline(pipelines.compute(t.p_cull));
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, t.cull_group);
  pass.DispatchWorkgroups(static_cast<uint32_t>(t.levels));
  ++stat.dispatches;
  pass.End();
}

void encode_terrain_horizon(Terrain& t, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                            wgpu::CommandEncoder& encoder) {
  encode_horizon(t.horizon, pipelines, rec, encoder);
}

void bind_terrain_shadows(Terrain& t, const wgpu::BindGroup& shadows) { t.shadows = shadows; }

void bind_terrain_material(Terrain& t, const wgpu::BindGroup& material) { t.material = material; }

void set_terrain_plain(Terrain& t, bool on) { t.plain = on && t.has_plain; }

namespace {

// `material`: the pipeline is the game's material's (its group 3 bound), not the plain one's.
void draw_tiles(const Terrain& t, wgpu::RenderPassEncoder& pass, uint32_t pipeline_id,
                const gpu::PipelineSet& pipelines, const FrameGroup& frame, bool material = true) {
  pass.SetPipeline(pipelines.render(pipeline_id));
  pass.SetBindGroup(0, frame.ground);
  pass.SetBindGroup(1, t.group);
  pass.SetBindGroup(2, t.shadows);
  if (t.has_material && material) pass.SetBindGroup(3, t.material);
  pass.SetIndexBuffer(t.indices, wgpu::IndexFormat::Uint16);
  pass.DrawIndexedIndirect(t.indirect, 0);
}

wgpu::RenderPassDepthStencilAttachment depth_attachment(const FrameTargets& targets, bool clear) {
  wgpu::RenderPassDepthStencilAttachment depth{};
  depth.view = targets.depth_view;
  if (clear) {
    depth.depthLoadOp = wgpu::LoadOp::Clear;
    depth.depthStoreOp = wgpu::StoreOp::Store;
    depth.depthClearValue = 0.0f;  // reversed-z: 0 is infinitely far
  } else {
    depth.depthReadOnly = true;
  }
  return depth;
}

}  // namespace

void encode_terrain_depth(const Terrain& t, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                          wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                          const FrameGroup& frame) {
  const wgpu::RenderPassDepthStencilAttachment depth = depth_attachment(targets, true);
  wgpu::RenderPassDescriptor desc{};
  desc.depthStencilAttachment = &depth;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "terrain.depth");
  draw_tiles(t, pass, t.plain ? t.p_depth_plain : t.p_depth, pipelines, frame, !t.plain);
  ++rec.current().draws;
  pass.End();
}

void encode_terrain(const Terrain& t, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                    wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                    const FrameGroup& frame) {
  wgpu::RenderPassColorAttachment colours[2]{};
  colours[0].view = targets.hdr_view;
  colours[1].view = targets.motion_view;
  for (auto& c : colours) {
    c.loadOp = wgpu::LoadOp::Clear;
    c.storeOp = wgpu::StoreOp::Store;
    c.clearValue = {0, 0, 0, 0};
  }
  motion_ops(colours[1], targets);
  colours[0].clearValue = {0, 0, 0, 1};
  const wgpu::RenderPassDepthStencilAttachment depth = depth_attachment(targets, false);
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 2;
  desc.colorAttachments = colours;
  desc.depthStencilAttachment = &depth;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "terrain");
  draw_tiles(t, pass, t.plain ? t.p_draw_plain : t.p_draw, pipelines, frame, !t.plain);
  ++rec.current().draws;
  pass.End();
}

void encode_terrain_overdraw(const Terrain& t, const gpu::PipelineSet& pipelines,
                             wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                             const FrameGroup& frame, const wgpu::TextureView& count,
                             bool after_prepass) {
  wgpu::RenderPassColorAttachment colour{};
  colour.view = count;
  colour.loadOp = wgpu::LoadOp::Clear;
  colour.storeOp = wgpu::StoreOp::Store;
  colour.clearValue = {0, 0, 0, 0};
  const wgpu::RenderPassDepthStencilAttachment depth = depth_attachment(targets, !after_prepass);
  wgpu::RenderPassDescriptor desc{};
  desc.label = "terrain.overdraw";
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &colour;
  desc.depthStencilAttachment = &depth;
  wgpu::RenderPassEncoder pass = gpu::begin_render_pass(encoder, desc);
  draw_tiles(t, pass, after_prepass ? t.p_count_equal : t.p_count_greater, pipelines, frame);
  pass.End();
}

void encode_terrain_wire(const Terrain& t, const gpu::PipelineSet& pipelines,
                         wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                         const FrameGroup& frame, const wgpu::TextureView& colour, bool clear) {
  if (!t.wire) return;
  // The tiles the cull kept this frame: its instance count into the lines' draw.
  encoder.CopyBufferToBuffer(t.indirect, 4, t.wire_args, 4, 4);
  wgpu::RenderPassColorAttachment c{};
  c.view = colour;
  c.loadOp = clear ? wgpu::LoadOp::Clear : wgpu::LoadOp::Load;
  c.storeOp = wgpu::StoreOp::Store;
  c.clearValue = {0, 0, 0, 1};
  const wgpu::RenderPassDepthStencilAttachment depth = depth_attachment(targets, false);
  wgpu::RenderPassDescriptor desc{};
  desc.label = "terrain.wire";
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &c;
  desc.depthStencilAttachment = &depth;
  wgpu::RenderPassEncoder pass = gpu::begin_render_pass(encoder, desc);
  pass.SetPipeline(pipelines.render(t.p_wire));
  pass.SetBindGroup(0, frame.ground);
  pass.SetBindGroup(1, t.group);
  pass.SetBindGroup(2, t.shadows);
  if (t.has_material) pass.SetBindGroup(3, t.material);
  pass.SetIndexBuffer(t.wire_indices, wgpu::IndexFormat::Uint16);
  pass.DrawIndexedIndirect(t.wire_args, 0);
  pass.End();
}

}  // namespace ge::render
