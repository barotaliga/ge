// The acid's fields placed and stepped, its contacts and domes turned into a step's numbers, and
// its pipelines.
//
// ge:summary The acid's fields: placing, stepping, contacts, domes and vents, pipelines
// ge:keywords render slime acid field step contacts domes vents warm-up pipelines
// ge:skill render water
// ge:test tests/render_slime_field_test.cpp
#include "render/slime.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

#include "core/libm/libm.hpp"
#include "render/liquid.hpp"
#include "render/slime.wgsl.hpp"
#include "render/slime_air.wgsl.hpp"
#include "render/slime_field.wgsl.hpp"
#include "render/slime_under.wgsl.hpp"

namespace ge::render {

namespace {

namespace lm = core::libm;
constexpr double kTwoPi = 6.283185307179586;
constexpr double kCutAfter = 1.0;       // s: a clock further on than this is a cut
constexpr double kReactionFade = 0.85;  // 1/s
constexpr double kReadsFade = 1.5;   // m: what a body did fades out over this at the window's rim
constexpr double kVentCell = 1.5;    // m: a vent a square of this
constexpr double kDomeReach = 4.5;   // m: domes rise this near a place ahead of the eye
constexpr double kDomeAhead = 3.0;   // m: how far ahead
constexpr double kDomeTears = 0.16;  // s: a burst film is gone after it
constexpr double kDomesPerRate = 0.07;  // fat domes a second a square metre, a share of the look's
constexpr double kDomesMost = 6;        // a second
constexpr double kKeepsField = 0.75;    // a level with a field ranks this much nearer

void put(float* out, double a, double b, double c, double d) {
  out[0] = static_cast<float>(a);
  out[1] = static_cast<float>(b);
  out[2] = static_cast<float>(c);
  out[3] = static_cast<float>(d);
}

bool is_slime(const Liquids::Slot& s) { return s.staged.info[1] > 0.5f; }

// How far the eye is from a body's surface, m.
double far_from(const LiquidGpuBody& b, const double eye[3]) {
  const double dx = std::max({b.box[0] - eye[0], 0.0, eye[0] - b.box[2]});
  const double dz = std::max({b.box[1] - eye[2], 0.0, eye[2] - b.box[3]});
  const double dy = eye[1] - b.info[0];
  return std::sqrt(dx * dx + dy * dy + dz * dz);
}

// Whether the surface of `b` lies open at (x, z): in its box and, where it has a cover, in an
// open cell of it.
bool open_at(const LiquidGpuBody& b, double x, double z) {
  if (x <= b.box[0] || x >= b.box[2] || z <= b.box[1] || z >= b.box[3]) return false;
  if (b.cover_info[2] < 0.5f) return true;
  const int nx = static_cast<int>(b.cover_info[0]), nz = static_cast<int>(b.cover_info[1]);
  const int i =
      std::clamp(static_cast<int>((x - b.box[0]) / (b.box[2] - b.box[0]) * nx), 0, nx - 1);
  const int j =
      std::clamp(static_cast<int>((z - b.box[1]) / (b.box[3] - b.box[1]) * nz), 0, nz - 1);
  const int k = j * nx + i;
  return ((b.cover[k / 128][(k / 32) % 4] >> (k % 32)) & 1u) != 0;
}

void make_field(gpu::Device& device, const Slime& slime, SlimeField& f) {
  if (f.view) return;
  using T = wgpu::TextureUsage;
  using U = wgpu::BufferUsage;
  std::array<wgpu::TextureView, 2> flow, stuff;
  for (size_t k = 0; k < 2; ++k) {
    f.flow[k] = make_texture(device, "slime.flow", kSlimeSide, kSlimeSide, 1,
                             wgpu::TextureFormat::RGBA16Float,
                             T::StorageBinding | T::TextureBinding | T::CopySrc);
    f.stuff[k] = make_texture(device, "slime.stuff", kSlimeSide, kSlimeSide, 1,
                              wgpu::TextureFormat::RGBA16Float,
                              T::StorageBinding | T::TextureBinding | T::CopySrc);
    flow[k] = f.flow[k].CreateView();
    stuff[k] = f.stuff[k].CreateView();
  }
  f.view = make_buffer(device, "slime.view", sizeof(SlimeViewGpu), U::Uniform);
  for (size_t k = 0; k < 2; ++k)
    f.read[k] = make_group(device, "slime.read", slime.read_layout, {f.view, flow[k], stuff[k]});
  f.uniforms.resize(kSlimeWarm + 1);
  f.groups.resize(f.uniforms.size());
  for (size_t i = 0; i < f.uniforms.size(); ++i) {
    f.uniforms[i] = make_buffer(device, "slime.step", sizeof(SlimeStepGpu), U::Uniform);
    for (size_t k = 0; k < 2; ++k)
      f.groups[i][k] =
          make_group(device, "slime.step", slime.step_layout,
                     {f.uniforms[i], flow[k], stuff[k], slime.wrap, flow[1 - k], stuff[1 - k]});
  }
}

// The levels of slime on the screen given a field each, the nearest first. A level keeps its field
// until one on the screen needs it: laying a field anew costs a warm-up.
void assign(Liquids& liquids, const FrameView& view) {
  Slime& slime = liquids.slime;
  slime.field_of.assign(liquids.bodies.size(), -1);
  const auto level_of = [&](int body) {
    return static_cast<double>(liquids.bodies[static_cast<size_t>(body)].staged.info[0]);
  };
  // A level by the body of it that is on the screen and nearest.
  struct Level {
    int body;
    bool drawn;
    double far;
    int field = -1;
    double rank() const { return field < 0 ? far : kKeepsField * far; }
  };
  std::vector<Level> levels;
  for (int i = 0; i < static_cast<int>(liquids.bodies.size()); ++i) {
    const Liquids::Slot& s = liquids.bodies[static_cast<size_t>(i)];
    if (s.hidden || !is_slime(s)) continue;
    const Level one{i, (s.shown && s.seen) || i == liquids.eye_under, far_from(s.staged, view.eye)};
    const auto same = std::find_if(levels.begin(), levels.end(), [&](const Level& w) {
      return std::fabs(level_of(w.body) - level_of(i)) < 0.01;
    });
    if (same == levels.end()) {
      levels.push_back(one);
    } else if (one.drawn != same->drawn ? one.drawn : one.far < same->far) {
      *same = one;
    }
  }
  for (size_t k = 0; k < slime.fields.size(); ++k) {
    SlimeField& f = slime.fields[k];
    if (f.body < 0) continue;
    f.body = -1;
    f.drawn = false;
    for (Level& w : levels)
      if (w.field < 0 && std::fabs(level_of(w.body) - f.level) < 0.01) {
        w.field = static_cast<int>(k);
        f.body = w.body;
        break;
      }
  }
  std::erase_if(levels, [](const Level& w) { return !w.drawn; });
  std::stable_sort(levels.begin(), levels.end(),
                   [](const Level& a, const Level& b) { return a.rank() < b.rank(); });
  if (levels.size() > size_t{kSlimeFields}) levels.resize(size_t{kSlimeFields});
  for (const Level& w : levels)
    if (w.field >= 0) slime.fields[static_cast<size_t>(w.field)].drawn = true;
  for (Level& w : levels) {
    if (w.field < 0) {
      // A free one, else one of those standing still: the longest out of sight.
      for (size_t k = 0; k < slime.fields.size(); ++k) {
        const SlimeField& f = slime.fields[k];
        const auto idle = [](const SlimeField& q) { return q.body < 0 ? 1e300 : q.away; };
        if (!f.drawn && (w.field < 0 || idle(f) > idle(slime.fields[static_cast<size_t>(w.field)])))
          w.field = static_cast<int>(k);
      }
      SlimeField& f = slime.fields[static_cast<size_t>(w.field)];
      f.level = level_of(w.body);
      f.clock = -1e300;
    }
    SlimeField& f = slime.fields[static_cast<size_t>(w.field)];
    f.body = w.body, f.drawn = true, f.far = w.far;
  }
  for (size_t i = 0; i < liquids.bodies.size(); ++i) {
    const Liquids::Slot& s = liquids.bodies[i];
    if (!is_slime(s)) continue;
    for (size_t k = 0; k < slime.fields.size(); ++k) {
      const SlimeField& f = slime.fields[k];
      if (f.body >= 0 && std::fabs(f.level - s.staged.info[0]) < 0.01)
        slime.field_of[i] = static_cast<int>(k);
    }
  }
}

// The window over the pool, the eye in its middle as far as the pool goes round it.
void centre(SlimeField& f, const LiquidGpuBody& b, const double eye[3]) {
  constexpr double kHalf = 0.5 * kSlimeSide * kSlimeCell;
  for (int a = 0; a < 2; ++a) {
    const double lo = b.box[a], hi = b.box[a + 2];
    const double in = std::min(0.5 * (hi - lo), kHalf - 1);
    const double mid = std::clamp(eye[static_cast<size_t>(a) * 2], lo + in, hi - in);
    f.corner[a] = static_cast<int>(std::lround((mid - kHalf) / kSlimeCell));
  }
}

// One tick of the domes: some burst, some rise.
void step_domes(Liquids& liquids, SlimeField& f, double dt, bool warm) {
  Slime& slime = liquids.slime;
  const LiquidGpuBody& b = liquids.bodies[static_cast<size_t>(f.body)].staged;
  std::erase_if(f.domes, [&](const SlimeDome& d) { return f.ran > d.born + d.grow + kDomeTears; });
  for (SlimeDome& d : f.domes) {
    if (d.burst || f.ran < d.born + d.grow) continue;
    d.burst = true;
    if (warm) continue;
    slime.bursts.push_back({d.x, f.level, d.z, d.radius});
    // The film gone, the hollow under it falls in and rings run out.
    SlimePush p;
    put(p.at, d.x, d.z, d.radius * 1.15, 0.42 * d.radius);
    put(p.give, 0.35, 0.55, 0, 1);
    p.weight = 1;
    slime.once.push_back(p);
  }
  const double rate = b.slime0[3], size = b.slime1[0];
  if (rate <= 0 || size <= 0) return;
  const double w = std::min<double>(b.box[2] - b.box[0], 2 * kDomeReach);
  const double h = std::min<double>(b.box[3] - b.box[1], 2 * kDomeReach);
  const double middle[2] = {std::clamp(f.ahead[0], b.box[0] + 0.5 * w, b.box[2] - 0.5 * w),
                            std::clamp(f.ahead[1], b.box[1] + 0.5 * h, b.box[3] - 0.5 * h)};
  const double a_second = std::min(kDomesPerRate * rate * w * h, kDomesMost);
  while (f.next_dome <= f.ran) {
    f.next_dome += -lm::log(1 - 0.98 * core::next(f.rng)) / std::max(a_second, 1e-3);
    // A vent: one place a square of the pool, which gas keeps coming up at.
    const double rx = middle[0] + core::range(f.rng, -0.5, 0.5) * w;
    const double rz = middle[1] + core::range(f.rng, -0.5, 0.5) * h;
    const double cx = std::floor(rx / kVentCell), cz = std::floor(rz / kVentCell);
    core::Rng vent = core::make_rng((static_cast<uint32_t>(static_cast<int32_t>(cx)) * 73856093u) ^
                                    (static_cast<uint32_t>(static_cast<int32_t>(cz)) * 19349663u));
    SlimeDome d;
    const double spread = 0.22;
    d.x = (cx + 0.15 + 0.7 * core::next(vent)) * kVentCell + core::range(f.rng, -spread, spread);
    d.z = (cz + 0.15 + 0.7 * core::next(vent)) * kVentCell + core::range(f.rng, -spread, spread);
    const double k = core::next(f.rng);
    d.radius = size * (1.5 + 4.0 * k * k);
    d.grow = 1.4 + 3.0 * k + 0.8 * core::next(f.rng);
    d.born = f.ran;
    d.hash = core::next(f.rng);
    if (f.domes.size() >= size_t{kSlimeDomes} || !open_at(b, d.x, d.z)) continue;
    // Not through another, nor through its bank.
    bool clear = true;
    for (int q = 0; q < 6 && clear; ++q)
      clear = open_at(b, d.x + 1.1 * d.radius * lm::cos(q * kTwoPi / 6),
                      d.z + 1.1 * d.radius * lm::sin(q * kTwoPi / 6));
    for (const SlimeDome& o : f.domes) {
      const double gap = d.radius + o.radius;
      if ((o.x - d.x) * (o.x - d.x) + (o.z - d.z) * (o.z - d.z) < gap * gap) clear = false;
    }
    if (clear) f.domes.push_back(d);
  }
  (void)dt;
}

// The look's own numbers for a step: how it flows and how long what it carries lasts.
// `dt`: the step. `away`: s it stood still before it, which what fades makes up for in this one.
void stage_look(SlimeStepGpu& g, const LiquidGpuBody& b, double viscosity, double dt, double away) {
  const double v = std::max(viscosity, 0.3), root = std::sqrt(v);
  const double wave = 0.95 / root;  // m/s
  // A wide step sharpens the shortest waves until they burst; this much more smoothing holds them.
  const double held = dt > kSlimeTick + 1e-9 && dt < kSlimeWarmTick ? 0.25 * wave * wave * dt : 0;
  put(g.flow, wave * wave, 0.28 * v, 0.0022 * v + held, 0.17 / root);
  const double gone = 1 + away / dt;
  put(g.fade, kReactionFade * gone, 0.28 * gone, 0.13 * gone, 0.05);
  // A slime that bites (it glows or bubbles) froths; a clear gel and tar hardly do.
  g.info[2] = static_cast<float>(0.4 * std::clamp(b.slime0[3] / 1.5 + 0.15, 0.0, 1.0));
  g.info[3] = static_cast<float>(0.25 * v * gone);
}

}  // namespace

SlimePush slime_push(const water::Contact& c, double acid, SlimePush& first) {
  water::Bite bite = water::acid_bite(c.matter);
  bite.reaction *= acid;
  bite.froth *= acid;
  const double fierce = water::bite_after(c.soaked);
  const double r = std::max(c.radius, 0.06);
  // How much of it is at the surface: all of a thing standing in it, little of one that sank.
  const double sunk = std::clamp((c.depth - c.height) / 0.6, 0.0, 1.0);
  const double at = 1 - 0.85 * sunk;
  SlimePush p;
  put(p.at, c.x, c.z, r, 0);
  put(p.move, c.vx, c.vz, 7 * at, 0.55 * bite.reaction * fierce * at);
  put(p.give, 3.2 * bite.reaction * fierce * at, 1.5 * bite.froth * fierce * at,
      1.1 * bite.stain * fierce * at, 0);
  p.weight = c.id == 0 ? 0 : at * r * (0.3 + bite.reaction * fierce);
  first = {};
  const double hit = c.entered ? (c.push > 0 ? c.push : 0.6) : 0;
  if (hit > 0) {
    const double wide = r * (1 + 0.35 * std::min(hit, 3.0));
    const double deep = std::min(0.10 * hit + 0.05, 0.32) * (c.vy > 0 ? -1 : 1);
    put(first.at, c.x, c.z, wide, deep);
    put(first.move, c.vx * 0.3, c.vz * 0.3, 0, 0);
    put(first.give, 0.9 * bite.reaction * std::min(hit, 1.5), 0.6 * bite.froth * std::min(hit, 1.5),
        0.22 * bite.stain, 1);
    first.weight = 2 * wide * hit;
  }
  return p;
}

void create_slime(gpu::Device& device, gpu::PipelineSet& pipelines, Liquids& liquids,
                  const wgpu::BindGroupLayout& frame) {
  Slime& s = liquids.slime;
  s.step_layout = make_layout(
      device, "slime.step",
      {Slot::uniform, Slot::texture, Slot::texture, Slot::sampler, Slot::store_2d, Slot::store_2d},
      wgpu::ShaderStage::Compute);
  s.read_layout = make_layout(device, "slime.read", {Slot::uniform, Slot::texture, Slot::texture},
                              wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  wgpu::SamplerDescriptor sd{};
  sd.label = "slime.wrap";
  sd.addressModeU = sd.addressModeV = wgpu::AddressMode::Repeat;
  sd.magFilter = sd.minFilter = wgpu::FilterMode::Linear;
  s.wrap = device.device.CreateSampler(&sd);
  {
    const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::slime_field, "slime.field");
    wgpu::ComputePipelineDescriptor desc{};
    desc.label = "slime.step";
    desc.layout = make_pipeline_layout(device, "slime.step", {s.step_layout});
    desc.compute.module = module;
    desc.compute.entryPoint = "cs_step";
    s.p_step = pipelines.add_compute(device, desc);
  }
  wgpu::ConstantEntry grid{};
  grid.key = "kGrid";
  grid.value = kLiquidGrid;
  wgpu::ColorTargetState colours[2] = {};
  colours[0].format = kHdrFormat;
  colours[1].format = kMotionFormat;
  wgpu::FragmentState fragment{};
  fragment.targetCount = 2;
  fragment.targets = colours;
  wgpu::DepthStencilState depth{};
  depth.format = kDepthFormat;
  wgpu::RenderPipelineDescriptor desc{};
  desc.layout = make_pipeline_layout(device, "slime.draw", {frame, liquids.layout, s.read_layout});
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.primitive.cullMode = wgpu::CullMode::None;
  desc.depthStencil = &depth;
  desc.fragment = &fragment;
  {
    const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::slime, "slime");
    depth.depthWriteEnabled = true;
    depth.depthCompare = wgpu::CompareFunction::Greater;
    fragment.module = module;
    fragment.entryPoint = "fs_main";
    desc.label = "slime.draw";
    desc.vertex.module = module;
    desc.vertex.entryPoint = "vs_main";
    desc.vertex.constantCount = 1;
    desc.vertex.constants = &grid;
    s.p_draw = pipelines.add_render(device, desc);
    desc.vertex.constantCount = 0;
    desc.vertex.constants = nullptr;
  }
  depth.depthWriteEnabled = false;
  depth.depthCompare = wgpu::CompareFunction::Always;
  colours[1].writeMask = wgpu::ColorWriteMask::None;
  {
    const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::slime_under, "slime.under");
    fragment.module = module;
    fragment.entryPoint = "fs_under";
    desc.label = "slime.under";
    desc.vertex.module = module;
    desc.vertex.entryPoint = "vs_under";
    s.p_under = pipelines.add_render(device, desc);
  }
  {
    // The vapour laid over the picture premultiplied, the far faces of its box alone.
    wgpu::BlendState over{};
    over.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::One,
                  wgpu::BlendFactor::OneMinusSrcAlpha};
    over.alpha = over.color;
    colours[0].blend = &over;
    const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::slime_air, "slime.air");
    fragment.module = module;
    fragment.entryPoint = "fs_air";
    desc.label = "slime.air";
    desc.vertex.module = module;
    desc.vertex.entryPoint = "vs_air";
    desc.primitive.cullMode = wgpu::CullMode::Back;
    s.p_air = pipelines.add_render(device, desc);
  }
}

void prepare_slime(gpu::Device& device, Liquids& liquids, const FrameView& view) {
  Slime& slime = liquids.slime;
  slime.bursts.clear();
  assign(liquids, view);
  // The contacts of the frame just noted, each frame's once (a second view of it adds nothing).
  std::span<const water::Contact> contacts;
  if (liquids.contacts.t != slime.taken && std::fabs(liquids.contacts.t - view.time_s) < 0.25)
    contacts = liquids.contacts.now;
  slime.taken = liquids.contacts.t;
  for (size_t k = 0; k < slime.fields.size(); ++k) {
    SlimeField& f = slime.fields[k];
    f.steps = 0;
    f.fresh = false;
    if (f.body < 0) continue;
    const double gone = view.time_s - f.clock;
    if (!f.drawn) {
      // Nothing to see: it stands still. A cut lays it anew when it is next seen.
      const bool cut = gone < 0 || gone > kCutAfter;
      f.clock = cut ? -1e300 : view.time_s;
      f.away = cut ? 0 : f.away + gone;
      f.waiting.clear();
      continue;
    }
    make_field(device, slime, f);
    f.ahead[0] = view.eye[0] + kDomeAhead * lm::sin(view.heading);
    f.ahead[1] = view.eye[2] + kDomeAhead * lm::cos(view.heading);
    const Liquids::Slot& slot = liquids.bodies[static_cast<size_t>(f.body)];
    const LiquidGpuBody& b = slot.staged;
    double tick = kSlimeTick;
    if (gone < 0 || gone > kCutAfter) {
      f.fresh = true;
      f.away = 0;
      tick = kSlimeWarmTick;
      f.owed = 0;
      f.ran = 0;
      f.boil = 0;
      f.rng = core::make_rng(0x5117u + static_cast<uint32_t>(k));
      f.next_dome = 0;
      f.domes.clear();
      centre(f, b, view.eye);
      f.was[0] = f.corner[0], f.was[1] = f.corner[1];
      f.steps = kSlimeWarm + 1;
    } else {
      f.was[0] = f.corner[0], f.was[1] = f.corner[1];
      centre(f, b, view.eye);
      f.owed += gone;
      // Few and wide where nobody could tell: far off, and for a frame so late that small ones
      // would be many.
      const auto due = [&](double t) { return static_cast<int>(std::floor(f.owed / t + 1e-6)); };
      if (f.far > kSlimeFar || due(kSlimeTick) > 2) tick = kSlimeWideTick;
      f.steps = due(tick);
      f.owed -= f.steps * tick;
      f.steps = std::min(f.steps, kSlimeSteps);
      // A moved window with no step due would show what its edge just took in; step it.
      if (f.steps == 0 && (f.was[0] != f.corner[0] || f.was[1] != f.corner[1])) {
        f.corner[0] = f.was[0], f.corner[1] = f.was[1];
      }
    }
    f.clock = view.time_s;
    // What is in it this frame, held over the frame's steps; its first touches wait for a step.
    std::vector<SlimePush> held;
    slime.once.clear();
    for (const water::Contact& c : contacts) {
      if (c.body < 0 || c.body >= static_cast<int>(slime.field_of.size()) ||
          slime.field_of[static_cast<size_t>(c.body)] != static_cast<int>(k))
        continue;
      SlimePush first;
      const SlimePush p = slime_push(c, slot.acid, first);
      if (p.weight > 0) held.push_back(p);
      if (first.weight > 0) f.waiting.push_back(first);
    }
    f.first = f.flip;
    for (int i = 0; i < f.steps; ++i) {
      const double dt = tick;
      f.ran += dt;
      step_domes(liquids, f, dt, f.fresh && i + 1 < f.steps);
      std::vector<SlimePush> now = std::move(f.waiting);
      f.waiting.clear();
      now.insert(now.end(), slime.once.begin(), slime.once.end());
      slime.once.clear();
      now.insert(now.end(), held.begin(), held.end());
      std::stable_sort(now.begin(), now.end(),
                       [](const SlimePush& p, const SlimePush& q) { return p.weight > q.weight; });
      if (now.size() > size_t{kSlimeContacts}) now.resize(size_t{kSlimeContacts});
      SlimeStepGpu g{};
      put(g.window, f.corner[0] * kSlimeCell, f.corner[1] * kSlimeCell, kSlimeCell, kSlimeSide);
      const int* was = i == 0 ? f.was : f.corner;
      put(g.was, was[0] * kSlimeCell, was[1] * kSlimeCell, dt, f.ran);
      stage_look(g, b, slot.wade.viscosity, dt, i == 0 ? f.away : 0);
      g.info[0] = static_cast<float>(now.size());
      g.info[1] = f.fresh && i == 0 ? 1.0f : 0.0f;
      for (size_t n = 0; n < now.size(); ++n) {
        std::memcpy(g.at[n], now[n].at, sizeof g.at[n]);
        std::memcpy(g.move[n], now[n].move, sizeof g.move[n]);
        std::memcpy(g.give[n], now[n].give, sizeof g.give[n]);
      }
      f.boil *= lm::exp(-kReactionFade * (dt + (i == 0 ? f.away : 0)));
      for (const SlimePush& push : now)
        f.boil = std::max(f.boil, static_cast<double>(push.give[0]));
      device.queue.WriteBuffer(f.uniforms[static_cast<size_t>(i)], 0, &g, sizeof g);
      f.flip = 1 - f.flip;
    }
    if (f.steps > 0) f.away = 0;
    SlimeViewGpu v{};
    put(v.window, f.corner[0] * kSlimeCell, f.corner[1] * kSlimeCell, kSlimeCell, kSlimeSide);
    put(v.info, 0, f.ran, kReadsFade, f.boil);
    int n = 0;
    const double now_at = f.ran + f.owed;
    for (const SlimeDome& d : f.domes) {
      const double age = now_at - d.born, share = std::clamp(age / d.grow, 0.0, 1.0);
      const double since = age - d.grow;
      // It pushes up fast and slows as its film drains; a tremble before it goes.
      const double full = std::sqrt(share) * (1 + 0.02 * lm::sin(age * 31) * share);
      put(v.dome[n], d.x, d.z, d.radius * full, share);
      put(v.skin[n], share * share, since >= 0 ? since : -1, d.hash, d.radius);
      ++n;
    }
    v.info[0] = static_cast<float>(n);
    device.queue.WriteBuffer(f.view, 0, &v, sizeof v);
  }
  // A body of slime with no field near it still needs one to read its marbling from.
  for (size_t i = 0; i < liquids.bodies.size(); ++i)
    if (is_slime(liquids.bodies[i]))
      liquids.bodies[i].staged.slime1[3] = slime.field_of[i] >= 0 ? 1.0f : 0.0f;
}

void encode_slime_field(const Liquids& liquids, const gpu::PipelineSet& pipelines,
                        FrameRecorder& rec, wgpu::CommandEncoder& encoder) {
  int steps = 0;
  for (const SlimeField& f : liquids.slime.fields) steps += f.steps;
  if (steps == 0) {
    rec.idle(encoder, "liquid.field");
    return;
  }
  // One pass for every step: a field laid anew runs its whole warm-up in one frame, and with a pass
  // a step Metal ran out of memory over that command buffer and lost the device.
  wgpu::ComputePassEncoder pass = rec.compute(encoder, "liquid.field");
  pass.SetPipeline(pipelines.compute(liquids.slime.p_step));
  for (const SlimeField& f : liquids.slime.fields) {
    uint32_t flip = f.first;
    for (int i = 0; i < f.steps; ++i) {
      pass.SetBindGroup(0, f.groups[static_cast<size_t>(i)][flip]);
      pass.DispatchWorkgroups(kSlimeSide / 8, kSlimeSide / 8);
      flip = 1 - flip;
    }
  }
  rec.current().dispatches += static_cast<uint32_t>(steps);
  pass.End();
}

Particle slime_drop(double x, double y, double z, double vx, double vy, double vz, double size,
                    double life_s) {
  Particle d{};
  d.p[0] = static_cast<float>(x), d.p[1] = static_cast<float>(y), d.p[2] = static_cast<float>(z);
  d.v[0] = static_cast<float>(vx), d.v[1] = static_cast<float>(vy), d.v[2] = static_cast<float>(vz);
  d.size = static_cast<float>(size);
  d.life = static_cast<float>(life_s);
  d.drag = 0.25f;
  d.fall = 1;
  d.streak = 0.03f;  // a drop of thick stuff is drawn out as it flies
  d.opacity = 1;
  d.albedo = 0.45f;
  d.tint[0] = 0.42f, d.tint[1] = 0.88f, d.tint[2] = 0.10f;
  return d;
}

void slime_spatter(const Liquids& liquids, double dt, uint32_t seed, std::vector<Particle>& out) {
  core::Rng r = core::make_rng(seed);
  const auto thrown = [&](double x, double level, double z, double round, double up, double wide,
                          double size) {
    const double a = core::range(r, 0, kTwoPi), v = wide * core::range(r, 0.3, 1.0);
    const double life_s = core::range(r, 0.45, 0.9);
    const double vy = up * core::range(r, 0.45, 1.0);
    Particle d = slime_drop(x + round * lm::sin(a), level + 0.02, z + round * lm::cos(a),
                            v * lm::sin(a), vy, v * lm::cos(a), size, life_s);
    d.floor_y = static_cast<float>(level);
    out.push_back(d);
  };
  for (const SlimeBurst& b : liquids.slime.bursts) {
    const int n = 4 + static_cast<int>(36 * b.radius);
    for (int i = 0; i < n; ++i)
      thrown(b.x, b.y, b.z, 0.7 * b.radius, 1.2 + 3.2 * b.radius, 0.7,
             core::range(r, 0.018, 0.03 + 0.12 * b.radius));
  }
  for (const water::Contact& c : liquids.contacts.now) {
    if (c.id == 0 || c.body < 0 || c.body >= static_cast<int>(liquids.bodies.size())) continue;
    const Liquids::Slot& s = liquids.bodies[static_cast<size_t>(c.body)];
    if (!is_slime(s) || c.depth > c.height + 0.2) continue;
    const double bite = s.acid * water::acid_bite(c.matter).reaction * water::bite_after(c.soaked) *
                        std::min(c.radius / 0.3, 1.5);
    const double want = 34 * bite * dt;
    int n = static_cast<int>(want);
    if (core::chance(r, want - n)) ++n;
    for (int i = std::min(n, 8); i > 0; --i)
      thrown(c.x, s.staged.info[0], c.z, c.radius, 1.1 + 1.3 * bite, 0.6,
             core::range(r, 0.012, 0.035));
  }
}

const wgpu::BindGroup& slime_read(const Liquids& liquids, int index) {
  const Slime& s = liquids.slime;
  const int k = s.field_of[static_cast<size_t>(index)];
  const SlimeField& f = s.fields[static_cast<size_t>(std::max(k, 0))];
  return f.read[f.flip];
}

}  // namespace ge::render
