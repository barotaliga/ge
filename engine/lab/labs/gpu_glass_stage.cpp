// The windows lab's uploads and its frame.
//
// ge:summary Defines the windows lab's stage: walls uploaded, panes planned, rooms kept, the frame
// ge:keywords lab glass window stage panes_of kept-room face draw_glass_stage
// ge:skill render labs
#include "gpu_glass_stage.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "lab/labs/gpu_glass_world.wgsl.hpp"

namespace ge::lab::glass_stage {

namespace gr = ge::render;
using gr::Slot;
using relight_scene::Stuff;
using relight_scene::Texture;
using relight_scene::World;

namespace {

struct Vertex {
  float at[3], normal[3], uv[2], light_uv[2];
};
struct LabBlock {
  float bright, lit, lamps, spare;
  float lamp[8][8];
};

bool is_glass(Stuff s) { return s == Stuff::glass || s == Stuff::portal; }

wgpu::TextureView upload(gpu::Device& d, const Texture& t) {
  uint32_t w = t.width, h = t.height, mips = 1;
  while ((std::max(w, h) >> mips) > 0) mips++;
  wgpu::Texture out =
      gr::make_texture(d, "glass-lab.skin", w, h, 1, wgpu::TextureFormat::RGBA8UnormSrgb,
                       wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst, mips);
  std::vector<uint8_t> px = t.rgba;
  for (uint32_t m = 0; m < mips; m++) {
    wgpu::TexelCopyTextureInfo dst{};
    dst.texture = out;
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
          uint32_t sum = 0;
          for (uint32_t k = 0; k < 4; k++)
            sum += px[(size_t{std::min(y * 2 + (k >> 1), h - 1)} * w +
                       std::min(x * 2 + (k & 1), w - 1)) *
                          4 +
                      c];
          next[(size_t{y} * nw + x) * 4 + c] = static_cast<uint8_t>((sum + 2) / 4);
        }
    px.swap(next);
    w = nw;
    h = nh;
  }
  return out.CreateView();
}

void corner(const World& w, uint32_t t, size_t c, Vertex& v) {
  const float* p = &w.scene.positions[size_t{w.scene.indices[size_t{t} * 3 + c]} * 3];
  std::copy(p, p + 3, v.at);
  v.uv[0] = w.uv[size_t{t} * 6 + c * 2];
  v.uv[1] = w.uv[size_t{t} * 6 + c * 2 + 1];
  if (!w.light_uv.empty() && w.light_uv[size_t{t} * 6] >= 0) {
    v.light_uv[0] = w.light_uv[size_t{t} * 6 + c * 2] / static_cast<float>(w.light_width);
    v.light_uv[1] = w.light_uv[size_t{t} * 6 + c * 2 + 1] / static_cast<float>(w.light_height);
  }
}

// A triangle's corners with its normal, right-handed over them as they run.
std::array<Vertex, 3> triangle(const World& w, uint32_t t) {
  std::array<Vertex, 3> v{};
  for (size_t c = 0; c < 3; c++) corner(w, t, c, v[c]);
  double a[3], b[3];
  for (int k = 0; k < 3; k++) {
    a[k] = v[1].at[k] - v[0].at[k];
    b[k] = v[2].at[k] - v[0].at[k];
  }
  const double n[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2],
                       a[0] * b[1] - a[1] * b[0]};
  const double len = std::max(std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]), 1e-12);
  for (Vertex& c : v)
    for (int k = 0; k < 3; k++) c.normal[k] = static_cast<float>(n[k] / len);
  return v;
}

wgpu::TextureView lightmap(gpu::Device& d, const World& w) {
  const uint32_t lw = std::max(w.light_width, 1u), lh = std::max(w.light_height, 1u);
  std::vector<uint16_t> px(size_t{lw} * lh * 4, gr::float_to_half(0.5f));
  for (size_t i = 0; i < w.light.size() / 3; i++)
    for (size_t k = 0; k < 3; k++) px[i * 4 + k] = gr::float_to_half(w.light[i * 3 + k]);
  wgpu::Texture t =
      gr::make_texture(d, "glass-lab.light", lw, lh, 1, wgpu::TextureFormat::RGBA16Float,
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

void add_world_pipelines(gpu::Device& d, Stage& s) {
  const wgpu::ShaderModule module =
      gpu::create_shader(d, ge::wgsl::gpu_glass_world, "gpu_glass_world");
  std::array<wgpu::VertexAttribute, 4> at{};
  const std::array<wgpu::VertexFormat, 4> formats = {
      wgpu::VertexFormat::Float32x3, wgpu::VertexFormat::Float32x3, wgpu::VertexFormat::Float32x2,
      wgpu::VertexFormat::Float32x2};
  const std::array<uint64_t, 4> offsets = {0, 12, 24, 32};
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
  desc.label = "glass-lab.world";
  desc.layout =
      gr::make_pipeline_layout(d, "glass-lab.world", {s.frame_layout, s.lab_layout, s.skin_layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.vertex.bufferCount = 1;
  desc.vertex.buffers = &vb;
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.primitive.cullMode = wgpu::CullMode::None;
  desc.depthStencil = &depth;
  desc.fragment = &fragment;
  s.p_world = s.pipelines.add_render(d, desc);
  desc.label = "glass-lab.face";
  fragment.targetCount = 1;
  s.p_face = s.pipelines.add_render(d, desc);
}

void upload_walls(gpu::Device& d, Stage& s, const World& w, std::vector<Skin>& out) {
  wgpu::SamplerDescriptor sd{};
  sd.magFilter = sd.minFilter = wgpu::FilterMode::Linear;
  sd.addressModeU = sd.addressModeV = wgpu::AddressMode::Repeat;
  sd.mipmapFilter = wgpu::MipmapFilterMode::Linear;
  sd.maxAnisotropy = 8;
  const wgpu::Sampler repeat = d.device.CreateSampler(&sd);
  std::vector<std::vector<Vertex>> corners(w.textures.size());
  for (uint32_t t = 0; t < w.scene.triangles(); t++) {
    const uint32_t m = w.scene.tri_material[t];
    if (is_glass(w.textures[m].stuff)) continue;
    for (const Vertex& v : triangle(w, t)) corners[m].push_back(v);
  }
  for (size_t m = 0; m < w.textures.size(); m++) {
    if (corners[m].empty()) continue;
    const float stuff[4] = {static_cast<float>(w.textures[m].stuff), 0, 0, 0};
    const wgpu::Buffer kind =
        gr::make_buffer(d, "glass-lab.stuff", sizeof stuff,
                        wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst);
    d.queue.WriteBuffer(kind, 0, stuff, sizeof stuff);
    Skin skin;
    skin.stuff = kind;
    skin.group = gr::make_group(d, "glass-lab.skin", s.skin_layout,
                                {upload(d, w.textures[m]), repeat, kind});
    skin.count = static_cast<uint32_t>(corners[m].size());
    skin.vertices = gr::make_buffer(d, "glass-lab.vertices", corners[m].size() * sizeof(Vertex),
                                    wgpu::BufferUsage::Vertex);
    d.queue.WriteBuffer(skin.vertices, 0, corners[m].data(), corners[m].size() * sizeof(Vertex));
    out.push_back(skin);
  }
}

void draw_skins(Stage& s, wgpu::RenderPassEncoder& pass, uint32_t pipeline,
                const gr::FrameGroup& frame, const std::vector<Skin>& skins) {
  pass.SetPipeline(s.pipelines.render(pipeline));
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, s.lab_group);
  for (const Skin& skin : skins) {
    pass.SetBindGroup(2, skin.group);
    pass.SetVertexBuffer(0, skin.vertices);
    pass.Draw(skin.count);
    s.rec.current().draws++;
  }
}

// The sky the kept rooms see past a scene's walls: a dim one, as a painted sky is.
constexpr wgpu::Color kDusk{0.05, 0.025, 0.015, 0};

wgpu::RenderPassEncoder open(Stage& s, wgpu::CommandEncoder& e, const wgpu::TextureView* colours,
                             size_t count, const wgpu::TextureView& depth_view, const char* name,
                             int part, int parts, const wgpu::Color& clear = {}) {
  wgpu::RenderPassColorAttachment colour[2]{};
  for (size_t i = 0; i < count; i++) {
    colour[i].view = colours[i];
    colour[i].loadOp = wgpu::LoadOp::Clear;
    colour[i].clearValue = clear;
    colour[i].storeOp = wgpu::StoreOp::Store;
  }
  wgpu::RenderPassDepthStencilAttachment depth{};
  depth.view = depth_view;
  depth.depthLoadOp = wgpu::LoadOp::Clear;
  depth.depthStoreOp = wgpu::StoreOp::Store;
  depth.depthClearValue = 0;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = count;
  desc.colorAttachments = colour;
  desc.depthStencilAttachment = &depth;
  return s.rec.render_part(e, desc, name, part, parts);
}

// Whether a wall's face lies within a few centimetres of a point: the lab's worlds are faces alone,
// so this stands for "solid there".
glass::Solid near_walls(const World& w) {
  std::vector<std::array<Vertex, 3>> walls;
  for (uint32_t t = 0; t < w.scene.triangles(); t++) {
    const Stuff s = w.textures[w.scene.tri_material[t]].stuff;
    const auto v = triangle(w, t);
    const float* n = v[0].normal;
    const bool flat = n[0] * n[0] + n[1] * n[1] + n[2] * n[2] > 0.5f;  // not a sliver of nothing
    if (s == Stuff::solid && flat) walls.push_back(v);
  }
  return [walls = std::move(walls)](const core::Vec3& p) {
    const double at[3] = {p.x, p.y, p.z};
    for (const auto& v : walls) {
      double off = 0;
      for (int k = 0; k < 3; k++) off += (at[k] - v[0].at[k]) * v[0].normal[k];
      if (std::fabs(off) > 0.05) continue;
      bool in = true;
      for (int c = 0; c < 3 && in; c++) {
        const Vertex &a = v[static_cast<size_t>(c)], &b = v[static_cast<size_t>((c + 1) % 3)];
        double e[3], q[3];
        for (int k = 0; k < 3; k++) {
          e[k] = b.at[k] - a.at[k];
          q[k] = at[k] - a.at[k];
        }
        const float* n = v[0].normal;
        in = (e[1] * q[2] - e[2] * q[1]) * n[0] + (e[2] * q[0] - e[0] * q[2]) * n[1] +
                 (e[0] * q[1] - e[1] * q[0]) * n[2] >=
             -1e-6;
      }
      if (in) return true;
    }
    return false;
  };
}

}  // namespace

glass::Plan panes_of(const World& w, std::vector<glass::Picture>& pictures) {
  std::vector<glass::Face> faces;
  std::vector<int> number(w.textures.size(), -1);
  pictures.clear();
  for (uint32_t t = 0; t < w.scene.triangles(); t++) {
    const uint32_t m = w.scene.tri_material[t];
    const Texture& tex = w.textures[m];
    if (!is_glass(tex.stuff) && tex.stuff != Stuff::window) continue;
    const bool painted = tex.stuff == Stuff::window;
    if (number[m] < 0) {
      number[m] = static_cast<int>(pictures.size());
      pictures.push_back(glass::read_picture(tex.rgba, tex.width, tex.height,
                                             painted ? glass::Read::painted : glass::Read::clear));
    }
    glass::Face f;
    f.picture = static_cast<uint32_t>(number[m]);
    f.painted = painted;
    f.portal = tex.stuff == Stuff::portal;
    for (const Vertex& v : triangle(w, t)) {
      f.points.push_back({v.at[0], v.at[1], v.at[2]});
      f.uv.push_back(v.uv[0]);
      f.uv.push_back(v.uv[1]);
      f.normal = {v.normal[0], v.normal[1], v.normal[2]};
    }
    faces.push_back(std::move(f));
  }
  return glass::plan_glass(faces, near_walls(w));
}

bool create_glass_stage(gpu::Device& d, Stage& s, const World& w, const glass::Plan& plan,
                        const std::vector<glass::Picture>& pictures,
                        const gr::GlassSettings& settings, uint32_t width, uint32_t height,
                        const World& figure, bool shape) {
  s.targets = gr::create_targets(d, "glass-lab", width, height);
  s.uniforms = gr::make_buffer(d, "glass-lab.uniforms", sizeof(gr::FrameUniforms),
                               wgpu::BufferUsage::Uniform);
  s.frame_layout = gr::frame_layout(d);
  gr::create_sky(d, s.pipelines, s.sky, s.uniforms, s.frame_layout);
  gr::create_bloom_pipelines(d, s.pipelines, s.bloom, {.levels = 6, .strength = 0.05});
  gr::PostSettings post;
  post.bloom = 0.05;
  post.toe = false;
  gr::create_post(d, s.pipelines, s.post, s.frame_layout, wgpu::TextureFormat::RGBA8Unorm, post);
  s.lab_layout = gr::make_layout(d, "glass-lab", {Slot::uniform, Slot::texture, Slot::sampler},
                                 wgpu::ShaderStage::Fragment);
  s.skin_layout =
      gr::make_layout(d, "glass-lab.skin", {Slot::texture, Slot::sampler, Slot::uniform},
                      wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  add_world_pipelines(d, s);
  gr::create_glass(d, s.pipelines, s.glass, settings);
  gr::create_portal_water(d, s.pipelines, s.portals, s.glass, s.portals.settings);
  if (!s.pipelines.finish(d)) return false;
  gpu::end_load(d);
  gr::set_glass(d, s.glass, plan, pictures);
  gr::set_portals(s.portals, plan);
  gr::bind_portal_targets(d, s.portals, s.targets);
  if (shape) {
    std::vector<float> level, sky;
    for (uint32_t t = 0; t < w.scene.triangles(); t++) {
      const Stuff stuff = w.textures[w.scene.tri_material[t]].stuff;
      if (is_glass(stuff)) continue;
      std::vector<float>& to = stuff == Stuff::sky ? sky : level;
      for (const Vertex& v : triangle(w, t)) to.insert(to.end(), v.at, v.at + 3);
    }
    gr::set_glass_level(d, s.glass, level, static_cast<uint32_t>(level.size() / 3), sky);
  }
  s.frame = gr::frame_group(d, s.frame_layout, s.uniforms, s.sky);
  for (int f = 0; f < 6; f++)
    s.face_frame[f] = gr::frame_group(d, s.frame_layout, s.glass.face_uniforms[f], s.sky);
  const wgpu::TextureView inputs[2] = {s.targets.hdr_view, s.targets.hdr_view};
  gr::create_bloom_targets(d, s.bloom, width, height, inputs);
  s.post_group = gr::post_group(d, s.post, s.targets.hdr_view, s.bloom.view);
  LabBlock b{1, w.light.empty() ? 0.0f : 1.0f, 0, 0, {}};
  for (size_t i = 0; i < std::min<size_t>(w.scene.lights.size(), 8); i++, b.lamps += 1)
    for (int k = 0; k < 3; k++) {
      b.lamp[i][k] = static_cast<float>(w.scene.lights[i].pos[k]);
      b.lamp[i][4 + k] = static_cast<float>(w.scene.lights[i].colour[k]);
    }
  s.block = gr::make_buffer(d, "glass-lab.block", sizeof b, wgpu::BufferUsage::Uniform);
  d.queue.WriteBuffer(s.block, 0, &b, sizeof b);
  wgpu::SamplerDescriptor sd{};
  sd.magFilter = sd.minFilter = wgpu::FilterMode::Linear;
  s.lab_group = gr::make_group(d, "glass-lab", s.lab_layout,
                               {s.block, lightmap(d, w), d.device.CreateSampler(&sd)});
  upload_walls(d, s, w, s.skins);
  if (!figure.textures.empty()) upload_walls(d, s, figure, s.figures);
  gr::bind_glass_targets(d, s.glass, width, height);
  s.mirror_frame = gr::frame_group(d, s.frame_layout, s.glass.mirror.uniforms, s.sky);
  s.rec.init(d, "glass-lab.timer", 32);
  s.out = gpu::create_target(d, "glass-lab.final", width, height);
  return true;
}

void move_figures(gpu::Device& d, const Stage& s, const double by[3]) {
  const float moved[3] = {static_cast<float>(by[0]), static_cast<float>(by[1]),
                          static_cast<float>(by[2])};
  for (const Skin& skin : s.figures) d.queue.WriteBuffer(skin.stuff, 4, moved, sizeof moved);
}

Picture draw_glass_stage(gpu::Device& d, Stage& s, const Shot& shot, bool read) {
  gr::FrameView v;
  for (int k = 0; k < 3; k++) v.eye[k] = shot.eye[k];
  v.heading = shot.heading;
  v.pitch = shot.pitch;
  v.fov_y = shot.fov_y;
  v.near_m = 0.05;
  v.time_s = s.time;
  s.time += 1.0 / 60;
  s.rec.begin_frame(d);
  gr::FrameUniforms u;
  gr::fill_uniforms(u, v, s.targets.width, s.targets.height);
  gr::prepare_sky(s.sky, v);
  d.queue.WriteBuffer(s.uniforms, 0, &u, sizeof u);
  d.queue.WriteBuffer(s.block, 0, &shot.bright, sizeof shot.bright);
  const bool figures = shot.figures && !s.figures.empty();
  const gr::GlassWork work =
      shot.glass ? gr::prepare_glass(d, s.glass, v, u, shot.lamps, {}, figures) : gr::GlassWork{};
  if (shot.glass) gr::prepare_portal_water(d, s.portals, s.glass, v, u, shot.bodies);
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  gr::encode_sky_tables(s.sky, s.pipelines, s.rec, e);
  for (int f = work.first; f < work.first + work.count; f++) {
    wgpu::RenderPassEncoder pass = open(s, e, &s.glass.face_colour_view, 1, s.glass.face_depth_view,
                                        "glass.face", f - work.first, work.count, kDusk);
    draw_skins(s, pass, s.p_face, s.face_frame[f], s.skins);
    pass.End();
    gr::encode_glass_keep(s.glass, s.pipelines, s.rec, e, f);
  }
  if (shot.glass) gr::encode_glass_soften(s.glass, s.pipelines, s.rec, e);
  if (shot.glass) gr::encode_glass_shape(d, s.glass, s.pipelines, s.rec, e);
  if (shot.glass && s.glass.mirror.on) {
    const gr::GlassMirror& m = s.glass.mirror;
    const wgpu::TextureView views[2] = {m.colour_view, m.motion_view};
    wgpu::RenderPassEncoder pass = open(s, e, views, 2, m.depth_view, "glass.figures", 0, 1);
    draw_skins(s, pass, s.p_world, s.mirror_frame, s.figures);
    pass.End();
  }
  {
    const wgpu::TextureView views[2] = {s.targets.hdr_view, s.targets.motion_view};
    wgpu::RenderPassEncoder pass = open(s, e, views, 2, s.targets.depth_view, "world", 0, 1);
    draw_skins(s, pass, s.p_world, s.frame, s.skins);
    if (figures && !shot.own) draw_skins(s, pass, s.p_world, s.frame, s.figures);
    pass.End();
  }
  gr::encode_sky(s.sky, s.pipelines, s.rec, e, s.targets, s.frame);
  if (shot.glass) {
    gr::encode_portal_water(s.portals, s.glass, s.pipelines, s.rec, e, s.targets, s.frame);
    gr::OverPass over{s.rec, e, s.targets, "glass"};
    gr::draw_glass(s.glass, s.pipelines, over, s.frame);
    over.end();
  }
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

}  // namespace ge::lab::glass_stage
