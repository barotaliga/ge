// engine/render/living_fog.hpp on a device: a closed room with one lamp, its fog's light read back
// from the volume's column. The slices grow no thinner than the law (their thickness 1 with no
// banks); the light is the lamp's colour and falls with the lamp's level; toward the lamp there is
// more of it than away; a room the lamp cannot see is dark; under an open sky the fog has the
// sky's light, and the sky's own slice the share the level lays over it. A guest lights the fog
// while it is there and leaves nothing behind it. With `live` 0, or no density, nothing is
// dispatched and the frame's block reads as without it.
//
// ge:summary Tests for the living fog: the lamp's light in it, a dark room, the sky's, a guest's
// ge:keywords test render living-fog distance-fog lamp-halo sky-lit guest dark-room volume live
// ge:skill render testing
#include "render/living_fog.hpp"

#include <cmath>
#include <vector>

#include "check.hpp"
#include "gpu_support.hpp"
#include "render/sky.hpp"

namespace {

namespace b = ge::bake;
namespace r = ge::render;
namespace rl = ge::relight;

constexpr uint32_t kW = 64, kH = 36;

void quad(b::Scene& s, std::vector<float> p, std::vector<float> a, std::vector<float> c,
          uint32_t m) {
  const auto at = static_cast<uint32_t>(s.positions.size() / 3);
  const float shares[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
  for (const auto& w : shares)
    for (size_t k = 0; k < 3; k++) s.positions.push_back(p[k] + a[k] * w[0] + c[k] * w[1]);
  for (const uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) s.indices.push_back(at + i);
  s.tri_material.insert(s.tri_material.end(), 2, m);
  s.tri_chart.insert(s.tri_chart.end(), 2, b::kNoChart);
}

void room(b::Scene& s, std::vector<float> lo, std::vector<float> size, uint32_t lid) {
  const std::vector<float> x = {size[0], 0, 0}, y = {0, size[1], 0}, z = {0, 0, size[2]};
  quad(s, lo, z, x, 0);
  quad(s, {lo[0], lo[1] + size[1], lo[2]}, x, z, lid);
  quad(s, lo, y, z, 0);
  quad(s, {lo[0] + size[0], lo[1], lo[2]}, z, y, 0);
  quad(s, lo, x, y, 0);
  quad(s, {lo[0], lo[1], lo[2] + size[2]}, y, x, 0);
}

// Three halls 40 m long side by side along z: one with a red lamp, one dark, one under the sky.
b::Scene halls() {
  b::Scene s;
  s.materials.push_back({{0.1f, 0.1f, 0.1f}, {0, 0, 0}, false});
  s.materials.push_back({{0, 0, 0}, {0, 0, 0}, true});
  room(s, {-20, 0, 0}, {10, 6, 40}, 0);
  room(s, {-5, 0, 0}, {10, 6, 40}, 0);
  room(s, {10, 0, 0}, {10, 6, 40}, 1);
  b::Light l;
  l.pos[0] = -15;
  l.pos[1] = 3;
  l.pos[2] = 20;
  l.colour[0] = 20;
  l.colour[1] = 5;
  l.colour[2] = 2;
  l.radius = 0.1;
  l.core = 0.4;
  l.reach = 30;
  s.lights.push_back(l);
  return s;
}

struct World {
  b::Scene scene = halls();
  rl::Field field;
  ge::gpu::PipelineSet pipelines;
  wgpu::Buffer uniforms;
  r::FrameUniforms staged{};
  wgpu::BindGroupLayout layout;
  r::FrameGroup frame;
  r::Sky sky;
  r::TraceScene trace;
  r::Relight relight;
  r::Fog fog;
  r::LivingFog living;
  r::FrameRecorder rec;
  double pitch = 0;      // what column looks at
  double sky_share = 0;  // FlatFog::sky
};

void make(ge::gpu::Device& d, World& w) {
  rl::Spec spec;
  spec.mood = 0;
  w.field = rl::build_field(w.scene, spec);
  w.uniforms =
      r::make_buffer(d, "test.uniforms", sizeof(r::FrameUniforms), wgpu::BufferUsage::Uniform);
  w.layout = r::frame_layout(d);
  r::create_sky(d, w.pipelines, w.sky, w.uniforms, w.layout);
  r::create_trace_scene(d, w.trace, r::build_trace(w.scene.positions, w.scene.indices));
  r::create_relight(d, w.pipelines, w.relight, w.trace.layout);
  r::FogSettings fog;
  fog.width = 16;
  fog.height = 9;
  fog.slices = 2;
  fog.air_slices = 24;
  r::create_fog(d, w.pipelines, w.fog, w.layout, nullptr, fog);
  r::LivingFogSettings own;
  own.width = 16;
  own.height = 9;
  r::create_living_fog(d, w.pipelines, w.living, w.fog, w.trace.layout, own);
  CHECK(w.pipelines.finish(d));
  ge::gpu::end_load(d);
  r::set_relight_field(d, w.relight, w.field, w.scene.lights);
  r::set_living_fog_air(d, w.living, &w.relight,
                        rl::build_air(w.field, w.scene, b::build_bvh(w.scene)));
  w.frame = r::frame_group(d, w.layout, w.uniforms, w.sky, nullptr, w.fog.volume_view);
  w.rec.init(d, "test.timer", 16);
}

// The living fog's slices in the picture's middle column, four floats each, the sky's last, after
// two frames from the middle of the hall at `x`, looking along +z or back.
std::vector<float> column(ge::gpu::Device& d, World& w, double x, double z, bool back,
                          float level = 1, std::vector<b::Light> guests = {}) {
  r::FrameView v;
  v.eye[0] = x;
  v.eye[1] = 3;
  v.eye[2] = z;
  v.heading = back ? 3.14159265 : 0;
  v.pitch = w.pitch;
  v.flat_fog.density = 0.05;
  v.flat_fog.live = 1;
  v.flat_fog.banks = 0;
  v.flat_fog.sky = w.sky_share;
  for (int f = 0; f < 2; f++) {
    v.frame = static_cast<uint64_t>(f);
    w.rec.begin_frame(d);
    r::fill_uniforms(w.staged, v, kW, kH);
    r::prepare_sky(w.sky, v);
    r::set_relight_levels(w.relight, std::vector<float>{level});
    r::prepare_relight(d, w.relight, guests, {}, &w.staged);
    r::prepare_living_fog(d, w.living, v, &w.relight, f == 0);
    r::living_fog_uniforms(w.living, w.fog, w.staged);
    d.queue.WriteBuffer(w.uniforms, 0, &w.staged, sizeof w.staged);
    wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
    r::encode_sky_tables(w.sky, w.pipelines, w.rec, e);
    r::encode_relight(w.relight, w.pipelines, w.trace, w.rec, e);
    r::encode_living_fog(w.living, w.pipelines, &w.trace, w.rec, e, w.frame);
    w.rec.end_frame(e);
    const wgpu::CommandBuffer c = e.Finish();
    d.queue.Submit(1, &c);
    w.rec.after_submit(d);
  }
  std::vector<float> all = r::read_fog_column(d, w.fog, 8, 4);
  all.erase(all.begin(), all.begin() + 8);  // two slices of four
  return all;
}

double sum(const std::vector<float>& c, size_t slice) {
  return double{c[slice * 4]} + c[slice * 4 + 1] + c[slice * 4 + 2];
}

}  // namespace

TEST(the_fog_has_the_light_of_the_lamp_it_can_see) {
  auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  World w;
  make(d, w);
  const std::vector<float> to = column(d, w, -15, 6, false);
  CHECK(to.size() == 100);  // 25 slices of four
  const size_t far = 23;
  for (size_t z = 0; z <= far; z++) CHECK(std::fabs(to[z * 4 + 3] - 1) < 0.02);
  CHECK(sum(to, far) > 0);
  CHECK(to[far * 4] > 2.5 * to[far * 4 + 1]);  // red as the lamp is
  // The lamp put out takes its light with it; the room's own is little.
  CHECK(sum(column(d, w, -15, 6, false, 0.0f), far) < 0.35 * sum(to, far));
  // Looking from past the lamp, away from it, there is less.
  CHECK(sum(column(d, w, -15, 26, false), far) < sum(to, far));
  // The hall next to it is dark: no light comes through the walls.
  const std::vector<float> dark = column(d, w, 0, 6, false);
  CHECK(sum(dark, far) < 0.002 * sum(to, far));
  // A guest there lights it, and is gone with the guest.
  b::Light fire = w.scene.lights[0];
  fire.pos[0] = 0;
  CHECK(sum(column(d, w, 0, 6, false, 1, {fire}), far) > 0.3 * sum(to, far));
  CHECK(sum(column(d, w, 0, 6, false), far) < 0.002 * sum(to, far));
  // Under the sky: the sky's light, over the sky's horizon as over the farthest walls.
  const std::vector<float> yard = column(d, w, 15, 6, false);
  CHECK(sum(yard, far) > 100 * sum(dark, far));
  CHECK(yard[far * 4 + 2] > yard[far * 4]);  // blue
  CHECK(yard[24 * 4 + 3] > 0.97 && yard[24 * 4 + 3] <= 1);
  CHECK(d.errors.load() == 0);
}

// A ray that climbs leaves the fog: the sky is lost at the horizon and shows overhead, through as
// much fog as lies there, or as much as the level asks for.
TEST(the_fog_lies_over_the_sky_thinner_with_the_height) {
  auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  World w;
  make(d, w);
  const auto veil = [&](double pitch) {
    w.pitch = pitch;
    return double{column(d, w, 15, 6, false)[24 * 4 + 3]};
  };
  const double low = veil(0.1);
  const double half = veil(0.6);
  const double high = veil(1.5);
  CHECK(low > 0.95);
  CHECK(low > half && half > high);
  CHECK(std::fabs(high - (1 - std::exp(-0.05 * 28 * 0.05 * 28))) < 0.03);
  w.sky_share = 0.999;
  CHECK(veil(1.5) > high);
  CHECK(d.errors.load() == 0);
}

TEST(a_fog_with_nothing_live_costs_nothing) {
  auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  World w;
  make(d, w);
  r::FrameView v;
  v.flat_fog.density = 0.05;
  r::fill_uniforms(w.staged, v, kW, kH);
  r::prepare_living_fog(d, w.living, v, &w.relight);
  CHECK(!w.living.on);
  r::living_fog_uniforms(w.living, w.fog, w.staged);
  CHECK(w.staged.fog[3] == 0);
  v.flat_fog.live = 1;
  v.flat_fog.thick = 0;
  r::prepare_living_fog(d, w.living, v, &w.relight);
  CHECK(!w.living.on);
  // Twice as thick closes at half the distance.
  v.flat_fog.thick = 1;
  r::prepare_living_fog(d, w.living, v, &w.relight);
  const double once = w.living.range;
  v.flat_fog.thick = 2;
  r::prepare_living_fog(d, w.living, v, &w.relight);
  CHECK(std::fabs(w.living.range - once / 2) < 1e-9);
  r::fill_uniforms(w.staged, v, kW, kH);
  CHECK(std::fabs(w.staged.flat_fog[0][3] - 0.1f) < 1e-6f);
}

// What the air's rays cost is held, however many rockets fly, and each cell still gets its answer.
TEST(a_fight_full_of_rockets_costs_no_more_rays_than_the_frame_has) {
  auto device = ge::test::test_device();
  if (!device) return;
  ge::gpu::Device& d = *device;
  World w;
  make(d, w);
  r::FrameView v;
  v.flat_fog.density = 0.05;
  v.flat_fog.live = 1;
  std::vector<b::Light> fires(1, w.scene.lights[0]);
  fires[0].reach = 6;
  const auto frame = [&] {
    r::set_relight_levels(w.relight, std::vector<float>{1.0f});
    r::prepare_relight(d, w.relight, fires, {}, &w.staged);
    r::prepare_living_fog(d, w.living, v, &w.relight);
    v.frame++;
    return w.living.jobs;
  };
  // A light that stays is asked about by every cell at once, then by a part of them a frame.
  const uint32_t first = frame();
  CHECK(first > 0);
  uint32_t later = 0;
  for (uint32_t f = 0; f < r::kFogAirTurn; f++) {
    const uint32_t some = frame();
    CHECK(some < first / 2);
    later += some;
  }
  CHECK(later == first);  // each once
  while (fires.size() < 14) {
    fires.push_back(fires[0]);
    fires.back().pos[2] += 0.7 * static_cast<double>(fires.size() - 1);
  }
  for (int f = 0; f < 40; f++) CHECK(frame() <= r::kFogAirAsks);
  for (const r::FogAirView& c : w.living.cell_views) {
    CHECK(c.near_at != w.living.count || c.asked == c.now);
  }
  CHECK(d.errors.load() == 0);
}
