// The water's scene copies, bodies, pipelines and passes.
//
// ge:summary The water pass's resources, bodies, pipelines, geometry levels and passes
// ge:keywords render water scene-copy bodies pipelines levels passes scissor dapples
// ge:skill render water
// ge:test tests/render_water_test.cpp
#include "render/water.hpp"
#include "render/sky.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <span>
#include <vector>

#include "core/libm/libm.hpp"
#include "render/room_probe.hpp"
#include "render/water.wgsl.hpp"
#include "render/water_below.wgsl.hpp"
#include "render/water_dapple.wgsl.hpp"
#include "render/water_shore.wgsl.hpp"
#include "render/water_stream.hpp"
#include "render/water_stream.wgsl.hpp"
#include "render/water_underside.wgsl.hpp"

namespace ge::render {

namespace {

namespace lm = core::libm;
constexpr double kPi = 3.14159265358979323846;
constexpr uint32_t kWaveSlots = water::kMaxComponents + kWaterDetailWaves;
// How far down a covered coarse vertex sinks, in its level's spacings; where the morph starts.
constexpr float kSink = 2.0f;
constexpr float kMorphStart = 0.8f;
constexpr float kSurfFrom = 0.15f;  // m: the least Hs that surfs white (water.wgsl's kSurfFrom)

// The deep-water wavenumber of an angular frequency.
double deep_k(double w) { return w * w / water::kGravity; }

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

// A body's shape in one number: the sheet of its level bakes its walls again when it changes.
uint64_t outline_key(const water::Body& body) {
  uint64_t h = 0x9e3779b97f4a7c15ull;
  const auto mix = [&](double v) {
    h = (h ^ std::bit_cast<uint64_t>(v)) * 0xff51afd7ed558ccdull;
    h ^= h >> 32;
  };
  mix(body.level);
  for (const water::Hull& hull : body.hulls) {
    for (const water::Plane& p : hull.planes) {
      mix(p.nx);
      mix(p.ny);
      mix(p.nz);
      mix(p.d);
    }
  }
  for (const water::Point& p : body.shore) {
    mix(p.x);
    mix(p.z);
  }
  return h;
}

void stage_body(Water::Slot& slot, const water::Body& body) {
  slot.outline = body;
  slot.outline_key = outline_key(body);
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
  put(slot.shaft, o.shaft);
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
  // The wind's waves the sheet carries: the detail band's, spread even in ln k as its slope is;
  // where the foam folds on the longer of them those are summed a pixel as the folds are.
  slot.wind_band[0] = 0;
  if (!detail.waves.empty()) {
    const double lo = lm::log(deep_k(body.waves.w_hi > 0 ? body.waves.w_hi : detail.waves[0].w));
    const double hi = lm::log(2 * kPi / kDetailShortest);
    const double from =
        slot.draw.foam ? std::max(lo, lm::log(2 * kPi / (1.4 * kFoamShortest))) : lo;
    slot.wind_band[0] = detail.mss * std::max(hi - from, 0.0) / std::max(hi - lo, 1e-6);
    slot.wind_band[1] = from;
    slot.wind_band[2] = hi;
  }
  slot.mss = detail.mss + detail.tail_mss + slot.draw.stir * slot.draw.stir +
             slot.draw.chop * slot.draw.chop;
  for (int c = 0; c < body.waves.count; ++c) {
    const double ka = body.waves.c[c].k * body.waves.c[c].a;
    slot.mss += 0.5 * ka * ka;
  }
  device.queue.WriteBuffer(slot.waves, 0, data.data(), data.size() * sizeof(float));
}

// What of water_surface.wgsl's group 1 the surface from above reads (the shore's band and the
// dapples too), and what it reads from under it: the view straight up and its depth are only
// looked through from below, the room's probe only mirrored from above.
constexpr uint32_t kOver = ~frame_bits({7, 9});
constexpr uint32_t kUnder = ~frame_bits({8});

// A body's group: its uniform and waves, the scene's copies, its shore, and the game's views
// where they are of it (else the blank stand-ins).
void bind_body(gpu::Device& device, const Water& water, Water::Slot& slot, int index) {
  if (!water.scene.colour_view) return;
  const int over = water_view_set(water, index, false);
  const int high = water_view_set(water, index, true);
  slot.mirror_set = over;
  slot.up_set = high;
  const WaterViews blank{.mirror = water.blank_colour_view,
                         .mirror_depth = water.blank_depth_view,
                         .up = water.blank_colour_view,
                         .up_depth = water.blank_depth_view};
  const WaterViews& m = over >= 0 ? water.views[static_cast<size_t>(over)] : blank;
  const WaterViews& u = high >= 0 ? water.views[static_cast<size_t>(high)] : blank;
  const auto group = [&](const wgpu::BindGroupLayout& layout, uint32_t reads) {
    return make_group(device, "water", layout,
                      {slot.uniform, slot.waves, water.scene.colour_view, water.scene.depth_view,
                       slot.shore_view, m.mirror, m.mirror_depth, u.up, water.probe_view,
                       u.up_depth, water.sheets.view, water.sheets.sampler},
                      reads);
  };
  slot.group = group(water.layout, kOver);
  slot.under_group = group(water.under_layout, kUnder);
}

}  // namespace

void create_water(gpu::Device& device, gpu::PipelineSet& pipelines, Water& water,
                  const wgpu::BindGroupLayout& /*frame: water reads only kFrameWater of it*/) {
  const auto layout = [&](uint32_t reads) {
    return make_layout(device, "water",
                       {Slot::uniform, Slot::storage_read, Slot::texture, Slot::texture_raw,
                        Slot::texture, Slot::texture, Slot::depth, Slot::texture, Slot::cube,
                        Slot::depth, Slot::texture_array, Slot::sampler},
                       wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment, reads);
  };
  water.layout = layout(kOver);
  water.under_layout = layout(kUnder);
  create_water_sheets(device, pipelines, water.sheets);
  {
    const auto usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding;
    water.blank_colour = make_texture(device, "water.blank", 1, 1, 1, kHdrFormat, usage);
    water.blank_depth = make_texture(device, "water.blank.depth", 1, 1, 1, kDepthFormat, usage);
    water.blank_colour_view = water.blank_colour.CreateView();
    water.probe_blank = make_blank_cube(device, "water.probe.blank", water.probe_blank_view);
    water.probe_view = water.probe_blank_view;
    water.blank_depth_view = water.blank_depth.CreateView();
  }
  create_scene_copy(device, pipelines, water.scene, frame_layout(device, kFrameWater),
                    "water.copy");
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
    // The same for a quiet body (`Slot::quiet`): the foam's code left out.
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
    desc.layout = make_pipeline_layout(device, "water.below",
                                       {frame_layout(device, kFrameWater), water.under_layout});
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
    // THE SHORE'S WET BAND and THE DAPPLES: full-screen triangles over the body's group, the ground
    // the waves wet darkened and the room over the water lit by what it throws (the colour
    // multiplied, the motion and the depth left alone). Each its own module over the shared half
    // (render/water_shore.wgsl, render/water_dapple.wgsl), drawn in the "water" pass before the
    // bodies.
    wgpu::BlendState multiply{};
    multiply.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::Zero, wgpu::BlendFactor::Src};
    multiply.alpha = {wgpu::BlendOperation::Add, wgpu::BlendFactor::Zero, wgpu::BlendFactor::One};
    wgpu::ColorTargetState colours[2] = {};
    colours[0].format = kHdrFormat;
    colours[0].blend = &multiply;
    colours[1].format = kMotionFormat;
    colours[1].writeMask = wgpu::ColorWriteMask::None;
    wgpu::FragmentState fragment{};
    fragment.targetCount = 2;
    fragment.targets = colours;
    wgpu::DepthStencilState depth{};
    depth.format = kDepthFormat;
    depth.depthWriteEnabled = false;
    depth.depthCompare = wgpu::CompareFunction::Always;
    wgpu::RenderPipelineDescriptor desc{};
    desc.layout = make_pipeline_layout(device, "water.shore",
                                       {frame_layout(device, kFrameWater), water.layout});
    desc.vertex.entryPoint = "vs_full";
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.depthStencil = &depth;
    desc.fragment = &fragment;
    const auto add = [&](std::string_view text, const char* label, const char* entry) {
      const wgpu::ShaderModule module = gpu::create_shader(device, text, label);
      fragment.module = module;
      fragment.entryPoint = entry;
      desc.label = label;
      desc.vertex.module = module;
      return pipelines.add_render(device, desc);
    };
    water.p_shore = add(wgsl::water_shore, "water.shore", "fs_shore");
    // The dapples' box: its far faces, kept where the scene stands in front of them.
    desc.vertex.entryPoint = "vs_box";
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleStrip;
    desc.primitive.cullMode = wgpu::CullMode::Front;
    depth.depthCompare = wgpu::CompareFunction::Less;
    water.p_dapple = add(wgsl::water_dapple, "water.dapple", "fs_dapple");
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
  create_scene_copy_targets(device, water.scene, targets, "water.copy");
  water.width = targets.width;
  water.height = targets.height;
  water.streams.group = make_group(device, "water.stream", water.streams.layout,
                                   {water.streams.optics, water.streams.vertices,
                                    water.scene.colour_view, water.scene.depth_view});
  water.below = make_texture(device, "water.below", targets.width, targets.height, 1,
                             wgpu::TextureFormat::RGBA16Float, usage);
  water.below_veil = make_texture(device, "water.below.veil", targets.width, targets.height, 1,
                                  wgpu::TextureFormat::R8Unorm, usage);
  water.below_view = water.below.CreateView();
  water.below_veil_view = water.below_veil.CreateView();
  for (size_t i = 0; i < water.bodies.size(); ++i)
    bind_body(device, water, water.bodies[i], static_cast<int>(i));
}

void set_water_views(gpu::Device& device, Water& water, const WaterViews& views, int set) {
  water.views[static_cast<size_t>(set)] = views;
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

int add_water_body(gpu::Device& device, Water& water, const water::Body& body,
                   const WaterDraw& draw) {
  Water::Slot slot;
  slot.draw = draw;
  slot.uniform =
      make_buffer(device, "water.body", sizeof(WaterGpuBody), wgpu::BufferUsage::Uniform);
  slot.waves =
      make_buffer(device, "water.waves", size_t{kWaveSlots} * 32, wgpu::BufferUsage::Storage);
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
  const int index = static_cast<int>(water.bodies.size());
  water.bodies.push_back(std::move(slot));
  bind_body(device, water, water.bodies.back(), index);
  return index;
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

void set_water_light(Water& water, int index, const PoolGpu& light) {
  water.bodies[static_cast<size_t>(index)].staged.pool = light;
}

void set_water_up_view(Water& water, const float up_view_proj[16], int set) {
  WaterViews& v = water.views[static_cast<size_t>(set)];
  std::memcpy(v.up_view_proj, up_view_proj, sizeof v.up_view_proj);
}

namespace {

// The screen's rectangle (x, y, width, height; empty: none) the slab from `low` to `high` m over
// the slot's level, `grow` m past its box, may touch, for the camera `cam` at `eye`.
void slab_rect(const Water::Slot& slot, double grow, double low, double high,
               const CameraMatrices& cam, const double eye[3], uint32_t width, uint32_t height,
               uint32_t* r) {
  r[0] = r[1] = r[2] = r[3] = 0;
  const WaterGpuBody& b = slot.staged;
  if (width == 0 || height == 0) return;
  const double xs[2] = {b.box[0] - grow, b.box[2] + grow};
  const double zs[2] = {b.box[1] - grow, b.box[3] + grow};
  const double ys[2] = {b.info[0] + low, b.info[0] + high};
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

// How far past a body's box the light it throws reaches, m (render/water_dapple.wgsl's box).
double dapple_reach(const WaterGpuBody& b) {
  const double lean = std::sqrt(double{b.key[0]} * b.key[0] + double{b.key[2]} * b.key[2]) * 1.333 /
                      std::max(-double{b.key[1]}, 0.2);
  return 0.3 + kDappleTop * std::max(0.45, lean);
}

// Whether the air its light reaches may be on the screen.
bool dapples_in_view(const Water::Slot& slot, const CameraMatrices& cam, const double eye[3]) {
  const WaterGpuBody& b = slot.staged;
  const double m = dapple_reach(b);
  const double lo[3] = {b.box[0] - m, b.info[0], b.box[1] - m};
  const double hi[3] = {b.box[2] + m, b.info[0] + kDappleTop, b.box[3] + m};
  return box_in_view(cam, eye, lo, hi);
}

// Which bodies draw the light the water throws on the room, the first of each sheet's for them all:
// only off a surface of its own with a key light on it, and never for an eye under water, whose
// view up and scene were drawn before it.
void place_dapples(Water& water, const CameraMatrices& cam, const double eye[3]) {
  std::array<Water::Slot*, kWaterSheets> first{};
  for (Water::Slot& slot : water.bodies) {
    WaterGpuBody& b = slot.staged;
    slot.dapples = false;
    if (!water.quality.dapples || !water.quality.sunlight || water.eye_under >= 0 || slot.hidden ||
        b.sheet[3] <= 0 || b.wind[3] == 0 || !dapples_in_view(slot, cam, eye))
      continue;
    Water::Slot*& drawn = first[static_cast<size_t>(b.sheet[2]) / kSheetLayers];
    if (drawn == nullptr) {
      drawn = &slot;
      slot.dapples = true;
      std::copy(std::begin(b.box), std::end(b.box), std::begin(b.room));
      continue;
    }
    float* room = drawn->staged.room;
    for (size_t a = 0; a < 2; ++a) {
      room[a] = std::min(room[a], b.box[a]);
      room[a + 2] = std::max(room[a + 2], b.box[a + 2]);
    }
  }
}

constexpr uint32_t kDappleVertices = 14;  // water_dapple.wgsl's `vs_box`, a strip

// Round everything this frame draws that reads the scene's copies (render/scene_copy.hpp): each
// body's surface as high as its waves and its splashes stand, the ground its shore wets, and the
// air its dapples light.
std::vector<ViewBox> reading_boxes(Water& water) {
  std::vector<ViewBox> out;
  for (Water::Slot& slot : water.bodies) {
    const WaterGpuBody& b = slot.staged;
    const double y = b.info[0];
    const auto add = [&](double grow, double down, double up) {
      out.push_back({{b.box[0] - grow, y - down, b.box[1] - grow},
                     {b.box[2] + grow, y + up, b.box[3] + grow}});
    };
    if (slot.shown && slot.seen) {
      const double m = 0.25 + 2 * slot.tall + (b.wake[0] > 0 ? kSurfaceReach : 0);
      add(0.05, m, m);
      if (slot.shore_rect[2] > 0) {
        add(slot.shore_grow + 0.05, 0.1, 1.3 * b.surf[1] + 0.05);
        out.back().ground = true;
      }
    }
    if (slot.dapples) {
      const double g = dapple_reach(b) + 0.05;
      slot.dapple_box = out.size();
      out.push_back({{b.room[0] - g, y - 0.05, b.room[1] - g},
                     {b.room[2] + g, y + kDappleTop + 0.05, b.room[3] + g},
                     kDappleVertices,
                     true});
    }
  }
  return out;
}

bool over_plan(const WaterGpuBody& b, const double eye[3]) {
  return eye[0] >= b.box[0] && eye[0] <= b.box[2] && eye[2] >= b.box[1] && eye[2] <= b.box[3];
}

// How much of a set's pictures its level shows this frame: whole for a game that never picks.
float share_of(const Water& water, int set) {
  if (set < 0) return 0;
  if (!water.picker.on) return 1;
  const WaterChoice::Set& s = water.picker.choice.sets[static_cast<size_t>(set)];
  const WaterViews& v = water.views[static_cast<size_t>(set)];
  const bool of_it = s.pick.body >= 0 && std::fabs(s.level - v.level) < kWaterSameLevel;
  return of_it ? static_cast<float>(s.pick.share) : 0.0f;
}

}  // namespace

namespace {

// The body whose water is nearest an eye under its level, on the plan and up from under its floor;
// -1 with none over the eye.
int nearest_water(const Water& water, const double eye[3]) {
  int nearest = -1;
  double least = 0;
  for (const Water::Slot& slot : water.bodies) {
    const float* box = slot.staged.box;
    if (slot.hidden || eye[1] > slot.staged.info[0]) continue;
    const double far = std::hypot(std::max({box[0] - eye[0], 0.0, eye[0] - box[2]}),
                                  std::max({box[1] - eye[2], 0.0, eye[2] - box[3]}),
                                  std::max(slot.floor - eye[1], 0.0));
    if (nearest >= 0 && far >= least) continue;
    nearest = static_cast<int>(&slot - water.bodies.data());
    least = far;
  }
  return nearest;
}

}  // namespace

// The body the eye is under, -1 none: the game's word (`eye_in`), else by the boxes. A pool's box
// is only its plan: an eye under the level but below the floor (a room under another pool) is not
// in it.
int water_body_round(const Water& water, const double eye[3], int eye_in) {
  const int count = static_cast<int>(water.bodies.size());
  for (int i = 0; i < count; ++i) {
    const Water::Slot& slot = water.bodies[static_cast<size_t>(i)];
    if (slot.hidden) continue;
    if (i == eye_in) return i;
    if (eye_in == kEyeFromBoxes && eye[1] <= slot.staged.info[0] && eye[1] > slot.floor &&
        over_plan(slot.staged, eye))
      return i;
  }
  return eye_in == kEyeInWater ? nearest_water(water, eye) : -1;
}

void prepare_water(gpu::Device& device, Water& water, const FrameView& view, int eye_in) {
  const CameraMatrices cam = camera_matrices(
      view, static_cast<double>(std::max(water.width, 1u)) / std::max(water.height, 1u));
  water.eye_under = water_body_round(water, view.eye, eye_in);
  water.eye_near = -1;
  for (Water::Slot& slot : water.bodies) slot.seen = in_view(slot, cam, view.eye);
  // Under water, the sheet in full is the one whose net falls round the eye.
  const bool picked = water.eye_under >= 0 && water.picker.on && water.picker.net_body >= 0;
  place_water_sheets(device, water, view, picked ? water.picker.net_body : water.eye_under);
  place_dapples(water, cam, view.eye);
  for (Water::Slot& slot : water.bodies) {
    WaterGpuBody& b = slot.staged;
    const int index = static_cast<int>(&slot - water.bodies.data());
    slot.shown = !slot.hidden && view.eye[1] > b.info[0];
    const bool inside = over_plan(b, view.eye);
    if (index == water.eye_under) slot.shown = false;
    const bool below =
        slot.mirror_set >= 0 && water.views[static_cast<size_t>(slot.mirror_set)].below;
    b.sun[3] = share_of(water, slot.mirror_set);
    b.view[0] = b.sun[3] <= 0 ? 0.0f : below ? 2.0f : 1.0f;
    b.view[1] = water.quality.window ? share_of(water, slot.up_set) : 0.0f;
    if (slot.up_set >= 0)
      std::memcpy(b.up_view_proj, water.views[static_cast<size_t>(slot.up_set)].up_view_proj,
                  sizeof b.up_view_proj);
    if (slot.shown && inside && view.eye[1] < b.info[0] + kWaterlineBand && water.eye_near < 0) {
      water.eye_near = static_cast<int>(&slot - water.bodies.data());
    }
    // The quality's cuts on what is uploaded, the staged body kept whole for the next frame's.
    const float sunlit = b.sun[0], mirror = b.view[0];
    if (!water.quality.sunlight) b.sun[0] = 0;
    if (!water.quality.reflect) b.view[0] = -1;
    b.deep[3] = water.quality.screen ? 0.0f : 1.0f;
    b.c[3] = water.quality.window ? 0.0f : 1.0f;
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
    const double runup = b.surf[1];
    std::fill(std::begin(slot.shore_rect), std::end(slot.shore_rect), 0u);
    if (slot.shown && slot.seen && runup >= 0) {
      slab_rect(slot, slot.shore_grow, -0.05, 1.3 * runup, cam, view.eye, water.width, water.height,
                slot.shore_rect);
    }
    b.sun[0] = sunlit;
    b.view[0] = mirror;
  }
  // Every body whose underside the eye may see: the eye in water, under the body's level, and
  // the body's water reaching down to it (a flooded passage's far pool, never a pool upstairs).
  for (Water::Slot& slot : water.bodies) {
    const WaterGpuBody& b = slot.staged;
    slot.quiet = b.foam[1] <= 0 && b.surf[0] <= kSurfFrom;
    slot.under = water.eye_under >= 0 && !slot.hidden && view.eye[1] < slot.staged.info[0] &&
                 view.eye[1] > slot.floor;
  }
  if (water.eye_under >= 0) water.bodies[static_cast<size_t>(water.eye_under)].under = true;
  // Every body hung over open air whose floor is over the eye, the eye in the air.
  for (Water::Slot& slot : water.bodies) {
    slot.from_under =
        water.eye_under < 0 && !slot.hidden && slot.draw.open_below && view.eye[1] < slot.floor;
  }
  // The view from under the water, and an underside (drawn with no depth test), read the copies
  // whatever stands before them.
  const bool always = water.eye_under >= 0 ||
                      std::any_of(water.bodies.begin(), water.bodies.end(),
                                  [](const Water::Slot& s) { return s.from_under && s.seen; });
  stage_scene_copy(device, water.scene, reading_boxes(water), view.eye, always);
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
  const bool drawn = std::any_of(water.bodies.begin(), water.bodies.end(),
                                 [](const Water::Slot& s) {
                                   return (s.seen && (s.shown || s.from_under)) || s.dapples;
                                 }) ||
                     water.streams.count > 0;
  // The living sheets first, for every pass after them that reads a body's surface.
  encode_water_sheets(water, pipelines, rec, encoder);
  if (!drawn && water.eye_under < 0) {
    warm_scene_copy(water.scene, pipelines, rec, encoder, targets, frame.water, "water.copy");
    rec.idle(encoder, "water");
    rec.idle(encoder, "water.below");
    return;
  }
  encode_scene_copy(water.scene, pipelines, rec, encoder, targets, frame.water, "water.copy",
                    water.streams.count > 0);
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
  if (water.picker.on) desc.occlusionQuerySet = water.picker.queries;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "water");
  pass.SetBindGroup(0, frame.water);
  // The shore's wet band and the dapples of every body first: the ground and the room over the
  // level, which the water then leaves alone.
  for (const Water::Slot& slot : water.bodies) {
    const uint32_t* r = slot.shore_rect;
    if (water.quality.shore && r[2] > 0 && r[3] > 0) {
      pass.SetPipeline(pipelines.render(water.p_shore));
      pass.SetScissorRect(r[0], r[1], r[2], r[3]);
      pass.SetBindGroup(1, slot.group);
      pass.Draw(3);
      ++rec.current().draws;
      pass.SetScissorRect(0, 0, targets.width, targets.height);
    }
    if (slot.dapples) {
      pass.SetPipeline(pipelines.render(water.p_dapple));
      pass.SetBindGroup(1, slot.group);
      draw_shown(water.scene, pass, rec, slot.dapple_box, kDappleVertices);
    }
  }
  pass.SetIndexBuffer(water.indices, wgpu::IndexFormat::Uint32);
  // Whose surfaces show is asked as they are drawn (render/water_views.hpp).
  std::vector<bool> asked(water.bodies.size(), false);
  const auto draw_asked = [&](wgpu::RenderPassEncoder& in, const Water::Slot& slot,
                              const wgpu::BindGroup& group, const WaterLevels& levels) {
    const auto index = static_cast<size_t>(&slot - water.bodies.data());
    in.SetBindGroup(1, group);
    asked[index] = ask_shows(water.picker, in, index);
    draw_grid(in, levels, rec);
    if (asked[index]) in.EndOcclusionQuery();
  };
  int set = -1;  // the pipeline set: p_draw's index
  for (const Water::Slot& slot : water.bodies) {
    if (!slot.shown || !slot.seen) continue;
    const int want = slot.quiet ? 1 : 0;
    if (set != want) {
      set = want;
      pass.SetPipeline(pipelines.render(water.p_draw[set]));
    }
    draw_asked(pass, slot, slot.group, slot.top_levels);
  }
  if (std::any_of(water.bodies.begin(), water.bodies.end(),
                  [](const Water::Slot& s) { return s.from_under && s.seen; })) {
    pass.SetPipeline(pipelines.render(water.p_underside));
    for (const Water::Slot& slot : water.bodies) {
      if (!slot.from_under || !slot.seen) continue;
      draw_asked(pass, slot, slot.under_group, slot.under_levels);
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
    send_shows(water.picker, encoder, asked);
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
  if (water.picker.on) under.occlusionQuerySet = water.picker.queries;
  wgpu::RenderPassEncoder bp = rec.render(encoder, under, "water.below");
  bp.SetPipeline(pipelines.render(water.p_below));
  bp.SetBindGroup(0, frame.water);
  bp.SetIndexBuffer(water.indices, wgpu::IndexFormat::Uint32);
  // Each underside the eye may see; the depth test keeps the nearest.
  for (const Water::Slot& slot : water.bodies) {
    if (slot.under) draw_asked(bp, slot, slot.under_group, slot.top_levels);
  }
  bp.End();
  send_shows(water.picker, encoder, asked);
}

}  // namespace ge::render
