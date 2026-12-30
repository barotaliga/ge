// Real windows (glass.hpp): the plan's panes on the GPU, which rooms are kept and when they are
// looked at, and the two draws a pane.
//
// ge:summary Real windows on the GPU: the panes' buffers, the kept rooms' turns, the two draws
// ge:keywords glass window pane create_glass prepare_glass draw_glass keep_rooms room priority
// ge:skill render
// ge:test tests/render_glass_test.cpp
#include "render/glass.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "render/glass.wgsl.hpp"
#include "render/sky.hpp"

namespace ge::render {

namespace {

using BU = wgpu::BufferUsage;
using core::Vec3;

struct SheetRow {
  float middle[4], normal[4], across[4], up[4], u_way[4], v_way[4], stand_way[4], tint[4];
  uint32_t first_edge, edges, first_stand, stands;
};
struct CornerRow {
  float at[3], u, place[2], v;
  uint32_t sheet;
};
struct Params {
  float reflect, dirt, levels, size, pixel, lamps, waver, time;
  float mirror[4];     // the mirrored pane's plane, its normal and how far along it
  float mirror_at[4];  // 1 when there is one, the near plane
};
struct LampRow {
  float at[4], light[4], image[4], aim[4];
};
constexpr float kFree = 1000.0f;  // glass.wgsl's mark of a broken length

double dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

void put(float out[4], const Vec3& v, double w) {
  out[0] = static_cast<float>(v.x);
  out[1] = static_cast<float>(v.y);
  out[2] = static_cast<float>(v.z);
  out[3] = static_cast<float>(w);
}

// Which way in the world the picture's columns and rows run over a sheet, unit: solved off its
// widest triangle.
void picture_ways(const glass::Plan& plan, const glass::Sheet& s, Vec3& u_way, Vec3& v_way) {
  double best = 0;
  u_way = s.across;
  v_way = {-s.up.x, -s.up.y, -s.up.z};
  for (uint32_t t = 0; t + 2 < s.corners; t += 3) {
    const glass::Corner* c = &plan.corners[s.first_corner + t];
    const double x1 = c[1].place[0] - c[0].place[0], y1 = c[1].place[1] - c[0].place[1];
    const double x2 = c[2].place[0] - c[0].place[0], y2 = c[2].place[1] - c[0].place[1];
    const double area = x1 * y2 - x2 * y1;
    if (std::abs(area) <= best) continue;
    best = std::abs(area);
    Vec3* ways[2] = {&u_way, &v_way};
    for (int k = 0; k < 2; ++k) {
      const double d1 = c[1].uv[k] - c[0].uv[k], d2 = c[2].uv[k] - c[0].uv[k];
      const double gx = (d1 * y2 - d2 * y1) / area, gy = (d2 * x1 - d1 * x2) / area;
      const double len = std::hypot(gx, gy);
      if (len < 1e-9) continue;
      *ways[k] = {(gx * s.across.x + gy * s.up.x) / len, (gx * s.across.y + gy * s.up.y) / len,
                  (gx * s.across.z + gy * s.up.z) / len};
    }
  }
}

template <class T>
wgpu::Buffer filled(gpu::Device& device, const char* label, const std::vector<T>& rows) {
  wgpu::Buffer b = make_buffer(device, label, std::max<size_t>(rows.size(), 1) * sizeof(T),
                               BU::Storage | BU::CopyDst);
  if (!rows.empty()) device.queue.WriteBuffer(b, 0, rows.data(), rows.size() * sizeof(T));
  return b;
}

// An RGBA8 map with its smaller levels, each texel the mean of the four above; with `covered` the
// colours weigh by their alpha, so a blot's edge keeps the blot's colour.
wgpu::Texture picture_map(gpu::Device& device, const char* label,
                          const std::vector<uint8_t>& texels, uint32_t w, uint32_t h,
                          bool covered) {
  uint32_t levels = 1;
  while ((std::max(w, h) >> levels) > 0) ++levels;
  wgpu::Texture t =
      make_texture(device, label, w, h, 1,
                   covered ? wgpu::TextureFormat::RGBA8UnormSrgb : wgpu::TextureFormat::RGBA8Unorm,
                   wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst, levels);
  std::vector<uint8_t> now = texels, next;
  for (uint32_t level = 0; level < levels; ++level) {
    wgpu::TexelCopyTextureInfo dst{};
    dst.texture = t;
    dst.mipLevel = level;
    wgpu::TexelCopyBufferLayout layout{};
    layout.bytesPerRow = w * 4;
    layout.rowsPerImage = h;
    const wgpu::Extent3D size{w, h, 1};
    device.queue.WriteTexture(&dst, now.data(), now.size(), &layout, &size);
    const uint32_t nw = std::max(w / 2, 1u), nh = std::max(h / 2, 1u);
    next.assign(size_t{4} * nw * nh, 0);
    for (uint32_t y = 0; y < nh; ++y)
      for (uint32_t x = 0; x < nw; ++x) {
        float sum[4] = {0, 0, 0, 0}, weight = 0;
        for (uint32_t k = 0; k < 4; ++k) {
          const uint32_t sx = std::min(2 * x + (k & 1), w - 1),
                         sy = std::min(2 * y + (k >> 1), h - 1);
          const uint8_t* p = &now[4 * (size_t{sy} * w + sx)];
          const float a = covered ? static_cast<float>(p[3]) + 0.01f : 1.0f;
          for (int c = 0; c < 3; ++c) sum[c] += a * static_cast<float>(p[c]);
          sum[3] += static_cast<float>(p[3]);
          weight += a;
        }
        uint8_t* q = &next[4 * (size_t{y} * nw + x)];
        for (int c = 0; c < 3; ++c) q[c] = static_cast<uint8_t>(std::lround(sum[c] / weight));
        q[3] = static_cast<uint8_t>(std::lround(sum[3] / 4));
      }
    now.swap(next);
    w = nw;
    h = nh;
  }
  return t;
}

void bind_panes(gpu::Device& device, Glass& g) {
  g.pane_group = make_group(
      device, "glass.panes", g.pane_layout,
      {g.corners, g.sheets, g.edges, g.stands, g.params, g.rooms.cube_view, g.room_sampler, g.lamps,
       g.mirror.colour_view, g.mirror.depth_view, g.shape.depth_view, g.shape.stencil_view});
}

// How much of the view a sheet fills, roughly: its area, turned from the eye, over the distance's
// square (sr, at most a half space's).
double fills(const glass::Sheet& s, const Glass::Bounds& b, const double eye[3]) {
  double d2 = 0;
  for (int k = 0; k < 3; ++k) {
    const double d = eye[k] - std::clamp(eye[k], b.lo[k], b.hi[k]);
    d2 += d * d;
  }
  const double before = (eye[0] - s.middle.x) * s.normal.x + (eye[1] - s.middle.y) * s.normal.y +
                        (eye[2] - s.middle.z) * s.normal.z;
  const double area = 4 * s.half[0] * s.half[1];
  const double turned = std::clamp(before / std::sqrt(d2 + 0.01), 0.05, 1.0);
  return std::min(area * turned / (d2 + 0.05), 6.28);
}

// The plane the figures are mirrored in: the pane's that fills the most of the view.
void pick_mirror(Glass& g, const FrameView& view, const FrameUniforms& frame) {
  double best = 0.02;  // sr: a pane smaller than this shows no one
  g.mirror.on = false;
  for (const uint32_t i : g.order) {
    const glass::Sheet& s = g.plan.sheets[i];
    if (s.kind == glass::Kind::rim) continue;
    const double worth = fills(s, g.bounds[i], view.eye);
    if (worth <= best) continue;
    best = worth;
    g.mirror.on = true;
    g.mirror.normal[0] = s.normal.x;
    g.mirror.normal[1] = s.normal.y;
    g.mirror.normal[2] = s.normal.z;
    g.mirror.from = dot(s.middle, s.normal);
  }
  if (!g.mirror.on) return;
  g.mirror.view = frame;
  turn_to_mirror(g.mirror.view, view, g.mirror);
  g.mirror.view.size[0] = static_cast<float>(g.mirror.width);
  g.mirror.view.size[1] = static_cast<float>(g.mirror.height);
  g.mirror.view.size[2] = 1.0f / static_cast<float>(g.mirror.width);
  g.mirror.view.size[3] = 1.0f / static_cast<float>(g.mirror.height);
}

struct Want {
  int stand;
  double worth;
};

// The stands this frame's panes look from, the most wanted first.
std::vector<Want> wanted(const Glass& g, const double eye[3]) {
  std::vector<Want> out;
  for (const uint32_t i : g.order) {
    const glass::Sheet& s = g.plan.sheets[i];
    const double worth = fills(s, g.bounds[i], eye);
    for (uint32_t k = 0; k < s.stands; ++k) {
      const int stand = static_cast<int>(s.first_stand + k);
      const Vec3& p = g.plan.stands[static_cast<size_t>(stand)];
      const double d = std::hypot(p.x - eye[0], p.y - eye[1], p.z - eye[2]);
      const double w = worth / (1 + 0.15 * d);
      const auto had =
          std::find_if(out.begin(), out.end(), [&](const Want& x) { return x.stand == stand; });
      if (had == out.end())
        out.push_back({stand, w});
      else
        had->worth = std::max(had->worth, w);
    }
  }
  std::stable_sort(out.begin(), out.end(),
                   [](const Want& a, const Want& b) { return a.worth > b.worth; });
  return out;
}

// Gives the most wanted stands a room each and picks the faces to draw this frame.
void keep_rooms(Glass& g, const std::vector<Want>& want, double now) {
  const size_t most = std::min(want.size(), g.kept.size());
  const auto room_of = [&](int stand) {
    for (size_t r = 0; r < g.kept.size(); ++r)
      if (g.kept[r].stand == stand) return static_cast<int>(r);
    return -1;
  };
  for (size_t k = 0; k < most; ++k)
    if (const int r = room_of(want[k].stand); r >= 0) g.kept[static_cast<size_t>(r)].age = now;
  for (size_t k = 0; k < most; ++k) {
    if (room_of(want[k].stand) >= 0) continue;
    // The one longest unwanted; none is taken from a stand among this frame's most wanted.
    size_t oldest = 0;
    for (size_t r = 1; r < g.kept.size(); ++r)
      if (g.kept[r].age < g.kept[oldest].age) oldest = r;
    if (g.kept[oldest].stand >= 0 && g.kept[oldest].age >= now) break;
    g.kept[oldest] = Glass::Kept{.stand = want[k].stand, .age = now};
  }

  g.work = {};
  g.soften = false;
  // A room not yet whole first, the most wanted before the others.
  for (size_t k = 0; k < most && g.work.count == 0; ++k) {
    const int r = room_of(want[k].stand);
    if (r < 0 || g.kept[static_cast<size_t>(r)].ready) continue;
    Glass::Kept& room = g.kept[static_cast<size_t>(r)];
    g.work.room = static_cast<uint32_t>(r);
    g.work.first = room.drawn;
    g.work.count = std::min(std::max(g.settings.faces_a_frame, 1), 6 - room.drawn);
    room.drawn += g.work.count;
    if (room.drawn == 6) {
      room.ready = true;
      room.since = now;
      g.soften = true;
    }
  }
  const auto every = static_cast<uint64_t>(std::max(g.settings.refresh_frames, 0));
  if (g.work.count == 0 && every > 0 && g.frame % every == 0 && most > 0) {
    // One whole round of a room, then the next wanted room's.
    size_t pick = g.kept.size();
    for (size_t k = 0; k < most; ++k) {
      const int r = room_of(want[k].stand);
      if (r < 0) continue;
      const auto i = static_cast<size_t>(r);
      if (g.kept[i].next > 0) {
        pick = i;
        break;
      }
      if (pick == g.kept.size() || g.kept[i].since < g.kept[pick].since) pick = i;
    }
    if (pick < g.kept.size()) {
      Glass::Kept& room = g.kept[pick];
      g.work.room = static_cast<uint32_t>(pick);
      g.work.first = room.next;
      g.work.count = 1;
      g.work.again = true;
      room.next = (room.next + 1) % 6;
      if (room.next == 0) {
        g.soften = true;
        room.since = std::max(room.since, now - g.settings.fade_s);
      }
    }
  }
  if (g.work.count > 0) {
    const Vec3& p = g.plan.stands[static_cast<size_t>(g.kept[g.work.room].stand)];
    g.work.eye[0] = p.x;
    g.work.eye[1] = p.y;
    g.work.eye[2] = p.z;
  }
}

}  // namespace

void follow_glass_clock(Glass& g, double now) {
  if (now < g.clock) {
    for (Glass::Kept& room : g.kept) {
      room.age = std::min(room.age, std::nextafter(now, now - 1.0));
      room.since = std::min(room.since, now - g.settings.fade_s);
    }
  }
  g.clock = now;
}

void create_glass(gpu::Device& device, gpu::PipelineSet& pipelines, Glass& g,
                  const GlassSettings& settings) {
  g.settings = settings;
  g.settings.rooms = std::clamp(settings.rooms, 1u, kMaxGlassRooms);
  uint32_t soft = 0;
  g.settings.fine = std::max(settings.fine, 1u);
  const uint32_t kept = g.settings.size / g.settings.fine;
  while ((kept >> (soft + 1)) >= 3) ++soft;
  create_room_probe(device, pipelines, g.rooms,
                    {.size = kept,
                     .soft = soft,
                     .rooms = g.settings.rooms,
                     .still = true,
                     .sky = g.settings.sky,
                     .fine = g.settings.fine});
  g.kept.assign(g.settings.rooms, {});
  const auto use = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding;
  const uint32_t n = g.settings.size;
  g.face_colour = make_texture(device, "glass.face", n, n, 1, kHdrFormat, use);
  g.face_depth = make_texture(device, "glass.face.depth", n, n, 1, kDepthFormat, use);
  g.face_colour_view = g.face_colour.CreateView();
  g.face_depth_view = g.face_depth.CreateView();
  for (int f = 0; f < 6; ++f) {
    g.face_uniforms[f] =
        make_buffer(device, "glass.face.frame", sizeof(FrameUniforms), BU::Uniform | BU::CopyDst);
    bind_room_probe_face(device, g.rooms, f, g.face_colour_view, g.face_depth_view,
                         g.face_uniforms[f]);
  }

  const auto vf = wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment;
  g.pane_layout =
      make_layout(device, "glass.panes",
                  {Slot::storage_verts, Slot::storage_read, Slot::storage_shade,
                   Slot::storage_shade, Slot::uniform, Slot::cube_array, Slot::sampler,
                   Slot::uniform, Slot::texture, Slot::depth, Slot::depth, Slot::texture_uint},
                  vf);
  g.picture_layout =
      make_layout(device, "glass.picture", {Slot::texture, Slot::texture, Slot::sampler},
                  wgpu::ShaderStage::Fragment);
  g.params = make_buffer(device, "glass.params", sizeof(Params), BU::Uniform | BU::CopyDst);
  g.lamps = make_buffer(device, "glass.lamps", kMaxGlassLamps * sizeof(LampRow),
                        BU::Uniform | BU::CopyDst);
  wgpu::SamplerDescriptor sd{};
  sd.label = "glass.rooms";
  sd.magFilter = sd.minFilter = wgpu::FilterMode::Linear;
  sd.mipmapFilter = wgpu::MipmapFilterMode::Linear;
  g.room_sampler = device.device.CreateSampler(&sd);
  sd.label = "glass.picture";
  sd.addressModeU = sd.addressModeV = wgpu::AddressMode::Repeat;
  sd.maxAnisotropy = 8;
  g.picture_sampler = device.device.CreateSampler(&sd);

  const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::glass, "glass");
  wgpu::BlendState keep{};
  keep.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::Zero, wgpu::BlendFactor::Src};
  keep.alpha = {wgpu::BlendOperation::Add, wgpu::BlendFactor::Zero, wgpu::BlendFactor::One};
  wgpu::BlendState add{};
  add.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::One, wgpu::BlendFactor::One};
  add.alpha = keep.alpha;
  wgpu::BlendState most{};
  most.color = {wgpu::BlendOperation::Max, wgpu::BlendFactor::One, wgpu::BlendFactor::One};
  most.alpha = most.color;
  wgpu::ColorTargetState colours[2]{};
  colours[0].format = kHdrFormat;
  colours[0].blend = &keep;
  colours[1].format = kMotionFormat;
  colours[1].writeMask = wgpu::ColorWriteMask::None;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_through";
  fragment.targetCount = 2;
  fragment.targets = colours;
  wgpu::DepthStencilState depth{};
  depth.format = kDepthFormat;
  depth.depthWriteEnabled = false;
  depth.depthCompare = wgpu::CompareFunction::GreaterEqual;  // reversed-z: nearer is greater
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "glass.through";
  desc.layout = make_pipeline_layout(
      device, "glass", {frame_layout(device, kFrameSurface), g.pane_layout, g.picture_layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.depthStencil = &depth;
  desc.fragment = &fragment;
  g.p_through = pipelines.add_render(device, desc);
  colours[0].blend = &add;
  colours[1].blend = &most;
  colours[1].writeMask = wgpu::ColorWriteMask::Blue;
  fragment.entryPoint = "fs_light";
  desc.label = "glass.light";
  g.p_light = pipelines.add_render(device, desc);
  create_glass_shape(device, pipelines, g.shape);
  g.mirror.uniforms =
      make_buffer(device, "glass.mirror.frame", sizeof(FrameUniforms), BU::Uniform | BU::CopyDst);
  bind_glass_targets(device, g, 2, 2);
  set_glass(device, g, {}, {});
}

void turn_to_mirror(FrameUniforms& u, const FrameView& view, GlassMirror& m) {
  const double* n = m.normal;
  const double before = view.eye[0] * n[0] + view.eye[1] * n[1] + view.eye[2] * n[2] - m.from;
  double shift[3];  // from the image to the eye
  for (int k = 0; k < 3; ++k) {
    shift[k] = 2 * before * n[k];
    m.eye[k] = view.eye[k] - shift[k];
    u.eye_delta[k] = 0;
  }
  double r[3][3];
  for (int i = 0; i < 3; ++i)
    for (int k = 0; k < 3; ++k) r[i][k] = (i == k ? 1.0 : 0.0) - 2 * n[i] * n[k];
  // clip = swap . view_proj . r . (p + shift), p from the eye: columns are the world's axes.
  float vp[16], inv[16];
  std::memcpy(vp, u.view_proj, sizeof vp);
  std::memcpy(inv, u.inv_view_proj, sizeof inv);
  for (int row = 0; row < 4; ++row) {
    const double side = row == 0 ? -1 : 1;
    double at = side * static_cast<double>(vp[12 + row]);
    for (int c = 0; c < 3; ++c) {
      double sum = 0;
      for (int k = 0; k < 3; ++k) sum += side * static_cast<double>(vp[k * 4 + row]) * r[k][c];
      u.view_proj[c * 4 + row] = static_cast<float>(sum);
      at += sum * shift[c];
    }
    u.view_proj[12 + row] = static_cast<float>(at);
  }
  for (int c = 0; c < 4; ++c) {
    const double side = c == 0 ? -1 : 1, w = static_cast<double>(inv[c * 4 + 3]);
    for (int row = 0; row < 3; ++row) {
      double sum = -shift[row] * w;
      for (int k = 0; k < 3; ++k) sum += r[row][k] * static_cast<double>(inv[c * 4 + k]);
      u.inv_view_proj[c * 4 + row] = static_cast<float>(side * sum);
    }
    u.inv_view_proj[c * 4 + 3] = static_cast<float>(side * w);
  }
  std::memcpy(u.prev_view_proj, u.view_proj, sizeof u.prev_view_proj);
  for (float& j : u.jitter) j = 0;
  for (float& f : u.fog) f = 0;
  frustum_rows(u);
  for (int k = 0; k < 3; ++k) u.planes[5][k] = static_cast<float>(n[k]);
  u.planes[5][3] = static_cast<float>(before);
  u.eye_delta[3] = 1;
}

bool in_glass_mirror(const GlassMirror& m, const double at[3], double radius) {
  return m.on && at[0] * m.normal[0] + at[1] * m.normal[1] + at[2] * m.normal[2] > m.from - radius;
}

void bind_glass_targets(gpu::Device& device, Glass& g, uint32_t width, uint32_t height) {
  GlassMirror& m = g.mirror;
  m.width = std::max(width / 2, 1u);
  m.height = std::max(height / 2, 1u);
  const auto use = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding;
  m.colour = make_texture(device, "glass.mirror", m.width, m.height, 1, kHdrFormat, use);
  m.motion = make_texture(device, "glass.mirror.motion", m.width, m.height, 1, kMotionFormat, use);
  m.depth = make_texture(device, "glass.mirror.depth", m.width, m.height, 1, kDepthFormat, use);
  m.colour_view = m.colour.CreateView();
  m.motion_view = m.motion.CreateView();
  m.depth_view = m.depth.CreateView();
  g.shape.width = width;
  g.shape.height = height;
  bind_glass_shape(device, g.shape);
  if (g.pane_group) bind_panes(device, g);
}

void set_glass(gpu::Device& device, Glass& g, const glass::Plan& plan,
               std::span<const glass::Picture> pictures) {
  g.plan = plan;
  g.order.clear();
  g.work = {};
  for (Glass::Kept& k : g.kept) k = {};
  plan_glass_shape(device, g.shape, plan);

  std::vector<SheetRow> sheets;
  std::vector<CornerRow> corners;
  std::vector<float> edges;
  g.bounds.clear();
  for (size_t i = 0; i < plan.sheets.size(); ++i) {
    const glass::Sheet& s = plan.sheets[i];
    SheetRow row{};
    put(row.middle, s.middle, s.thick);
    put(row.normal, s.normal, static_cast<double>(s.kind));
    put(row.across, s.across, s.half[0]);
    put(row.up, s.up, s.half[1]);
    Vec3 u, v;
    picture_ways(plan, s, u, v);
    const double own = std::fmod(0.618034 * (s.window + 1), 1.0);
    put(row.u_way, u, own);
    put(row.v_way, v, 0);
    put(row.stand_way, s.stand_way, s.stand_from);
    for (int k = 0; k < 3; ++k)
      row.tint[k] = s.picture < pictures.size() ? pictures[s.picture].tint[k] : 1.0f;
    row.tint[3] = static_cast<float>(g.shape.plane_of[i] + 1);
    row.first_edge = s.first_edge;
    row.edges = s.edges;
    row.first_stand = s.first_stand;
    row.stands = std::max(s.stands, 1u);
    sheets.push_back(row);
    Glass::Bounds b{{1e30, 1e30, 1e30}, {-1e30, -1e30, -1e30}};
    for (uint32_t c = 0; c < s.corners; ++c) {
      const Vec3& p = plan.corners[s.first_corner + c].at;
      const double at[3] = {p.x, p.y, p.z};
      for (int k = 0; k < 3; ++k) {
        b.lo[k] = std::min(b.lo[k], at[k]);
        b.hi[k] = std::max(b.hi[k], at[k]);
      }
    }
    if (s.round[0] > 0) {
      const double r = std::max(s.round[0], s.round[1]), at[3] = {s.axis.x, s.axis.y, s.axis.z};
      for (int k = 0; k < 3; ++k) {
        b.lo[k] = at[k] - (k == 1 ? s.half[1] : r);
        b.hi[k] = at[k] + (k == 1 ? s.half[1] : r);
      }
    }
    g.bounds.push_back(b);
  }
  corners.resize(plan.corners.size());
  for (size_t i = 0; i < plan.sheets.size(); ++i) {
    const glass::Sheet& s = plan.sheets[i];
    for (uint32_t c = s.first_corner; c < s.first_corner + s.corners; ++c) {
      const glass::Corner& from = plan.corners[c];
      CornerRow& to = corners[c];
      to.at[0] = static_cast<float>(from.at.x);
      to.at[1] = static_cast<float>(from.at.y);
      to.at[2] = static_cast<float>(from.at.z);
      to.u = static_cast<float>(from.uv[0]);
      to.v = static_cast<float>(from.uv[1]);
      to.place[0] = static_cast<float>(from.place[0]);
      to.place[1] = static_cast<float>(from.place[1]);
      to.sheet = static_cast<uint32_t>(i);
    }
  }
  for (const glass::Edge& e : plan.edges) {
    edges.push_back(static_cast<float>(e.a[0]));
    edges.push_back(static_cast<float>(e.a[1]));
    edges.push_back(static_cast<float>(e.b[0]) + (e.free ? kFree : 0.0f));
    edges.push_back(static_cast<float>(e.b[1]));
  }
  if (edges.empty()) edges.assign(4, 0.0f);
  g.stand_rows.assign(4 * std::max<size_t>(plan.stands.size(), 1), -1.0f);
  for (size_t i = 0; i < plan.stands.size(); ++i) {
    g.stand_rows[4 * i] = static_cast<float>(plan.stands[i].x);
    g.stand_rows[4 * i + 1] = static_cast<float>(plan.stands[i].y);
    g.stand_rows[4 * i + 2] = static_cast<float>(plan.stands[i].z);
  }
  g.sheets = filled(device, "glass.sheets", sheets);
  g.corners = filled(device, "glass.corners", corners);
  g.edges = filled(device, "glass.edges", edges);
  g.stands = filled(device, "glass.stands", g.stand_rows);
  bind_panes(device, g);

  g.pictures.clear();
  g.picture_groups.clear();
  for (const glass::Picture& p : pictures) {
    wgpu::Texture coat = picture_map(device, "glass.coat", p.coat, p.width, p.height, true);
    wgpu::Texture form = picture_map(device, "glass.form", p.form, p.width, p.height, false);
    g.picture_groups.push_back(
        make_group(device, "glass.picture", g.picture_layout,
                   {coat.CreateView(), form.CreateView(), g.picture_sampler}));
    g.pictures.push_back(std::move(coat));
    g.pictures.push_back(std::move(form));
  }
}

const GlassWork& prepare_glass(gpu::Device& device, Glass& g, const FrameView& view,
                               const FrameUniforms& frame, std::span<const GlassLamp> lamps,
                               std::span<const uint8_t> hidden, bool figures) {
  g.order.clear();
  g.work = {};
  g.soften = false;
  g.mirror.on = false;
  ++g.frame;
  if (g.plan.sheets.empty()) return g.work;
  const CameraMatrices cam = camera_matrices(
      view, static_cast<double>(frame.size[0]) / static_cast<double>(frame.size[1]));
  std::vector<std::pair<double, uint32_t>> seen;
  for (size_t i = 0; i < g.plan.sheets.size(); ++i) {
    glass::Sheet& s = g.plan.sheets[i];
    if (!(s.round[0] > 0)) continue;
    glass::turn_column(s, view.eye);
    float row[12];
    put(&row[0], s.middle, s.thick);
    put(&row[4], s.normal, static_cast<double>(s.kind));
    put(&row[8], s.across, s.half[0]);
    device.queue.WriteBuffer(g.sheets, i * sizeof(SheetRow), row, sizeof row);
  }
  for (uint32_t i = 0; i < g.plan.sheets.size(); ++i) {
    const glass::Sheet& s = g.plan.sheets[i];
    if (i < hidden.size() && hidden[i]) continue;
    if (s.kind != glass::Kind::portal && s.picture >= g.picture_groups.size()) continue;
    const Vec3 to{view.eye[0] - s.middle.x, view.eye[1] - s.middle.y, view.eye[2] - s.middle.z};
    if (dot(to, s.normal) <= 1e-4) continue;
    const Glass::Bounds& b = g.bounds[i];
    if (!box_in_view(cam, view.eye, b.lo, b.hi)) continue;
    double d2 = 0;
    for (int k = 0; k < 3; ++k) {
      const double d = view.eye[k] - std::clamp(view.eye[k], b.lo[k], b.hi[k]);
      d2 += d * d;
    }
    seen.emplace_back(d2, i);
  }
  std::stable_sort(seen.begin(), seen.end(),
                   [](const auto& a, const auto& b) { return a.first > b.first; });
  for (const auto& [d2, i] : seen) g.order.push_back(i);

  const double now = view.time_s;
  follow_glass_clock(g, now);
  keep_rooms(g, wanted(g, view.eye), now);
  for (int f = g.work.first; f < g.work.first + g.work.count; ++f) {
    FrameUniforms u = frame;
    cube_face_uniforms(u, g.work.eye, f, g.settings.size);
    device.queue.WriteBuffer(g.face_uniforms[f], 0, &u, sizeof u);
  }

  pick_glass_shape(device, g, view.eye, frame);
  if (figures && g.settings.figures) pick_mirror(g, view, frame);
  if (g.mirror.on)
    device.queue.WriteBuffer(g.mirror.uniforms, 0, &g.mirror.view, sizeof g.mirror.view);

  for (size_t i = 3; i < g.stand_rows.size(); i += 4) g.stand_rows[i] = -1.0f;
  for (size_t r = 0; r < g.kept.size(); ++r) {
    const Glass::Kept& k = g.kept[r];
    if (!k.ready) continue;
    const double in =
        g.settings.fade_s > 0 ? std::clamp((now - k.since) / g.settings.fade_s, 0.0, 1.0) : 1;
    g.stand_rows[4 * static_cast<size_t>(k.stand) + 3] =
        static_cast<float>(static_cast<double>(r) + 0.99 * in);
  }
  device.queue.WriteBuffer(g.stands, 0, g.stand_rows.data(), g.stand_rows.size() * sizeof(float));

  LampRow rows[kMaxGlassLamps]{};
  const size_t count = std::min<size_t>(lamps.size(), kMaxGlassLamps);
  for (size_t i = 0; i < count; ++i) {
    for (int k = 0; k < 3; ++k) {
      rows[i].at[k] = static_cast<float>(lamps[i].at[k]);
      rows[i].light[k] = lamps[i].light[k];
    }
    rows[i].light[3] = lamps[i].in_white ? 1.0f : 0.0f;
    rows[i].at[3] = static_cast<float>(std::max(lamps[i].size, 0.005));
    const float aimed[4] = {lamps[i].image, lamps[i].cone_cos[0], lamps[i].cone_cos[1],
                            lamps[i].reach > 0 ? 1.0f / lamps[i].reach : 0.0f};
    std::copy_n(aimed, 4, rows[i].image);
    std::copy_n(lamps[i].dir, 3, rows[i].aim);
    rows[i].aim[3] = lamps[i].core * lamps[i].core;
  }
  device.queue.WriteBuffer(g.lamps, 0, rows, sizeof rows);
  const Params p{
      static_cast<float>(g.settings.reflect),
      static_cast<float>(g.settings.dirt),
      static_cast<float>(g.rooms.levels - 1),
      static_cast<float>(g.rooms.size),
      static_cast<float>(2 * std::tan(view.fov_y / 2) / static_cast<double>(frame.size[1])),
      static_cast<float>(count),
      static_cast<float>(g.settings.waver),
      static_cast<float>(view.time_s),
      {static_cast<float>(g.mirror.normal[0]), static_cast<float>(g.mirror.normal[1]),
       static_cast<float>(g.mirror.normal[2]), static_cast<float>(g.mirror.from)},
      {g.mirror.on ? 1.0f : 0.0f, static_cast<float>(view.near_m),
       static_cast<float>(g.settings.behind), g.shape.picked.empty() ? 0.0f : 1.0f}};
  device.queue.WriteBuffer(g.params, 0, &p, sizeof p);
  return g.work;
}

double glass_lamp_lights(const GlassLamp& lamp, const double at[3], double least) {
  const double to[3] = {lamp.at[0] - at[0], lamp.at[1] - at[1], lamp.at[2] - at[2]};
  const double d2 = to[0] * to[0] + to[1] * to[1] + to[2] * to[2];
  const double d = std::sqrt(d2), inner = static_cast<double>(lamp.cone_cos[0]),
               outer = static_cast<double>(lamp.cone_cos[1]), core = static_cast<double>(lamp.core),
               reach = static_cast<double>(lamp.reach);
  double share = 1;
  if (outer > -1) {
    double along = 0;
    for (int k = 0; k < 3; ++k) along -= to[k] * static_cast<double>(lamp.dir[k]);
    const double x =
        std::clamp((along / std::max(d, 1e-4) - outer) / std::max(inner - outer, 1e-4), 0.0, 1.0);
    share = x * x * (3 - 2 * x);
  }
  if (reach > 0) {
    const double q2 = d2 / (reach * reach), near = std::max(1 - q2 * q2, 0.0);
    share *= near * near;
  }
  return share / (std::max(d2, least) + core * core);
}

double glass_sheet_fills(const Glass& g, size_t i, const double eye[3]) {
  return fills(g.plan.sheets[i], g.bounds[i], eye);
}

void set_glass_level(gpu::Device& device, Glass& g, std::span<const float> corners, uint32_t still,
                     std::span<const float> sky) {
  GlassShape& s = g.shape;
  s.corners.assign(corners.begin(), corners.end());
  s.level = static_cast<uint32_t>(corners.size() / 3);
  s.still = std::min(still, s.level);
  s.corners.insert(s.corners.end(), sky.begin(), sky.end());
  s.vertices = {};
  if (!s.corners.empty()) {
    s.vertices = make_buffer(device, "glass.shape.level", s.corners.size() * sizeof(float),
                             BU::Vertex | BU::CopyDst);
    device.queue.WriteBuffer(s.vertices, 0, s.corners.data(), s.corners.size() * sizeof(float));
  }
  for (GlassShape::Plane& p : s.planes) p.made = false;
  s.picked.clear();
  bind_glass_shape(device, s);
  bind_panes(device, g);
}

int glass_rooms_ready(const Glass& g) {
  return static_cast<int>(
      std::count_if(g.kept.begin(), g.kept.end(), [](const Glass::Kept& k) { return k.ready; }));
}

void encode_glass_keep(const Glass& g, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                       wgpu::CommandEncoder& encoder, int face) {
  // A face looked at again comes in over the old one by half.
  encode_room_probe_keep(g.rooms, pipelines, rec, encoder, face, "glass.keep", face - g.work.first,
                         g.work.count, g.work.room, g.work.again ? 0.5 : 1.0);
}

void encode_glass_soften(const Glass& g, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                         wgpu::CommandEncoder& encoder) {
  if (g.soften) encode_room_probe_soften(g.rooms, pipelines, rec, encoder, g.work.room);
}

void draw_glass(const Glass& g, const gpu::PipelineSet& pipelines, OverPass& over,
                const FrameGroup& frame) {
  // The portals' water is drawn by its own pass (render/portal_water.hpp).
  const auto pane = [&](uint32_t i) { return g.plan.sheets[i].kind != glass::Kind::portal; };
  if (std::none_of(g.order.begin(), g.order.end(), pane)) return;
  wgpu::RenderPassEncoder& pass = over.open();
  pass.SetBindGroup(0, frame.surface);
  pass.SetBindGroup(1, g.pane_group);
  for (const uint32_t i : g.order) {
    if (!pane(i)) continue;
    const glass::Sheet& s = g.plan.sheets[i];
    pass.SetBindGroup(2, g.picture_groups[s.picture]);
    pass.SetPipeline(pipelines.render(g.p_through));
    pass.Draw(s.corners, 1, s.first_corner);
    pass.SetPipeline(pipelines.render(g.p_light));
    pass.Draw(s.corners, 1, s.first_corner);
    over.rec.current().draws += 2;
  }
}

}  // namespace ge::render
