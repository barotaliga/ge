// The living light's morph pipelines (morph.wgsl with `living` on), the shade tiles' draws and the
// lit draws.
//
// ge:summary Defines the living morph pipelines, the casts dealt to the shade tiles, their pass
// ge:keywords morph relight living vs_shade casts shade-tile viewport
// ge:skill render
// ge:test tests/render_relight_test.cpp
#include "render/morph_living.hpp"

#include <array>
#include <cstring>

#include "render/morph.wgsl.hpp"

namespace ge::render {

namespace {

struct GpuCast {
  float view[16];
  uint32_t who[4];
};
static_assert(sizeof(GpuCast) == 80, "match morph.wgsl's Cast");

constexpr std::array<std::string_view, 1> kLiving = {"living"};
constexpr std::array<std::string_view, 2> kLivingMaterial = {"living", "material"};
constexpr std::array<std::string_view, 2> kDrawn = {"vs_main", "fs_main"};
constexpr std::array<std::string_view, 5> kEntries = {"vs_main", "fs_main", "vs_shade", "vs_flake",
                                                      "fs_flake"};

}  // namespace

void create_morph_living(gpu::Device& device, gpu::PipelineSet& pipelines, MorphLiving& living,
                         const Morph& morph, const wgpu::BindGroupLayout& frame,
                         const Relight& relight) {
  living.casts =
      make_buffer(device, "morph.casts", kMorphCasts * sizeof(GpuCast), wgpu::BufferUsage::Storage);
  living.casts_layout =
      make_layout(device, "morph.casts", {Slot::storage_read}, wgpu::ShaderStage::Vertex);
  living.casts_group = make_group(device, "morph.casts", living.casts_layout, {living.casts});
  living.none_layout = make_layout(device, "morph.none", {}, wgpu::ShaderStage::Fragment);
  living.none_group = make_group(device, "morph.none", living.none_layout, {});
  living.staged.reserve(kMorphCasts);
  if (morph.material_layout) {
    living.p_material = pipelines.find("morph.living.material.draw");
    living.p_material_blend = pipelines.find("morph.living.material.blend");
    if (living.p_material == gpu::PipelineSet::kNone ||
        living.p_material_blend == gpu::PipelineSet::kNone)
      add_morph_draws(
          device, pipelines, "morph.living.material",
          gpu::create_shader(device, wgsl::morph, gpu::ShaderCut{kLivingMaterial, kDrawn}, "morph"),
          make_pipeline_layout(device, "morph.living.material",
                               {frame, morph.layout, morph.material_layout, relight.figure_layout}),
          &living.p_material, &living.p_material_blend);
  }
  if (const uint32_t solid = pipelines.find("morph.living.draw"),
      blend = pipelines.find("morph.living.blend"), shade = pipelines.find("morph.shade"),
      flakes = pipelines.find("morph.living.flakes");
      solid != gpu::PipelineSet::kNone && blend != gpu::PipelineSet::kNone &&
      shade != gpu::PipelineSet::kNone &&
      flakes != gpu::PipelineSet::kNone) {  // the models read again: the same pipelines
    living.p_draw = solid;
    living.p_blend = blend;
    living.p_shade = shade;
    living.p_flakes = flakes;
    return;
  }
  const wgpu::ShaderModule module =
      gpu::create_shader(device, wgsl::morph, gpu::ShaderCut{kLiving, kEntries}, "morph");
  const wgpu::PipelineLayout drawn = make_pipeline_layout(
      device, "morph.living", {frame, morph.layout, living.none_layout, relight.figure_layout});
  add_morph_draws(device, pipelines, "morph.living", module, drawn, &living.p_draw,
                  &living.p_blend);
  living.p_flakes = add_flakes(device, pipelines, "morph.living.flakes", module, drawn);
  // Depth alone, from the lamp, the faces turned toward it left out: a tile holds each part's far
  // side, so a lit face never meets its own depth. A tile's axes are the shader's, mirrored against
  // a camera's, which turns the winding round.
  wgpu::DepthStencilState depth{};
  depth.format = wgpu::TextureFormat::Depth32Float;
  depth.depthWriteEnabled = true;
  depth.depthCompare = wgpu::CompareFunction::Less;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "morph.shade";
  desc.layout =
      make_pipeline_layout(device, "morph.shade", {frame, morph.self_layout, living.casts_layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_shade";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.primitive.frontFace = wgpu::FrontFace::CW;
  desc.primitive.cullMode = wgpu::CullMode::Front;
  desc.depthStencil = &depth;
  living.p_shade = pipelines.add_render(device, desc);
}

void prepare_morph_shades(gpu::Device& device, MorphLiving& living, const Morph& morph,
                          const Relight& relight) {
  living.staged.clear();
  std::array<GpuCast, kMorphCasts> table;
  for (uint32_t p = 0; p < relight.pairs.size(); p++) {
    for (uint32_t k = 0; k < morph.solid && living.staged.size() < kMorphCasts; k++) {
      if (morph.staged_figures[k] != static_cast<int32_t>(relight.pairs[p].figure)) continue;
      GpuCast& c = table[living.staged.size()];
      std::memcpy(c.view, relight.pairs[p].view, sizeof c.view);
      c.who[0] = k;
      c.who[1] = c.who[2] = c.who[3] = 0;
      living.staged.push_back({p, k});
    }
  }
  if (!living.staged.empty())
    device.queue.WriteBuffer(living.casts, 0, table.data(), living.staged.size() * sizeof(GpuCast));
}

void encode_morph_shades(const MorphLiving& living, const Morph& morph, const Relight& relight,
                         const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                         wgpu::CommandEncoder& encoder, const wgpu::BindGroup& frame) {
  if (living.staged.empty()) return;  // no pair is read either: its figure had nothing to draw
  wgpu::RenderPassEncoder pass = open_relight_shades(relight, rec, encoder);
  pass.SetPipeline(pipelines.render(living.p_shade));
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, morph.self_group);
  pass.SetBindGroup(2, living.casts_group);
  for (uint32_t c = 0; c < living.staged.size(); c++) {
    const RelightPair& p = relight.pairs[living.staged[c].pair];
    const auto side = static_cast<float>(p.side);
    pass.SetViewport(static_cast<float>(p.x), static_cast<float>(p.y), side, side, 0, 1);
    pass.Draw(morph.index_counts[morph.staged_models[living.staged[c].draw]], 1, 0, c);
    rec.current().draws++;
  }
  pass.End();
}

void draw_morph_living(const MorphLiving& living, const Morph& morph, const Relight& relight,
                       const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                       wgpu::RenderPassEncoder& pass, const wgpu::BindGroup& frame) {
  if (morph.drawn == 0) return;
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, morph.group);
  pass.SetBindGroup(2, living.none_group);
  pass.SetBindGroup(3, relight.figure_group);
  uint32_t set = gpu::PipelineSet::kNone, worn = kNoMaterial;
  // The flakes read no material: their group is the empty one.
  auto flakes = [&] {
    pass.SetBindGroup(2, living.none_group);
    draw_morph_flakes(morph, pipelines.render(living.p_flakes), rec, pass);
    set = gpu::PipelineSet::kNone;
    worn = kNoMaterial;
  };
  for (uint32_t k = 0; k < morph.drawn; k++) {
    if (k == morph.solid) flakes();  // before the blended draws, which are laid over them
    const uint32_t material = morph.staged_material[k];
    const bool made = material != kNoMaterial, solid = k < morph.solid;
    const uint32_t wanted = made ? (solid ? living.p_material : living.p_material_blend)
                                 : (solid ? living.p_draw : living.p_blend);
    if (wanted != set) pass.SetPipeline(pipelines.render(set = wanted));
    if (material != worn)
      pass.SetBindGroup(2, made ? morph.materials[material] : living.none_group);
    worn = material;
    pass.Draw(morph.index_counts[morph.staged_models[k]], 1, 0, k);
    rec.current().draws++;
  }
  if (morph.solid == morph.drawn) flakes();
}

}  // namespace ge::render
