// The water's detail band, its scene copies, bodies, pipelines and passes.
//
// ge:summary The water pass's detail waves, resources, pipelines, levels and passes
// ge:keywords render water detail-waves spectrum-tail scene-copy pipelines levels passes
// ge:skill render water
// ge:test tests/render_water_test.cpp
#include "render/water.hpp"
#include "render/sky.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <span>
#include <vector>

#include "core/libm/libm.hpp"
#include "core/prng.hpp"
#include "render/room_probe.hpp"
#include "render/water.wgsl.hpp"
#include "render/water_below.wgsl.hpp"
#include "render/water_copy.wgsl.hpp"
#include "render/water_shore.wgsl.hpp"
#include "render/water_stream.hpp"
#include "render/water_stream.wgsl.hpp"
#include "render/water_underside.wgsl.hpp"
#include "render/water_wakes.wgsl.hpp"
#include "water/spectrum.hpp"

namespace ge::render {

namespace {

namespace lm = core::libm;
constexpr double kPi = 3.14159265358979323846;
constexpr uint32_t kWaveSlots = water::kMaxComponents + kWaterDetailWaves + kWaterChopWaves;
// How far down a covered coarse vertex sinks, in its level's spacings; where the morph starts.
constexpr float kSink = 2.0f;
constexpr float kMorphStart = 0.8f;
constexpr float kSurfFrom = 0.15f;  // m: the least Hs that surfs white (water.wgsl's kSurfFrom)

// The deep-water wavenumber of an angular frequency.
double deep_k(double w) { return w * w / water::kGravity; }
double deep_w(double length) { return std::sqrt(water::kGravity * 2 * kPi / length); }

// The lowest a volume's water reaches: its hulls' lowest floor. A lake, an ocean or a river is
// open below (its bed is the ground), so an eye anywhere under its level is in it.
double floor_of(const water::Body& body) {
  if (body.kind != water::Kind::volume) return -1e300;
  double floor = body.level;
  for (const water::Hull& hull : body.hulls) {
    for (const water::Plane& p : hull.planes) {
      if (p.ny < 0 && p.nx == 0 && p.nz == 0) floor = std::min(floor, p.d / p.ny);
    }
  }
  return floor;
}

void stage_body(Water::Slot& slot, const water::Body& body) {
  slot.floor = floor_of(body);
  WaterGpuBody& b = slot.staged;
  b.info[0] = static_cast<float>(body.level);
  b.info[1] = 1.0f;
  b.info[2] = static_cast<float>(body.waves.count);
  for (int i = 0; i < 4; ++i) b.box[i] = static_cast<float>(body.box[i]);
  b.grid[0] = static_cast<float>(std::clamp(slot.draw.levels, 1, kWaterLevels));
  b.grid[1] = kSink;
  b.grid[2] = kMorphStart;
  b.grid[3] = static_cast<float>(slot.draw.rim);
  b.rough[1] = static_cast<float>(slot.draw.calm_mss);
  b.rough[2] = static_cast<float>(slot.draw.refraction);
  b.rough[3] = static_cast<float>(slot.draw.open_sky);
  const water::Optics& o = body.optics;
  const auto put = [](float* out, const water::Rgb& c) {
    out[0] = static_cast<float>(c.r);
    out[1] = static_cast<float>(c.g);
    out[2] = static_cast<float>(c.b);
    out[3] = 0;
  };
  put(b.c, o.c);
  put(b.kd, o.kd);
  put(b.deep, o.deep);
  put(b.emission, o.emission);
  b.emission[3] = static_cast<float>(slot.draw.room);
  put(slot.veil, o.veil);
  const WaterDraw& d = slot.draw;
  b.air[0] = static_cast<float>(d.daylight < 0 ? d.open_sky : d.daylight);
  b.sun[0] = static_cast<float>(d.sunlit < 0 ? b.air[0] : d.sunlit);
  b.sun[1] = static_cast<float>(d.pace);
  b.sun[2] = static_cast<float>(std::max(slot.floor, -1e6));
  b.air[1] = static_cast<float>(d.stir);
  b.air[2] = static_cast<float>(d.gusts);
  // The gusts drift downwind at about the speed of the waves the wind grows most (the peak's
  // phase speed, g Tp / 2 pi, is a little over the wind's own at these fetches; take most of it).
  const water::Sea& sea = body.waves.sea;
  b.air[3] =
      static_cast<float>(sea.tp > 0 ? d.pace * 0.8 * water::kGravity * sea.tp / (2 * kPi) : 0.0);
  b.view[2] = static_cast<float>(lm::sin(sea.toward));
  b.view[3] = static_cast<float>(lm::cos(sea.toward));
}

void upload_waves(gpu::Device& device, Water::Slot& slot, const water::Body& body) {
  const WaterDetail detail =
      detail_waves(body.waves, kWaterDetailWaves, slot.draw.seed + 977u * slot.draw.seed);
  slot.staged.info[3] = static_cast<float>(detail.waves.size());
  slot.staged.rough[0] = static_cast<float>(detail.tail_mss);
  WaterFoam foam = foam_of(body.waves, detail.waves);
  slot.tall = foam.hs;
  if (!slot.draw.foam) {
    foam.fold = -1e9;
    foam.cover = 0;
    foam.hs = 0;
  }
  // A run-up under the ground's lowest reach (-0.05 m) leaves no band.
  if (!slot.draw.wet_band) foam.runup = -1;
  slot.staged.foam[0] = static_cast<float>(foam.fold);
  slot.staged.foam[1] = static_cast<float>(foam.cover);
  const double pace = slot.draw.pace;
  slot.staged.foam[2] = static_cast<float>(pace * foam.drift * lm::sin(body.waves.sea.toward));
  slot.staged.foam[3] = static_cast<float>(pace * foam.drift * lm::cos(body.waves.sea.toward));
  slot.staged.surf[0] = static_cast<float>(foam.hs);
  slot.staged.surf[1] = static_cast<float>(foam.runup);
  slot.staged.surf[2] = static_cast<float>(foam.fold_length);
  slot.staged.surf[3] = static_cast<float>(foam.sigma);
  std::vector<float> data(size_t{kWaveSlots} * 8, 0.0f);
  size_t i = 0;
  const auto put = [&](const water::Component& c) {
    float* w = &data[i * 8];
    w[0] = static_cast<float>(c.kx);
    w[1] = static_cast<float>(c.kz);
    w[2] = static_cast<float>(c.a);
    w[3] = static_cast<float>(pace * c.w);  // the water's pace: every phase runs at its share
    // The phase taken round once, so a float keeps its bits of it.
    w[4] = static_cast<float>(std::fmod(c.phase, 2 * kPi));
    w[5] = static_cast<float>(c.k);
    ++i;
  };
  for (int c = 0; c < body.waves.count; ++c) put(body.waves.c[c]);
  for (const water::Component& c : detail.waves) put(c);
  const std::vector<water::Component> chop = chop_waves(
      slot.draw.chop, kWaterChopWaves, slot.draw.seed * 131u + 5u, 1.2, slot.draw.chop_shortest);
  for (const water::Component& c : chop) put(c);
  slot.staged.chop[0] = static_cast<float>(chop.size());
  slot.staged.chop[1] = static_cast<float>(slot.draw.chop);
  slot.mss = detail.mss + detail.tail_mss + slot.draw.stir * slot.draw.stir +
             slot.draw.chop * slot.draw.chop;
  for (int c = 0; c < body.waves.count; ++c) {
    const double ka = body.waves.c[c].k * body.waves.c[c].a;
    slot.mss += 0.5 * ka * ka;
  }
  device.queue.WriteBuffer(slot.waves, 0, data.data(), data.size() * sizeof(float));
}

// A body's group: its uniform, waves and rings, the scene's copies, its shore, and the game's views
// where they are of it (else the blank stand-ins).
// Whether the game's mirror serves this body: it is the one the views are of, or (seen from over
// the surface) it lies in the mirror's plane.
bool mirrored(const WaterViews& v, const Water::Slot& slot, int index) {
  if (!v.has_mirror) return false;
  if (v.body == index) return true;
  return !v.below && std::fabs(slot.staged.info[0] - v.level) < 0.01;
}

void bind_body(gpu::Device& device, const Water& water, Water::Slot& slot, int index) {
  if (!water.scene_colour_view) return;
  const WaterViews& v = water.views;
  const bool ours = v.body == index;
  const bool mirror_on = mirrored(v, slot, index);
  const wgpu::TextureView mirror = mirror_on ? v.mirror : water.blank_colour_view;
  const wgpu::TextureView mirror_depth = mirror_on ? v.mirror_depth : water.blank_depth_view;
  const wgpu::TextureView up = ours && v.has_up ? v.up : water.blank_colour_view;
  const wgpu::TextureView up_depth = ours && v.has_up ? v.up_depth : water.blank_depth_view;
  slot.group = make_group(
      device, "water", water.layout,
      {slot.uniform, slot.waves, water.scene_colour_view, water.scene_depth_view, slot.rings,
       slot.shore_view, mirror, mirror_depth, up, water.probe_view, up_depth, water.wake_view});
}

}  // namespace

WaterFoam foam_of(const water::Waves& waves, std::span<const water::Component> detail) {
  WaterFoam f;
  f.hs = 4 * std::sqrt(waves.m0);
  // A calm lake still laps its shore a few centimetres; a sea runs up most of its height.
  f.runup = 0.03 + 0.7 * f.hs;
  if (waves.count == 0 || waves.sea.hs <= 0) return f;
  // The waves that fold: every laid one, and the detail band's down to kFoamShortest m (faded in
  // from twice that, as water.wgsl's `fold_at` keeps them), so the whitecaps are the short steep
  // waves breaking where the long ones' crests carry them; and the folds' own size, the wavelength
  // their slopes weigh most (k weighted by (k a)^2).
  double var = 0, sk = 0;
  const auto fold = [&](const water::Component& c) {
    double keep = std::clamp((2 * kPi / c.k - kFoamShortest) / kFoamShortest, 0.0, 1.0);
    keep = keep * keep * (3 - 2 * keep);
    const double ka = keep * c.k * c.a;
    var += 0.5 * ka * ka;
    sk += 0.5 * ka * ka * c.k;
  };
  for (int i = 0; i < waves.count; ++i) fold(waves.c[i]);
  for (const water::Component& c : detail) fold(c);
  f.fold_length = sk > 0 ? 2 * kPi * var / sk : 0;
  f.wind = water::wind_of(waves.sea);
  f.cover = water::whitecap_cover(f.wind);
  // The foam drifts with the surface's water, about 3 % of the wind.
  f.drift = 0.03 * f.wind;
  // The Jacobian's trace is 1 - sum k a sin(phi), Gaussian of variance sum (k a)^2 / 2: the
  // fold under which `active` of the surface lies is 1 - sigma z, z the normal's quantile.
  const double active = kFoamActive * f.cover;
  if (active < 1e-6 || var <= 0) return f;
  double lo = 0, hi = 12;
  for (int i = 0; i < 60; ++i) {
    const double z = 0.5 * (lo + hi);
    (0.5 * std::erfc(z / std::sqrt(2.0)) > active ? lo : hi) = z;
  }
  f.sigma = std::sqrt(var);
  f.fold = 1 - f.sigma * 0.5 * (lo + hi);
  return f;
}

WaterDetail detail_waves(const water::Waves& laid, int count, uint32_t seed, double shortest,
                         double finest) {
  WaterDetail out;
  const water::Sea& sea = laid.sea;
  if (sea.hs <= 0 || sea.tp <= 0 || count <= 0) return out;
  const double norm = water::normaliser(sea);
  const double w0 = laid.w_hi > 0 ? laid.w_hi : 2 * kPi / sea.tp * 3;
  const double w1 = deep_w(shortest), w2 = deep_w(finest);
  if (w1 <= w0) return out;
  core::Rng rng = core::make_rng(seed);
  // Slices even in the log of the frequency; each its energy at its middle.
  const double step = lm::log(w1 / w0) / count;
  for (int i = 0; i < count; ++i) {
    const double lo = w0 * lm::exp(step * i), hi = w0 * lm::exp(step * (i + 1));
    double e = 0;
    constexpr int kTaps = 8;
    for (int j = 0; j < kTaps; ++j) {
      const double w = lo + (hi - lo) * (j + 0.5) / kTaps;
      e += water::jonswap_at(sea, w, norm) * (hi - lo) / kTaps;
    }
    const double w = std::sqrt(lo * hi), k = deep_k(w);
    // The short waves spread wider than the peak: up to a right angle either side.
    const double off = (core::next(rng) * 2 - 1) * kPi * 0.5;
    const double heading = sea.toward + off;
    water::Component c;
    c.w = w;
    c.k = k;
    c.kx = k * lm::sin(heading);
    c.kz = k * lm::cos(heading);
    c.a = std::sqrt(2 * e);
    c.phase = core::next(rng) * 2 * kPi;
    out.mss += 0.5 * (k * c.a) * (k * c.a);
    out.waves.push_back(c);
  }
  // The tail's slope variance, the integral of k^2 S over the band past the detail's.
  constexpr int kTail = 64;
  const double tail = lm::log(w2 / w1) / kTail;
  for (int i = 0; i < kTail; ++i) {
    const double lo = w1 * lm::exp(tail * i), hi = w1 * lm::exp(tail * (i + 1));
    const double w = std::sqrt(lo * hi), k = deep_k(w);
    out.tail_mss += k * k * water::jonswap_at(sea, w, norm) * (hi - lo);
  }
  return out;
}

std::vector<water::Component> chop_waves(double rms_slope, int count, uint32_t seed, double longest,
                                         double shortest) {
  std::vector<water::Component> out;
  if (rms_slope <= 0 || count <= 0 || shortest <= 0 || longest <= shortest) return out;
  // Surface tension over density (m^3/s^2): the ripples under a couple of centimetres run faster
  // than gravity alone would take them.
  constexpr double kTension = 7.28e-5;
  core::Rng rng = core::make_rng(seed);
  // Each component the same share of the slope's variance: ka = sqrt(2 s^2 / count).
  const double ka = std::sqrt(2 * rms_slope * rms_slope / count);
  // Coprime with any count it is given that is not a multiple of 7: the headings shuffled
  // against the lengths, so no length runs only one way.
  const int stride = count % 7 == 0 ? 5 : 7;
  for (int i = 0; i < count; ++i) {
    const double f = (i + 0.5) / count;
    const double length = longest * lm::exp(f * lm::log(shortest / longest));
    const double k = 2 * kPi / length;
    const double heading = 2 * kPi * (((i * stride) % count) + core::next(rng)) / count;
    water::Component c;
    c.k = k;
    c.w = std::sqrt(water::kGravity * k + kTension * k * k * k);
    c.kx = k * lm::sin(heading);
    c.kz = k * lm::cos(heading);
    c.a = ka / k;
    c.phase = core::next(rng) * 2 * kPi;
    out.push_back(c);
  }
  return out;
}

void create_water(gpu::Device& device, gpu::PipelineSet& pipelines, Water& water,
                  const wgpu::BindGroupLayout& /*frame: water reads only kFrameWater of it*/) {
  water.layout = make_layout(device, "water",
                             {Slot::uniform, Slot::storage_read, Slot::texture, Slot::texture_raw,
                              Slot::storage_read, Slot::texture, Slot::texture, Slot::depth,
                              Slot::texture, Slot::cube, Slot::depth, Slot::texture},
                             wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  {
    // THE WAKES' MAP and its bake (water_wakes.wgsl): one texture for the body baked each frame.
    const auto usage = wgpu::TextureUsage::StorageBinding | wgpu::TextureUsage::TextureBinding;
    water.wake_map = make_texture(device, "water.wakes", kWaterWakeTexels, 3 * kWaterWakeTexels, 1,
                                  wgpu::TextureFormat::RGBA16Float, usage);
    water.wake_view = water.wake_map.CreateView();
    water.wake_uniform =
        make_buffer(device, "water.wakes", 12 * sizeof(float), wgpu::BufferUsage::Uniform);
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
  {
    const auto usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding;
    water.blank_colour = make_texture(device, "water.blank", 1, 1, 1, kHdrFormat, usage);
    water.blank_depth = make_texture(device, "water.blank.depth", 1, 1, 1, kDepthFormat, usage);
    water.blank_colour_view = water.blank_colour.CreateView();
    water.probe_blank = make_blank_cube(device, "water.probe.blank", water.probe_blank_view);
    water.probe_view = water.probe_blank_view;
    water.blank_depth_view = water.blank_depth.CreateView();
  }
  water.copy_layout =
      make_layout(device, "water.copy", {Slot::texture, Slot::depth}, wgpu::ShaderStage::Fragment);

  {
    const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::water_copy, "water.copy");
    wgpu::ColorTargetState colours[2] = {};
    colours[0].format = kHdrFormat;
    colours[1].format = wgpu::TextureFormat::R32Float;
    wgpu::FragmentState fragment{};
    fragment.module = module;
    fragment.entryPoint = "fs_main";
    fragment.targetCount = 2;
    fragment.targets = colours;
    wgpu::RenderPipelineDescriptor desc{};
    desc.label = "water.copy";
    desc.layout = make_pipeline_layout(device, "water.copy", {water.copy_layout});
    desc.vertex.module = module;
    desc.vertex.entryPoint = "vs_main";
    desc.fragment = &fragment;
    water.p_copy = pipelines.add_render(device, desc);
  }
  {
    const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::water, "water");
    wgpu::ConstantEntry grid{};
    grid.key = "kGrid";
    grid.value = kWaterGrid;
    wgpu::ColorTargetState colours[2] = {};
    colours[0].format = kHdrFormat;
    colours[1].format = kMotionFormat;
    wgpu::FragmentState fragment{};
    fragment.module = module;
    fragment.entryPoint = "fs_main";
    fragment.constantCount = 1;
    fragment.constants = &grid;
    fragment.targetCount = 2;
    fragment.targets = colours;
    wgpu::DepthStencilState depth{};
    depth.format = kDepthFormat;
    depth.depthWriteEnabled = true;
    depth.depthCompare = wgpu::CompareFunction::Greater;
    wgpu::RenderPipelineDescriptor desc{};
    desc.label = "water.draw";
    desc.layout = make_pipeline_layout(device, "water.draw",
                                       {frame_layout(device, kFrameWater), water.layout});
    desc.vertex.module = module;
    desc.vertex.entryPoint = "vs_main";
    desc.vertex.constantCount = 1;
    desc.vertex.constants = &grid;
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.primitive.cullMode = wgpu::CullMode::None;
    desc.depthStencil = &depth;
    desc.fragment = &fragment;
    water.p_draw[0] = pipelines.add_render(device, desc);
    // The same for a quiet body (`Slot::quiet`): the foam's, the rain's and the summed rings' code
    // left out.
    const wgpu::ConstantEntry quiet[2] = {grid, {.key = "kQuiet", .value = 1}};
    fragment.constantCount = 2;
    fragment.constants = quiet;
    desc.label = "water.draw.quiet";
    water.p_draw[1] = pipelines.add_render(device, desc);
    fragment.constantCount = 1;
    fragment.constants = &grid;
    // From below: the same geometry into the `below` targets, tested against the opaque depth
    // (a ceiling over a flooded passage hides the surface beyond it) and writing its own.
    // Its own module (render/water_below.wgsl over the same shared half): the two fragment stages
    // together would pass the embedding's 60 KB cap.
    const wgpu::ShaderModule below_module =
        gpu::create_shader(device, wgsl::water_below, "water.below");
    wgpu::ColorTargetState below[2] = {};
    below[0].format = wgpu::TextureFormat::RGBA16Float;
    below[1].format = wgpu::TextureFormat::R8Unorm;
    fragment.module = below_module;
    fragment.entryPoint = "fs_below";
    fragment.targets = below;
    desc.vertex.module = below_module;
    // Its covered coarse vertices rise rather than sink (water_surface.wgsl's kBelow), and the
    // nearest fragment, the true surface, is kept.
    wgpu::ConstantEntry below_grid[2]{};
    below_grid[0].key = "kGrid";
    below_grid[0].value = kWaterGrid;
    below_grid[1].key = "kBelow";
    below_grid[1].value = 1;
    desc.vertex.constantCount = 2;
    desc.vertex.constants = below_grid;
    desc.label = "water.below";
    water.p_below = pipelines.add_render(device, desc);
    // The underside from the air under it: the same geometry at the floor, into the frame's own
    // colour and motion beside the top (its covered vertices rise, as seen from below).
    const wgpu::ShaderModule underside_module =
        gpu::create_shader(device, wgsl::water_underside, "water.underside");
    fragment.module = underside_module;
    fragment.entryPoint = "fs_underside";
    fragment.targets = colours;
    desc.vertex.module = underside_module;
    wgpu::ConstantEntry underside_grid[3]{};
    underside_grid[0].key = "kGrid";
    underside_grid[0].value = kWaterGrid;
    underside_grid[1].key = "kBelow";
    underside_grid[1].value = 1;
    underside_grid[2].key = "kUnderside";
    underside_grid[2].value = 1;
    desc.vertex.constantCount = 3;
    desc.vertex.constants = underside_grid;
    // No depth test: the fragment keeps the map where it stands at the floor's plane itself.
    wgpu::DepthStencilState over = depth;
    over.depthCompare = wgpu::CompareFunction::Always;
    desc.depthStencil = &over;
    desc.label = "water.underside";
    water.p_underside = pipelines.add_render(device, desc);
  }
  {
    // THE SHORE'S WET BAND: a full-screen triangle over the body's group, darkening the ground the
    // waves wet (the colour multiplied, the motion and the depth left alone). Its own module
    // (render/water_shore.wgsl over the shared half), drawn in the "water" pass before the bodies.
    const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::water_shore, "water.shore");
    wgpu::BlendState multiply{};
    multiply.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::Zero, wgpu::BlendFactor::Src};
    multiply.alpha = {wgpu::BlendOperation::Add, wgpu::BlendFactor::Zero, wgpu::BlendFactor::One};
    wgpu::ColorTargetState colours[2] = {};
    colours[0].format = kHdrFormat;
    colours[0].blend = &multiply;
    colours[1].format = kMotionFormat;
    colours[1].writeMask = wgpu::ColorWriteMask::None;
    wgpu::FragmentState fragment{};
    fragment.module = module;
    fragment.entryPoint = "fs_shore";
    fragment.targetCount = 2;
    fragment.targets = colours;
    wgpu::DepthStencilState depth{};
    depth.format = kDepthFormat;
    depth.depthWriteEnabled = false;
    depth.depthCompare = wgpu::CompareFunction::Always;
    wgpu::RenderPipelineDescriptor desc{};
    desc.label = "water.shore";
    desc.layout = make_pipeline_layout(device, "water.shore",
                                       {frame_layout(device, kFrameWater), water.layout});
    desc.vertex.module = module;
    desc.vertex.entryPoint = "vs_full";
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.depthStencil = &depth;
    desc.fragment = &fragment;
    water.p_shore = pipelines.add_render(device, desc);
  }
  {
    Water::Streams& st = water.streams;
    st.layout =
        make_layout(device, "water.stream",
                    {Slot::storage_read, Slot::storage_read, Slot::texture, Slot::texture_raw},
                    wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
    st.optics = make_buffer(device, "water.stream.optics", size_t{kStreamBodies} * 64,
                            wgpu::BufferUsage::Storage);
    st.vertex_bytes = 4096;
    st.vertices =
        make_buffer(device, "water.stream.vertices", st.vertex_bytes, wgpu::BufferUsage::Storage);
    st.index_bytes = 4096;
    st.indices =
        make_buffer(device, "water.stream.indices", st.index_bytes, wgpu::BufferUsage::Index);
    const wgpu::ShaderModule module =
        gpu::create_shader(device, wgsl::water_stream, "water.stream");
    wgpu::ColorTargetState colours[2] = {};
    colours[0].format = kHdrFormat;
    colours[1].format = kMotionFormat;
    wgpu::FragmentState fragment{};
    fragment.module = module;
    fragment.entryPoint = "fs_main";
    fragment.targetCount = 2;
    fragment.targets = colours;
    wgpu::DepthStencilState depth{};
    depth.format = kDepthFormat;
    depth.depthWriteEnabled = true;
    depth.depthCompare = wgpu::CompareFunction::Greater;
    wgpu::RenderPipelineDescriptor desc{};
    desc.label = "water.stream";
    desc.layout = make_pipeline_layout(device, "water.stream",
                                       {frame_layout(device, kFrameWater), st.layout});
    desc.vertex.module = module;
    desc.vertex.entryPoint = "vs_main";
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.primitive.cullMode = wgpu::CullMode::None;
    desc.depthStencil = &depth;
    desc.fragment = &fragment;
    st.p_draw = pipelines.add_render(device, desc);
  }
  // The grid's indices: kWaterGrid^2 quads of two triangles over (kWaterGrid + 1)^2 vertices.
  std::vector<uint32_t> idx;
  idx.reserve(size_t{kWaterGrid} * kWaterGrid * 6);
  const uint32_t n = kWaterGrid + 1;
  for (uint32_t y = 0; y < kWaterGrid; ++y) {
    for (uint32_t x = 0; x < kWaterGrid; ++x) {
      const uint32_t a = y * n + x, b = a + 1, c = a + n, d = c + 1;
      idx.insert(idx.end(), {a, c, b, b, c, d});
    }
  }
  water.indices =
      make_buffer(device, "water.indices", idx.size() * sizeof(uint32_t), wgpu::BufferUsage::Index);
  device.queue.WriteBuffer(water.indices, 0, idx.data(), idx.size() * sizeof(uint32_t));
}

void create_water_targets(gpu::Device& device, Water& water, const FrameTargets& targets) {
  const auto usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding;
  water.scene_colour = make_texture(device, "water.scene.colour", targets.width, targets.height, 1,
                                    kHdrFormat, usage);
  water.scene_depth = make_texture(device, "water.scene.depth", targets.width, targets.height, 1,
                                   wgpu::TextureFormat::R32Float, usage);
  water.scene_colour_view = water.scene_colour.CreateView();
  water.scene_depth_view = water.scene_depth.CreateView();
  water.width = targets.width;
  water.height = targets.height;
  water.copy_group =
      make_group(device, "water.copy", water.copy_layout, {targets.hdr_view, targets.depth_view});
  water.streams.group = make_group(device, "water.stream", water.streams.layout,
                                   {water.streams.optics, water.streams.vertices,
                                    water.scene_colour_view, water.scene_depth_view});
  water.below = make_texture(device, "water.below", targets.width, targets.height, 1,
                             wgpu::TextureFormat::RGBA16Float, usage);
  water.below_veil = make_texture(device, "water.below.veil", targets.width, targets.height, 1,
                                  wgpu::TextureFormat::R8Unorm, usage);
  water.below_view = water.below.CreateView();
  water.below_veil_view = water.below_veil.CreateView();
  for (size_t i = 0; i < water.bodies.size(); ++i)
    bind_body(device, water, water.bodies[i], static_cast<int>(i));
}

void set_water_views(gpu::Device& device, Water& water, const WaterViews& views) {
  water.views = views;
  for (size_t i = 0; i < water.bodies.size(); ++i)
    bind_body(device, water, water.bodies[i], static_cast<int>(i));
}

void set_water_probe(gpu::Device& device, Water& water, const wgpu::TextureView* cube) {
  const wgpu::TextureView& v = cube != nullptr ? *cube : water.probe_blank_view;
  if (v.Get() == water.probe_view.Get()) return;
  water.probe_view = v;
  for (size_t i = 0; i < water.bodies.size(); ++i)
    bind_body(device, water, water.bodies[i], static_cast<int>(i));
}

ShoreMask shore_mask(const water::Body& body) {
  ShoreMask m;
  const std::vector<water::Point>& s = body.shore;
  const double w = body.box[2] - body.box[0], h = body.box[3] - body.box[1];
  if (s.size() < 3 || !(w > 0) || !(h > 0)) return m;
  m.texel = std::max(kShoreTexel, std::max(w, h) / kShoreMask);
  m.cols = std::max(1, static_cast<int>(std::ceil(w / m.texel)));
  m.rows = std::max(1, static_cast<int>(std::ceil(h / m.texel)));
  m.texels.assign(static_cast<size_t>(m.cols) * static_cast<size_t>(m.rows), 0);
  const auto at = [&](int c, int r) -> uint8_t& {
    return m.texels[static_cast<size_t>(r) * static_cast<size_t>(m.cols) + static_cast<size_t>(c)];
  };
  // Filled even-odd at each texel's middle, a row at a time.
  std::vector<double> xs;
  for (int r = 0; r < m.rows; ++r) {
    const double z = body.box[1] + (r + 0.5) * m.texel;
    xs.clear();
    for (size_t i = 0, j = s.size() - 1; i < s.size(); j = i++) {
      if ((s[i].z > z) != (s[j].z > z))
        xs.push_back(s[i].x + (s[j].x - s[i].x) * (z - s[i].z) / (s[j].z - s[i].z));
    }
    std::sort(xs.begin(), xs.end());
    for (size_t k = 0; k + 1 < xs.size(); k += 2) {
      const int c0 =
          std::max(0, static_cast<int>(std::ceil((xs[k] - body.box[0]) / m.texel - 0.5)));
      const int c1 = std::min(
          m.cols - 1, static_cast<int>(std::floor((xs[k + 1] - body.box[0]) / m.texel - 0.5)));
      for (int c = c0; c <= c1; ++c) at(c, r) = 255;
    }
  }
  // Grown by a texel round the outline: every texel the shore passes through, and its neighbours.
  for (size_t i = 0, j = s.size() - 1; i < s.size(); j = i++) {
    const double ex = s[i].x - s[j].x, ez = s[i].z - s[j].z;
    const double len = std::sqrt(ex * ex + ez * ez);
    const int n = std::max(1, static_cast<int>(std::ceil(2 * len / m.texel)));
    for (int k = 0; k <= n; ++k) {
      const double t = static_cast<double>(k) / n;
      const int c =
          static_cast<int>(std::floor((s[j].x + t * (s[i].x - s[j].x) - body.box[0]) / m.texel));
      const int r =
          static_cast<int>(std::floor((s[j].z + t * (s[i].z - s[j].z) - body.box[1]) / m.texel));
      for (int dr = -1; dr <= 1; ++dr) {
        for (int dc = -1; dc <= 1; ++dc) {
          if (c + dc >= 0 && c + dc < m.cols && r + dr >= 0 && r + dr < m.rows)
            at(c + dc, r + dr) = 255;
        }
      }
    }
  }
  // Past the shore, how near the water: 127 at the grown outline falling to 0 at kShoreReach m,
  // by a chamfer distance (3 a side step, 4 a diagonal) in two sweeps.
  const int reach = std::max(2, static_cast<int>(std::ceil(kShoreReach / m.texel)));
  constexpr int kFar = 1 << 28;
  std::vector<int> d(m.texels.size(), kFar);
  for (size_t i = 0; i < d.size(); ++i)
    if (m.texels[i] == 255) d[i] = 0;
  const auto relax = [&](int c, int r, int dc, int dr, int step) {
    const int cc = c + dc, rr = r + dr;
    if (cc < 0 || cc >= m.cols || rr < 0 || rr >= m.rows) return;
    int& here = d[static_cast<size_t>(r) * static_cast<size_t>(m.cols) + static_cast<size_t>(c)];
    const int there =
        d[static_cast<size_t>(rr) * static_cast<size_t>(m.cols) + static_cast<size_t>(cc)];
    here = std::min(here, there + step);
  };
  for (int r = 0; r < m.rows; ++r) {
    for (int c = 0; c < m.cols; ++c) {
      relax(c, r, -1, 0, 3);
      relax(c, r, 0, -1, 3);
      relax(c, r, -1, -1, 4);
      relax(c, r, 1, -1, 4);
    }
  }
  for (int r = m.rows - 1; r >= 0; --r) {
    for (int c = m.cols - 1; c >= 0; --c) {
      relax(c, r, 1, 0, 3);
      relax(c, r, 0, 1, 3);
      relax(c, r, 1, 1, 4);
      relax(c, r, -1, 1, 4);
    }
  }
  for (size_t i = 0; i < d.size(); ++i) {
    if (m.texels[i] == 255) continue;
    const double near = 1 - d[i] / (3.0 * reach);
    m.texels[i] = near > 0 ? static_cast<uint8_t>(std::lround(127 * near)) : 0;
  }
  return m;
}

int add_water_body(gpu::Device& device, Water& water, const water::Body& body,
                   const WaterDraw& draw) {
  Water::Slot slot;
  slot.draw = draw;
  slot.uniform =
      make_buffer(device, "water.body", sizeof(WaterGpuBody), wgpu::BufferUsage::Uniform);
  slot.waves =
      make_buffer(device, "water.waves", size_t{kWaveSlots} * 32, wgpu::BufferUsage::Storage);
  slot.rings =
      make_buffer(device, "water.rings", size_t{kWaterRings} * 64, wgpu::BufferUsage::Storage);
  slot.wake_group = make_group(device, "water.wakes", water.wake_layout,
                               {water.wake_uniform, slot.rings, water.wake_view});
  stage_body(slot, body);
  upload_waves(device, slot, body);
  {
    const ShoreMask mask = shore_mask(body);
    // water_shore.wgsl reads a mask of more than one column as a lake's, its band out past the box.
    slot.shore_grow = mask.cols > 1 ? kShoreReach : 0;
    const auto cols = static_cast<uint32_t>(mask.cols), rows = static_cast<uint32_t>(mask.rows);
    slot.shore = make_texture(device, "water.shore", cols, rows, 1, wgpu::TextureFormat::R8Unorm,
                              wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst);
    slot.shore_view = slot.shore.CreateView();
    wgpu::TexelCopyTextureInfo dst{};
    dst.texture = slot.shore;
    wgpu::TexelCopyBufferLayout layout{};
    layout.bytesPerRow = cols;
    layout.rowsPerImage = rows;
    const wgpu::Extent3D extent{cols, rows, 1};
    device.queue.WriteTexture(&dst, mask.texels.data(), mask.texels.size(), &layout, &extent);
  }
  bind_body(device, water, slot, static_cast<int>(water.bodies.size()));
  water.bodies.push_back(std::move(slot));
  return static_cast<int>(water.bodies.size()) - 1;
}

void set_water_sunlit(Water& water, int index, double share) {
  Water::Slot& slot = water.bodies[static_cast<size_t>(index)];
  slot.draw.sunlit = share;
  slot.staged.sun[0] = static_cast<float>(share);
}

void set_water_body(gpu::Device& device, Water& water, int index, const water::Body& body) {
  Water::Slot& slot = water.bodies[static_cast<size_t>(index)];
  stage_body(slot, body);
  upload_waves(device, slot, body);
}

void set_water_pace(gpu::Device& device, Water& water, int index, const water::Body& body,
                    double pace) {
  Water::Slot& slot = water.bodies[static_cast<size_t>(index)];
  slot.draw.pace = pace;
  set_water_body(device, water, index, body);
}

void set_water_wakes(gpu::Device& device, Water& water, int index, const water::Wakes& wakes,
                     int body, double now) {
  Water::Slot& slot = water.bodies[static_cast<size_t>(index)];
  std::vector<float> data;
  data.reserve(size_t{kWaterRings} * 16);
  int n = 0;
  bool craters = false;
  double until = 1e300;
  for (auto r = wakes.rings.rbegin(); r != wakes.rings.rend() && n < kWaterRings; ++r) {
    if (r->body != body) continue;
    // A ring done by `now` (its far field faded out at its own life, its crater and jet over)
    // adds nothing anywhere: left out, so no pixel loops over it.
    const double crater = water::crater_time(*r);
    const double life = r->life > 0 ? r->life : wakes.life;
    const double done = r->t0 + std::max(life, crater);
    if (done <= now) continue;
    until = std::min(until, done);
    craters = craters || r->crater > 0;
    data.insert(
        data.end(),
        {static_cast<float>(r->x), static_cast<float>(r->z), static_cast<float>(r->t0),
         static_cast<float>(r->volume), static_cast<float>(r->size),
         static_cast<float>(r->shortest), static_cast<float>(r->crater),
         static_cast<float>(r->depth), static_cast<float>(r->lean_x), static_cast<float>(r->lean_z),
         static_cast<float>(r->reach), static_cast<float>(r->life), static_cast<float>(r->edge),
         static_cast<float>(wakes.steepest), static_cast<float>(crater), 0.0f});
    ++n;
  }
  slot.staged.wake[0] = static_cast<float>(n);
  slot.staged.wake[1] = static_cast<float>(wakes.life);
  slot.staged.wake[2] = static_cast<float>(wakes.shortest);
  slot.staged.wake[3] = static_cast<float>(wakes.viscosity);
  slot.rings_until = until;
  slot.craters = craters;
  slot.rings_body = body;
  if (n > 0) device.queue.WriteBuffer(slot.rings, 0, data.data(), data.size() * sizeof(float));
}

void set_water_up_view(Water& water, const float up_view_proj[16]) {
  std::memcpy(water.views.up_view_proj, up_view_proj, sizeof water.views.up_view_proj);
}

namespace {

// The slot's shore band's rectangle on screen (Slot::shore_rect) for the camera `cam` at `eye`.
void shore_rect(Water::Slot& slot, const CameraMatrices& cam, const double eye[3], uint32_t width,
                uint32_t height) {
  uint32_t* r = slot.shore_rect;
  r[0] = r[1] = r[2] = r[3] = 0;
  const WaterGpuBody& b = slot.staged;
  const double runup = b.surf[1];
  if (!slot.shown || runup < 0 || width == 0 || height == 0) return;
  const double g = slot.shore_grow;
  const double xs[2] = {b.box[0] - g, b.box[2] + g}, zs[2] = {b.box[1] - g, b.box[3] + g};
  const double ys[2] = {b.info[0] - 0.05, b.info[0] + 1.3 * runup};
  double lo[2] = {1e30, 1e30}, hi[2] = {-1e30, -1e30};
  for (int k = 0; k < 8; ++k) {
    const float p[4] = {static_cast<float>(xs[k & 1] - eye[0]),
                        static_cast<float>(ys[(k >> 1) & 1] - eye[1]),
                        static_cast<float>(zs[(k >> 2) & 1] - eye[2]), 1.0f};
    float c[4];
    transform(cam.view_proj, p, c);
    if (c[3] < 1e-3f) {  // a corner at or behind the eye: the slab may span the screen
      r[2] = width;
      r[3] = height;
      return;
    }
    for (int a = 0; a < 2; ++a) {
      lo[a] = std::min(lo[a], double(c[a]) / c[3]);
      hi[a] = std::max(hi[a], double(c[a]) / c[3]);
    }
  }
  // NDC to pixels (y down), two pixels' margin for the jitter, held on the screen.
  const double x0 = std::max(0.0, (lo[0] * 0.5 + 0.5) * width - 2);
  const double x1 = std::min(double(width), (hi[0] * 0.5 + 0.5) * width + 2);
  const double y0 = std::max(0.0, (0.5 - hi[1] * 0.5) * height - 2);
  const double y1 = std::min(double(height), (0.5 - lo[1] * 0.5) * height + 2);
  if (x1 <= x0 || y1 <= y0) return;
  r[0] = static_cast<uint32_t>(x0);
  r[1] = static_cast<uint32_t>(y0);
  r[2] = static_cast<uint32_t>(std::ceil(x1)) - r[0];
  r[3] = static_cast<uint32_t>(std::ceil(y1)) - r[1];
}

// How far past a body's box and its level anything of its surface reaches, m, before its waves: a
// splash's jet, a wake's crest, the temporal jitter.
constexpr double kSurfaceReach = 3;

// Whether the slot's surface (its waves, its shore band, its underside) may be on the screen.
bool in_view(const Water::Slot& slot, const CameraMatrices& cam, const double eye[3]) {
  const WaterGpuBody& b = slot.staged;
  const double m = kSurfaceReach + 2 * slot.tall + slot.shore_grow;
  const double low = slot.draw.open_below ? std::min<double>(b.info[0], slot.floor) : b.info[0];
  const double lo[3] = {b.box[0] - m, low - m, b.box[1] - m};
  const double hi[3] = {b.box[2] + m, b.info[0] + m, b.box[3] + m};
  return box_in_view(cam, eye, lo, hi);
}

}  // namespace

void prepare_water(gpu::Device& device, Water& water, const FrameView& view, int eye_in) {
  const CameraMatrices cam = camera_matrices(
      view, static_cast<double>(std::max(water.width, 1u)) / std::max(water.height, 1u));
  water.eye_under = -1;
  water.eye_near = -1;
  if (eye_in >= 0 && eye_in < static_cast<int>(water.bodies.size()) &&
      !water.bodies[static_cast<size_t>(eye_in)].hidden)
    water.eye_under = eye_in;
  // THE WAKES' MAP: the body with rings nearest the eye (its box's plan distance; a body the eye
  // is under first), centred on the eye snapped to the coarsest level's texel, so no texel swims.
  water.wake_body = -1;
  double wake_near = 1e300;
  for (const Water::Slot& slot : water.bodies) {
    const WaterGpuBody& b = slot.staged;
    if (slot.hidden || b.wake[0] <= 0) continue;
    const int index = static_cast<int>(&slot - water.bodies.data());
    const double dx = std::max({b.box[0] - view.eye[0], 0.0, view.eye[0] - b.box[2]});
    const double dz = std::max({b.box[1] - view.eye[2], 0.0, view.eye[2] - b.box[3]});
    const double d = index == eye_in ? -1 : dx * dx + dz * dz;
    if (d < wake_near) {
      wake_near = d;
      water.wake_body = index;
    }
  }
  for (Water::Slot& slot : water.bodies) {
    const int at = static_cast<int>(&slot - water.bodies.data());
    float* w = slot.staged.wakes;
    w[0] = w[1] = w[2] = w[3] = 0;
    if (at != water.wake_body) continue;
    const double coarse = 16 * kWaterWakeTexel;
    w[0] = static_cast<float>(std::round(view.eye[0] / coarse) * coarse);
    w[1] = static_cast<float>(std::round(view.eye[2] / coarse) * coarse);
    w[2] = static_cast<float>(kWaterWakeTexel);
    w[3] = 1;
    const float bake[12] = {slot.staged.wake[0],
                            slot.staged.wake[1],
                            slot.staged.wake[2],
                            slot.staged.wake[3],
                            w[0],
                            w[1],
                            w[2],
                            w[3],
                            static_cast<float>(view.time_s),
                            0,
                            0,
                            0};
    device.queue.WriteBuffer(water.wake_uniform, 0, bake, sizeof bake);
  }
  for (Water::Slot& slot : water.bodies) {
    WaterGpuBody& b = slot.staged;
    const int index = static_cast<int>(&slot - water.bodies.data());
    slot.shown = !slot.hidden && view.eye[1] > b.info[0];
    const bool inside = view.eye[0] >= b.box[0] && view.eye[0] <= b.box[2] &&
                        view.eye[2] >= b.box[1] && view.eye[2] <= b.box[3];
    // A pool's box is only its plan: an eye under the level but below the floor (a room under
    // another pool) is not in it. The game's word (`eye_in`) stands over both.
    if (eye_in == kEyeFromBoxes && !slot.hidden && !slot.shown && inside &&
        view.eye[1] > slot.floor && water.eye_under < 0) {
      water.eye_under = index;
    }
    if (index == water.eye_under) slot.shown = false;
    const WaterViews& v = water.views;
    const bool ours = v.body == index;
    b.view[0] = mirrored(v, slot, index) ? (v.below ? 2.0f : 1.0f) : 0.0f;
    b.view[1] = ours && v.has_up ? 1.0f : 0.0f;
    std::memcpy(b.up_view_proj, v.up_view_proj, sizeof b.up_view_proj);
    if (slot.shown && inside && view.eye[1] < b.info[0] + kWaterlineBand && water.eye_near < 0) {
      water.eye_near = static_cast<int>(&slot - water.bodies.data());
    }
    // The quality's cuts on what is uploaded, the staged body kept whole for the next frame's.
    const float chop = b.chop[0], sunlit = b.sun[0], mirror = b.view[0];
    if (!water.quality.chop) b.chop[0] = 0;
    if (!water.quality.sunlight) b.sun[0] = 0;
    if (!water.quality.reflect) b.view[0] = -1;
    const int levels = static_cast<int>(b.grid[0]);
    const double half = kWaterGrid / 2.0;
    for (int i = 0; i < levels; ++i) {
      const double s = slot.draw.base_spacing * std::ldexp(1.0, i);
      const double cx = std::round(view.eye[0] / (2 * s)) * 2 * s;
      const double cz = std::round(view.eye[2] / (2 * s)) * 2 * s;
      b.levels[i][0] = static_cast<float>(cx - half * s);
      b.levels[i][1] = static_cast<float>(cz - half * s);
      b.levels[i][2] = static_cast<float>(s);
      b.levels[i][3] = 0;
    }
    const double top[4] = {b.box[0], b.box[1], b.box[2], b.box[3]};
    const double out = kWaterUnderReach;
    const double under[4] = {top[0] - out, top[1] - out, top[2] + out, top[3] + out};
    slot.top_levels = water_levels(b.levels, levels, top);
    slot.under_levels = water_levels(b.levels, levels, under);
    device.queue.WriteBuffer(slot.uniform, 0, &b, sizeof b);
    shore_rect(slot, cam, view.eye, water.width, water.height);
    b.chop[0] = chop;
    b.sun[0] = sunlit;
    b.view[0] = mirror;
  }
  // Every body whose underside the eye may see: the eye in water, under the body's level, and
  // the body's water reaching down to it (a flooded passage's far pool, never a pool upstairs).
  const bool rain = view.weather.rain > 0;
  for (Water::Slot& slot : water.bodies) {
    const WaterGpuBody& b = slot.staged;
    slot.quiet = b.foam[1] <= 0 && b.surf[0] <= kSurfFrom && !slot.craters &&
                 !(rain && b.rough[3] > 0) && (b.wake[0] <= 0 || b.wakes[3] > 0.5f);
    slot.seen = in_view(slot, cam, view.eye);
    slot.under = water.eye_under >= 0 && !slot.hidden && view.eye[1] < slot.staged.info[0] &&
                 view.eye[1] > slot.floor;
  }
  if (water.eye_under >= 0) water.bodies[static_cast<size_t>(water.eye_under)].under = true;
  // Every body hung over open air whose floor is over the eye, the eye in the air.
  for (Water::Slot& slot : water.bodies) {
    slot.from_under =
        water.eye_under < 0 && !slot.hidden && slot.draw.open_below && view.eye[1] < slot.floor;
    if (!slot.seen) slot.shore_rect[2] = slot.shore_rect[3] = 0;
  }
}

WaterLevels water_levels(const float (*levels)[4], int count, const double box[4]) {
  WaterLevels out;
  for (int i = 0; i < count; ++i) {
    const double x = levels[i][0], z = levels[i][1], s = levels[i][2], side = kWaterGrid * s;
    uint32_t first = 0, rows = kWaterGrid;
    if (i + 1 < count) {  // the last level's rim reaches far past its square: whole
      // Row r's vertices lie from row r - 1 (a vertex eased onto the coarser grid) to r + 1; one
      // row more each way for the rounding.
      if (x + side + s < box[0] || x - 2 * s > box[2]) continue;
      const double lo = std::floor((box[1] - z) / s) - 2, hi = std::ceil((box[3] - z) / s) + 2;
      if (hi <= 0 || lo >= kWaterGrid) continue;
      first = static_cast<uint32_t>(std::max(lo, 0.0));
      rows = static_cast<uint32_t>(std::min(hi, double{kWaterGrid})) - first;
    }
    out.at[static_cast<size_t>(out.count++)] = {static_cast<uint32_t>(i), first, rows};
    // The next level sinks where this one lies over it, from half of this one's quad in.
    const double in = 0.55 * s;
    if (box[0] > x + in && box[1] > z + in && box[2] < x + side - in && box[3] < z + side - in)
      break;
  }
  return out;
}

namespace {

// The bound body's grid: its levels' rows (water_levels), the level the instance.
void draw_grid(wgpu::RenderPassEncoder& pass, const WaterLevels& levels, FrameRecorder& rec) {
  for (int i = 0; i < levels.count; ++i) {
    const WaterLevels::Rows& r = levels.at[static_cast<size_t>(i)];
    pass.DrawIndexed(r.count * kWaterGrid * 6, 1, r.first * kWaterGrid * 6, 0, r.level);
    ++rec.current().draws;
  }
}

}  // namespace

void encode_water(const Water& water, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                  wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                  const FrameGroup& frame) {
  // Nothing drawn and no eye under the water: the rows run empty (no copy), so every later pass
  // keeps its timing row.
  const bool drawn =
      std::any_of(water.bodies.begin(), water.bodies.end(),
                  [](const Water::Slot& s) { return s.seen && (s.shown || s.from_under); }) ||
      water.streams.count > 0;
  // The wakes' map first, for every pass after it that reads the body's surface.
  {
    wgpu::ComputePassEncoder wp = rec.compute(encoder, "water.wakes");
    // Read by the surface it is of (drawn, or from under it): none is on the screen, none baked.
    if (water.wake_body >= 0 &&
        (water.eye_under >= 0 || water.bodies[static_cast<size_t>(water.wake_body)].seen)) {
      wp.SetPipeline(pipelines.compute(water.p_wakes));
      wp.SetBindGroup(0, water.bodies[static_cast<size_t>(water.wake_body)].wake_group);
      const uint32_t groups = (kWaterWakeTexels + 7) / 8;
      wp.DispatchWorkgroups(groups, groups, 3);
      rec.current().dispatches += 1;
    }
    wp.End();
  }
  if (!drawn && water.eye_under < 0) {
    rec.idle(encoder, "water.copy");
    rec.idle(encoder, "water");
    rec.idle(encoder, "water.below");
    return;
  }
  {
    wgpu::RenderPassColorAttachment colours[2]{};
    colours[0].view = water.scene_colour_view;
    colours[1].view = water.scene_depth_view;
    for (auto& c : colours) {
      c.loadOp = wgpu::LoadOp::Clear;
      c.storeOp = wgpu::StoreOp::Store;
    }
    wgpu::RenderPassDescriptor desc{};
    desc.colorAttachmentCount = 2;
    desc.colorAttachments = colours;
    wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "water.copy");
    pass.SetPipeline(pipelines.render(water.p_copy));
    pass.SetBindGroup(0, water.copy_group);
    pass.Draw(3);
    ++rec.current().draws;
    pass.End();
  }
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
  depth.depthLoadOp = wgpu::LoadOp::Load;
  depth.depthStoreOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 2;
  desc.colorAttachments = colours;
  desc.depthStencilAttachment = &depth;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "water");
  pass.SetBindGroup(0, frame.water);
  // The shore's wet band under every body first: the ground over the level, which the water
  // then leaves alone.
  pass.SetPipeline(pipelines.render(water.p_shore));
  for (const Water::Slot& slot : water.bodies) {
    const uint32_t* r = slot.shore_rect;
    if (!slot.shown || !water.quality.shore || r[2] == 0 || r[3] == 0) continue;
    pass.SetScissorRect(r[0], r[1], r[2], r[3]);
    pass.SetBindGroup(1, slot.group);
    pass.Draw(3);
    ++rec.current().draws;
  }
  pass.SetScissorRect(0, 0, targets.width, targets.height);
  pass.SetIndexBuffer(water.indices, wgpu::IndexFormat::Uint32);
  int set = -1;  // the pipeline set: p_draw's index
  for (const Water::Slot& slot : water.bodies) {
    if (!slot.shown || !slot.seen) continue;
    if (set != (slot.quiet ? 1 : 0)) {
      set = slot.quiet ? 1 : 0;
      pass.SetPipeline(pipelines.render(water.p_draw[set]));
    }
    pass.SetBindGroup(1, slot.group);
    draw_grid(pass, slot.top_levels, rec);
  }
  if (std::any_of(water.bodies.begin(), water.bodies.end(),
                  [](const Water::Slot& s) { return s.from_under && s.seen; })) {
    pass.SetPipeline(pipelines.render(water.p_underside));
    for (const Water::Slot& slot : water.bodies) {
      if (!slot.from_under || !slot.seen) continue;
      pass.SetBindGroup(1, slot.group);
      draw_grid(pass, slot.under_levels, rec);
    }
  }
  if (water.streams.count > 0) {
    pass.SetPipeline(pipelines.render(water.streams.p_draw));
    pass.SetBindGroup(1, water.streams.group);
    pass.SetIndexBuffer(water.streams.indices, wgpu::IndexFormat::Uint32);
    pass.DrawIndexed(water.streams.count);
    ++rec.current().draws;
  }
  pass.End();
  if (water.eye_under < 0) {
    rec.idle(encoder, "water.below");
    return;
  }
  wgpu::RenderPassColorAttachment below[2]{};
  below[0].view = water.below_view;
  below[1].view = water.below_veil_view;
  for (auto& c : below) {
    c.loadOp = wgpu::LoadOp::Clear;
    c.storeOp = wgpu::StoreOp::Store;
    c.clearValue = {0, 0, 0, 0};
  }
  wgpu::RenderPassDepthStencilAttachment test{};
  test.view = targets.depth_view;
  test.depthLoadOp = wgpu::LoadOp::Load;
  test.depthStoreOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor under{};
  under.colorAttachmentCount = 2;
  under.colorAttachments = below;
  under.depthStencilAttachment = &test;
  wgpu::RenderPassEncoder bp = rec.render(encoder, under, "water.below");
  bp.SetPipeline(pipelines.render(water.p_below));
  bp.SetBindGroup(0, frame.water);
  bp.SetIndexBuffer(water.indices, wgpu::IndexFormat::Uint32);
  // Each underside the eye may see; the depth test keeps the nearest.
  for (const Water::Slot& slot : water.bodies) {
    if (!slot.under) continue;
    bp.SetBindGroup(1, slot.group);
    draw_grid(bp, slot.top_levels, rec);
  }
  bp.End();
}

}  // namespace ge::render
