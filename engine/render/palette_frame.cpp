// A palette frame's targets, tables and pipelines, its faces' buffers, and its two passes.
//
// ge:summary A palette frame: targets, the light tables' upload, faces, sprites' runs, the show
// ge:keywords render palette frame numbers r8uint light-table upload faces sprites shadow copy show
// ge:skill render
// ge:test tests/render_palette_light_test.cpp
#include "render/palette_frame.hpp"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <vector>

#include "render/palette_frame.wgsl.hpp"
#include "render/palette_show.wgsl.hpp"
#include "render/sprites_numbers.wgsl.hpp"

namespace ge::render {

namespace {

using BU = wgpu::BufferUsage;
using TU = wgpu::TextureUsage;
constexpr wgpu::TextureFormat kNumberFormat = wgpu::TextureFormat::R8Uint;

// palette_light.wgsl's PaletteView and PaletteRule.
struct GpuView {
  float view_proj[16];
  float eye[4];
  float look[4];
  uint32_t info[4];
  uint32_t show[4];
};
static_assert(sizeof(GpuView) == 128, "match palette_light.wgsl's PaletteView");
struct GpuRule {
  uint32_t lights, steps, first, inverse;
  float scale;
  uint32_t pad[3];
};
static_assert(sizeof(GpuRule) == 32, "match palette_light.wgsl's PaletteRule");
static_assert(sizeof(PaletteVertex) == 24, "match palette_frame.wgsl's Vertex");
static_assert(sizeof(PaletteSurface) == 32, "match palette_frame.wgsl's Surface");

wgpu::BindGroupLayout faces_layout(gpu::Device& device) {
  return make_layout(device, "palette.faces", {Slot::storage_read, Slot::storage_read},
                     wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
}

void regroup(gpu::Device& device, PaletteFrame& f) {
  if (!f.numbers || !f.tables || !f.palettes) return;
  f.group = make_group(device, "palette", f.layout, {f.view, f.tables, f.under.CreateView()});
  f.show_group =
      make_group(device, "palette.show", f.show_layout, {f.view, f.numbers_view, f.palettes});
}

// One pipeline into the numbers, its depth rule by kind.
uint32_t add_numbers(gpu::Device& device, gpu::PipelineSet& pipelines, const char* name,
                     const wgpu::ShaderModule& module, const wgpu::PipelineLayout& layout,
                     const char* fragment_entry, bool depth_write, wgpu::CompareFunction compare) {
  wgpu::ColorTargetState colour{};
  colour.format = kNumberFormat;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = fragment_entry;
  fragment.targetCount = 1;
  fragment.targets = &colour;
  wgpu::DepthStencilState depth{};
  depth.format = kDepthFormat;
  depth.depthWriteEnabled = depth_write;
  depth.depthCompare = compare;  // reversed z
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = name;
  desc.layout = layout;
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.primitive.cullMode = wgpu::CullMode::None;
  desc.depthStencil = &depth;
  desc.fragment = &fragment;
  return pipelines.add_render(device, desc);
}

}  // namespace

void create_palette_surfaces(gpu::Device& device, PaletteSurfaces& faces, uint32_t vertices,
                             uint32_t surfaces) {
  faces.vertices = make_buffer(device, "palette.vertices",
                               std::max(vertices, 1u) * sizeof(PaletteVertex), BU::Storage);
  faces.surfaces = make_buffer(device, "palette.surfaces",
                               std::max(surfaces, 1u) * sizeof(PaletteSurface), BU::Storage);
  faces.group =
      make_group(device, "palette.faces", faces_layout(device), {faces.vertices, faces.surfaces});
  faces.count = 0;
}

void write_palette_vertices(gpu::Device& device, PaletteSurfaces& faces, uint32_t first,
                            std::span<const PaletteVertex> vertices) {
  if (vertices.empty()) return;
  device.queue.WriteBuffer(faces.vertices, first * sizeof(PaletteVertex), vertices.data(),
                           vertices.size_bytes());
  faces.count = std::max(faces.count, first + static_cast<uint32_t>(vertices.size()));
}

void write_palette_surfaces(gpu::Device& device, PaletteSurfaces& faces, uint32_t first,
                            std::span<const PaletteSurface> surfaces) {
  if (surfaces.empty()) return;
  device.queue.WriteBuffer(faces.surfaces, first * sizeof(PaletteSurface), surfaces.data(),
                           surfaces.size_bytes());
}

void size_palette_frame(gpu::Device& device, PaletteFrame& f, uint32_t width, uint32_t height) {
  f.width = width;
  f.height = height;
  f.numbers = make_texture(device, "palette.numbers", width, height, 1, kNumberFormat,
                           TU::RenderAttachment | TU::TextureBinding | TU::CopySrc);
  f.under = make_texture(device, "palette.under", width, height, 1, kNumberFormat,
                         TU::TextureBinding | TU::CopyDst);
  f.depth =
      make_texture(device, "palette.depth", width, height, 1, kDepthFormat, TU::RenderAttachment);
  f.numbers_view = f.numbers.CreateView();
  f.depth_view = f.depth.CreateView();
  regroup(device, f);
}

void set_palette_light(gpu::Device& device, PaletteFrame& f, std::span<const uint8_t> table,
                       std::span<const PaletteLightRule> rules) {
  GpuRule heads[kPaletteRules]{};
  std::vector<uint8_t> bytes(table.begin(), table.end());
  f.light_rows = static_cast<uint32_t>(table.size() / 256);
  for (size_t i = 0; i < kPaletteRules; ++i) {
    const PaletteLightRule still;  // row 0 at any light and distance
    const PaletteLightRule& r = i < rules.size() ? rules[i] : still;
    heads[i].lights = std::max(r.lights, 1u);
    heads[i].steps = std::max(r.steps, 1u);
    heads[i].first = static_cast<uint32_t>(bytes.size());
    heads[i].inverse = r.inverse ? 1 : 0;
    heads[i].scale = r.scale;
    bytes.insert(bytes.end(), r.rows.begin(), r.rows.end());
    bytes.resize(heads[i].first + size_t{heads[i].lights} * heads[i].steps, 0);
  }
  bytes.resize((bytes.size() + 3) / 4 * 4, 0);
  const size_t size = sizeof heads + bytes.size();
  if (!f.tables || f.tables.GetSize() != size) {
    f.tables = make_buffer(device, "palette.tables", size, BU::Storage);
    regroup(device, f);
  }
  device.queue.WriteBuffer(f.tables, 0, heads, sizeof heads);
  device.queue.WriteBuffer(f.tables, sizeof heads, bytes.data(), bytes.size());
}

void set_palettes(gpu::Device& device, PaletteFrame& f, std::span<const uint8_t> palettes) {
  f.palette_count = std::max(static_cast<uint32_t>(palettes.size() / 768), 1u);
  std::vector<uint8_t> bytes(size_t{f.palette_count} * 1024, 255);
  for (size_t i = 0; i < palettes.size() / 768 * 256; ++i) {
    for (size_t k = 0; k < 3; ++k) bytes[i * 4 + k] = palettes[i * 3 + k];
  }
  if (!f.palettes || f.palettes.GetSize() != bytes.size()) {
    f.palettes = make_buffer(device, "palette.palettes", bytes.size(), BU::Storage);
    regroup(device, f);
  }
  device.queue.WriteBuffer(f.palettes, 0, bytes.data(), bytes.size());
}

void create_palette_frame(gpu::Device& device, gpu::PipelineSet& pipelines, PaletteFrame& f,
                          const Sprites& sprites, uint32_t width, uint32_t height,
                          wgpu::TextureFormat output) {
  const auto vf = wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment;
  f.layout =
      make_layout(device, "palette", {Slot::uniform, Slot::storage_shade, Slot::texture_uint}, vf);
  f.show_layout = make_layout(device, "palette.show",
                              {Slot::uniform, Slot::texture_uint, Slot::storage_shade}, vf);
  f.view = make_buffer(device, "palette.view", sizeof(GpuView), BU::Uniform);
  size_palette_frame(device, f, width, height);
  set_palette_light(device, f, {}, {});
  set_palettes(device, f, {});

  constexpr auto greater = wgpu::CompareFunction::Greater, always = wgpu::CompareFunction::Always;
  const wgpu::PipelineLayout faces = make_pipeline_layout(
      device, "palette.faces", {f.layout, sprites.layout, faces_layout(device)});
  f.p_faces = add_numbers(device, pipelines, "palette.faces",
                          gpu::create_shader(device, wgsl::palette_frame, "palette_frame"), faces,
                          "fs_main", true, greater);
  const wgpu::ShaderModule module =
      gpu::create_shader(device, wgsl::sprites_numbers, "sprites_numbers");
  const wgpu::PipelineLayout flat =
      make_pipeline_layout(device, "palette.sprites", {f.layout, sprites.layout});
  // In SpriteRun::Kind's order.
  f.p_sprites[0] = add_numbers(device, pipelines, "palette.sprites.cutout", module, flat,
                               "fs_number", true, greater);
  f.p_sprites[1] = add_numbers(device, pipelines, "palette.sprites.blend", module, flat,
                               "fs_number", false, greater);
  f.p_sprites[2] = add_numbers(device, pipelines, "palette.sprites.top", module, flat, "fs_number",
                               false, always);
  f.p_sprites[3] = add_numbers(device, pipelines, "palette.sprites.shadow", module, flat,
                               "fs_shadow", false, greater);
  f.p_sprites[4] = add_numbers(device, pipelines, "palette.sprites.top-shadow", module, flat,
                               "fs_shadow", false, always);

  const wgpu::ShaderModule show = gpu::create_shader(device, wgsl::palette_show, "palette_show");
  wgpu::ColorTargetState colour{};
  colour.format = output;
  wgpu::FragmentState fragment{};
  fragment.module = show;
  fragment.entryPoint = "fs_main";
  fragment.targetCount = 1;
  fragment.targets = &colour;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "palette.show";
  desc.layout = make_pipeline_layout(device, "palette.show", {f.show_layout});
  desc.vertex.module = show;
  desc.vertex.entryPoint = "vs_main";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.fragment = &fragment;
  f.p_show = pipelines.add_render(device, desc);
}

void prepare_palette_frame(gpu::Device& device, PaletteFrame& f, const FrameView& view,
                           const PaletteSight& sight) {
  const CameraMatrices m =
      camera_matrices(view, static_cast<double>(f.width) / std::max(f.height, 1u));
  GpuView g{};
  std::memcpy(g.view_proj, m.view_proj.m, sizeof g.view_proj);
  for (int k = 0; k < 3; ++k) {
    g.eye[k] = static_cast<float>(view.eye[k]);
    g.look[k] = -m.view.m[k * 4 + 2];
  }
  g.info[0] = f.width;
  g.info[1] = f.height;
  g.info[2] = static_cast<uint32_t>(sight.row + 1);
  g.info[3] = std::min(sight.palette, f.palette_count - 1);
  g.show[0] = f.light_rows;
  device.queue.WriteBuffer(f.view, 0, &g, sizeof g);
  f.clear = sight.clear;
}

void encode_palette_frame(const PaletteFrame& f, const PaletteSurfaces& faces,
                          const Sprites& sprites, const gpu::PipelineSet& pipelines,
                          FrameRecorder& rec, wgpu::CommandEncoder& encoder) {
  int parts = 1;
  for (const SpriteRun& run : sprites.runs) parts += run.copies ? 1 : 0;
  auto open = [&](int part) {
    wgpu::RenderPassColorAttachment colour{};
    colour.view = f.numbers_view;
    colour.loadOp = part == 0 ? wgpu::LoadOp::Clear : wgpu::LoadOp::Load;
    colour.storeOp = wgpu::StoreOp::Store;
    colour.clearValue = {static_cast<double>(f.clear), 0, 0, 0};
    wgpu::RenderPassDepthStencilAttachment depth{};
    depth.view = f.depth_view;
    depth.depthLoadOp = part == 0 ? wgpu::LoadOp::Clear : wgpu::LoadOp::Load;
    depth.depthStoreOp = part == parts - 1 ? wgpu::StoreOp::Discard : wgpu::StoreOp::Store;
    depth.depthClearValue = 0;
    wgpu::RenderPassDescriptor desc{};
    desc.colorAttachmentCount = 1;
    desc.colorAttachments = &colour;
    desc.depthStencilAttachment = &depth;
    wgpu::RenderPassEncoder pass = rec.render_part(encoder, desc, "palette", part, parts);
    pass.SetBindGroup(0, f.group);
    pass.SetBindGroup(1, sprites.group);
    return pass;
  };
  wgpu::RenderPassEncoder pass = open(0);
  if (faces.count > 0) {
    pass.SetPipeline(pipelines.render(f.p_faces));
    pass.SetBindGroup(2, faces.group);
    pass.Draw(faces.count, 1, 0, 0);
    ++rec.current().draws;
  }
  int part = 1;
  for (const SpriteRun& run : sprites.runs) {
    if (run.copies) {
      pass.End();
      copy_behind(run, encoder, f.numbers, f.under);
      pass = open(part++);
    }
    pass.SetPipeline(pipelines.render(f.p_sprites[static_cast<size_t>(run.kind)]));
    pass.Draw(6, run.count, 0, run.first);
    ++rec.current().draws;
  }
  pass.End();
}

void encode_palette_show(const PaletteFrame& f, const gpu::PipelineSet& pipelines,
                         FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                         const wgpu::TextureView& out) {
  wgpu::RenderPassColorAttachment colour{};
  colour.view = out;
  colour.loadOp = wgpu::LoadOp::Clear;
  colour.storeOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &colour;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "palette.show");
  pass.SetPipeline(pipelines.render(f.p_show));
  pass.SetBindGroup(0, f.show_group);
  pass.Draw(3, 1, 0, 0);
  ++rec.current().draws;
  pass.End();
}

}  // namespace ge::render
