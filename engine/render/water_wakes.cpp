// The wakes' maps: the rings handed in, each body's map placed over its box, and their bake.
//
// ge:summary The water's wake rings handed in and each body's map of them placed and baked
// ge:keywords render water wake rings map bake churn crater water-wakes set_water_wakes
// ge:skill render water
// ge:test tests/render_water_test.cpp
#include "render/water_wakes.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <vector>

#include "render/water_wakes.wgsl.hpp"

namespace ge::render {

namespace {

// s: how long a crater's churn is drawn (render/water.wgsl's `churn_at`: four of its kChurnLife).
constexpr double kChurned = 4.4;

// The bake's uniform (render/water_wakes.wgsl's `WakeBake`).
struct WakeBake {
  float wake[4];
  float wakes[4];
  float time[4];
  float over[kWaterWakeLevels][4];
};

}  // namespace

WakeTexels wake_texels(double x, double z, double texel, const float box[4]) {
  constexpr double kSide = kWaterWakeTexels;
  // Two texels past the box each way: the filter reads one, and one for the rounding.
  const auto first = [&](double at, double centre) {
    return std::clamp(std::floor((at - centre) / texel + 0.5 * kSide) - 2, 0.0, kSide);
  };
  const auto last = [&](double at, double centre) {
    return std::clamp(std::ceil((at - centre) / texel + 0.5 * kSide) + 2, 0.0, kSide);
  };
  const double x0 = first(box[0], x), x1 = last(box[2], x);
  const double z0 = first(box[1], z), z1 = last(box[3], z);
  if (x1 <= x0 || z1 <= z0) return {};
  return {.x = static_cast<uint32_t>(x0),
          .y = static_cast<uint32_t>(z0),
          .cols = static_cast<uint32_t>(x1 - x0),
          .rows = static_cast<uint32_t>(z1 - z0)};
}

void create_wake_maps(gpu::Device& device, gpu::PipelineSet& pipelines, Water& water) {
  const auto usage = wgpu::TextureUsage::StorageBinding | wgpu::TextureUsage::TextureBinding;
  water.wake_map =
      make_texture(device, "water.wakes", kWaterWakeMaps * kWaterWakeTexels,
                   kWaterWakeLevels * kWaterWakeTexels, 1, wgpu::TextureFormat::RGBA16Float, usage);
  water.wake_view = water.wake_map.CreateView();
  water.wake_layout =
      make_layout(device, "water.wakes", {Slot::uniform, Slot::storage_shade, Slot::store_2d},
                  wgpu::ShaderStage::Compute);
  wgpu::ComputePipelineDescriptor cd{};
  cd.label = "water.wakes";
  cd.layout = make_pipeline_layout(device, "water.wakes", {water.wake_layout});
  cd.compute.module = gpu::create_shader(device, wgsl::water_wakes, "water.wakes");
  cd.compute.entryPoint = "cs_main";
  water.p_wakes = pipelines.add_compute(device, cd);
}

void bind_wake_map(gpu::Device& device, const Water& water, Water::Slot& slot) {
  slot.wake_uniform =
      make_buffer(device, "water.wakes", sizeof(WakeBake), wgpu::BufferUsage::Uniform);
  slot.wake_group = make_group(device, "water.wakes", water.wake_layout,
                               {slot.wake_uniform, slot.rings, water.wake_view});
}

void set_water_wakes(gpu::Device& device, Water& water, int index, const water::Wakes& wakes,
                     int body, double now) {
  Water::Slot& slot = water.bodies[static_cast<size_t>(index)];
  // The newest rings of the body's still alive; those whose crater still churns before the rest.
  std::vector<const water::Ring*> alive;
  alive.reserve(size_t{kWaterRings});
  double until = 1e300, churn_until = -1e300;
  for (auto r = wakes.rings.rbegin(); r != wakes.rings.rend() && alive.size() < kWaterRings; ++r) {
    if (r->body != body) continue;
    // A ring done by `now` (its far field faded out at its own life, its crater and jet over)
    // adds nothing anywhere: left out, so nothing loops over it.
    const double life = r->life > 0 ? r->life : wakes.life;
    const double done = r->t0 + std::max(life, water::crater_time(*r));
    if (done <= now) continue;
    until = std::min(until, done);
    if (r->crater > 0) churn_until = std::max(churn_until, r->t0 + kChurned);
    alive.push_back(&*r);
  }
  const auto churns = [&](const water::Ring* r) { return r->crater > 0 && r->t0 + kChurned > now; };
  const auto still = std::stable_partition(alive.begin(), alive.end(), churns);
  const auto churning = static_cast<float>(std::distance(alive.begin(), still));
  std::vector<float> data;
  data.reserve(alive.size() * 16);
  for (const water::Ring* r : alive) {
    data.insert(
        data.end(),
        {static_cast<float>(r->x), static_cast<float>(r->z), static_cast<float>(r->t0),
         static_cast<float>(r->volume), static_cast<float>(r->size),
         static_cast<float>(r->shortest), static_cast<float>(r->crater),
         static_cast<float>(r->depth), static_cast<float>(r->lean_x), static_cast<float>(r->lean_z),
         static_cast<float>(r->reach), static_cast<float>(r->life), static_cast<float>(r->edge),
         static_cast<float>(wakes.steepest), static_cast<float>(water::crater_time(*r)),
         r == alive.front() ? churning : 0.0f});
  }
  slot.staged.wake[0] = static_cast<float>(alive.size());
  slot.staged.wake[1] = static_cast<float>(wakes.life);
  slot.staged.wake[2] = static_cast<float>(wakes.shortest);
  slot.staged.wake[3] = static_cast<float>(wakes.viscosity);
  slot.rings_until = until;
  slot.churn_until = churn_until;
  slot.rings_body = body;
  if (!data.empty())
    device.queue.WriteBuffer(slot.rings, 0, data.data(), data.size() * sizeof(float));
}

void place_wake_maps(gpu::Device& device, Water& water, const FrameView& view, int eye_in) {
  for (Water::Slot& slot : water.bodies) {
    std::fill(std::begin(slot.staged.wakes), std::end(slot.staged.wakes), 0.0f);
    slot.wake_groups[0] = slot.wake_groups[1] = 0;
  }
  // Centred on the eye snapped to the coarsest level's texel, so no texel swims.
  const double coarse = kWaterWakeTexel * std::ldexp(1.0, 2 * (kWaterWakeLevels - 1));
  const double cx = std::round(view.eye[0] / coarse) * coarse;
  const double cz = std::round(view.eye[2] / coarse) * coarse;
  for (uint32_t map = 0; map < kWaterWakeMaps; ++map) {
    // The nearest body left (its box's plan distance; the one the eye is in before all).
    Water::Slot* next = nullptr;
    double near = 1e300;
    for (Water::Slot& slot : water.bodies) {
      const WaterGpuBody& b = slot.staged;
      if (slot.hidden || b.wake[0] <= 0 || b.wakes[3] > 0) continue;
      if (!slot.seen && view.eye[1] >= b.info[0]) continue;
      const double dx = std::max({b.box[0] - view.eye[0], 0.0, view.eye[0] - b.box[2]});
      const double dz = std::max({b.box[1] - view.eye[2], 0.0, view.eye[2] - b.box[3]});
      const double d = &slot - water.bodies.data() == eye_in ? -1 : dx * dx + dz * dz;
      if (d < near) {
        near = d;
        next = &slot;
      }
    }
    if (next == nullptr) return;
    WaterGpuBody& b = next->staged;
    b.wakes[0] = static_cast<float>(cx);
    b.wakes[1] = static_cast<float>(cz);
    b.wakes[2] = static_cast<float>(kWaterWakeTexel);
    b.wakes[3] = static_cast<float>(map + 1);
    WakeBake bake{};
    std::copy(std::begin(b.wake), std::end(b.wake), std::begin(bake.wake));
    std::copy(std::begin(b.wakes), std::end(b.wakes), std::begin(bake.wakes));
    bake.wakes[3] = static_cast<float>(map * kWaterWakeTexels);
    bake.time[0] = static_cast<float>(view.time_s);
    uint32_t cols = 0, rows = 0;
    for (uint32_t level = 0; level < kWaterWakeLevels; ++level) {
      const double texel = kWaterWakeTexel * std::ldexp(1.0, 2 * static_cast<int>(level));
      const WakeTexels over = wake_texels(cx, cz, texel, b.box);
      float* to = bake.over[level];
      to[0] = static_cast<float>(over.x);
      to[1] = static_cast<float>(over.y);
      to[2] = static_cast<float>(over.cols);
      to[3] = static_cast<float>(over.rows);
      cols = std::max(cols, over.cols);
      rows = std::max(rows, over.rows);
    }
    next->wake_groups[0] = (cols + 7) / 8;
    next->wake_groups[1] = (rows + 7) / 8;
    device.queue.WriteBuffer(next->wake_uniform, 0, &bake, sizeof bake);
  }
}

void encode_wake_maps(const Water& water, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                      wgpu::CommandEncoder& encoder) {
  wgpu::ComputePassEncoder pass = rec.compute(encoder, "water.wakes");
  bool set = false;
  for (const Water::Slot& slot : water.bodies) {
    // Read by the surface it is of, drawn or from under it.
    if (slot.wake_groups[0] == 0 || slot.wake_groups[1] == 0) continue;
    if (water.eye_under < 0 && !slot.seen) continue;
    if (!set) pass.SetPipeline(pipelines.compute(water.p_wakes));
    set = true;
    pass.SetBindGroup(0, slot.wake_group);
    pass.DispatchWorkgroups(slot.wake_groups[0], slot.wake_groups[1], kWaterWakeLevels);
    rec.current().dispatches += 1;
  }
  pass.End();
}

}  // namespace ge::render
