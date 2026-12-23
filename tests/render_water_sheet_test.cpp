// render/water_sheet.hpp on a device: a pool's surface as its sheet's pictures hold it. A ring set
// off in a still pool runs out, turns back off the walls and dies away, the surface outside the
// walls never read; the field a second on is the same however many frames stepped it there; a cut
// (a clock that jumps) shows the rings of the last second at their ages; the sea has the slope it
// was asked for; and the light the surface throws is all of the light, a slice's mean is 1, and is
// thrown only on the depths the pool has; past the sheet's window the light is the sea's alone,
// with no ring in it; frames shorter than a step share one.
//
// ge:summary Tests for the living water sheet: rings, walls, steps, cuts, the sea, the net's light
// ge:keywords test water sheet simulation rings walls reflection step cut slope net caustics
// ge:skill render water testing
#include <cmath>
#include <cstring>
#include <memory>
#include <vector>

#include "check.hpp"
#include "gpu/pipeline.hpp"
#include "gpu_support.hpp"
#include "render/frame.hpp"
#include "render/sky.hpp"
#include "render/water.hpp"
#include "water/world.hpp"
#include "wind/field.hpp"

namespace {

namespace r = ge::render;
namespace gw = ge::water;

constexpr uint32_t kN = r::kSheetTexels;

// A sheet's pictures out into a buffer, a layer after another.
constexpr const char* kCopy = R"(
@group(0) @binding(0) var pictures: texture_2d_array<f32>;
@group(0) @binding(1) var<storage, read_write> texels: array<vec4f>;
@compute @workgroup_size(8, 8)
fn cs_main(@builtin(global_invocation_id) id: vec3u) {
  texels[(id.z * 256u + id.y) * 256u + id.x] = textureLoad(pictures, id.xy, id.z, 0);
}
)";

// A square pool round the origin, `half` m to its walls, 1.5 m deep, its level at 0.
gw::World pool(double half = 3) {
  gw::World world;
  gw::Hull h;
  h.planes = {{.nx = -1, .ny = 0, .nz = 0, .d = half}, {.nx = 1, .ny = 0, .nz = 0, .d = half},
              {.nx = 0, .ny = 0, .nz = -1, .d = half}, {.nx = 0, .ny = 0, .nz = 1, .d = half},
              {.nx = 0, .ny = -1, .nz = 0, .d = 1.5},  {.nx = 0, .ny = 1, .nz = 0, .d = 0}};
  gw::add_volume(world, {&h, 1});
  for (int i = 0; i < 4; ++i) world.bodies[0].box[i] = i < 2 ? -half : half;
  return world;
}

struct Stage {
  std::unique_ptr<ge::gpu::Device> device = ge::test::test_device();
  ge::gpu::PipelineSet pipelines;
  r::Water water;
  r::FrameRecorder rec;
  wgpu::BindGroupLayout layout;
  wgpu::Buffer out, map;
  uint32_t copy = 0;
  r::FrameView view;

  explicit Stage(const r::WaterDraw& draw, double half = 3) {
    if (!device) return;
    ge::gpu::Device& d = *device;
    r::create_water(d, pipelines, water, r::frame_layout(d));
    layout = r::make_layout(d, "test.copy", {r::Slot::texture_array, r::Slot::storage},
                            wgpu::ShaderStage::Compute);
    wgpu::ComputePipelineDescriptor cd{};
    cd.layout = r::make_pipeline_layout(d, "test.copy", {layout});
    cd.compute.module = ge::gpu::create_shader(d, kCopy, "test.copy");
    cd.compute.entryPoint = "cs_main";
    copy = pipelines.add_compute(d, cd);
    CHECK(pipelines.finish(d));
    ge::gpu::end_load(d);
    constexpr uint64_t kBytes = uint64_t{kN} * kN * r::kSheetLayers * 16;
    out = r::make_buffer(d, "test.out", kBytes,
                         wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopySrc);
    map = r::make_buffer(d, "test.map", kBytes,
                         wgpu::BufferUsage::MapRead | wgpu::BufferUsage::CopyDst);
    r::add_water_body(d, water, pool(half).bodies[0], draw);
    rec.init(d, "test.timer", 9);
    view.eye[0] = view.eye[2] = 0;
    view.eye[1] = 1.7;
    view.pitch = -0.8;
  }

  // The rings as they stand at `now`, handed to the water as a game hands them each frame.
  void rings(const gw::Wakes& wakes, double now) {
    r::set_water_wakes(*device, water, 0, wakes, 0, now);
  }
  void frame(double now) {
    ge::gpu::Device& d = *device;
    view.time_s = now;
    rec.begin_frame(d);
    r::prepare_water(d, water, view);
    wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
    r::encode_water_sheets(water, pipelines, rec, e);
    rec.end_frame(e);
    wgpu::CommandBuffer c = e.Finish();
    d.queue.Submit(1, &c);
    rec.after_submit(d);
  }
  // The sheet's pictures as they stand, a mip of them in each layer's first corner.
  std::vector<float> pictures(uint32_t mip = 0) {
    ge::gpu::Device& d = *device;
    wgpu::TextureViewDescriptor vd{};
    vd.dimension = wgpu::TextureViewDimension::e2DArray;
    vd.baseArrayLayer = static_cast<uint32_t>(water.bodies[0].staged.sheet[2]);
    vd.arrayLayerCount = r::kSheetLayers;
    vd.baseMipLevel = mip;
    vd.mipLevelCount = 1;
    const wgpu::BindGroup group =
        r::make_group(d, "test.copy", layout, {water.sheets.pictures.CreateView(&vd), out});
    wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
    wgpu::ComputePassEncoder p = e.BeginComputePass();
    p.SetPipeline(pipelines.compute(copy));
    p.SetBindGroup(0, group);
    p.DispatchWorkgroups(kN / 8, kN / 8, r::kSheetLayers);
    p.End();
    e.CopyBufferToBuffer(out, 0, map, 0, map.GetSize());
    wgpu::CommandBuffer c = e.Finish();
    d.queue.Submit(1, &c);
    std::vector<float> texels(map.GetSize() / 4);
    const wgpu::Future done =
        map.MapAsync(wgpu::MapMode::Read, 0, map.GetSize(), wgpu::CallbackMode::WaitAnyOnly,
                     [](wgpu::MapAsyncStatus, wgpu::StringView) {});
    d.instance.WaitAny(done, UINT64_MAX);
    if (const void* at = map.GetConstMappedRange()) std::memcpy(texels.data(), at, map.GetSize());
    map.Unmap();
    return texels;
  }
};

const float* texel(const std::vector<float>& p, uint32_t layer, uint32_t x, uint32_t y) {
  return &p[(size_t{layer} * kN * kN + size_t{y & 255} * kN + (x & 255)) * 4];
}
// The fine texel nearest a place of the pool.
uint32_t cell(double x) {
  return static_cast<uint32_t>(static_cast<int>(std::floor(x / r::kSheetFine)) & 255);
}
// The rms slope over a square of the pool, `half` m either way of (x, z).
double steep(const std::vector<float>& p, double x, double z, double half) {
  double sum = 0;
  const int n = static_cast<int>(std::ceil(2 * half / r::kSheetFine));
  for (int a = 0; a < n; ++a) {
    for (int b = 0; b < n; ++b) {
      const float* t =
          texel(p, 0, cell(x - half + a * r::kSheetFine), cell(z - half + b * r::kSheetFine));
      sum += t[0] * t[0] + t[1] * t[1];
    }
  }
  return std::sqrt(sum / (n * n));
}

gw::Wakes one_ring(double x, double z, double t0) {
  gw::Wakes w;
  w.shortest = 0.05;
  w.rings.push_back({.x = x, .z = z, .t0 = t0, .volume = 0.004, .size = 0.15, .body = 0});
  return w;
}

}  // namespace

TEST(a_ring_runs_out_turns_back_and_dies_away) {
  Stage s({});
  if (!s.device) return;
  s.rings({}, 10);
  s.frame(10);
  const gw::Wakes w = one_ring(-2.2, 0, 10);  // 80 cm off the wall x = -3
  const auto run_to = [&](int from, int to) {
    for (int i = from + 1; i <= to; ++i) {
      s.rings(w, 0.1 * i);
      s.frame(0.1 * i);
    }
    return s.pictures();
  };
  const std::vector<float> early = run_to(100, 105);
  const double near = steep(early, -2.2, 0, 0.6), out = steep(early, -0.4, 0, 0.3);
  CHECK(near > 0.01);
  CHECK(out < 0.05 * near);  // not there yet
  // Its waves turned back off the wall: the surface level across it, whatever runs along it, and
  // the ring's own way back over the place it was set off at.
  const std::vector<float> met = run_to(105, 135);
  double across = 0, along = 0;
  for (int i = 0; i * r::kSheetFine < 4; ++i) {
    const float* at = texel(met, 0, cell(-3 + 0.5 * r::kSheetFine), cell(-2 + i * r::kSheetFine));
    across += at[0] * at[0];
    along += at[1] * at[1];
  }
  CHECK(along > 0);
  CHECK(across < 0.35 * along);
  CHECK(steep(met, -0.4, 0, 0.3) > 0.05 * near);
  const std::vector<float> still = run_to(135, 250);
  CHECK(steep(still, 0, 0, 2.5) < 0.2 * steep(met, 0, 0, 2.5));
  for (const float v : still) CHECK(std::isfinite(v));
  CHECK(s.device->errors.load() == 0);
}

TEST(the_field_does_not_depend_on_the_frames_that_stepped_it) {
  Stage s({});
  if (!s.device) return;
  const gw::Wakes w = one_ring(0, 0, 10);
  const auto after = [&](int frames) {
    s.rings({}, 1);
    s.frame(1);  // a clock back: a cut
    s.frame(10);
    for (int i = 1; i <= frames; ++i) {
      const double t = 10 + 0.6 * i / frames;
      s.rings(w, t);
      s.frame(t);
    }
    return s.pictures();
  };
  const std::vector<float> few = after(6), many = after(24);
  double off = 0, all = 0;
  for (size_t i = 0; i < size_t{kN} * kN * 4; ++i) {
    off += (few[i] - many[i]) * (few[i] - many[i]);
    all += many[i] * many[i];
  }
  CHECK(all > 0);
  CHECK(std::sqrt(off / all) < 0.05);
  // A cut at the same moment: the ring at its age, off the walls' way.
  s.rings({}, 1);
  s.frame(1);
  s.rings(w, 10.6);
  s.frame(10.6);
  const std::vector<float> cut = s.pictures();
  CHECK(std::fabs(steep(cut, 0, 0, 1) / steep(many, 0, 0, 1) - 1) < 0.1);
}

TEST(the_sea_is_as_steep_as_asked_and_throws_all_its_light) {
  r::WaterDraw draw;
  draw.chop = 0.08;
  Stage s(draw);
  if (!s.device) return;
  s.frame(3);
  const std::vector<float> p = s.pictures();
  double slope = 0;
  for (uint32_t y = 0; y < kN; ++y) {
    for (uint32_t x = 0; x < kN; ++x) {
      const float *fine = texel(p, 0, x, y), *wide = texel(p, 3, x, y);
      const float* ripple = texel(p, 2, x, y);
      for (int a = 0; a < 2; ++a)
        slope += fine[2 + a] * fine[2 + a] + wide[a] * wide[a] + ripple[a] * ripple[a] +
                 ripple[2 + a] * ripple[2 + a];
    }
  }
  slope = std::sqrt(slope / (kN * kN));
  CHECK(slope > 0.06 && slope < 0.1);
  for (uint32_t slice = 0; slice < 12; ++slice) {
    double sum = 0, square = 0;
    for (uint32_t i = 0; i < kN * kN; ++i) {
      const double v = texel(p, 4 + slice / 4, i % kN, i / kN)[slice % 4];
      sum += v;
      square += v * v;
    }
    const double mean = sum / (kN * kN), spread = std::sqrt(square / (kN * kN) - mean * mean);
    CHECK(std::fabs(mean - 1) < 0.01);  // no light lost, none made
    // The pool is 1.5 m deep: the depths past its floor (0.35 * 1.55^(slice - 1) m) stay flat.
    if (slice >= 5 && slice < 8)
      CHECK(spread == 0);
    else
      CHECK(spread > 0.02 && spread < 3);
  }
  CHECK(s.device->errors.load() == 0);
}

// Ten metres off the window comes round again: a ring's light must not be there with it, and the
// sea's own must look as it does near the eye.
TEST(past_the_window_the_light_has_no_ring_in_it) {
  r::WaterDraw flat, waved;
  waved.chop = 0.03;
  // How far a slice's light swings, over a whole layer of `side` texels.
  const auto swing = [](const std::vector<float>& p, uint32_t layer, uint32_t side) {
    double sum = 0, square = 0;
    for (uint32_t i = 0; i < side * side; ++i) {
      const double v = texel(p, layer, i % side, i / side)[2];
      sum += v;
      square += v * v;
    }
    const double n = static_cast<double>(side) * side, mean = sum / n;
    CHECK(std::fabs(mean - 1) < 0.01);  // no light lost, none made
    return std::sqrt(std::max(square / n - mean * mean, 0.0));
  };
  // Whether the readers are told of a second net once a ring has run 0.6 s.
  const auto apart = [](Stage& s, bool ring) {
    for (int i = 0; i <= 6; ++i) {
      s.rings(ring ? one_ring(0, 0, 10) : gw::Wakes{}, 10 + 0.1 * i);
      s.frame(10 + 0.1 * i);
    }
    return s.water.bodies[0].staged.chop[3] == 1;
  };
  Stage rung(flat, 12), sea(waved, 12), small(flat, 3), calm(waved, 12);
  if (!rung.device) return;
  CHECK(apart(rung, true));
  CHECK(swing(rung.pictures(), 4, kN) > 0.03);
  CHECK(swing(rung.pictures(1), 7, kN / 2) < 0.003);
  CHECK(apart(sea, true));
  CHECK(std::fabs(swing(sea.pictures(1), 7, kN / 2) / swing(sea.pictures(), 4, kN) - 1) < 0.1);
  // One net holds it all in a pool inside the window, and where no ring runs: none is paid for.
  CHECK(!apart(small, true));
  CHECK(!apart(calm, false));
  CHECK(rung.device->errors.load() == 0);
}

TEST(short_frames_share_a_step) {
  Stage s({});
  if (!s.device) return;
  const gw::Wakes w = one_ring(0, 0, 10);
  s.rings(w, 10);
  s.frame(10);
  int stepped = 0;
  const auto run = [&](double from, double hz) {
    stepped = 0;
    for (int i = 1; i <= hz / 10; ++i) {
      s.frame(from + i / hz);
      for (const auto& sheet : s.water.sheets.at) stepped += sheet.steps > 0;
    }
  };
  run(10, 60);
  CHECK(stepped == 6);
  run(10.1, 300);
  CHECK(stepped > 4 && stepped < 10);
  CHECK(s.device->errors.load() == 0);
}

TEST(a_pool_left_alone_falls_still_and_wakes_to_a_ring) {
  Stage s({});
  if (!s.device) return;
  const auto ring_at = [&](double t0) {
    const gw::Wakes w = one_ring(0, 0, t0);
    for (int i = 0; i <= 5; ++i) {
      s.rings(w, t0 + 0.1 * i);
      s.frame(t0 + 0.1 * i);
    }
    return steep(s.pictures(), 0, 0, 0.8);
  };
  s.rings({}, 9.9);
  s.frame(9.9);
  const double first = ring_at(10);
  CHECK(first > 0.01);
  s.rings({}, 11);
  for (int i = 0; i < 70; ++i) s.frame(11 + 0.5 * i);  // past where its waves are stepped
  CHECK(steep(s.pictures(), 0, 0, 0.8) < 0.02 * first);
  CHECK(std::fabs(ring_at(46) / first - 1) < 0.02);
  CHECK(s.device->errors.load() == 0);
}
