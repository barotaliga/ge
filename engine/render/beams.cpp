// The beams' pass: its buffers, atlas and pipelines, the staging of channels and burns, the draw.
//
// ge:summary The beams' pass: buffers, atlas, pipelines, staging, the burns and beams drawn
// ge:keywords render beams pass staging pipelines atlas burn ribbon additive
// ge:skill render
// ge:test tests/render_beam_test.cpp
#include "render/beams.hpp"

#include <algorithm>
#include <cmath>

#include "core/size.hpp"
#include "render/beams.wgsl.hpp"
#include "render/room_probe.hpp"

namespace ge::render {

namespace {

using BU = wgpu::BufferUsage;

// A soft round mark, for a pass given no atlas: full in its middle, gone at its rim.
std::vector<uint8_t> round_mark(uint32_t n) {
  std::vector<uint8_t> px(size_t{n} * n * 4, 0);
  for (uint32_t y = 0; y < n; ++y) {
    for (uint32_t x = 0; x < n; ++x) {
      const double dx = (x + 0.5) / n * 2 - 1, dy = (y + 0.5) / n * 2 - 1;
      const double r = std::sqrt(dx * dx + dy * dy);
      const double c = std::clamp((1 - r) * 2.5, 0.0, 1.0);
      uint8_t* p = &px[(size_t{y} * n + x) * 4];
      p[0] = p[3] = static_cast<uint8_t>(std::lround(c * 255));
      p[1] = 128;
    }
  }
  return px;
}

void write_atlas(gpu::Device& device, const wgpu::Texture& atlas, const std::vector<uint8_t>& px,
                 uint32_t aw, uint32_t ah) {
  wgpu::TexelCopyTextureInfo dst{};
  dst.texture = atlas;
  wgpu::TexelCopyBufferLayout copy{};
  copy.bytesPerRow = aw * 4;
  copy.rowsPerImage = ah;
  const wgpu::Extent3D size{aw, ah, 1};
  device.queue.WriteTexture(&dst, px.data(), size_t{aw} * ah * 4, &copy, &size);
}

}  // namespace

void create_beams(gpu::Device& device, gpu::PipelineSet& pipelines, Beams& beams,
                  const wgpu::BindGroupLayout& frame, const BeamSettings& settings) {
  beams.settings = settings;
  beams.settings.max_segments = std::max(settings.max_segments, 1u);
  beams.settings.max_burn_verts = std::max(settings.max_burn_verts, 3u);
  beams.seg_staging.assign(beams.settings.max_segments, GpuBeamSeg{});
  beams.burn_staging.assign(beams.settings.max_burn_verts, GpuBurnVert{});
  beams.params = make_buffer(device, "beams.params", sizeof(GpuBeamParams), BU::Uniform);
  beams.segs = make_buffer(device, "beams.segs",
                           uint64_t{beams.settings.max_segments} * sizeof(GpuBeamSeg), BU::Storage);
  beams.burns =
      make_buffer(device, "beams.burns",
                  uint64_t{beams.settings.max_burn_verts} * sizeof(GpuBurnVert), BU::Storage);

  // The atlas: the game's (now, or filled later), or a round mark.
  std::vector<uint8_t> fallback;
  const std::vector<uint8_t>* px = settings.atlas;
  uint32_t aw = settings.atlas_width, ah = settings.atlas_height;
  const bool later = settings.atlas_later != nullptr && aw > 0 && ah > 0;
  if (!later && (px == nullptr || px->size() < size_t{aw} * ah * 4 || aw == 0 || ah == 0)) {
    aw = ah = 64;
    fallback = round_mark(aw);
    px = &fallback;
  }
  beams.atlas = make_texture(device, "beams.atlas", aw, ah, 1, wgpu::TextureFormat::RGBA8Unorm,
                             wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst);
  beams.atlas_filled = !later;
  if (!later) write_atlas(device, beams.atlas, *px, aw, ah);
  beams.atlas_view = beams.atlas.CreateView();

  const auto vf = wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment;
  beams.layout = make_layout(device, "beams",
                             {Slot::uniform, Slot::storage_read, Slot::storage_read, Slot::depth,
                              Slot::texture, Slot::cube},
                             vf);
  beams.probe_blank = make_blank_cube(device, "beams.probe.blank", beams.probe_blank_view);
  beams.probe_view = beams.probe_blank_view;
  const wgpu::PipelineLayout pl = make_pipeline_layout(device, "beams", {frame, beams.layout});
  const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::beams, "beams");

  wgpu::DepthStencilState depth{};
  depth.format = kDepthFormat;
  depth.depthWriteEnabled = false;
  depth.depthCompare = wgpu::CompareFunction::GreaterEqual;  // reversed-z: nearer is greater

  // THE BURNS: the ember added, the picture under it kept by the soot's alpha.
  wgpu::BlendState burn{};
  burn.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::One, wgpu::BlendFactor::SrcAlpha};
  burn.alpha = {wgpu::BlendOperation::Add, wgpu::BlendFactor::Zero, wgpu::BlendFactor::One};
  wgpu::ColorTargetState burn_targets[2]{};
  burn_targets[0].format = kHdrFormat;
  burn_targets[0].blend = &burn;
  burn_targets[1].format = kMotionFormat;
  burn_targets[1].writeMask = wgpu::ColorWriteMask::None;
  wgpu::FragmentState burn_fs{};
  burn_fs.module = module;
  burn_fs.entryPoint = "burn_fs";
  burn_fs.targetCount = 2;
  burn_fs.targets = burn_targets;
  wgpu::RenderPipelineDescriptor bd{};
  bd.label = "beams.burns";
  bd.layout = pl;
  bd.vertex.module = module;
  bd.vertex.entryPoint = "burn_vs";
  bd.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  bd.depthStencil = &depth;
  bd.fragment = &burn_fs;
  beams.p_burn = pipelines.add_render(device, bd);

  // THE BEAMS: added; the reactive mask's largest.
  wgpu::BlendState add{};
  add.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::One, wgpu::BlendFactor::One};
  add.alpha = {wgpu::BlendOperation::Add, wgpu::BlendFactor::Zero, wgpu::BlendFactor::One};
  wgpu::BlendState most{};
  most.color = {wgpu::BlendOperation::Max, wgpu::BlendFactor::One, wgpu::BlendFactor::One};
  most.alpha = most.color;
  wgpu::ColorTargetState beam_targets[2]{};
  beam_targets[0].format = kHdrFormat;
  beam_targets[0].blend = &add;
  beam_targets[1].format = kMotionFormat;
  beam_targets[1].blend = &most;
  beam_targets[1].writeMask = wgpu::ColorWriteMask::Blue;
  wgpu::FragmentState beam_fs{};
  beam_fs.module = module;
  beam_fs.entryPoint = "beam_fs";
  beam_fs.targetCount = 2;
  beam_fs.targets = beam_targets;
  wgpu::DepthStencilState beam_depth = depth;
  beam_depth.depthCompare = wgpu::CompareFunction::Greater;
  wgpu::RenderPipelineDescriptor rd{};
  rd.label = "beams.ribbons";
  rd.layout = pl;
  rd.vertex.module = module;
  rd.vertex.entryPoint = "beam_vs";
  rd.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  rd.depthStencil = &beam_depth;
  rd.fragment = &beam_fs;
  beams.p_beam = pipelines.add_render(device, rd);
}

void bind_beam_targets(gpu::Device& device, Beams& beams, const FrameTargets& targets) {
  beams.depth_view = targets.depth_view;
  beams.group = make_group(device, "beams", beams.layout,
                           {beams.params, beams.segs, beams.burns, targets.depth_view,
                            beams.atlas_view, beams.probe_view});
}

void set_beam_probe(gpu::Device& device, Beams& beams, const wgpu::TextureView* cube) {
  const wgpu::TextureView& v = cube != nullptr ? *cube : beams.probe_blank_view;
  if (v.Get() == beams.probe_view.Get()) return;
  beams.probe_view = v;
  if (!beams.depth_view) return;
  beams.group = make_group(device, "beams", beams.layout,
                           {beams.params, beams.segs, beams.burns, beams.depth_view,
                            beams.atlas_view, beams.probe_view});
}

void stage_beams(Beams& beams, std::span<const BeamDraw> draws, std::span<const BurnVertex> burns,
                 const FrameView& view, float hot_ember_cd, float paint_mirror) {
  GpuBeamParams& p = beams.staged;
  p = GpuBeamParams{};
  beams.dropped = 0;
  uint32_t nseg = 0, nbeam = 0;
  for (const BeamDraw& d : draws) {
    if (d.shape == nullptr || d.look == nullptr || d.shape->count == 0) continue;
    if (nbeam >= kMaxBeamDraws) {
      beams.dropped += static_cast<uint32_t>(d.shape->count);
      continue;
    }
    const BeamLook& l = *d.look;
    const float level = d.shape->level;
    GpuBeamLook& g = p.looks[nbeam];
    for (int k = 0; k < 3; ++k) {
      g.core[k] = l.core_rgb[k];
      g.glow[k] = l.glow_rgb[k];
    }
    g.core[3] = l.core_cd * level;
    g.glow[3] = l.glow_cd * level;
    g.shape[0] = l.core_m;
    g.shape[1] = l.glow_m;
    g.shape[2] = l.shimmer;
    g.shape[3] = static_cast<float>(d.seed % 997u) / 997.0f;
    g.more[0] = std::min(l.glow_m * 0.5f, std::max(0.02f, l.step_m * 0.45f));
    g.more[1] = 0.12f;
    g.more[2] = l.core_keys * level;
    g.more[3] = l.glow_keys * level;
    float rel[3];
    for (int k = 0; k < 3; ++k) rel[k] = static_cast<float>(d.shape->origin[k] - view.eye[k]);
    for (int i = 0; i < d.shape->count; ++i) {
      if (nseg >= beams.settings.max_segments) {
        ++beams.dropped;
        continue;
      }
      const BeamSegment& s = d.shape->seg[i];
      GpuBeamSeg& o = beams.seg_staging[nseg++];
      for (int k = 0; k < 3; ++k) {
        o.a[k] = rel[k] + s.a[k];
        o.b[k] = rel[k] + s.b[k];
      }
      o.a[3] = s.width_a;
      o.b[3] = s.width_b;
      o.c[0] = s.glow;
      o.c[1] = s.s_a;
      o.c[2] = s.s_b;
      o.c[3] = static_cast<float>(nbeam);
    }
    ++nbeam;
  }
  const uint32_t nburn = std::min<uint32_t>(static_cast<uint32_t>(burns.size() / 3 * 3),
                                            beams.settings.max_burn_verts / 3 * 3);
  beams.dropped += static_cast<uint32_t>(burns.size()) - nburn;
  for (uint32_t i = 0; i < nburn; ++i) {
    const BurnVertex& b = burns[i];
    GpuBurnVert& o = beams.burn_staging[i];
    for (int k = 0; k < 3; ++k) o.at[k] = static_cast<float>(b.at[k] - view.eye[k]);
    o.at[3] = b.fade;
    o.uv[0] = b.u;
    o.uv[1] = b.v;
    o.uv[2] = b.soot;
    o.uv[3] = b.ember;
    o.more[0] = b.relief;
    o.more[1] = b.up[0];
    o.more[2] = b.up[1];
    o.more[3] = b.glow_keys;
    if (b.paint > 0) {  // paint has no ember, relief, up nor keys: its spread, normal and gloss
      o.uv[3] = b.spread;
      for (int k = 0; k < 3; ++k) o.more[k] = b.normal[k];
      o.more[3] = b.gloss;
    }
    for (int k = 0; k < 3; ++k) o.lit[k] = b.light[k];
    o.lit[3] = b.paint;
  }
  beams.seg_count = nseg;
  beams.burn_count = nburn;
  p.info[0] = static_cast<float>(nbeam);
  p.info[1] = static_cast<float>(nseg);
  p.info[2] = static_cast<float>(nburn);
  // The shader's clock: the shimmer's phase, wrapped so a float keeps its fraction.
  p.info[3] = static_cast<float>(std::fmod(view.time_s, 1000.0));
  p.more[0] = static_cast<float>(view.near_m);
  p.more[1] = hot_ember_cd;
  p.more[2] = std::max(paint_mirror, 0.0f);
}

bool fill_beam_atlas(gpu::Device& device, Beams& beams, bool wait) {
  if (beams.atlas_filled) return true;
  const BeamSettings& s = beams.settings;
  if (!wait && (s.atlas_ready == nullptr || !s.atlas_ready())) return false;
  const std::vector<uint8_t>& px = s.atlas_later();
  if (px.size() < size_t{s.atlas_width} * s.atlas_height * 4) return false;
  write_atlas(device, beams.atlas, px, s.atlas_width, s.atlas_height);
  beams.atlas_filled = true;
  return true;
}

void prepare_beams(gpu::Device& device, Beams& beams, std::span<const BeamDraw> draws,
                   std::span<const BurnVertex> burns, const FrameView& view, float hot_ember_cd,
                   float paint_mirror) {
  fill_beam_atlas(device, beams, !burns.empty());
  stage_beams(beams, draws, burns, view, hot_ember_cd, paint_mirror);
  device.queue.WriteBuffer(beams.params, 0, &beams.staged, sizeof beams.staged);
  if (beams.seg_count > 0) {
    device.queue.WriteBuffer(beams.segs, 0, beams.seg_staging.data(),
                             core::to_size(uint64_t{beams.seg_count} * sizeof(GpuBeamSeg)));
  }
  if (beams.burn_count > 0) {
    device.queue.WriteBuffer(beams.burns, 0, beams.burn_staging.data(),
                             core::to_size(uint64_t{beams.burn_count} * sizeof(GpuBurnVert)));
  }
}

void encode_beams(const Beams& beams, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                  wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                  const wgpu::BindGroup& frame, BeamParts parts) {
  const char* name = parts == BeamParts::burns ? "burns" : "beams";
  const bool burns = beams.burn_count > 0 && parts != BeamParts::ribbons;
  const bool ribbons = beams.seg_count > 0 && parts != BeamParts::burns;
  if (!burns && !ribbons) return rec.idle(encoder, name);
  wgpu::RenderPassColorAttachment colours[2]{};
  colours[0].view = targets.hdr_view;
  colours[1].view = targets.motion_view;
  for (auto& c : colours) {
    c.loadOp = wgpu::LoadOp::Load;
    c.storeOp = wgpu::StoreOp::Store;
  }
  motion_ops(colours[1], targets);
  wgpu::RenderPassDepthStencilAttachment depth{};
  depth.view = targets.depth_view;
  depth.depthReadOnly = true;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 2;
  desc.colorAttachments = colours;
  desc.depthStencilAttachment = &depth;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, name);
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, beams.group);
  if (burns) {
    pass.SetPipeline(pipelines.render(beams.p_burn));
    pass.Draw(beams.burn_count);
    ++rec.current().draws;
  }
  if (ribbons) {
    pass.SetPipeline(pipelines.render(beams.p_beam));
    pass.Draw(6, beams.seg_count);
    ++rec.current().draws;
  }
  pass.End();
}

}  // namespace ge::render
