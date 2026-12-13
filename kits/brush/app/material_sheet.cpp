// Every picture a 46 map's frame holds, as a sheet (material_sheet.hpp): the cells, the
// pipeline, a draw a cell.
//
// ge:summary The sheet of a 46 map's pictures: cells in a 20 by 15 grid, the pipeline, the draws
// ge:keywords material sheet r_showimages sheet_cells create_material_sheet encode_material_sheet
// ge:skill brush render
#include "brush/app/material_sheet.hpp"

#include <algorithm>

#include "brush/app/material_sheet.wgsl.hpp"
#include "render/frame.hpp"

namespace ge::brush::app {

namespace r = ge::render;

namespace {
constexpr uint32_t kAcross = 20, kDown = 15;
}  // namespace

std::vector<SheetCell> sheet_cells(std::span<const std::pair<uint32_t, uint32_t>> sizes,
                                   bool own_sizes) {
  std::vector<SheetCell> out;
  out.push_back({-1, 1, 1, -1, 0, {}});
  // Clip space is two wide and two high; the grid's cells are that over 20 and 15.
  const float w = 2.0f / float(kAcross), h = 2.0f / float(kDown);
  for (size_t i = 0; i < sizes.size(); ++i) {
    const float left = -1 + float(i % kAcross) * w;
    const auto row = uint32_t(i / kAcross);  // whole rows above
    const float top = 1 - float(row) * h;
    float cw = w, ch = h;
    if (own_sizes) {
      cw *= float(sizes[i].first) / 512.0f;
      ch *= float(sizes[i].second) / 512.0f;
    }
    out.push_back({left, top, left + cw, top - ch, 1, {}});
  }
  return out;
}

void create_material_sheet(gpu::Device& device, gpu::PipelineSet& pipelines, MaterialSheet& sheet,
                           wgpu::TextureFormat colour, wgpu::TextureFormat depth,
                           const wgpu::BindGroupLayout& pair_layout) {
  sheet.layout =
      r::make_layout(device, "material.sheet", {r::Slot::storage_read}, wgpu::ShaderStage::Vertex);
  const wgpu::ShaderModule module =
      gpu::create_shader(device, wgsl::material_sheet, "material.sheet");
  wgpu::ColorTargetState target{};
  target.format = colour;
  target.writeMask =
      wgpu::ColorWriteMask::Red | wgpu::ColorWriteMask::Green | wgpu::ColorWriteMask::Blue;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_main";
  fragment.targetCount = 1;
  fragment.targets = &target;
  wgpu::DepthStencilState over{};
  over.format = depth;
  over.depthWriteEnabled = false;
  over.depthCompare = wgpu::CompareFunction::Always;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "material.sheet";
  desc.layout = r::make_pipeline_layout(device, "material.sheet", {sheet.layout, pair_layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.depthStencil = &over;
  desc.fragment = &fragment;
  sheet.pipeline = pipelines.add_render(device, desc);
  sheet.made = true;
}

void prepare_material_sheet(gpu::Device& device, MaterialSheet& sheet,
                            std::span<const std::pair<uint32_t, uint32_t>> sizes, int mode) {
  sheet.count = 0;
  if (!sheet.made || mode <= 0) return;
  const std::vector<SheetCell> cells = sheet_cells(sizes, mode == 2);
  const auto need = uint32_t(cells.size());
  if (need > sheet.room) {
    sheet.room = need;
    sheet.cells = r::make_buffer(device, "material.sheet.cells", uint64_t(need) * sizeof(SheetCell),
                                 wgpu::BufferUsage::Storage);
    sheet.group = r::make_group(device, "material.sheet", sheet.layout, {sheet.cells});
  }
  device.queue.WriteBuffer(sheet.cells, 0, cells.data(), cells.size() * sizeof(SheetCell));
  sheet.count = need;
}

void encode_material_sheet(const MaterialSheet& sheet, const gpu::PipelineSet& pipelines,
                           wgpu::RenderPassEncoder& pass,
                           const std::function<const wgpu::BindGroup&(uint32_t)>& group_of) {
  if (sheet.count == 0) return;
  pass.SetPipeline(pipelines.render(sheet.pipeline));
  pass.SetBindGroup(0, sheet.group);
  // The black cell over everything binds the first picture, shown at nothing.
  for (uint32_t i = 0; i < sheet.count; ++i) {
    pass.SetBindGroup(1, group_of(i == 0 ? 0 : i - 1));
    pass.Draw(6, 1, 0, i);
  }
}

}  // namespace ge::brush::app
