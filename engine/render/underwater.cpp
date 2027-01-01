// The view under water: the presets, the pipeline, the pass (underwater.hpp).
//
// ge:summary The view under water's presets, pipeline, uniforms and pass
// ge:keywords render underwater presets pipeline pass uniforms
// ge:skill render water
// ge:test tests/render_water_test.cpp
#include "render/underwater.hpp"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "relight/store.hpp"
#include "render/underwater.wgsl.hpp"

namespace ge::render {

bool underwater_look(std::string_view name, UnderwaterLook& out) {
  UnderwaterLook l;
  if (name == "eyes-open") {
    // the default
  } else if (name == "mask") {
    l.blur = 0.6;
    l.magnify = 1.33;
    l.warp = 0.0008;
  } else if (name == "murky") {
    l.fog = 3;
    l.blur = 9;
    l.blur_range = 1;
    l.motes = 0.45;
    l.mote_size = 0.0035;
  } else if (name == "classic") {
    l.fog = 0.25;
    l.blur = 0;
    l.warp = 0.006;
    l.warp_hz = 0.5;
    l.window = 0;
    l.tint[0] = 0.55;
    l.tint[1] = 0.85;
    l.tint[2] = 0.75;
    l.tint_mix = 0.6;
    l.motes = 0;
    l.caustics = 0;
    l.shafts = 0;
  } else if (name == "pool") {
    // Clear water under a lit room: the light read off the room.
    l.fog = 0.15;
    l.blur = 2;
    l.motes = 0.1;
    l.ambient = 1;
  } else {
    return false;
  }
  out = l;
  return true;
}

void create_underwater(gpu::Device& device, gpu::PipelineSet& pipelines, Underwater& under,
                       const wgpu::BindGroupLayout& frame) {
  under.layout = make_layout(device, "water.under",
                             {Slot::uniform, Slot::texture, Slot::texture_raw, Slot::texture,
                              Slot::texture, Slot::uniform, Slot::texture_array, Slot::sampler},
                             wgpu::ShaderStage::Fragment);
  under.uniform = make_buffer(device, "water.under", sizeof(UnderGpu), wgpu::BufferUsage::Uniform);
  const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::underwater, "water.under");
  // Premultiplied over the frame: the share under the waterline replaces what was drawn.
  wgpu::BlendState blend{};
  blend.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::One,
                 wgpu::BlendFactor::OneMinusSrcAlpha};
  blend.alpha = {wgpu::BlendOperation::Add, wgpu::BlendFactor::Zero, wgpu::BlendFactor::One};
  wgpu::ColorTargetState colour{};
  colour.format = kHdrFormat;
  colour.blend = &blend;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_main";
  fragment.targetCount = 1;
  fragment.targets = &colour;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "water.under";
  under.shafts_layout =
      make_layout(device, "water.shafts", {Slot::texture}, wgpu::ShaderStage::Fragment);
  desc.layout =
      make_pipeline_layout(device, "water.under", {frame, under.layout, under.shafts_layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.fragment = &fragment;
  under.p_under = pipelines.add_render(device, desc);
  // The shafts' own pass: written whole into their target, no blend.
  wgpu::ColorTargetState shafts{};
  shafts.format = wgpu::TextureFormat::RGBA16Float;
  wgpu::FragmentState shafts_fragment{};
  shafts_fragment.module = module;
  shafts_fragment.entryPoint = "fs_shafts";
  shafts_fragment.targetCount = 1;
  shafts_fragment.targets = &shafts;
  wgpu::RenderPipelineDescriptor shafts_desc{};
  shafts_desc.label = "water.shafts";
  shafts_desc.layout = make_pipeline_layout(device, "water.shafts", {frame, under.layout});
  shafts_desc.vertex.module = module;
  shafts_desc.vertex.entryPoint = "vs_main";
  shafts_desc.fragment = &shafts_fragment;
  under.p_shafts = pipelines.add_render(device, shafts_desc);
}

void bind_underwater(gpu::Device& device, Underwater& under, const Water& water) {
  // Made in prepare_underwater, for the body the eye is in.
  under.water = &water;
  under.group_body = -1;
  if (water.width == 0 || water.height == 0) return;
  under.shafts =
      make_texture(device, "water.shafts", (water.width + 1) / 2, (water.height + 1) / 2, 1,
                   wgpu::TextureFormat::RGBA16Float,
                   wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding);
  under.shafts_view = under.shafts.CreateView();
  under.shafts_group = make_group(device, "water.shafts", under.shafts_layout, {under.shafts_view});
}

double level_over(const float tops[][4], const float* levels, int count, double x, double z,
                  const float* shares) {
  double sum = 0, weights = 0;
  for (int i = 0; i < count; ++i) {
    const double dx = std::max({tops[i][0] - x, 0.0, x - tops[i][2]});
    const double dz = std::max({tops[i][1] - z, 0.0, z - tops[i][3]});
    // A centimetre's square keeps the weight finite in the box, where it all but decides alone.
    const double w = (shares ? shares[i] : 1) / (dx * dx + dz * dz + 1e-4);
    sum += w * levels[i];
    weights += w;
  }
  return weights > 0 ? sum / weights : 0;
}

namespace {

double to_box(const float box[4], double x, double z) {
  const double dx = std::max({box[0] - x, 0.0, x - box[2]});
  const double dz = std::max({box[1] - z, 0.0, z - box[3]});
  return std::sqrt(dx * dx + dz * dz);
}

// How far under a body's water the eye counts as, 0..1: whole in its box, and beside it from
// nothing at its level (and at its floor) to whole as far under it as the eye is beside it. So a
// body comes in and goes out softly where the eye crosses its level in another's water (a shaft
// that falls from a high pool past a low one's surface).
double share_under(const Water::Slot& s, const double eye[3]) {
  const double d = to_box(s.staged.box, eye[0], eye[2]);
  const double down = (s.staged.info[0] - eye[1]) / std::max(d, 1e-3);
  const double up = (eye[1] - s.floor) / std::max(d, 0.5);
  return std::clamp(std::min(down, up), 1e-3, 1.0);
}

// The light on a body's surface at the place of it nearest (`x`, `z`), as wgsl/pool_light.wgsl's
// `room_at` reads it; false with none.
bool room_on(const WaterGpuBody& b, double x, double z, double out[3]) {
  std::fill(out, out + 3, double{b.emission[3]});
  if (b.pool.info[2] < 0.5f) return b.emission[3] > 0;
  const auto along = [](double v, float lo, float hi, float points, int& at) {
    const double most = points - 1;
    const double t = std::clamp((v - lo) / std::max(double{hi} - lo, 1e-3), 0.0, 1.0) * most;
    at = static_cast<int>(std::min(std::floor(t), std::max(most - 1, 0.0)));
    return t - at;
  };
  int i = 0, j = 0;
  const double fx = along(x, b.box[0], b.box[2], b.pool.info[0], i);
  const double fz = along(z, b.box[1], b.box[3], b.pool.info[1], j);
  const int nx = static_cast<int>(b.pool.info[0]), nz = static_cast<int>(b.pool.info[1]);
  std::fill(out, out + 3, 0.0);
  for (const int dj : {0, 1}) {
    for (const int di : {0, 1}) {
      float c[3];
      relight::unpack_light(b.pool.light[std::min(j + dj, nz - 1) * nx + std::min(i + di, nx - 1)],
                            c);
      const double w = (di ? fx : 1 - fx) * (dj ? fz : 1 - fz);
      for (int k = 0; k < 3; ++k) out[k] += w * c[k];
    }
  }
  return true;
}

}  // namespace

UnderWaters under_waters(const Water& water, const double eye[3]) {
  UnderWaters out{};
  double weights = 0, lit = 0;
  for (size_t i = 0; i < water.bodies.size(); ++i) {
    const Water::Slot& s = water.bodies[i];
    const int index = static_cast<int>(i);
    if (!s.under && index != water.eye_under && index != water.eye_near) continue;
    const double d = to_box(s.staged.box, eye[0], eye[2]);
    const double w = share_under(s, eye) / (d * d + 1);
    for (int k = 0; k < 3; ++k) {
      out.c[k] += w * s.staged.c[k];
      out.kd[k] += w * s.staged.kd[k];
      out.veil[k] += w * s.veil[k];
      out.shaft[k] += w * s.shaft[k];
    }
    out.depth += w * std::max(s.staged.info[0] - eye[1], 0.0);
    weights += w;
    double room[3];
    if (room_on(s.staged, eye[0], eye[2], room)) {
      for (int k = 0; k < 3; ++k) out.room[k] += w * room[k];
      lit += w;
    }
  }
  for (int k = 0; k < 3; ++k) {
    out.c[k] /= std::max(weights, 1e-12);
    out.kd[k] /= std::max(weights, 1e-12);
    out.veil[k] /= std::max(weights, 1e-12);
    out.shaft[k] /= std::max(weights, 1e-12);
    out.room[k] /= std::max(lit, 1e-12);
  }
  out.depth /= std::max(weights, 1e-12);
  out.lit = lit > 0;
  return out;
}

void prepare_underwater(gpu::Device& device, Underwater& under, const Water& water,
                        const FrameView& view, uint32_t render_height, const Waterline* line) {
  const UnderwaterLook& l = under.look;
  // At the waterline only with a lens plate to split; under the level always.
  const int body = water.eye_under >= 0 ? water.eye_under : (l.waterline > 0 ? water.eye_near : -1);
  under.active = body >= 0;
  if (!under.active) return;
  const Water::Slot& slot = water.bodies[static_cast<size_t>(body)];
  // The body whose net of light falls round the eye, by its share.
  const bool picked = water.eye_under >= 0 && water.picker.on && water.picker.net_body >= 0;
  const int net = picked ? water.picker.net_body : body;
  const double net_share = picked ? water.picker.net_share : 1;
  const Water::Slot& lights = water.bodies[static_cast<size_t>(net)];
  if (under.group_body != net || under.water != &water) {
    under.group = make_group(
        device, "water.under", under.layout,
        {under.uniform, water.scene.colour_view, water.scene.depth_view, water.below_view,
         water.below_veil_view, lights.uniform, water.sheets.view, water.sheets.sampler});
    under.group_body = net;
    under.water = &water;
  }
  UnderGpu& u = under.staged;
  // The tops the eye is under: its own body's first, then the others the water pass draws from
  // below (a flooded passage's other end), the nearest of them.
  int tops = 0;
  const auto add_top = [&](const Water::Slot& s) {
    if (tops >= kUnderTops) return;
    for (int k = 0; k < 4; ++k) u.tops[tops][k] = s.staged.box[k];
    u.top_share[tops] = static_cast<float>(share_under(s, view.eye));
    u.top_level[tops++] = s.staged.info[0];
  };
  add_top(slot);
  if (water.eye_under >= 0) {
    std::vector<std::pair<double, const Water::Slot*>> others;
    for (const Water::Slot& s : water.bodies) {
      if (s.under && &s != &slot)
        others.emplace_back(to_box(s.staged.box, view.eye[0], view.eye[2]), &s);
    }
    std::stable_sort(others.begin(), others.end(),
                     [](const auto& a, const auto& b) { return a.first < b.first; });
    // One top of each level first, then the rest: a hall cut into many pools of one level never
    // crowds out the lower water it falls to.
    std::vector<const Water::Slot*> rest;
    for (const auto& [far, s] : others) {
      const float level = s->staged.info[0];
      if (std::find(u.top_level, u.top_level + tops, level) == u.top_level + tops)
        add_top(*s);
      else
        rest.push_back(s);
    }
    for (const Water::Slot* s : rest) add_top(*s);
  }
  // Tops all at one level (a pool its bridges and pillars cut in two) are one surface: every
  // weighing of them gives that level.
  bool one_level = true;
  for (int i = 1; i < tops; ++i) one_level = one_level && u.top_level[i] == u.top_level[0];
  if (one_level) tops = std::min(tops, 1);
  for (int i = tops; i < kUnderTops; ++i) u.top_level[i] = u.top_share[i] = 0;
  const bool given = line && line->body == body;
  const double surface =
      given ? line->surface
            : level_over(u.tops, u.top_level, tops, view.eye[0], view.eye[2], u.top_share);
  u.info[0] = static_cast<float>(surface);
  u.info[1] = static_cast<float>(surface - view.eye[1]);
  u.info[2] = static_cast<float>(l.blur * render_height / 1080.0);
  u.info[3] = static_cast<float>(l.blur_range);
  const UnderWaters w = under_waters(water, view.eye);
  for (int i = 0; i < 3; ++i) {
    u.c[i] = static_cast<float>(w.c[i]);
    u.kd[i] = static_cast<float>(w.kd[i]);
    u.veil[i] = static_cast<float>(w.veil[i]);
    u.shaft[i] = static_cast<float>(w.shaft[i]);
    u.room[i] = static_cast<float>(w.room[i]);
  }
  u.room[3] = w.lit ? 1.0f : 0.0f;
  u.look[0] = static_cast<float>(l.magnify);
  u.look[1] = static_cast<float>(l.warp);
  u.look[2] = static_cast<float>(l.warp_hz);
  u.look[3] = static_cast<float>(l.window);
  for (int i = 0; i < 3; ++i) u.tint[i] = static_cast<float>(l.tint[i]);
  u.tint[3] = static_cast<float>(l.tint_mix);
  u.fog[0] = static_cast<float>(l.fog);
  u.fog[1] = static_cast<float>(l.adapt);
  // Under tops of many levels, how much more water the light came down through than the surface
  // at the eye says.
  const double flat = given ? slot.staged.info[0] : surface;
  u.fog[2] = tops > 1 ? static_cast<float>(w.depth - std::max(flat - view.eye[1], 0.0)) : 0;
  u.surface[0] = static_cast<float>(surface);
  u.surface[1] = static_cast<float>(given ? line->dx : 0.0);
  u.surface[2] = static_cast<float>(given ? line->dz : 0.0);
  u.surface[3] = water.eye_under >= 0 ? 1.0f : 0.0f;
  // The specks thicken with the water's beam attenuation (its green band's): none to speak of in
  // a pool, the look's share at 2 per metre, three times it in a brown lake's murk.
  const double turbid = std::clamp(w.c[1] / 2.0, 0.05, 3.0);
  u.motes[0] = static_cast<float>(std::min(0.9, l.motes * turbid));
  u.motes[1] = static_cast<float>(l.mote_size);
  u.motes[2] = static_cast<float>(l.waterline);
  u.motes[3] = 0;
  u.lit[0] = static_cast<float>(l.ambient);
  u.lit[1] = static_cast<float>(l.caustics * net_share);
  // The shafts only where the look has them and a sun's beam reaches the water (over 0; a room's
  // lamps are under it: many and wide, they light a net on the bed and no beam worth its march).
  under.shafts_on = l.shafts > 0 && lights.staged.wind[3] > 0 && under.shafts_view != nullptr;
  u.lit[2] = static_cast<float>(under.shafts_on ? l.shafts * net_share : 0.0);
  u.lit[3] = static_cast<float>(tops);
  device.queue.WriteBuffer(under.uniform, 0, &u, sizeof u);
}

void encode_underwater(const Underwater& under, const gpu::PipelineSet& pipelines,
                       FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                       const FrameTargets& targets, const wgpu::BindGroup& frame) {
  if (!under.active || !under.shafts_on) {
    // The table's rows run empty, so every later pass keeps its timing row.
    rec.idle(encoder, "water.shafts");
  } else {
    wgpu::RenderPassColorAttachment shafts{};
    shafts.view = under.shafts_view;
    shafts.loadOp = wgpu::LoadOp::Clear;
    shafts.storeOp = wgpu::StoreOp::Store;
    shafts.clearValue = {0, 0, 0, 0};
    wgpu::RenderPassDescriptor desc{};
    desc.colorAttachmentCount = 1;
    desc.colorAttachments = &shafts;
    wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "water.shafts");
    pass.SetPipeline(pipelines.render(under.p_shafts));
    pass.SetBindGroup(0, frame);
    pass.SetBindGroup(1, under.group);
    pass.Draw(3);
    ++rec.current().draws;
    pass.End();
  }
  if (!under.active) {
    rec.idle(encoder, "water.under");
    return;
  }
  wgpu::RenderPassColorAttachment colour{};
  colour.view = targets.hdr_view;
  colour.loadOp = wgpu::LoadOp::Load;
  colour.storeOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &colour;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "water.under");
  pass.SetPipeline(pipelines.render(under.p_under));
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, under.group);
  pass.SetBindGroup(2, under.shafts_group);
  pass.Draw(3);
  ++rec.current().draws;
  pass.End();
}

}  // namespace ge::render
