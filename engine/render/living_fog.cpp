// The living fog's textures and pipelines, a world's air on the GPU, the frame's block, the cells
// near its guests, and the passes.
//
// ge:summary Defines the living fog's create, set, prepare and encode
// ge:keywords living-fog create_living_fog set_living_fog_air prepare_living_fog encode_living_fog
// ge:keywords fog-range air-jobs lobes
// ge:skill render
// ge:test tests/render_living_fog_test.cpp
#include "render/living_fog.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

#include "core/size.hpp"
#include "render/living_fog.wgsl.hpp"
#include "render/living_fog_gather.wgsl.hpp"
#include "render/living_fog_guests.wgsl.hpp"
#include "render/sky.hpp"

namespace ge::render {

namespace {

using BU = wgpu::BufferUsage;
using TU = wgpu::TextureUsage;
constexpr uint32_t kRays = 256;     // living_fog.wgsl's
constexpr uint32_t kLobeSide = 24;  // living_fog.wgsl's

// wgsl/living_fog_types.wgsl's FogAir.
struct Params {
  uint32_t grid[4];
  uint32_t volume[4];
  float look[4];
  float law[4];
  float tint[4];
  float sky_tint[4];
  float nudge[4];
  float air_lo[4];
  uint32_t air_n[4];
  float bank[4];
};

double wrap01(double v) { return v - std::floor(v); }
// The van der Corput number of `i` in `base`: evenly spread over 0..1 at every length.
double spread(uint32_t i, uint32_t base) {
  double out = 0, step = 1;
  for (; i > 0; i /= base) {
    step /= base;
    out += step * (i % base);
  }
  return out;
}
uint32_t groups(uint32_t n, uint32_t size) { return (n + size - 1) / size; }

// The group of living_fog.wgsl's light pass, which reads the living light's lamps and guests.
void bind_light(gpu::Device& device, LivingFog& l, const Relight* relight) {
  const wgpu::Buffer none;
  const bool lit = relight != nullptr && relight->info && relight->lamps;
  const wgpu::Buffer& info = lit ? relight->info : l.no_info;
  const wgpu::Buffer& lamps = lit ? relight->lamps : l.no_lamps;
  for (int k = 0; k < 2; k++) {
    l.light_group[k] =
        make_group(device, "airfog.light", l.light_layout,
                   {l.params, none, none, l.media_view[1 - k], l.media_view[k], l.spark_view,
                    l.lobes_view, l.cells, l.views, info, lamps, l.halos},
                   frame_bits({0, 3, 4, 5, 6, 7, 8, 9, 10, 11}));
  }
  l.seen_group = make_group(device, "airfog.guests", l.seen_layout,
                            {l.params, info, l.job_list, l.cells, l.views});
}

}  // namespace

void create_living_fog(gpu::Device& device, gpu::PipelineSet& pipelines, LivingFog& l,
                       const Fog& fog, const wgpu::BindGroupLayout& trace,
                       const LivingFogSettings& settings) {
  l.settings = settings;
  l.settings.width = std::max(settings.width, 8u);
  l.settings.height = std::max(settings.height, 8u);
  l.slices = fog.settings.air_slices;
  l.areas = fog.settings.slices;
  l.volume_width = fog.settings.width;
  l.volume_height = fog.settings.height;
  if (l.slices == 0) return;
  const auto f16 = wgpu::TextureFormat::RGBA16Float;
  const auto cs = wgpu::ShaderStage::Compute;
  auto volume = [&](const char* label) {
    return make_texture(device, label, l.settings.width, l.settings.height, l.slices, f16,
                        TU::StorageBinding | TU::TextureBinding);
  };
  for (int k = 0; k < 2; k++) {
    l.media[k] = volume(k == 0 ? "airfog.media0" : "airfog.media1");
    l.media_view[k] = l.media[k].CreateView();
  }
  l.spark = volume("airfog.spark");
  l.spark_view = l.spark.CreateView();
  l.lobes = make_texture(device, "airfog.lobes", 2 * kLobeSide, kLobeSide, 1, f16,
                         TU::StorageBinding | TU::TextureBinding);
  l.lobes_view = l.lobes.CreateView();
  l.params = make_buffer(device, "airfog.params", sizeof(Params), BU::Uniform);
  l.rays = make_buffer(device, "airfog.rays", uint64_t{kRays} * 16, BU::Storage);
  l.cells = make_buffer(device, "airfog.cells", sizeof(relight::AirCell), BU::Storage);
  l.halos = make_buffer(device, "airfog.halos", 16, BU::Storage);
  l.views = make_buffer(device, "airfog.views", 16, BU::Storage);
  l.job_list = make_buffer(device, "airfog.jobs", (uint64_t{kFogAirAsks} + 1) * 4, BU::Storage);
  l.no_info = make_buffer(device, "airfog.no_info", 1u << 16, BU::Uniform);
  l.no_lamps = make_buffer(device, "airfog.no_lamps", 256, BU::Storage);
  wgpu::SamplerDescriptor sd{};
  sd.label = "airfog.linear";
  sd.magFilter = sd.minFilter = wgpu::FilterMode::Linear;
  l.linear = device.device.CreateSampler(&sd);

  // living_fog.wgsl's group 1, cut to what each half of it reads.
  const std::initializer_list<Slot> slots = {
      Slot::uniform,      Slot::storage,  Slot::store_2d,     Slot::texture_3d,
      Slot::store_3d,     Slot::store_3d, Slot::texture,      Slot::storage_read,
      Slot::storage_read, Slot::uniform,  Slot::storage_read, Slot::storage_read};
  l.sky_layout = make_layout(device, "airfog.sky", slots, cs, frame_bits({1, 2}));
  l.light_layout =
      make_layout(device, "airfog.light", slots, cs, frame_bits({0, 3, 4, 5, 6, 7, 8, 9, 10, 11}));
  l.gather_layout = make_layout(device, "airfog.gather",
                                {Slot::uniform, Slot::texture_3d, Slot::texture_3d, Slot::sampler,
                                 Slot::store_3d, Slot::texture},
                                cs);
  l.seen_layout = make_layout(
      device, "airfog.guests",
      {Slot::uniform, Slot::uniform, Slot::storage_read, Slot::storage_read, Slot::storage}, cs);
  const wgpu::BindGroupLayout frame = frame_layout(device, kFrameFog);
  wgpu::ComputePipelineDescriptor c{};
  c.compute.module = gpu::create_shader(device, wgsl::living_fog, "living_fog");
  c.layout = make_pipeline_layout(device, "airfog.sky", {frame, l.sky_layout});
  c.label = "airfog.rays";
  c.compute.entryPoint = "rays_main";
  l.p_rays = pipelines.add_compute(device, c);
  c.label = "airfog.lobes";
  c.compute.entryPoint = "lobes_main";
  l.p_lobes = pipelines.add_compute(device, c);
  c.layout = make_pipeline_layout(device, "airfog.light", {frame, l.light_layout});
  c.label = "airfog.light";
  c.compute.entryPoint = "light_main";
  l.p_light = pipelines.add_compute(device, c);
  c.compute.module = gpu::create_shader(device, wgsl::living_fog_gather, "living_fog_gather");
  c.layout = make_pipeline_layout(device, "airfog.gather", {frame, l.gather_layout});
  c.label = "airfog.gather";
  c.compute.entryPoint = "gather_main";
  l.p_gather = pipelines.add_compute(device, c);
  c.compute.module = gpu::create_shader(device, wgsl::living_fog_guests, "living_fog_guests");
  c.layout = make_pipeline_layout(device, "airfog.guests", {l.seen_layout, trace});
  c.label = "airfog.guests";
  c.compute.entryPoint = "seen_main";
  l.p_seen = pipelines.add_compute(device, c);

  const wgpu::Buffer none;
  l.sky_group = make_group(device, "airfog.sky", l.sky_layout, {none, l.rays, l.lobes_view},
                           frame_bits({1, 2}));
  for (int k = 0; k < 2; k++) {
    l.gather_group[k] = make_group(
        device, "airfog.gather", l.gather_layout,
        {l.params, l.media_view[k], l.spark_view, l.linear, fog.volume_view, l.lobes_view});
  }
  bind_light(device, l, nullptr);
}

void set_living_fog_air(gpu::Device& device, LivingFog& l, const Relight* relight,
                        const relight::AirField& air) {
  if (l.slices == 0) return;
  l.air = {};
  for (int k = 0; k < 3; k++) {
    l.air.lo[k] = air.lo[k];
    l.air.n[k] = air.n[k];
  }
  l.air.cell = air.cell;
  l.cell_views.assign(air.cells.size(), {});
  for (size_t i = 0; i < air.cells.size(); i++) l.cell_views[i].open = air.cells[i].open == 255;
  l.had_last = false;
  if (!air.empty()) {
    const uint64_t bytes = air.cells.size() * sizeof(relight::AirCell);
    l.cells = make_buffer(device, "airfog.cells", bytes, BU::Storage);
    device.queue.WriteBuffer(l.cells, 0, air.cells.data(), core::to_size(bytes));
    const uint64_t lamps = std::max<uint64_t>(air.lamps.size() * sizeof(relight::AirLamp), 16);
    l.halos = make_buffer(device, "airfog.halos", lamps, BU::Storage);
    device.queue.WriteBuffer(l.halos, 0, air.lamps.data(),
                             air.lamps.size() * sizeof(relight::AirLamp));
    // Made zeroed: no guest seen.
    l.views = make_buffer(device, "airfog.views", air.cells.size() * 8, BU::Storage);
  }
  bind_light(device, l, relight);
}

namespace {

// The cells the guests may light this frame, and of them the ones that ask by rays: those that
// never asked about these guests at once, the others in turn, one in kFogAirTurn a frame, or fewer
// when a fight has more than half of kFogAirAsks near it. A cell not asked keeps what it saw.
void list_cells(LivingFog& l, const Relight& relight) {
  l.staged_jobs.assign(1, 0);
  l.near_cells.clear();
  l.count++;
  size_t asks = 0;
  for (size_t place = 0; place < relight.guest.size(); place++) {
    const RelightGuest& g = relight.guest[place];
    if (!g.here || g.reach <= 0) continue;
    uint32_t lo[3], hi[3];
    bool in = true;
    for (int k = 0; k < 3; k++) {
      const double at = (double{g.pos[k]} - l.air.lo[k]) / l.air.cell,
                   r = double{g.reach} / l.air.cell;
      const double from = std::floor(at - r), to = std::floor(at + r);
      in = in && to >= 0 && from < l.air.n[k];
      lo[k] = static_cast<uint32_t>(std::max(from, 0.0));
      hi[k] = static_cast<uint32_t>(std::clamp(to, 0.0, double(l.air.n[k] - 1)));
    }
    if (!in) continue;
    const double reach = double{g.reach} + 0.5 * l.air.cell;
    const uint32_t name = (g.of * 16 + static_cast<uint32_t>(place) + 1) * 2654435761u;
    for (uint32_t z = lo[2]; z <= hi[2]; z++) {
      for (uint32_t y = lo[1]; y <= hi[1]; y++) {
        for (uint32_t x = lo[0]; x <= hi[0]; x++) {
          const uint32_t at[3] = {x, y, z};
          double d2 = 0;
          for (int k = 0; k < 3; k++) {
            const double off = l.air.lo[k] + (at[k] + 0.5) * l.air.cell - double{g.pos[k]};
            d2 += off * off;
          }
          const uint32_t i = x + l.air.n[0] * (y + l.air.n[1] * z);
          FogAirView& v = l.cell_views[i];
          if (d2 > reach * reach || !v.open) continue;
          if (v.near_at != l.count) {
            if (v.near_at + 1 != l.count) v.asked = 0;
            v.near_at = l.count;
            v.now = v.guests = 0;
            l.near_cells.push_back(i);
          }
          v.now += name;
          v.guests |= 1u << place;
          asks++;
        }
      }
    }
  }
  const auto turn = static_cast<uint32_t>(
      std::max<size_t>(kFogAirTurn, (asks + kFogAirAsks / 2 - 1) / (kFogAirAsks / 2)));
  // New ones first. Those past the frame's asks stay new, and ask the next frame.
  const auto old = std::partition(l.near_cells.begin(), l.near_cells.end(), [&](uint32_t i) {
    return l.cell_views[i].asked != l.cell_views[i].now;
  });
  asks = 0;
  for (auto it = l.near_cells.begin(); it != l.near_cells.end(); ++it) {
    FogAirView& v = l.cell_views[*it];
    if (it >= old && (*it * 2654435761u >> 8) % turn != l.count % turn) continue;
    const auto many = static_cast<size_t>(std::popcount(v.guests));
    if (asks + many > kFogAirAsks) continue;
    asks += many;
    v.asked = v.now;
    for (uint32_t g = 0; g < relight.guest.size(); g++) {
      if (v.guests >> g & 1u) l.staged_jobs.push_back(*it | g << 28);
    }
  }
  l.jobs = static_cast<uint32_t>(l.staged_jobs.size() - 1);
  l.staged_jobs[0] = l.jobs;
}

}  // namespace

void prepare_living_fog(gpu::Device& device, LivingFog& l, const FrameView& view,
                        const Relight* relight, bool cut) {
  const FlatFog& f = view.flat_fog;
  const double density = f.density * f.thick;
  l.on = l.slices > 0 && f.live > 0 && density > 0 && f.alpha > 0;
  l.guests = l.jobs = 0;
  if (!l.on) {
    l.had_last = false;
    return;
  }
  const bool mapped = l.air.n[0] > 0;
  if (mapped && relight != nullptr && relight->info) {
    list_cells(l, *relight);
    for (uint32_t g = 0; g < relight->guest.size(); g++) {
      if (relight->guest[g].here && relight->guest[g].reach > 0) l.guests = g + 1;
    }
    if (l.jobs > 0)
      device.queue.WriteBuffer(l.job_list, 0, l.staged_jobs.data(), l.staged_jobs.size() * 4);
  }
  // Past two of its lengths the fog has closed; in a thin one the last slices hold the rest.
  const double was = l.range;
  l.range = std::min((2.0 + std::max(f.bias, 0.0)) / density, l.settings.range);
  const bool history = l.had_last && !cut && std::fabs(was - l.range) < 1e-6 * l.range;
  Params p{};
  p.grid[0] = l.settings.width;
  p.grid[1] = l.settings.height;
  p.grid[2] = l.slices;
  p.grid[3] = l.guests;
  p.volume[0] = l.volume_width;
  p.volume[1] = l.volume_height;
  p.volume[2] = l.areas;
  p.volume[3] = static_cast<uint32_t>(view.frame % 4u);
  p.look[0] = static_cast<float>(l.range);
  p.look[1] = history ? static_cast<float>(std::clamp(l.settings.history, 0.0, 0.98)) : 0.0f;
  // A place inside each froxel, another each time its turn comes (every fourth frame), so the mean
  // over a few is the froxel's own.
  const uint32_t turn = view.frame / 4u % 16u + 1;
  p.look[2] = history ? static_cast<float>(spread(turn, 2)) : 0.5f;
  p.look[3] = static_cast<float>(std::clamp(f.live, 0.0, 1.0));
  p.law[0] = static_cast<float>(density);
  p.law[1] = static_cast<float>(std::max(f.bias, 0.0));
  p.law[2] = static_cast<float>(std::clamp(f.alpha, 0.0, 1.0));
  p.law[3] = static_cast<float>(2 * std::tan(0.5 * view.fov_y) / l.settings.height);
  for (int k = 0; k < 3; k++) p.tint[k] = static_cast<float>(std::max(f.tint[k], 0.0));
  // A game sets the tint for its lamps' strength. Of the sky's light the fog gives back all of the
  // tint's hue, as the player sees the sky, so the fog before it veils the sky and does not dim it.
  const double most = std::max({f.tint[0], f.tint[1], f.tint[2], 1e-6});
  for (int k = 0; k < 3; k++)
    p.sky_tint[k] =
        static_cast<float>(std::max(f.tint[k], 0.0) / most * std::max(view.sky_lift, 1e-6));
  p.nudge[0] = history ? static_cast<float>(spread(turn, 3) - 0.5) : 0.0f;
  p.nudge[1] = history ? static_cast<float>(spread(turn, 5) - 0.5) : 0.0f;
  p.nudge[2] = static_cast<float>(std::clamp(f.banks, 0.0, 0.95));
  p.nudge[3] = static_cast<float>(std::max(f.overhead_m, 0.01));
  for (int k = 0; k < 3; k++) {
    p.air_lo[k] = static_cast<float>(l.air.lo[k]);
    p.air_n[k] = l.air.n[k];
  }
  p.air_lo[3] = static_cast<float>(l.air.cell);
  p.air_n[3] = mapped ? 1 : 0;
  const double tile = std::max(f.bank_m, 0.1) * 4;  // the noise's tile holds four banks or so
  for (int k = 0; k < 3; k++)
    p.bank[k] = static_cast<float>(wrap01(-f.drift[k] * view.time_s / tile));
  p.bank[3] = static_cast<float>(1 / tile);
  device.queue.WriteBuffer(l.params, 0, &p, sizeof p);
  l.current = 1 - l.current;
  l.had_last = true;
}

void living_fog_uniforms(const LivingFog& l, const Fog& fog, FrameUniforms& u) {
  if (!l.on) return;
  u.fog[1] = static_cast<float>(fog.settings.slices);
  u.fog[2] = 1.0f / static_cast<float>(fog_depth(fog.settings));
  u.fog[3] = static_cast<float>(static_cast<double>(l.slices) * l.slices / l.range);
}

void encode_living_fog(LivingFog& l, const gpu::PipelineSet& pipelines, const TraceScene* trace,
                       FrameRecorder& rec, wgpu::CommandEncoder& encoder, const FrameGroup& frame) {
  if (!l.on) return;
  {
    wgpu::ComputePassEncoder pass = rec.compute(encoder, "airfog.sky");
    pass.SetBindGroup(0, frame.fog);
    pass.SetBindGroup(1, l.sky_group);
    pass.SetPipeline(pipelines.compute(l.p_rays));
    pass.DispatchWorkgroups(groups(kRays, 64));
    pass.SetPipeline(pipelines.compute(l.p_lobes));
    pass.DispatchWorkgroups(groups(2 * kLobeSide, 8), groups(kLobeSide, 8));
    rec.current().dispatches += 2;
    pass.End();
  }
  if (l.jobs > 0 && trace != nullptr) {
    wgpu::ComputePassEncoder pass = rec.compute(encoder, "airfog.guests");
    pass.SetPipeline(pipelines.compute(l.p_seen));
    pass.SetBindGroup(0, l.seen_group);
    pass.SetBindGroup(1, trace->group);
    pass.DispatchWorkgroups(groups(3 * l.jobs, 64));
    rec.current().dispatches++;
    pass.End();
  }
  wgpu::ComputePassEncoder pass = rec.compute(encoder, "airfog.light");
  pass.SetPipeline(pipelines.compute(l.p_light));
  pass.SetBindGroup(0, frame.fog);
  pass.SetBindGroup(1, l.light_group[l.current]);
  pass.DispatchWorkgroups(groups(l.settings.width, 8), groups(l.settings.height, 8),
                          groups(l.slices, 4));
  pass.SetPipeline(pipelines.compute(l.p_gather));
  pass.SetBindGroup(1, l.gather_group[l.current]);
  pass.DispatchWorkgroups(groups(l.volume_width, 8), groups(l.volume_height, 8));
  rec.current().dispatches += 2;
  pass.End();
}

}  // namespace ge::render
