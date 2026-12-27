// The living-light stage's uploads and its frame.
//
// ge:summary Defines the living-light stage: skins and bumps uploaded, the frame drawn, read back
// ge:keywords lab relight stage skin bump normal-from-brightness mips draw_stage
// ge:skill render labs
#include "gpu_relight_stage.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>

#include "assets/image.hpp"
#include "core/libm/libm.hpp"
#include "lab/labs/gpu_relight_world.wgsl.hpp"
#include "relight/pool.hpp"
#include "render/pool_light.hpp"
#include "water/liquids.hpp"
#include "water/world.hpp"
#include "wind/field.hpp"

namespace ge::lab::relight_stage {

namespace gr = ge::render;
using gr::Slot;
using relight_scene::Stuff;
using relight_scene::Texture;
using relight_scene::World;

namespace {

struct Vertex {
  float at[3], normal[3], tangent[3], bitangent[3], uv[2], light_uv[2], cell[2];
  int32_t box[4];
};
static_assert(sizeof(Vertex) == 88);

struct LabBlock {
  uint32_t mode;
  float bump, bright, open_sky;
};
struct SkinBlock {
  uint32_t stuff;
  float rough, spec, spare;
  float mean[4];
};

// A texture and its mips; `linear` averages the values as they are (a bump).
wgpu::TextureView upload(gpu::Device& d, const char* label, std::vector<uint8_t> px, uint32_t w,
                         uint32_t h, bool srgb) {
  uint32_t mips = 1;
  while ((std::max(w, h) >> mips) > 0) mips++;
  wgpu::Texture t =
      gr::make_texture(d, label, w, h, 1,
                       srgb ? wgpu::TextureFormat::RGBA8UnormSrgb : wgpu::TextureFormat::RGBA8Unorm,
                       wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst, mips);
  for (uint32_t m = 0; m < mips; m++) {
    wgpu::TexelCopyTextureInfo dst{};
    dst.texture = t;
    dst.mipLevel = m;
    wgpu::TexelCopyBufferLayout lay{};
    lay.bytesPerRow = w * 4;
    lay.rowsPerImage = h;
    const wgpu::Extent3D size{w, h, 1};
    d.queue.WriteTexture(&dst, px.data(), px.size(), &lay, &size);
    const uint32_t nw = std::max(w / 2, 1u), nh = std::max(h / 2, 1u);
    std::vector<uint8_t> next(size_t{nw} * nh * 4);
    for (uint32_t y = 0; y < nh; y++)
      for (uint32_t x = 0; x < nw; x++)
        for (uint32_t c = 0; c < 4; c++) {
          const uint32_t x1 = std::min(x * 2 + 1, w - 1), y1 = std::min(y * 2 + 1, h - 1);
          const uint32_t sum = px[(size_t{y * 2 % h} * w + x * 2 % w) * 4 + c] +
                               px[(size_t{y * 2 % h} * w + x1) * 4 + c] +
                               px[(size_t{y1} * w + x * 2 % w) * 4 + c] +
                               px[(size_t{y1} * w + x1) * 4 + c];
          next[(size_t{y} * nw + x) * 4 + c] = static_cast<uint8_t>((sum + 2) / 4);
        }
    px.swap(next);
    w = nw;
    h = nh;
  }
  return t.CreateView();
}

// A bump off a painted texture's brightness: slopes in rg, the brightness itself in a, twice the
// texture's size so the slopes run smoothly between its texels.
std::vector<uint8_t> bump_of(const Texture& t) {
  const uint32_t w = t.width, h = t.height;
  std::vector<double> lum(size_t{w} * h);
  for (size_t i = 0; i < lum.size(); i++)
    lum[i] = (0.3 * t.rgba[i * 4] + 0.59 * t.rgba[i * 4 + 1] + 0.11 * t.rgba[i * 4 + 2]) / 255;
  auto at = [&](double x, double y) {  // smooth between texels, wrapping
    const double fx = std::floor(x), fy = std::floor(y);
    double u = x - fx, v = y - fy;
    u = u * u * (3 - 2 * u);
    v = v * v * (3 - 2 * v);
    auto tx = [&](double a, double b) {
      const auto xi = static_cast<uint32_t>(static_cast<int64_t>(a) + int64_t{w} * 8) % w;
      const auto yi = static_cast<uint32_t>(static_cast<int64_t>(b) + int64_t{h} * 8) % h;
      return lum[size_t{yi} * w + xi];
    };
    return (tx(fx, fy) * (1 - u) + tx(fx + 1, fy) * u) * (1 - v) +
           (tx(fx, fy + 1) * (1 - u) + tx(fx + 1, fy + 1) * u) * v;
  };
  std::vector<uint8_t> out(size_t{w} * h * 16);
  for (uint32_t y = 0; y < h * 2; y++) {
    for (uint32_t x = 0; x < w * 2; x++) {
      const double px = (x + 0.5) / 2 - 0.5, py = (y + 0.5) / 2 - 0.5;
      const double sx = (at(px - 1, py) - at(px + 1, py)) * 1.6;
      const double sy = (at(px, py - 1) - at(px, py + 1)) * 1.6;
      uint8_t* o = &out[(size_t{y} * w * 2 + x) * 4];
      o[0] = static_cast<uint8_t>(std::lround(std::clamp(sx * 0.5 + 0.5, 0.0, 1.0) * 255));
      o[1] = static_cast<uint8_t>(std::lround(std::clamp(sy * 0.5 + 0.5, 0.0, 1.0) * 255));
      o[2] = 128;
      o[3] = static_cast<uint8_t>(std::lround(std::clamp(at(px, py), 0.0, 1.0) * 255));
    }
  }
  return out;
}

// The world's triangles by material, each corner with its place on its sheet.
std::vector<std::vector<Vertex>> corners_of(const World& w, const relight::Field& field) {
  std::vector<std::vector<Vertex>> out(w.textures.size());
  for (uint32_t t = 0; t < w.scene.triangles(); t++) {
    const gr::RelightSheet sheet = gr::relight_sheet(field, t);
    Vertex v[3]{};
    double e1[3], e2[3], n[3];
    for (size_t c = 0; c < 3; c++) {
      const float* p = &w.scene.positions[size_t{w.scene.indices[size_t{t} * 3 + c]} * 3];
      for (size_t k = 0; k < 3; k++) {
        v[c].at[k] = p[k];
        v[c].cell[0] += p[k] * sheet.u[k];
        v[c].cell[1] += p[k] * sheet.v[k];
      }
      v[c].uv[0] = w.uv[size_t{t} * 6 + c * 2];
      v[c].uv[1] = w.uv[size_t{t} * 6 + c * 2 + 1];
      if (!w.light_uv.empty() && w.light_uv[size_t{t} * 6] >= 0) {
        v[c].light_uv[0] = w.light_uv[size_t{t} * 6 + c * 2] / static_cast<float>(w.light_width);
        v[c].light_uv[1] =
            w.light_uv[size_t{t} * 6 + c * 2 + 1] / static_cast<float>(w.light_height);
      }
      std::copy(std::begin(sheet.box), std::end(sheet.box), v[c].box);
    }
    for (int k = 0; k < 3; k++) {
      e1[k] = v[1].at[k] - v[0].at[k];
      e2[k] = v[2].at[k] - v[0].at[k];
    }
    n[0] = e1[1] * e2[2] - e1[2] * e2[1];
    n[1] = e1[2] * e2[0] - e1[0] * e2[2];
    n[2] = e1[0] * e2[1] - e1[1] * e2[0];
    const double nl = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    // The ways the texture's u and v run over the face.
    const double u1 = v[1].uv[0] - v[0].uv[0], v1 = v[1].uv[1] - v[0].uv[1];
    const double u2 = v[2].uv[0] - v[0].uv[0], v2 = v[2].uv[1] - v[0].uv[1];
    const double det = u1 * v2 - u2 * v1;
    double tu[3] = {0, 0, 0}, tv[3] = {0, 0, 0}, lu = 0, lv = 0;
    for (int k = 0; k < 3; k++) {
      if (std::fabs(det) > 1e-12) {
        tu[k] = (e1[k] * v2 - e2[k] * v1) / det;
        tv[k] = (e2[k] * u1 - e1[k] * u2) / det;
      }
      lu += tu[k] * tu[k];
      lv += tv[k] * tv[k];
    }
    for (Vertex& c : v) {
      for (int k = 0; k < 3; k++) {
        c.normal[k] = static_cast<float>(n[k] / std::max(nl, 1e-12));
        c.tangent[k] = static_cast<float>(tu[k] / std::sqrt(std::max(lu, 1e-12)));
        c.bitangent[k] = static_cast<float>(tv[k] / std::sqrt(std::max(lv, 1e-12)));
      }
      out[w.scene.tri_material[t]].push_back(c);
    }
  }
  return out;
}

wgpu::TextureView old_light(gpu::Device& d, const World& w) {
  const uint32_t lw = std::max(w.light_width, 1u), lh = std::max(w.light_height, 1u);
  std::vector<uint16_t> px(size_t{lw} * lh * 4, gr::float_to_half(0.5f));
  for (size_t i = 0; i < w.light.size() / 3; i++)
    for (size_t k = 0; k < 3; k++) px[i * 4 + k] = gr::float_to_half(w.light[i * 3 + k]);
  wgpu::Texture t =
      gr::make_texture(d, "relight-lab.old", lw, lh, 1, wgpu::TextureFormat::RGBA16Float,
                       wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst);
  wgpu::TexelCopyTextureInfo dst{};
  dst.texture = t;
  wgpu::TexelCopyBufferLayout lay{};
  lay.bytesPerRow = lw * 8;
  lay.rowsPerImage = lh;
  const wgpu::Extent3D size{lw, lh, 1};
  d.queue.WriteTexture(&dst, px.data(), px.size() * 2, &lay, &size);
  return t.CreateView();
}

void add_world_pipeline(gpu::Device& d, Stage& s) {
  const wgpu::ShaderModule module =
      gpu::create_shader(d, ge::wgsl::gpu_relight_world, "gpu_relight_world");
  std::array<wgpu::VertexAttribute, 8> at{};
  const wgpu::VertexFormat f3 = wgpu::VertexFormat::Float32x3, f2 = wgpu::VertexFormat::Float32x2;
  const std::array<wgpu::VertexFormat, 8> formats = {f3, f3, f3, f3,
                                                     f2, f2, f2, wgpu::VertexFormat::Sint32x4};
  const std::array<uint64_t, 8> offsets = {0, 12, 24, 36, 48, 56, 64, 72};
  for (uint32_t i = 0; i < at.size(); i++) {
    at[i].format = formats[i];
    at[i].offset = offsets[i];
    at[i].shaderLocation = i;
  }
  wgpu::VertexBufferLayout vb{};
  vb.arrayStride = sizeof(Vertex);
  vb.stepMode = wgpu::VertexStepMode::Vertex;
  vb.attributeCount = at.size();
  vb.attributes = at.data();
  wgpu::ColorTargetState colours[2]{};
  colours[0].format = gr::kHdrFormat;
  colours[1].format = gr::kMotionFormat;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_main";
  fragment.targetCount = 2;
  fragment.targets = colours;
  wgpu::DepthStencilState depth{};
  depth.format = gr::kDepthFormat;
  depth.depthWriteEnabled = true;
  depth.depthCompare = wgpu::CompareFunction::Greater;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "relight-lab.world";
  desc.layout = gr::make_pipeline_layout(
      d, "relight-lab.world",
      {gr::frame_layout(d, gr::kFrameWalls), s.lab_layout, s.skin_layout, s.relight.layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.vertex.bufferCount = 1;
  desc.vertex.buffers = &vb;
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.primitive.cullMode = wgpu::CullMode::None;
  desc.depthStencil = &depth;
  desc.fragment = &fragment;
  s.p_world = s.pipelines.add_render(d, desc);
  // The sky faces' depth, before the world: no light and no lab group (it holds the texture drawn).
  fragment.entryPoint = "fs_sky";
  fragment.targetCount = 0;
  fragment.targets = nullptr;
  desc.label = "relight-lab.sky-faces";
  desc.layout = gr::make_pipeline_layout(d, "relight-lab.sky-faces", {s.frame_layout});
  s.p_sky_faces = s.pipelines.add_render(d, desc);
}

}  // namespace

void set_stage_field(gpu::Device& d, Stage& s, const World& w, const relight::Field& field) {
  gr::set_relight_field(d, s.relight, field, w.scene.lights);
  if (s.foggy) gr::set_living_fog_air(d, s.living_fog, &s.relight, s.air);
}

namespace {

struct Ball {
  double at[3], size[3];
};

// A ball as rings of quads, its middle and half sizes in the model's frame.
void add_ball(render::MorphModel& m, const Ball& b) {
  constexpr int kAround = 20, kUp = 12;
  const auto first = static_cast<uint32_t>(m.uv.size() / 2);
  for (int j = 0; j <= kUp; j++) {
    for (int i = 0; i <= kAround; i++) {
      const double a = i * 6.283185307179586 / kAround,
                   e = (j / double{kUp} - 0.5) * 3.141592653589793;
      const double way[3] = {core::libm::cos(e) * core::libm::sin(a), core::libm::sin(e),
                             core::libm::cos(e) * core::libm::cos(a)};
      double n[3], len = 0;
      for (int k = 0; k < 3; k++) {
        m.positions[0].push_back(static_cast<float>(b.at[k] + way[k] * b.size[k]));
        n[k] = way[k] / b.size[k];
        len += n[k] * n[k];
      }
      for (const double k : n) m.normals[0].push_back(static_cast<float>(k / std::sqrt(len)));
      m.uv.push_back(static_cast<float>(i) / kAround);
      m.uv.push_back(static_cast<float>(j) / kUp);
    }
  }
  for (uint32_t j = 0; j < kUp; j++) {
    for (uint32_t i = 0; i < kAround; i++) {
      const uint32_t p = first + j * (kAround + 1) + i, q = p + kAround + 1;
      for (const uint32_t k : {p, p + 1, q + 1, p, q + 1, q}) m.indices.push_back(k);
    }
  }
}

double now_ms() {
  using Clock = std::chrono::steady_clock;
  return std::chrono::duration<double, std::milli>(Clock::now().time_since_epoch()).count();
}

// Each pool's body and the grid of light on it.
void lay_pools(gpu::Device& d, Stage& s, const World& w, const relight::Field& field) {
  gr::create_liquid_targets(d, s.liquids, s.targets);
  gr::create_water_targets(d, s.water, s.targets);
  for (Pool& p : s.pools) {
    water::World world{wind::Field{}};
    water::Hull h;
    h.planes = {{0, 1, 0, p.level},    {0, -1, 0, 0},       {1, 0, 0, p.box[2]},
                {-1, 0, 0, -p.box[0]}, {0, 0, 1, p.box[3]}, {0, 0, -1, -p.box[1]}};
    const std::vector<water::Hull> hulls{h};
    water::add_volume(world, hulls, p.liquid.empty() ? water::Stuff{} : water::liquid(p.liquid));
    water::Body& b = world.bodies[0];
    b.level = p.level;
    std::copy_n(p.box, 4, b.box);
    water::lay_waves(world, 0, 8);
    relight::PoolSpec spec;
    std::copy_n(p.box, 4, spec.box);
    spec.level = p.level;
    const double t0 = now_ms();
    p.light = relight::build_pool(field, w.scene, s.tree, spec);
    p.ms_build = now_ms() - t0;
    if (p.liquid.empty()) {
      gr::WaterDraw draw;
      draw.open_sky = 0;
      draw.stir = 0.01;
      p.body = gr::add_water_body(d, s.water, b, draw);
    } else {
      gr::LiquidLook look = *gr::find_liquid_look(p.liquid);
      look.open_sky = 0;
      p.body = gr::add_liquid_body(d, s.liquids, b, look, 0, 0, 8);
    }
  }
}

// The picture's pool lit for the frame; the others put away.
void prepare_pools(gpu::Device& d, Stage& s, const World& w, const Shot& shot,
                   std::span<const float> levels, const gr::FrameView& view) {
  for (size_t i = 0; i < s.pools.size(); i++) {
    Pool& p = s.pools[i];
    const bool drawn = shot.pool == static_cast<int>(i);
    const auto body = static_cast<size_t>(p.body);
    (p.liquid.empty() ? s.water.bodies[body].hidden : s.liquids.bodies[body].hidden) = !drawn;
    if (!drawn) continue;
    std::vector<float> light;
    const double t0 = now_ms();
    relight::light_pool(p.light, levels, shot.guests, w.scene, &s.tree, light, shot.dome);
    p.ms_light = now_ms() - t0;
    if (!shot.pool_living) {
      // What a game without the grid has to give: the pool's mean, grey.
      double sum = 0;
      for (size_t k = 0; k + 2 < light.size(); k += 3)
        sum += 0.2126 * light[k] + 0.7152 * light[k + 1] + 0.0722 * light[k + 2];
      std::fill(light.begin(), light.end(),
                static_cast<float>(sum * 3 / static_cast<double>(light.size())));
    }
    const gr::PoolGpu shown = gr::show_pool(p.light, light, shot.bright, shot.dark);
    if (p.liquid.empty()) {
      gr::set_water_light(s.water, p.body, shown);
    } else {
      gr::set_liquid_light(s.liquids, p.body, shown);
    }
  }
  gr::prepare_liquid(d, s.liquids, view);
  gr::prepare_water(d, s.water, view);
}

}  // namespace

render::MorphModel stand_in() {
  render::MorphModel m;
  m.positions.resize(1);
  m.normals.resize(1);
  const Ball parts[] = {
      {{0, 1.62, 0}, {0.13, 0.17, 0.14}},    {{0, 1.15, 0}, {0.24, 0.36, 0.17}},
      {{-0.12, 0.42, 0}, {0.1, 0.44, 0.11}}, {{0.12, 0.42, 0}, {0.1, 0.44, 0.11}},
      {{-0.33, 1.1, 0}, {0.08, 0.36, 0.09}}, {{0.2, 1.3, 0.34}, {0.07, 0.07, 0.36}}};
  for (const Ball& b : parts) add_ball(m, b);
  m.skin.width = m.skin.height = 4;
  for (int i = 0; i < 16; i++) m.skin.rgba.insert(m.skin.rgba.end(), {172, 166, 156, 255});
  m.skin.marks.assign(16, 0);
  return m;
}

render::MorphModel in_metal() {
  render::MorphModel m = stand_in();
  auto& s = m.skin.surface;
  s.width = s.height = 4;
  for (int i = 0; i < 16; i++) s.rgba.insert(s.rgba.end(), {255, 90, 255, 255});
  return m;
}

bool create_stage(gpu::Device& d, Stage& s, const World& w, const relight::Field& field,
                  uint32_t width, uint32_t height, std::vector<gr::MorphModel> models) {
  s.targets = gr::create_targets(d, "relight-lab", width, height);
  s.uniforms = gr::make_buffer(d, "relight-lab.uniforms", sizeof(gr::FrameUniforms),
                               wgpu::BufferUsage::Uniform);
  s.frame_layout = gr::frame_layout(d);
  gr::create_sky(d, s.pipelines, s.sky, s.uniforms, s.frame_layout);
  gr::create_bloom_pipelines(d, s.pipelines, s.bloom, {.levels = 6, .strength = 0.05});
  gr::PostSettings post;
  post.bloom = 0.05;
  post.toe = false;
  gr::create_post(d, s.pipelines, s.post, s.frame_layout, wgpu::TextureFormat::RGBA8Unorm, post);
  s.lab_layout =
      gr::make_layout(d, "relight-lab", {Slot::uniform, Slot::texture, Slot::sampler, Slot::depth},
                      wgpu::ShaderStage::Fragment);
  s.skin_layout = gr::make_layout(d, "relight-lab.skin",
                                  {Slot::uniform, Slot::texture, Slot::texture, Slot::sampler},
                                  wgpu::ShaderStage::Fragment);
  gr::create_trace_scene(d, s.trace, gr::build_trace(w.scene.positions, w.scene.indices));
  gr::create_relight(d, s.pipelines, s.relight, s.trace.layout);
  add_world_pipeline(d, s);
  if (s.foggy) {
    gr::FogSettings fog;
    fog.slices = 2;  // no fog in areas here
    fog.air_slices = 32;
    gr::create_fog(d, s.pipelines, s.fog, s.frame_layout, nullptr, fog);
    gr::create_living_fog(d, s.pipelines, s.living_fog, s.fog, s.trace.layout);
  }
  if (s.clouded) gr::create_clouds(d, s.pipelines, s.clouds, s.frame_layout);
  s.models = std::move(models);
  gr::TintRamps ramps;
  const float cloth[3] = {0.35f, 0.3f, 0.2f};
  gr::ramp_from(ramps, cloth);
  if (!s.models.empty()) {
    if (!gr::create_morph(d, s.pipelines, s.morph, s.frame_layout, s.models, ramps)) return false;
    gr::create_morph_living(d, s.pipelines, s.living, s.morph, s.frame_layout, s.relight);
  }
  if (!s.weapons.empty() &&
      !gr::create_viewmodel(d, s.pipelines, s.held, s.frame_layout, s.weapons))
    return false;
  s.tree = bake::build_bvh(w.scene);
  if (!s.pools.empty()) {
    gr::create_liquid(d, s.pipelines, s.liquids, s.frame_layout);
    gr::create_water(d, s.pipelines, s.water, s.frame_layout);
  }
  if (!s.pipelines.finish(d)) return false;
  if (s.clouded) gr::bind_cloud_targets(d, s.clouds, s.targets);
  gpu::end_load(d);
  if (!s.pools.empty()) lay_pools(d, s, w, field);
  set_stage_field(d, s, w, field);
  s.frame = gr::frame_group(d, s.frame_layout, s.uniforms, s.sky, nullptr,
                            s.foggy ? s.fog.volume_view : nullptr);
  const wgpu::TextureView inputs[2] = {s.targets.hdr_view, s.targets.hdr_view};
  gr::create_bloom_targets(d, s.bloom, width, height, inputs);
  s.post_group = gr::post_group(d, s.post, s.targets.hdr_view, s.bloom.view);
  s.block = gr::make_buffer(d, "relight-lab.block", sizeof(LabBlock), wgpu::BufferUsage::Uniform);
  wgpu::SamplerDescriptor sd{};
  sd.magFilter = sd.minFilter = wgpu::FilterMode::Linear;
  s.sky_faces =
      gr::make_texture(d, "relight-lab.sky-faces", width, height, 1, gr::kDepthFormat,
                       wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding)
          .CreateView();
  s.lab_group =
      gr::make_group(d, "relight-lab", s.lab_layout,
                     {s.block, old_light(d, w), d.device.CreateSampler(&sd), s.sky_faces});
  sd.addressModeU = sd.addressModeV = wgpu::AddressMode::Repeat;
  sd.mipmapFilter = wgpu::MipmapFilterMode::Linear;
  sd.maxAnisotropy = 8;
  const wgpu::Sampler repeat = d.device.CreateSampler(&sd);
  const auto corners = corners_of(w, field);
  for (size_t m = 0; m < w.textures.size(); m++) {
    if (corners[m].empty()) continue;
    const Texture& t = w.textures[m];
    Skin skin;
    skin.sky = t.stuff == Stuff::sky;
    SkinBlock b{};
    b.stuff = static_cast<uint32_t>(t.stuff);
    b.rough = 0.8f;
    b.spec = 0.3f;
    for (size_t i = 0; i < t.rgba.size(); i++)
      if (i % 4 < 3)
        b.mean[i % 4] += assets::srgb_to_linear(t.rgba[i]) * 4 / static_cast<float>(t.rgba.size());
    skin.block = gr::make_buffer(d, "relight-lab.skin", sizeof b, wgpu::BufferUsage::Uniform);
    d.queue.WriteBuffer(skin.block, 0, &b, sizeof b);
    skin.group =
        gr::make_group(d, "relight-lab.skin", s.skin_layout,
                       {skin.block, upload(d, "skin", t.rgba, t.width, t.height, true),
                        upload(d, "bump", bump_of(t), t.width * 2, t.height * 2, false), repeat});
    skin.count = static_cast<uint32_t>(corners[m].size());
    skin.vertices = gr::make_buffer(d, "relight-lab.vertices", corners[m].size() * sizeof(Vertex),
                                    wgpu::BufferUsage::Vertex);
    d.queue.WriteBuffer(skin.vertices, 0, corners[m].data(), corners[m].size() * sizeof(Vertex));
    s.skins.push_back(skin);
  }
  s.rec.init(d, "relight-lab.timer", 16);
  s.out = gpu::create_target(d, "relight-lab.final", width, height);
  return true;
}

namespace {

// The figures' draws, each lit by what it sees from where it stands.
void stage_figures(gpu::Device& d, Stage& s, const World& w, const relight::Field& field,
                   const Shot& shot, const std::vector<float>& levels, const gr::FrameView& view) {
  std::vector<gr::MorphDraw> draws;
  std::vector<relight::BodyLight> lights(shot.figures.size());
  std::vector<gr::RelightFigure> figures;
  for (size_t f = 0; f < shot.figures.size(); f++) {
    const Figure& who = shot.figures[f];
    const std::vector<float>& p = s.models[who.model].positions[who.pose];
    double lo[3] = {1e9, 1e9, 1e9}, hi[3] = {-1e9, -1e9, -1e9};
    const double c = core::libm::cos(who.turn), n = core::libm::sin(who.turn);
    for (size_t i = 0; i + 2 < p.size(); i += 3) {
      const double q[3] = {p[i] * c + p[i + 2] * n, p[i + 1], p[i + 2] * c - p[i] * n};
      for (int k = 0; k < 3; k++) {
        lo[k] = std::min(lo[k], who.at[k] + q[k]);
        hi[k] = std::max(hi[k], who.at[k] + q[k]);
      }
    }
    gr::RelightFigure g;
    double mid[3], r2 = 0;
    for (int k = 0; k < 3; k++) {
      mid[k] = (lo[k] + hi[k]) / 2;
      g.centre[k] = static_cast<float>(mid[k]);
      r2 += (hi[k] - lo[k]) * (hi[k] - lo[k]) / 4;
    }
    g.radius = static_cast<float>(std::sqrt(r2));
    lights[f] = relight::light_body(field, w.scene, s.tree, mid, (hi[1] - lo[1]) / 2, levels,
                                    shot.guests, {.sky = shot.dome});
    g.light = &lights[f];
    figures.push_back(g);
    gr::MorphDraw m;
    m.model = who.model;
    for (int k = 0; k < 3; k++) m.now.position[k] = who.at[k];
    m.now.rotation[1] = static_cast<float>(core::libm::sin(who.turn / 2));
    m.now.rotation[3] = static_cast<float>(core::libm::cos(who.turn / 2));
    m.now.frame_a = who.pose;
    m.now.frame_b = who.blend > 0 ? who.next : who.pose;
    m.now.blend = who.blend;
    m.last = m.now;
    m.warp = who.warp;
    m.smooth = true;
    m.glow = 1.5f / shot.bright;
    m.figure = static_cast<int32_t>(f);
    draws.push_back(m);
  }
  s.relight.settings.bright = shot.bright;
  s.relight.settings.dark = shot.dark;
  gr::prepare_relight(d, s.relight, shot.guests, figures, &s.staged, shot.doors);
  if (s.models.empty()) return;
  gr::prepare_morph(d, s.morph, draws, view);
  gr::prepare_morph_shades(d, s.living, s.morph, s.relight);
}

}  // namespace

Picture draw_stage(gpu::Device& d, Stage& s, const World& w, const relight::Field& field,
                   const Shot& shot, bool read) {
  gr::FrameView v;
  if (shot.under != nullptr) v = *shot.under;
  for (int k = 0; k < 3; k++) v.eye[k] = shot.eye[k];
  v.heading = shot.heading;
  v.pitch = shot.pitch;
  v.fov_y = shot.fov_y;
  v.near_m = 0.05;
  v.time_s = shot.time;
  if (s.foggy) {
    v.frame = s.number++;
    v.flat_fog = shot.fog;
    v.toe = false;
    if (shot.under == nullptr) {
      v.sky_lift = shot.sky_lift;
      v.sun_elevation = shot.sun_elevation;
      v.sun_azimuth = shot.sun_azimuth;
      if (shot.sky != nullptr) v.style = shot.sky->style;
    }
  }
  s.rec.begin_frame(d);
  gr::fill_uniforms(s.staged, v, s.targets.width, s.targets.height, s.foggy ? &s.history : nullptr);
  gr::prepare_sky(s.sky, v);
  const LabBlock b{static_cast<uint32_t>(shot.show), shot.bump, shot.bright,
                   shot.sky != nullptr || shot.under != nullptr ? 1.0f : 0.0f};
  d.queue.WriteBuffer(s.block, 0, &b, sizeof b);
  std::vector<float> levels(w.scene.lights.size());
  for (size_t i = 0; i < levels.size(); i++)
    levels[i] =
        shot.lamps * (shot.time > 0 ? relight_scene::style_level(w.styles[i], shot.time) : 1.0f);
  gr::set_relight_levels(s.relight, levels);
  std::vector<std::array<float, 3>> sway;
  if (shot.sway != 0) sway.assign(levels.size(), {static_cast<float>(shot.sway), 0, 0});
  gr::set_relight_sway(s.relight, sway);
  if (shot.dome != nullptr) gr::set_relight_sky(s.relight, *shot.dome);
  stage_figures(d, s, w, field, shot, levels, v);
  if (!s.weapons.empty())
    gr::prepare_viewmodel(d, s.held, shot.held, v, s.targets.width, s.targets.height);
  if (!s.pools.empty()) prepare_pools(d, s, w, shot, levels, v);
  if (s.foggy) {
    gr::prepare_living_fog(d, s.living_fog, v, &s.relight);
    gr::living_fog_uniforms(s.living_fog, s.fog, s.staged);
  }
  d.queue.WriteBuffer(s.uniforms, 0, &s.staged, sizeof s.staged);
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  gr::encode_sky_tables(s.sky, s.pipelines, s.rec, e);
  gr::encode_relight(s.relight, s.pipelines, s.trace, s.rec, e);
  if (s.foggy) gr::encode_living_fog(s.living_fog, s.pipelines, &s.trace, s.rec, e, s.frame);
  if (!s.models.empty())
    gr::encode_morph_shades(s.living, s.morph, s.relight, s.pipelines, s.rec, e, s.frame);
  {
    wgpu::RenderPassDepthStencilAttachment depth{};
    depth.view = s.sky_faces;
    depth.depthLoadOp = wgpu::LoadOp::Clear;
    depth.depthStoreOp = wgpu::StoreOp::Store;
    depth.depthClearValue = 0;
    wgpu::RenderPassDescriptor desc{};
    desc.depthStencilAttachment = &depth;
    wgpu::RenderPassEncoder pass = s.rec.render(e, desc, "sky-faces");
    pass.SetPipeline(s.pipelines.render(s.p_sky_faces));
    pass.SetBindGroup(0, s.frame);
    for (const Skin& skin : s.skins) {
      if (!skin.sky) continue;
      pass.SetVertexBuffer(0, skin.vertices);
      pass.Draw(skin.count);
    }
    pass.End();
  }
  {
    wgpu::RenderPassColorAttachment colour[2]{};
    colour[0].view = s.targets.hdr_view;
    colour[1].view = s.targets.motion_view;
    for (auto& c : colour) {
      c.loadOp = wgpu::LoadOp::Clear;
      c.storeOp = wgpu::StoreOp::Store;
    }
    wgpu::RenderPassDepthStencilAttachment depth{};
    depth.view = s.targets.depth_view;
    depth.depthLoadOp = wgpu::LoadOp::Clear;
    depth.depthStoreOp = wgpu::StoreOp::Store;
    depth.depthClearValue = 0;
    wgpu::RenderPassDescriptor desc{};
    desc.colorAttachmentCount = 2;
    desc.colorAttachments = colour;
    desc.depthStencilAttachment = &depth;
    wgpu::RenderPassEncoder pass = s.rec.render(e, desc, "world");
    pass.SetPipeline(s.pipelines.render(s.p_world));
    pass.SetBindGroup(0, s.frame.walls);
    pass.SetBindGroup(1, s.lab_group);
    pass.SetBindGroup(3, s.relight.group);
    for (const Skin& skin : s.skins) {
      pass.SetBindGroup(2, skin.group);
      pass.SetVertexBuffer(0, skin.vertices);
      pass.Draw(skin.count);
      s.rec.current().draws++;
    }
    if (!s.models.empty())
      gr::draw_morph_living(s.living, s.morph, s.relight, s.pipelines, s.rec, pass, s.frame);
    pass.End();
  }
  if (shot.sky != nullptr || shot.under != nullptr)
    gr::encode_sky(s.sky, s.pipelines, s.rec, e, s.targets, s.frame);
  if (s.clouded)
    gr::encode_clouds(s.clouds, s.pipelines, s.rec, e, s.targets, s.frame, v, s.staged);
  if (shot.pool >= 0) {
    if (s.pools[static_cast<size_t>(shot.pool)].liquid.empty()) {
      gr::encode_water(s.water, s.pipelines, s.rec, e, s.targets, s.frame);
    } else {
      gr::encode_liquid(s.liquids, s.pipelines, s.rec, e, s.targets, s.frame);
    }
  }
  if (!shot.held.empty()) gr::encode_viewmodel(s.held, s.pipelines, s.rec, e, s.targets, s.frame);
  gr::encode_bloom(s.bloom, s.pipelines, s.rec, e, 0);
  gr::encode_post(s.post, s.pipelines, s.rec, e, s.frame, s.post_group, s.out.view);
  s.rec.end_frame(e);
  wgpu::CommandBuffer c = e.Finish();
  d.queue.Submit(1, &c);
  s.rec.after_submit(d);
  if (!read) return {};
  const gpu::Image img = gpu::read_now(d, s.out);
  return Picture{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba};
}

}  // namespace ge::lab::relight_stage
