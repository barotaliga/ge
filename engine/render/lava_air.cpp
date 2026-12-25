// The air over a lava on the GPU: a pool's map of its melt, the coarse targets, the pipelines.
//
// ge:summary The lava air's pipelines, a pool's melt map with its mips, tops and coarse targets
// ge:keywords render lava air smoke pipelines air-map mips tops coarse targets upload
// ge:skill render water
// ge:test tests/render_lava_air_test.cpp
#include "render/lava_air.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

#include "render/lava_air.wgsl.hpp"
#include "render/lava_air_map.wgsl.hpp"
#include "render/lava_air_up.wgsl.hpp"
#include "render/lava_heat.hpp"

namespace ge::render {

namespace {

struct GpuMapRow {
  float box[4], map[4], tile[4], tops[4];  // lava_air_map.wgsl's AirMapRow
};
struct GpuAirRow {
  float map[4], size[4], gas[4], tint[4];  // lava_air.wgsl's AirRow
};

void put(float* out, double a, double b, double c, double d) {
  out[0] = static_cast<float>(a);
  out[1] = static_cast<float>(b);
  out[2] = static_cast<float>(c);
  out[3] = static_cast<float>(d);
}

wgpu::TextureView level(const wgpu::Texture& t, uint32_t mip) {
  wgpu::TextureViewDescriptor d{};
  d.baseMipLevel = mip;
  d.mipLevelCount = 1;
  return t.CreateView(&d);
}

wgpu::BlendState premultiplied() {
  wgpu::BlendState over{};
  over.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::One,
                wgpu::BlendFactor::OneMinusSrcAlpha};
  over.alpha = over.color;
  return over;
}

bool same(const AirMapShape& a, const AirMapShape& b) {
  return a.nx == b.nx && a.nz == b.nz && a.cell == b.cell && a.x == b.x && a.z == b.z;
}

void upload_tops(gpu::Device& device, LavaAir::Pool& p) {
  // Whole words, and never an empty buffer.
  std::vector<uint8_t> bytes = p.tops;
  bytes.resize(std::max<size_t>((bytes.size() + 3) / 4 * 4, 4), 0);
  if (!p.tops_buffer || p.tops_buffer.GetSize() < bytes.size()) {
    p.tops_buffer = make_buffer(device, "lava.air.tops", bytes.size(), wgpu::BufferUsage::Storage);
    p.lake = -1;  // its groups are made anew
  }
  device.queue.WriteBuffer(p.tops_buffer, 0, bytes.data(), bytes.size());
  p.tops_new = false;
}

}  // namespace

AirMapShape air_map_shape(const std::array<double, 4>& box) {
  const double w = std::max(box[2] - box[0], 0.0) + 2 * kAirMargin;
  const double d = std::max(box[3] - box[1], 0.0) + 2 * kAirMargin;
  AirMapShape s;
  s.cell = std::max(kAirCell, std::max(w, d) / kAirMapMost);
  constexpr uint32_t whole = 1u << (kAirMips - 1);
  const auto cells = [&](double m) {
    const auto n = static_cast<uint32_t>(std::ceil(m / s.cell - 1e-6));
    return std::clamp((n + whole - 1) / whole * whole, whole, kAirMapMost);
  };
  s.nx = cells(w);
  s.nz = cells(d);
  s.x = 0.5 * (box[0] + box[2]) - 0.5 * s.nx * s.cell;
  s.z = 0.5 * (box[1] + box[3]) - 0.5 * s.nz * s.cell;
  return s;
}

void create_lava_air(gpu::Device& device, gpu::PipelineSet& pipelines, LavaAir& air,
                     const wgpu::BindGroupLayout& frame, const wgpu::BindGroupLayout& body) {
  air.map_layout = make_layout(device, "lava.air.map",
                               {Slot::uniform, Slot::storage_shade, Slot::storage_shade,
                                Slot::texture_raw, Slot::texture, Slot::sampler, Slot::store_2d},
                               wgpu::ShaderStage::Compute);
  air.half_layout = make_layout(device, "lava.air.half", {Slot::store_2d, Slot::texture_raw},
                                wgpu::ShaderStage::Compute);
  air.march_layout = make_layout(device, "lava.air", {Slot::uniform, Slot::texture},
                                 wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  air.up_layout =
      make_layout(device, "lava.air.up", {Slot::texture, Slot::texture_raw, Slot::texture_raw},
                  wgpu::ShaderStage::Fragment);
  const auto compute = [&](const char* entry, const char* label,
                           const wgpu::BindGroupLayout& layout) {
    wgpu::ComputePipelineDescriptor cd{};
    cd.label = label;
    cd.layout = make_pipeline_layout(device, label, {layout});
    cd.compute.module = gpu::create_shader(device, wgsl::lava_air_map, label);
    cd.compute.entryPoint = entry;
    return pipelines.add_compute(device, cd);
  };
  air.p_map = compute("cs_map", "lava.air.map", air.map_layout);
  air.p_half = compute("cs_half", "lava.air.half", air.half_layout);

  const wgpu::BlendState over = premultiplied();
  wgpu::ColorTargetState colours[2] = {};
  colours[0].format = kHdrFormat;
  colours[0].blend = &over;
  colours[1].format = wgpu::TextureFormat::R32Float;
  wgpu::FragmentState fragment{};
  const wgpu::ShaderModule march = gpu::create_shader(device, wgsl::lava_air, "lava.air");
  fragment.module = march;
  fragment.entryPoint = "fs_air";
  fragment.targetCount = 2;
  fragment.targets = colours;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "lava.air";
  desc.layout = make_pipeline_layout(device, "lava.air", {frame, body, air.march_layout});
  desc.vertex.module = fragment.module;
  desc.vertex.entryPoint = "vs_air";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.primitive.cullMode = wgpu::CullMode::Back;
  desc.fragment = &fragment;
  air.p_march = pipelines.add_render(device, desc);

  colours[1].format = kMotionFormat;
  colours[1].writeMask = wgpu::ColorWriteMask::Blue;
  fragment.module = gpu::create_shader(device, wgsl::lava_air_up, "lava.air.up");
  fragment.entryPoint = "fs_up";
  wgpu::DepthStencilState depth{};
  depth.format = kDepthFormat;
  depth.depthWriteEnabled = false;
  depth.depthCompare = wgpu::CompareFunction::Always;
  desc.label = "lava.air.up";
  desc.layout = make_pipeline_layout(device, "lava.air.up", {frame, air.up_layout});
  desc.vertex.module = fragment.module;
  desc.vertex.entryPoint = "vs_full";
  desc.primitive.cullMode = wgpu::CullMode::None;
  desc.depthStencil = &depth;
  air.p_up = pipelines.add_render(device, desc);

  // The embers: light added to the picture, behind what stands before them.
  wgpu::BlendState add = over;
  add.color.dstFactor = add.alpha.dstFactor = wgpu::BlendFactor::One;
  colours[0].blend = &add;
  fragment.module = march;
  fragment.entryPoint = "fs_ember";
  depth.depthCompare = wgpu::CompareFunction::Greater;
  desc.label = "lava.air.embers";
  desc.layout = make_pipeline_layout(device, "lava.air.embers", {frame, body, air.march_layout});
  desc.vertex.module = march;
  desc.vertex.entryPoint = "vs_ember";
  air.p_ember = pipelines.add_render(device, desc);
}

void create_lava_air_targets(gpu::Device& device, LavaAir& air, const FrameTargets& targets,
                             const wgpu::TextureView& scene_depth) {
  // A ray for every two pixels at 1080 lines, every three at 1440, every four past 1800.
  air.block = targets.height > 1300 ? 4 : targets.height > 700 ? 3 : 2;
  const uint32_t w = (targets.width + air.block - 1) / air.block;
  const uint32_t h = (targets.height + air.block - 1) / air.block;
  const auto usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding;
  air.gas = make_texture(device, "lava.air.gas", w, h, 1, kHdrFormat, usage);
  air.depth = make_texture(device, "lava.air.depth", w, h, 1, wgpu::TextureFormat::R32Float, usage);
  air.gas_view = air.gas.CreateView();
  air.depth_view = air.depth.CreateView();
  air.up_group =
      make_group(device, "lava.air.up", air.up_layout, {air.gas_view, air.depth_view, scene_depth});
}

namespace {

LavaAir::Pool& pool_of(LavaAir& air, int index) {
  if (air.pools.size() <= static_cast<size_t>(index))
    air.pools.resize(static_cast<size_t>(index) + 1);
  return air.pools[static_cast<size_t>(index)];
}

void make_pool(gpu::Device& device, const LavaAir& air, const Lava& lava, LavaAir::Pool& p,
               const AirMapShape& shape, int lake) {
  p.shape = shape;
  p.lake = lake;
  if (!p.row) {
    p.row = make_buffer(device, "lava.air.map", sizeof(GpuMapRow), wgpu::BufferUsage::Uniform);
    p.march_row = make_buffer(device, "lava.air", sizeof(GpuAirRow), wgpu::BufferUsage::Uniform);
  }
  p.map = make_texture(
      device, "lava.air.map", shape.nx, shape.nz, 1, wgpu::TextureFormat::RGBA16Float,
      wgpu::TextureUsage::StorageBinding | wgpu::TextureUsage::TextureBinding, kAirMips);
  const Lava::Lake& l = lava.lakes[static_cast<size_t>(lake)];
  for (int h = 0; h < 2; ++h)
    p.map_groups[h] = make_group(device, "lava.air.map", air.map_layout,
                                 {p.row, l.rafts, p.tops_buffer, l.map.CreateView(),
                                  l.heats[h].CreateView(), lava.skin_sampler, level(p.map, 0)});
  p.halves.clear();
  for (uint32_t m = 1; m < kAirMips; ++m)
    p.halves.push_back(make_group(device, "lava.air.half", air.half_layout,
                                  {level(p.map, m), level(p.map, m - 1)}));
  p.march_group =
      make_group(device, "lava.air", air.march_layout, {p.march_row, p.map.CreateView()});
}

}  // namespace

void set_air_tops(LavaAir& air, int index, int nx, int nz, std::span<const uint8_t> tops) {
  LavaAir::Pool& p = pool_of(air, index);
  const bool set = nx > 0 && nz > 0 && tops.size() == static_cast<size_t>(nx) * nz;
  if (set && p.tops_x == nx && p.tops_z == nz &&
      std::equal(tops.begin(), tops.end(), p.tops.begin()))
    return;
  p.tops_x = set ? nx : 0;
  p.tops_z = set ? nz : 0;
  p.tops.assign(tops.begin(), set ? tops.end() : tops.begin());
  p.tops_new = true;
  p.heat_new = true;
}

bool prepare_heat_cover(gpu::Device& device, LavaAir& air, int index,
                        const std::array<double, 4>& box) {
  LavaAir::Pool& p = pool_of(air, index);
  if (!p.heat_new) return false;
  p.heat_new = false;
  std::vector<uint8_t> cells;
  if (p.tops_x > 0)
    cells = heat_cover(p.tops_x, p.tops_z, (box[2] - box[0]) / p.tops_x,
                       (box[3] - box[1]) / p.tops_z, p.tops);
  const bool open = cells.empty();
  if (open) cells = {0, 255};
  const wgpu::Extent3D size{open ? 1 : static_cast<uint32_t>(p.tops_x),
                            open ? 1 : static_cast<uint32_t>(p.tops_z), 1};
  const bool other =
      !p.heat || p.heat.GetWidth() != size.width || p.heat.GetHeight() != size.height;
  if (other)
    p.heat = make_texture(device, "lava.heat.cover", size.width, size.height, 1,
                          wgpu::TextureFormat::RG8Unorm,
                          wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst);
  wgpu::TexelCopyTextureInfo to{};
  to.texture = p.heat;
  wgpu::TexelCopyBufferLayout layout{};
  layout.bytesPerRow = size.width * 2;
  layout.rowsPerImage = size.height;
  device.queue.WriteTexture(&to, cells.data(), cells.size(), &layout, &size);
  return other;
}

void prepare_air_pool(gpu::Device& device, LavaAir& air, const Lava& lava, int index,
                      const AirPool& pool, double ahead) {
  LavaAir::Pool& p = pool_of(air, index);
  p.wanted = pool.density > 0;
  if (!p.wanted) return;
  if (p.tops_new) upload_tops(device, p);
  const AirMapShape shape = air_map_shape(pool.box);
  if (p.lake != pool.lake || !same(p.shape, shape))
    make_pool(device, air, lava, p, shape, pool.lake);
  GpuMapRow row{};
  for (size_t i = 0; i < 4; ++i) row.box[i] = static_cast<float>(pool.box[i]);
  put(row.map, shape.x, shape.z, shape.cell, pool.kelvin);
  put(row.tile, pool.offset[0], pool.offset[1], ahead, 0);
  put(row.tops, p.tops_x, p.tops_z, kAirTop, 0);
  device.queue.WriteBuffer(p.row, 0, &row, sizeof row);
  GpuAirRow march{};
  put(march.map, shape.x, shape.z, shape.cell, kAirMips - 1);
  put(march.size, shape.nx * shape.cell, shape.nz * shape.cell, kAirTop, air.block);
  put(march.gas, pool.density, std::max(pool.scale_m, 0.05), pool.climb_mps, 0);
  put(march.tint, pool.albedo[0], pool.albedo[1], pool.albedo[2], pool.gain);
  device.queue.WriteBuffer(p.march_row, 0, &march, sizeof march);
}

void encode_air_maps(const LavaAir& air, const Lava& lava, const gpu::PipelineSet& pipelines,
                     wgpu::ComputePassEncoder& pass, FrameRecorder& rec) {
  for (const LavaAir::Pool& p : air.pools) {
    if (!p.wanted) continue;
    pass.SetPipeline(pipelines.compute(air.p_map));
    pass.SetBindGroup(0, p.map_groups[lava.lakes[static_cast<size_t>(p.lake)].heat]);
    pass.DispatchWorkgroups((p.shape.nx + 7) / 8, (p.shape.nz + 7) / 8);
    pass.SetPipeline(pipelines.compute(air.p_half));
    for (uint32_t m = 1; m < kAirMips; ++m) {
      pass.SetBindGroup(0, p.halves[m - 1]);
      pass.DispatchWorkgroups(((p.shape.nx >> m) + 7) / 8, ((p.shape.nz >> m) + 7) / 8);
    }
    rec.current().dispatches += kAirMips;
  }
}

}  // namespace ge::render
