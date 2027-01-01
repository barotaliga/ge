// Lava and slime drawn: the looks, the scene copies, the bodies, the pipelines and the passes.
//
// ge:summary The liquid pass's named looks, resources, pipelines and passes
// ge:keywords render liquid lava slime looks glow-table ripples scene-copy pipelines passes
// ge:skill render water
// ge:test tests/render_liquid_test.cpp
#include "render/liquid.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <utility>
#include <vector>

#include "render/liquid.wgsl.hpp"
#include "water/glow.hpp"
#include "water/liquid.hpp"

namespace ge::render {

namespace {

constexpr double kKelvin = 273.15;
constexpr uint32_t kRippleSeed = 0x5117u;

LiquidLook lava(double cover, double plate, double ropes, double cold, double life) {
  LiquidLook l;
  l.kind = LiquidKind::lava;
  l.lava.cover = cover;
  l.lava.plate = plate;
  l.lava.ropes = ropes;
  l.lava.crust_cold = cold;
  l.lava.life = life;
  return l;
}

LiquidLook slime(water::Rgb absorb, water::Rgb scatter, double rough) {
  LiquidLook l;
  l.kind = LiquidKind::slime;
  l.slime.absorb = absorb;
  l.slime.scatter = scatter;
  l.slime.rough = rough;
  return l;
}

struct Named {
  std::string_view name;
  LiquidLook look;
};

std::array<Named, 7> build() {
  // Lava: a molten lake with its crust breaking into plates; the same crusted over near its
  // solidus.
  LiquidLook molten = lava(0.45, 1.0, 1, 380, 50);
  LiquidLook crusted = lava(0.93, 1.8, 0.3, 300, 125);
  crusted.lava.core = 1100;
  crusted.lava.crust_hot = 720;
  // Over lava a thin soot hangs, its underside lit orange by the melt.
  for (LiquidLook* l : {&molten, &crusted}) {
    l->fume.density = 1.8;
    l->fume.scale_m = 2.8;
    l->fume.albedo = {0.40, 0.34, 0.28};
    l->fume.drift_mps = 1.15;
    l->fume.glow_lit = 5;
  }
  // Toxic: an opaque green, faintly glowing, bubbling.
  LiquidLook toxic = slime({150, 6, 240}, {30, 60, 30}, 0.12);
  toxic.slime.glow = {6, 60, 4};
  toxic.slime.pulse = 0.3;
  toxic.slime.bubbles = 1.5;
  toxic.slime.bubble_size = 0.08;
  // Its acid fumes: a pale yellow-green vapour clinging to the surface, lit by its own glow.
  toxic.fume.density = 0.07;
  toxic.fume.scale_m = 0.3;
  toxic.fume.albedo = {0.42, 0.66, 0.22};
  toxic.fume.drift_mps = 0.12;
  toxic.fume.glow_lit = 0.01;
  // A clear gel: little scattering, a green-cyan tint over what lies in it, glassy.
  LiquidLook gel = slime({0.45, 0.08, 0.25}, {0.06, 0.06, 0.06}, 0.03);
  // A pale mucus: milky, yellow-green, very glossy, a few small bubbles.
  LiquidLook mucus = slime({3, 2, 12}, {20, 20, 20}, 0.04);
  mucus.slime.bubbles = 2;
  mucus.slime.bubble_size = 0.035;
  // A sludge: olive-brown, matte under its scum, bubbling, an oily sheen between the patches.
  LiquidLook sludge = slime({60, 50, 150}, {50, 50, 50}, 0.3);
  sludge.slime.scum = 0.45;
  sludge.slime.scum_albedo = {0.30, 0.28, 0.18};
  sludge.slime.bubbles = 3;
  sludge.slime.bubble_size = 0.05;
  sludge.slime.film = 320;
  sludge.fume.density = 0.15;  // a sewer's damp haze
  sludge.fume.scale_m = 0.4;
  sludge.fume.albedo = {0.5, 0.52, 0.42};
  sludge.fume.drift_mps = 0.08;
  // Tar: black glass with an oil's rainbow, a rare slow bubble.
  LiquidLook tar = slime({5000, 5000, 5000}, {0.5, 0.5, 0.5}, 0.05);
  tar.slime.film = 420;
  tar.slime.bubbles = 0.08;
  tar.slime.bubble_size = 0.14;
  // How hard each bites: the toxic one is an acid, a sewer's sludge a weak one, the rest hardly.
  sludge.slime.acid = 0.6;
  gel.slime.acid = 0.4;
  mucus.slime.acid = 0.3;
  tar.slime.acid = 0.12;
  // How thick each surface moves when a body wades through it (render/liquid_wade.hpp): lava
  // four times water, a slime twice, a gel and a sludge a little more, tar the thickest.
  molten.wade.viscosity = 4;
  crusted.wade.viscosity = 5;
  toxic.wade.viscosity = 2;
  gel.wade.viscosity = 3;
  mucus.wade.viscosity = 2;
  sludge.wade.viscosity = 2.5;
  tar.wade.viscosity = 8;
  return {{{"lava", molten},
           {"lava-crusted", crusted},
           {"slime", toxic},
           {"slime-gel", gel},
           {"slime-mucus", mucus},
           {"slime-sludge", sludge},
           {"slime-tar", tar}}};
}

const std::array<Named, 7>& rows() {
  static const std::array<Named, 7> table = build();
  return table;
}

void put(float* out, double a, double b, double c, double d = 0) {
  out[0] = static_cast<float>(a);
  out[1] = static_cast<float>(b);
  out[2] = static_cast<float>(c);
  out[3] = static_cast<float>(d);
}
void put(float* out, const water::Rgb& c, double w = 0) { put(out, c.r, c.g, c.b, w); }

// The lowest a body's liquid reaches: a volume's lowest hull floor, else its level less its depth.
double floor_of(const water::Body& body) {
  if (body.kind != water::Kind::volume) return body.level - body.depth;
  double floor = body.level;
  for (const water::Hull& hull : body.hulls) {
    for (const water::Plane& p : hull.planes) {
      if (p.ny < 0 && p.nx == 0 && p.nz == 0) floor = std::min(floor, p.d / p.ny);
    }
  }
  return floor;
}

void stage_body(Liquids::Slot& slot, const water::Body& body, const LiquidLook& look, int ripples) {
  slot.floor = floor_of(body);
  slot.place = body.level;
  LiquidGpuBody& b = slot.staged;
  put(b.info, body.level, look.kind == LiquidKind::lava ? 0 : 1, ripples, 0);
  for (int i = 0; i < 4; ++i) b.box[i] = static_cast<float>(body.box[i]);
  put(b.flow, look.flow[0], look.flow[1], look.open_sky, look.room);
  const LavaLook& l = look.lava;
  put(b.lava0, l.core + kKelvin, l.crust_hot + kKelvin, l.crust_cold + kKelvin, l.cover);
  put(b.lava1, l.plate, 0, l.ropes, 0);
  put(b.lava2, l.emissivity, l.crust_rough, l.melt_rough, 0);
  put(b.crust, l.crust_albedo);
  const SlimeLook& s = look.slime;
  put(b.absorb, s.absorb);
  put(b.scatter, s.scatter);
  put(b.glow, s.glow, s.pulse);
  put(b.slime0, s.rough, s.film, s.scum, s.bubbles);
  put(b.slime1, s.bubble_size, s.grime, s.debris, b.slime1[3]);
  put(b.scum, s.scum_albedo);
  b.fx[1] = static_cast<float>(look.kind == LiquidKind::lava ? l.shimmer : 0);
  const FumeLook& f = look.fume;
  put(b.fume, f.density, std::max(f.scale_m, 0.05), f.drift_mps, 0);
  put(b.fume_albedo, f.albedo, f.glow_lit);
  put(b.fume_light, liquid_glow(look));
  slot.shimmer = b.fx[1];  // staged each frame as the switches say (prepare_liquid)
  slot.fume_density = b.fume[0];
  slot.wade = look.wade;
  slot.acid = s.acid;
  const WadeWaves w = wade_waves(look.wade);
  put(b.wade0, b.wade0[0], look.wade.leg_m, w.depth_m, w.amp_m);
  put(b.wade1, w.speed_mps, w.wavelength_m, w.ring_s, w.furrow_s);
  put(b.wade2, w.heal_s, w.life_s, 0, 0);
  const std::vector<water::Rgb> table = water::glow_table(kGlowLo, kGlowHi, kGlowEntries, 1.0);
  for (int i = 0; i < kGlowEntries; ++i) put(b.table[i], table[static_cast<size_t>(i)]);
}

// The ripples a body draws: the wind's sea over its fetch cut by its liquid (none on lava).
int upload_ripples(gpu::Device& device, Liquids::Slot& slot, const water::Body& body,
                   const LiquidLook& look, double wind, double toward, double fetch) {
  std::vector<float> data(size_t{kLiquidRipples} * 8, 0.0f);
  int n = 0;
  if (look.kind == LiquidKind::slime && wind > 0) {
    const std::vector<water::Component> r = water::ripples(
        body.stuff.liquid, body.stuff.density, wind, toward, fetch, kLiquidRipples, kRippleSeed);
    for (const water::Component& c : r) {
      if (c.a <= 0) continue;
      float* w = &data[static_cast<size_t>(n) * 8];
      put(w, c.kx, c.kz, c.a, c.w);
      put(w + 4, std::fmod(c.phase, 6.283185307179586), c.k, 0, 0);
      ++n;
    }
  }
  device.queue.WriteBuffer(slot.ripples, 0, data.data(), data.size() * sizeof(float));
  return n;
}

// The lake of rafts a look shows (lava), or -1.
int lake_of(gpu::Device& device, Liquids& liquids, const LiquidLook& look) {
  if (look.kind != LiquidKind::lava) return -1;
  return lava_lake(device, liquids.lava, look.lava.plate, look.lava.cover, look.lava.life);
}

const std::array<std::string_view, 7>& names() {
  static const std::array<std::string_view, 7> out = [] {
    std::array<std::string_view, 7> n{};
    for (size_t i = 0; i < rows().size(); ++i) n[i] = rows()[i].name;
    return n;
  }();
  return out;
}

constexpr uint32_t kAirVertices = 36;  // the box over a body: liquid.wgsl's, slime_air.wgsl's

// Whether the air over a body is drawn: the heat haze over a lava, or gas, its own or a stir's.
bool air_drawn(const LiquidGpuBody& b) {
  const bool haze = b.info[1] == 0 && b.fx[1] > 0;
  const bool gas = b.fume[0] > 0 || (b.fume_light[3] > 0 && b.fume[3] > 0);
  return haze || gas;
}

// Whether `slot`'s smoke is marched this frame.
bool air_marched(const Liquids& liquids, const Liquids::Slot& slot) {
  return slot.lake >= 0 && liquids.fumes && slot.fume_density > 0 && slot.shown && slot.seen;
}

// Every lava's air this frame, over the lakes as they have just been stepped.
void prepare_air(gpu::Device& device, Liquids& liquids) {
  for (size_t i = 0; i < liquids.bodies.size(); ++i) {
    const Liquids::Slot& slot = liquids.bodies[i];
    if (slot.lake < 0) continue;
    const LiquidGpuBody& b = slot.staged;
    AirPool pool{.lake = slot.lake,
                 .box = {b.box[0], b.box[1], b.box[2], b.box[3]},
                 .offset = {b.lava_tile[0], b.lava_tile[1]},
                 .kelvin = b.lava0[0],
                 .density = air_marched(liquids, slot) ? slot.fume_density : 0,
                 .scale_m = b.fume[1],
                 .climb_mps = b.fume[2],
                 .gain = b.fume_albedo[3],
                 .albedo = {b.fume_albedo[0], b.fume_albedo[1], b.fume_albedo[2]}};
    prepare_air_pool(device, liquids.air, liquids.lava, static_cast<int>(i), pool,
                     liquids.lava.lakes[static_cast<size_t>(slot.lake)].ahead);
  }
}

// "lava.air": the smoke over every lava on the screen into the coarse target, the farthest first.
void encode_air(const Liquids& liquids, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                wgpu::CommandEncoder& encoder, const wgpu::BindGroup& frame,
                std::span<const size_t> order) {
  wgpu::RenderPassColorAttachment colours[2]{};
  colours[0].view = liquids.air.gas_view;
  colours[1].view = liquids.air.depth_view;
  for (auto& c : colours) {
    c.loadOp = wgpu::LoadOp::Clear;
    c.storeOp = wgpu::StoreOp::Store;
    c.clearValue = {0, 0, 0, 0};
  }
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 2;
  desc.colorAttachments = colours;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "lava.air");
  pass.SetPipeline(pipelines.render(liquids.air.p_march));
  pass.SetBindGroup(0, frame);
  for (const size_t i : order) {
    pass.SetBindGroup(1, liquids.bodies[i].group);
    pass.SetBindGroup(2, liquids.air.pools[i].march_group);
    draw_shown(liquids.scene, pass, rec, liquids.bodies[i].box, kAirVertices);
  }
  pass.End();
}

// Where a box stands on the screen (NDC): what of the frame its rays pass through. The whole of it
// when a corner is beside or behind the eye.
struct ScreenRect {
  double lo[2] = {-1e9, -1e9}, hi[2] = {1e9, 1e9};
};

ScreenRect screen_rect(const CameraMatrices& cam, const FrameView& view, const double lo[3],
                       const double hi[3]) {
  constexpr double kNearW = 0.05;  // m before the eye
  ScreenRect r{{1e9, 1e9}, {-1e9, -1e9}};
  for (int c = 0; c < 8; ++c) {
    float rel[4] = {0, 0, 0, 1}, clip[4];
    for (int k = 0; k < 3; ++k)
      rel[k] = static_cast<float>(((c >> k) & 1 ? hi[k] : lo[k]) - view.eye[k]);
    transform(cam.view_proj, rel, clip);
    if (clip[3] < kNearW) return {};
    for (int k = 0; k < 2; ++k) {
      const double at = static_cast<double>(clip[k]) / static_cast<double>(clip[3]);
      r.lo[k] = std::min(r.lo[k], at);
      r.hi[k] = std::max(r.hi[k], at);
    }
  }
  return r;
}

// The other bodies a ray through this lava's air can land on, to its uniform (its air leaves those
// rays alone): the ones that stand in the screen's part its air covers, let out by the most it can
// bend a ray. A level may hold far more bodies than that (a pool cut round what stands in it is a
// body a piece), and past kLiquidOthers the farthest are the ones let go.
void list_others(const Liquids& liquids, Liquids::Slot& slot, const FrameView& view,
                 const CameraMatrices& cam) {
  LiquidGpuBody& own = slot.staged;
  own.lava_tile[2] = 0;
  if (!slot.shown || !slot.seen || own.fx[1] <= 0) return;  // nothing bent, nothing asked
  const double lo[3] = {own.box[0], own.info[0], own.box[1]};
  const double hi[3] = {own.box[2], own.info[0] + kShimmerHeight, own.box[3]};
  ScreenRect air = screen_rect(cam, view, lo, hi);
  if (own.fume[3] > 0) {
    air = {};  // a stir's plume is hotter than the layer: no bound on its bend
  } else {
    // A ray's bend, rad, is at most the shimmer over its whole path in the layer, across and up;
    // on the screen that is the lens's scale times it, and more off the middle.
    const double path = std::hypot(hi[0] - lo[0], hi[2] - lo[2], kShimmerHeight);
    const double lens = std::max(std::abs(cam.proj.m[0]), std::abs(cam.proj.m[5]));
    const double out = 3 * lens * static_cast<double>(own.fx[1]) * path;
    for (int k = 0; k < 2; ++k) {
      air.lo[k] -= out;
      air.hi[k] += out;
    }
  }
  std::vector<std::pair<double, const LiquidGpuBody*>> near;
  for (const Liquids::Slot& other : liquids.bodies) {
    if (&other == &slot || !other.shown || !other.seen) continue;
    const float* b = other.staged.box;
    const double level = other.staged.info[0];
    const double from[3] = {b[0], level, b[1]}, to[3] = {b[2], level, b[3]};
    const ScreenRect r = screen_rect(cam, view, from, to);
    if (r.lo[0] > air.hi[0] || r.hi[0] < air.lo[0] || r.lo[1] > air.hi[1] || r.hi[1] < air.lo[1])
      continue;
    const double dx = view.eye[0] - std::clamp<double>(view.eye[0], b[0], b[2]);
    const double dz = view.eye[2] - std::clamp<double>(view.eye[2], b[1], b[3]);
    near.emplace_back(dx * dx + dz * dz, &other.staged);
  }
  const size_t n = std::min<size_t>(near.size(), kLiquidOthers);
  std::partial_sort(near.begin(), near.begin() + static_cast<std::ptrdiff_t>(n), near.end());
  for (size_t i = 0; i < n; ++i) {
    std::memcpy(own.others[i], near[i].second->box, sizeof own.others[i]);
    own.other_levels[i / 4][i % 4] = near[i].second->info[0];
  }
  own.lava_tile[2] = static_cast<float>(n);
}

}  // namespace

const LiquidLook* find_liquid_look(std::string_view name) {
  for (const Named& n : rows())
    if (n.name == name) return &n.look;
  return nullptr;
}

std::span<const std::string_view> liquid_look_names() { return names(); }

double adapt_for(const LiquidLook& look, double key) {
  if (look.kind == LiquidKind::slime) {
    const water::Rgb& g = look.slime.glow;
    return key * (0.2126 * g.r + 0.7152 * g.g + 0.0722 * g.b);
  }
  const LavaLook& l = look.lava;
  return key * water::glow_of(l.core + kKelvin, l.emissivity).luminance;
}

water::Rgb liquid_glow(const LiquidLook& look) {
  if (look.kind == LiquidKind::slime) return look.slime.glow;
  const LavaLook& l = look.lava;
  const water::Glow melt = water::glow_of(l.core + kKelvin, l.emissivity);
  const water::Glow skin = water::glow_of(l.crust_hot + kKelvin, l.emissivity);
  const double open = std::clamp(1 - l.cover, 0.0, 1.0);
  const double a = open * melt.luminance, b = (1 - open) * kCrustGlowShare * skin.luminance;
  return {a * melt.colour.r + b * skin.colour.r, a * melt.colour.g + b * skin.colour.g,
          a * melt.colour.b + b * skin.colour.b};
}

void liquid_lamps(const water::Body& body, const LiquidLook& look, std::vector<LocalLight>& out,
                  double cell_m) {
  const water::Rgb glow = liquid_glow(look);
  const double lum = 0.2126 * glow.r + 0.7152 * glow.g + 0.0722 * glow.b;
  const double w = body.box[2] - body.box[0], d = body.box[3] - body.box[1];
  if (lum <= 0 || !(w > 0) || !(d > 0)) return;
  // The grid: cells of `cell_m`, grown until there are no more than the most.
  int nx = std::max(1, static_cast<int>(std::ceil(w / cell_m)));
  int nz = std::max(1, static_cast<int>(std::ceil(d / cell_m)));
  while (nx * nz > kLiquidLampsMost) {
    if (nx >= nz) {
      --nx;
    } else {
      --nz;
    }
  }
  const double cw = w / nx, cd = d / nz, area = cw * cd;
  const double radius = std::sqrt(area / 3.14159265358979323846);
  LocalLight lamp;
  lamp.colour[0] = static_cast<float>(glow.r / lum);
  lamp.colour[1] = static_cast<float>(glow.g / lum);
  lamp.colour[2] = static_cast<float>(glow.b / lum);
  lamp.candela = static_cast<float>(lum * area * 0.5);
  lamp.radius_m = static_cast<float>(radius);
  // Out to where it lights a face at a tenth of a lux, past the cell's own reach, and no further
  // than a frame's lamps reach (kLiquidLampReach): a lake's glow on the cloud over it is the sky's.
  lamp.range_m = static_cast<float>(
      std::max(std::min(std::sqrt(lamp.candela / 0.1), kLiquidLampReach), 4 * radius));
  for (int i = 0; i < nx; ++i) {
    for (int k = 0; k < nz; ++k) {
      lamp.position[0] = body.box[0] + (i + 0.5) * cw;
      lamp.position[1] = body.level + radius;
      lamp.position[2] = body.box[1] + (k + 0.5) * cd;
      out.push_back(lamp);
    }
  }
}

void create_liquid(gpu::Device& device, gpu::PipelineSet& pipelines, Liquids& liquids,
                   const wgpu::BindGroupLayout& /*frame: liquids read only kFrameWater of it*/) {
  const wgpu::BindGroupLayout frame = frame_layout(device, kFrameWater);
  liquids.layout = make_layout(
      device, "liquid",
      {Slot::uniform, Slot::storage_read, Slot::texture, Slot::texture_raw, Slot::texture},
      wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  create_scene_copy(device, pipelines, liquids.scene, frame, "liquid.copy");
  {
    // The air over a lava: the box of hot air and gas over it, its far faces only (one fragment a
    // pixel; they are wound so the back-face cull keeps them, from outside and inside alike), no
    // depth test (the fragment clips its ray by the scene's depth copy), the motion kept, laid over
    // the picture premultiplied (the haze's bent pixel opaque, the gas alone over the melt).
    const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::liquid, "liquid");
    wgpu::BlendState over{};
    over.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::One,
                  wgpu::BlendFactor::OneMinusSrcAlpha};
    over.alpha = over.color;
    wgpu::ColorTargetState colours[2] = {};
    colours[0].format = kHdrFormat;
    colours[0].blend = &over;
    colours[1].format = kMotionFormat;
    colours[1].writeMask = wgpu::ColorWriteMask::None;
    wgpu::FragmentState fragment{};
    fragment.module = module;
    fragment.entryPoint = "fs_air";
    fragment.targetCount = 2;
    fragment.targets = colours;
    wgpu::DepthStencilState depth{};
    depth.format = kDepthFormat;
    depth.depthWriteEnabled = false;
    depth.depthCompare = wgpu::CompareFunction::Always;
    wgpu::RenderPipelineDescriptor desc{};
    desc.label = "liquid.air";
    desc.layout = make_pipeline_layout(device, "liquid.air", {frame, liquids.layout});
    desc.vertex.module = module;
    desc.vertex.entryPoint = "vs_shimmer";
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.primitive.cullMode = wgpu::CullMode::Back;
    desc.depthStencil = &depth;
    desc.fragment = &fragment;
    liquids.p_air = pipelines.add_render(device, desc);
  }
  create_lava(device, pipelines, liquids.lava, frame, liquids.layout);
  create_lava_air(device, pipelines, liquids.air, frame, liquids.layout);
  create_slime(device, pipelines, liquids, frame);
  liquids.indices = make_grid_indices(device, "liquid.indices", kLiquidGrid);
}

namespace {

std::array<double, 4> box_of(const LiquidGpuBody& b) {
  return {b.box[0], b.box[1], b.box[2], b.box[3]};
}

// Body `i`'s bindings, over the scene's copies as they are now (none before they are made).
void bind_body(gpu::Device& device, Liquids& liquids, size_t i) {
  Liquids::Slot& slot = liquids.bodies[i];
  if (!liquids.scene.colour_view) return;
  prepare_heat_cover(device, liquids.air, static_cast<int>(i), box_of(slot.staged));
  slot.group = make_group(device, "liquid", liquids.layout,
                          {slot.uniform, slot.ripples, liquids.scene.colour_view,
                           liquids.scene.depth_view, liquids.air.pools[i].heat.CreateView()});
}

}  // namespace

void create_liquid_targets(gpu::Device& device, Liquids& liquids, const FrameTargets& targets) {
  create_scene_copy_targets(device, liquids.scene, targets, "liquid.copy");
  create_lava_air_targets(device, liquids.air, targets, liquids.scene.depth_view);
  for (size_t i = 0; i < liquids.bodies.size(); ++i) bind_body(device, liquids, i);
}

int add_liquid_body(gpu::Device& device, Liquids& liquids, const water::Body& body,
                    const LiquidLook& look, double wind, double toward, double fetch) {
  Liquids::Slot slot;
  slot.uniform =
      make_buffer(device, "liquid.body", sizeof(LiquidGpuBody), wgpu::BufferUsage::Uniform);
  slot.ripples = make_buffer(device, "liquid.ripples", size_t{kLiquidRipples} * 32,
                             wgpu::BufferUsage::Storage);
  const int n = upload_ripples(device, slot, body, look, wind, toward, fetch);
  stage_body(slot, body, look, n);
  slot.lake = lake_of(device, liquids, look);
  liquids.bodies.push_back(std::move(slot));
  bind_body(device, liquids, liquids.bodies.size() - 1);
  return static_cast<int>(liquids.bodies.size()) - 1;
}

void set_liquid_body(gpu::Device& device, Liquids& liquids, int index, const water::Body& body,
                     const LiquidLook& look, double wind, double toward, double fetch) {
  Liquids::Slot& slot = liquids.bodies[static_cast<size_t>(index)];
  const int n = upload_ripples(device, slot, body, look, wind, toward, fetch);
  stage_body(slot, body, look, n);
  slot.lake = lake_of(device, liquids, look);
  if (liquids.air.pools.size() > static_cast<size_t>(index))
    liquids.air.pools[static_cast<size_t>(index)].heat_new =
        true;  // its cells may be as wide again
}

void prepare_liquid(gpu::Device& device, Liquids& liquids, const FrameView& view) {
  liquids.eye_under = -1;
  const double width = liquids.scene.colour ? liquids.scene.colour.GetWidth() : 1;
  const double height = liquids.scene.colour ? liquids.scene.colour.GetHeight() : 1;
  const CameraMatrices cam = camera_matrices(view, width / height);
  std::vector<LavaPool> pools;
  std::vector<Liquids::Slot*> pooled;
  for (Liquids::Slot& slot : liquids.bodies) {
    const LiquidGpuBody& b = slot.staged;
    slot.shown = !slot.hidden && view.eye[1] > b.info[0];
    const bool inside = view.eye[0] > b.box[0] && view.eye[0] < b.box[2] &&
                        view.eye[2] > b.box[1] && view.eye[2] < b.box[3] &&
                        view.eye[1] > slot.floor;
    // On the screen or not: its box with the air drawn over it and a
    // margin for its ripples and what wades and plunges in it.
    constexpr double kReach = 3;
    const double lo[3] = {b.box[0] - kReach, b.info[0] - kReach, b.box[1] - kReach};
    const double hi[3] = {b.box[2] + kReach, b.info[0] + kReach + kShimmerHeight,
                          b.box[3] + kReach};
    slot.seen = box_in_view(cam, view.eye, lo, hi);
    slot.away = std::hypot(std::max({b.box[0] - view.eye[0], 0.0, view.eye[0] - b.box[2]}),
                           std::max({b.box[1] - view.eye[2], 0.0, view.eye[2] - b.box[3]}));
    if (!slot.hidden && !slot.shown && inside && liquids.eye_under < 0)
      liquids.eye_under = static_cast<int>(&slot - liquids.bodies.data());
    slot.staged.fx[0] = liquids.reflections ? 1.0f : 0.0f;
    slot.staged.fx[1] = liquids.shimmer ? slot.shimmer : 0.0f;
    // A lava's own smoke is marched (render/lava_air.hpp); its box here holds its haze and stirs.
    slot.staged.fume[0] = liquids.fumes && slot.lake < 0 ? slot.fume_density : 0.0f;
    slot.staged.fume_light[3] = liquids.fumes ? 1.0f : 0.0f;
    slot.staged.fx[3] = static_cast<float>(liquids.under_reach);
    if (slot.lake >= 0) {
      const std::array<double, 2> tile = lava_offset(slot.place, b.flow[0], b.flow[1], view.time_s);
      put(slot.staged.lava_tile, tile[0], tile[1], 0, 0);
      slot.blobs = 0;
      const bool round = liquids.eye_under == static_cast<int>(&slot - liquids.bodies.data());
      if ((slot.shown && slot.seen) || round) {
        const bool cover = b.cover_info[2] > 0;
        pools.push_back({.lake = slot.lake,
                         .box = {b.box[0], b.box[1], b.box[2], b.box[3]},
                         .level = b.info[0],
                         .offset = tile,
                         .cover = cover ? &b.cover[0][0] : nullptr,
                         .cover_x = static_cast<int>(b.cover_info[0]),
                         .cover_z = static_cast<int>(b.cover_info[1])});
        pooled.push_back(&slot);
      }
    }
  }
  prepare_slime(device, liquids, view);
  for (size_t i = 0; i < liquids.bodies.size(); ++i) {
    Liquids::Slot& slot = liquids.bodies[i];
    if (slot.lake >= 0) {
      list_others(liquids, slot, view, cam);
      if (prepare_heat_cover(device, liquids.air, static_cast<int>(i), box_of(slot.staged)))
        bind_body(device, liquids, i);
    }
    device.queue.WriteBuffer(slot.uniform, 0, &slot.staged, sizeof slot.staged);
  }
  for (size_t i = 0; i < pools.size(); ++i) {
    const auto at = static_cast<size_t>(pooled[i] - liquids.bodies.data());
    if (at >= liquids.air.pools.size() || liquids.air.pools[at].tops_x <= 0) continue;
    const LavaAir::Pool& over = liquids.air.pools[at];
    pools[i].tops = over.tops.data();
    pools[i].tops_x = over.tops_x;
    pools[i].tops_z = over.tops_z;
  }
  prepare_lava(device, liquids.lava, view, pools);
  for (size_t i = 0; i < pools.size(); ++i) {
    pooled[i]->first_blob = pools[i].first;
    pooled[i]->blobs = pools[i].blobs;
  }
  prepare_air(device, liquids);
  // Round everything that reads the scene's copies: each surface as far as its ripples, domes and
  // swell stand from its level, and the air over it.
  std::vector<ViewBox> boxes;
  for (Liquids::Slot& slot : liquids.bodies) {
    if (!slot.shown || !slot.seen) continue;
    const LiquidGpuBody& b = slot.staged;
    slot.box = boxes.size();
    const double up = air_marched(liquids, slot) ? kAirTop + 0.05
                      : air_drawn(b)             ? kShimmerHeight + 0.05
                                                 : 1;
    boxes.push_back({{b.box[0] - 0.05, b.info[0] - 1, b.box[1] - 0.05},
                     {b.box[2] + 0.05, b.info[0] + up, b.box[3] + 0.05},
                     kAirVertices});
  }
  stage_scene_copy(device, liquids.scene, boxes, view.eye, liquids.eye_under >= 0);
}

void set_liquid_light(Liquids& liquids, int index, const PoolGpu& light) {
  liquids.bodies[static_cast<size_t>(index)].staged.pool = light;
}

void set_liquid_cover(Liquids& liquids, int index, const LiquidCover& cover) {
  LiquidGpuBody& b = liquids.bodies[static_cast<size_t>(index)].staged;
  std::memset(b.cover, 0, sizeof b.cover);
  const bool set = cover.nx > 0 && cover.nz > 0 && cover.nx <= kLiquidCoverSide &&
                   cover.nz <= kLiquidCoverSide &&
                   cover.open.size() == static_cast<size_t>(cover.nx) * cover.nz;
  put(b.cover_info, set ? cover.nx : 0, set ? cover.nz : 0, set ? 1 : 0, 0);
  std::vector<uint8_t> tops(set ? cover.open.size() : 0);
  for (size_t i = 0; i < tops.size(); ++i) tops[i] = cover.open[i] != 0 ? kAirOpen : 0;
  set_air_tops(liquids.air, index, cover.nx, cover.nz, tops);
  if (!set) return;
  for (size_t i = 0; i < cover.open.size(); ++i)
    if (cover.open[i] != 0) b.cover[i / 128][(i / 32) % 4] |= 1u << (i % 32);
}

int liquid_body_at(const Liquids& liquids, double x, double y, double z, double reach) {
  for (size_t i = 0; i < liquids.bodies.size(); ++i) {
    const LiquidGpuBody& b = liquids.bodies[i].staged;
    if (x > b.box[0] && x < b.box[2] && z > b.box[1] && z < b.box[3] &&
        std::abs(y - b.info[0]) < reach)
      return static_cast<int>(i);
  }
  return -1;
}

void set_liquid_stirs(Liquids& liquids, std::span<const LiquidStir> stirs) {
  for (Liquids::Slot& slot : liquids.bodies) slot.staged.fume[3] = 0;
  for (const LiquidStir& st : stirs) {
    if (st.heat <= 0 && st.smoke <= 0) continue;
    const int at = liquid_body_at(liquids, st.x, st.y, st.z);
    if (at < 0) continue;
    LiquidGpuBody& b = liquids.bodies[static_cast<size_t>(at)].staged;
    const auto strength = [](const float* s, const float* m) { return s[3] + m[0]; };
    int k = static_cast<int>(b.fume[3]);
    if (k == kLiquidStirs) {  // full: the weakest gives way if this one is stronger
      int weakest = 0;
      for (int i = 1; i < kLiquidStirs; ++i)
        if (strength(b.stirs[i], b.stir_smoke[i]) <
            strength(b.stirs[weakest], b.stir_smoke[weakest]))
          weakest = i;
      if (st.heat + st.smoke <= strength(b.stirs[weakest], b.stir_smoke[weakest])) continue;
      k = weakest;
    } else {
      b.fume[3] = static_cast<float>(k + 1);
    }
    put(b.stirs[k], st.x, st.z, std::max(st.radius_m, 0.05), st.heat);
    put(b.stir_smoke[k], st.smoke, 0, 0, 0);
  }
}

void break_liquid_crust(Liquids& liquids, int index, double x, double z, double radius, double) {
  touch_lava_body(liquids, index, {.x = x, .z = z, .radius = radius, .hit = true});
}

void touch_lava_body(Liquids& liquids, int index, water::LavaTouch touch) {
  Liquids::Slot& slot = liquids.bodies[static_cast<size_t>(index)];
  if (slot.lake < 0) return;
  Lava::Lake& lake = liquids.lava.lakes[static_cast<size_t>(slot.lake)];
  touch.x = water::tile_wrap(touch.x + slot.staged.lava_tile[0]);
  touch.z = water::tile_wrap(touch.z + slot.staged.lava_tile[1]);
  (touch.hit ? lake.hits : lake.wades).push_back(touch);
}

double lava_lamp_level(const Liquids& liquids, int index, double x, double z, double radius) {
  const Liquids::Slot& slot = liquids.bodies[static_cast<size_t>(index)];
  if (slot.lake < 0) return 1;
  return water::lava_level(liquids.lava.lakes[static_cast<size_t>(slot.lake)].lake,
                           x + slot.staged.lava_tile[0], z + slot.staged.lava_tile[1], radius);
}

std::vector<water::LavaPlace> lava_places(const Liquids& liquids, int lake) {
  std::vector<water::LavaPlace> places;
  for (const Liquids::Slot& slot : liquids.bodies) {
    if (slot.lake != lake || slot.hidden) continue;
    const LiquidGpuBody& b = slot.staged;
    places.push_back({.box = {b.box[0], b.box[1], b.box[2], b.box[3]},
                      .level = b.info[0],
                      .floor = slot.floor,
                      .offset = {b.lava_tile[0], b.lava_tile[1]}});
  }
  return places;
}

void encode_liquid(const Liquids& liquids, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                   wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                   const FrameGroup& frame) {
  const bool drawn = liquids.eye_under >= 0 ||
                     std::any_of(liquids.bodies.begin(), liquids.bodies.end(),
                                 [](const Liquids::Slot& s) { return s.shown && s.seen; });
  if (!drawn) {
    rec.idle(encoder, "lava.maps");
    rec.idle(encoder, "liquid.field");
    warm_scene_copy(liquids.scene, pipelines, rec, encoder, targets, frame.water, "liquid.copy");
    rec.idle(encoder, "lava.air");
    rec.idle(encoder, "liquid");
    return;
  }
  std::vector<size_t> smoky;
  for (size_t i = 0; i < liquids.bodies.size(); ++i)
    if (air_marched(liquids, liquids.bodies[i])) smoky.push_back(i);
  std::sort(smoky.begin(), smoky.end(),
            [&](size_t a, size_t b) { return liquids.bodies[a].away > liquids.bodies[b].away; });
  if (smoky.empty()) {
    encode_lava_maps(liquids.lava, pipelines, rec, encoder);
  } else {
    encode_lava_maps(liquids.lava, pipelines, rec, encoder, [&](wgpu::ComputePassEncoder& pass) {
      encode_air_maps(liquids.air, liquids.lava, pipelines, pass, rec);
    });
  }
  encode_slime_field(liquids, pipelines, rec, encoder);
  encode_scene_copy(liquids.scene, pipelines, rec, encoder, targets, frame.water, "liquid.copy");
  if (smoky.empty()) {
    rec.idle(encoder, "lava.air");
  } else {
    encode_air(liquids, pipelines, rec, encoder, frame.water, smoky);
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
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "liquid");
  pass.SetBindGroup(0, frame.water);
  // Body `i`'s pipeline by its kind, its own group, and what its kind reads: its lake or its field.
  const auto bind = [&](size_t i, uint32_t lava, uint32_t slime) {
    const Liquids::Slot& slot = liquids.bodies[i];
    const bool lake = slot.lake >= 0;
    pass.SetPipeline(pipelines.render(lake ? lava : slime));
    pass.SetBindGroup(1, slot.group);
    pass.SetBindGroup(
        2, lake ? lava_group(liquids.lava, slot.lake) : slime_read(liquids, static_cast<int>(i)));
  };
  for (size_t i = 0; i < liquids.bodies.size(); ++i) {
    const Liquids::Slot& slot = liquids.bodies[i];
    if (!slot.shown || !slot.seen) continue;
    const bool lava = slot.lake >= 0;
    const uint32_t side = lava ? kLavaGrid : kLiquidGrid;
    bind(i, liquids.lava.p_draw, liquids.slime.p_draw);
    pass.SetIndexBuffer(lava ? liquids.lava.indices : liquids.indices, wgpu::IndexFormat::Uint32);
    pass.DrawIndexed(side * side * 6);
    ++rec.current().draws;
  }
  // Lava's bubbles and drops, solid over the surfaces.
  for (size_t i = 0; i < liquids.bodies.size(); ++i) {
    const Liquids::Slot& slot = liquids.bodies[i];
    if (!slot.shown || !slot.seen || slot.blobs == 0) continue;
    bind(i, liquids.lava.p_blob, liquids.lava.p_blob);
    pass.Draw(kLavaBlobVertices, slot.blobs, 0, slot.first_blob);
    ++rec.current().draws;
  }
  // The air over each body with any (the heat haze over lava, the gas, a stir's plume): the scene
  // across it seen again through the bent rays, the gas over that, in one box. Then the view from
  // under a body, over it all. Both read the copy, never the targets, so they draw on in the
  // surfaces' pass: another pass would only load and store the same three targets again.
  for (size_t k = 0; k < liquids.bodies.size(); ++k) {
    const Liquids::Slot& slot = liquids.bodies[k];
    if (!slot.shown || !slot.seen || !air_drawn(slot.staged)) continue;
    bind(k, liquids.p_air, liquids.slime.p_air);
    for (int i = 0; i < std::max(liquids.air_draws, 1); ++i) {
      draw_shown(liquids.scene, pass, rec, slot.box, kAirVertices);
    }
  }
  if (!smoky.empty()) {
    pass.SetPipeline(pipelines.render(liquids.air.p_up));
    pass.SetBindGroup(1, liquids.air.up_group);
    pass.Draw(3);
    pass.SetPipeline(pipelines.render(liquids.air.p_ember));
    for (const size_t i : smoky) {
      pass.SetBindGroup(1, liquids.bodies[i].group);
      pass.SetBindGroup(2, liquids.air.pools[i].march_group);
      pass.Draw(kEmberVertices, kEmbers);
    }
    rec.current().draws += static_cast<uint32_t>(1 + smoky.size());
  }
  if (liquids.eye_under >= 0) {
    bind(static_cast<size_t>(liquids.eye_under), liquids.lava.p_under, liquids.slime.p_under);
    pass.Draw(3);
    ++rec.current().draws;
  }
  pass.End();
}

}  // namespace ge::render
