// Lava's lakes on the GPU: the pipelines, the skins, the steps and their maps, the blobs.
//
// ge:summary Lava's resources, pipelines, steps, raft and heat maps and its bubbles and drops
// ge:keywords render lava lake rafts heat-map skins compute steps blobs upload
// ge:skill render water
// ge:test tests/render_lava_test.cpp
#include "render/lava.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "render/lava.wgsl.hpp"
#include "render/lava_air.hpp"
#include "render/lava_field.wgsl.hpp"
#include "render/lava_skin.wgsl.hpp"

namespace ge::render {

namespace {

constexpr double kTile = water::kRaftTile;
constexpr int kWarmSteps = 14;                     // the coarse steps a cold heat map is given
constexpr double kWarmStep = 0.3;                  // s: each of them
constexpr int kStepsMost = 12;                     // steps a frame runs, the rest let go
constexpr int64_t kMotionEvery = 6;                // steps between two uploads of the melt's motion
constexpr double kFlightStep = 1.0 / 60;           // s: between two looks at the room over a drop
constexpr double kDropSeen = 2000;                 // radii off: farther a drop is under a pixel
constexpr double kDropStands = 1.5;                // a drop's reach over its middle, of its radius
enum StepKind : uint8_t { kFirst, kRest, kWarm };  // `Lava::Lake::step_groups`

struct GpuRaft {
  float at[4], turn[4], sink[4], go[4];  // wgsl/lava_rafts.wgsl's RaftRow
};
struct GpuStamp {
  float at[4], push[4];
};

void put(float* out, double a, double b, double c, double d) {
  out[0] = static_cast<float>(a);
  out[1] = static_cast<float>(b);
  out[2] = static_cast<float>(c);
  out[3] = static_cast<float>(d);
}

double mark_of(uint32_t id) {
  uint32_t h = id * 2654435761u;
  h ^= h >> 15;
  return static_cast<double>((h * 2246822519u) >> 8) / 16777216.0;
}

uint32_t mips_of(uint32_t side) {
  uint32_t n = 1;
  while (side >>= 1) ++n;
  return n;
}

wgpu::TextureView level(const wgpu::Texture& t, uint32_t mip) {
  wgpu::TextureViewDescriptor d{};
  d.baseMipLevel = mip;
  d.mipLevelCount = 1;
  return t.CreateView(&d);
}

void write_lake(gpu::Device& device, const Lava::Lake& l, const wgpu::Buffer& to, double ahead,
                double step, double stamps, double blobs) {
  LavaGpuLake row{};
  put(row.now, l.lake.t, ahead, static_cast<double>(l.lake.rafts.size()), blobs);
  put(row.step, step, stamps, l.lake.spec.life, l.lake.spec.plate);
  device.queue.WriteBuffer(to, 0, &row, sizeof row);
}

// The rafts and the cells the raft map reads them by.
void upload_rafts(gpu::Device& device, const Lava::Lake& l) {
  const water::LavaLake& lake = l.lake;
  std::vector<GpuRaft> rows(std::max<size_t>(lake.rafts.size(), 1));
  for (size_t i = 0; i < lake.rafts.size(); ++i) {
    const water::Raft& r = lake.rafts[i];
    GpuRaft& g = rows[i];
    put(g.at, r.x, r.z, r.r, std::min(r.age / lake.spec.life, 1.0));
    put(g.turn, std::cos(r.angle), std::sin(r.angle), r.spin, r.sink);
    put(g.sink, std::cos(r.sink_dir), std::sin(r.sink_dir), r.heat, mark_of(r.id));
    put(g.go, r.vx, r.vz, std::min(r.squeeze, 1.0), 0);
  }
  device.queue.WriteBuffer(l.rafts, 0, rows.data(), rows.size() * sizeof(GpuRaft));
  std::vector<uint32_t> cells;
  cells.reserve(2 + lake.start.size() + lake.order.size());
  cells.push_back(static_cast<uint32_t>(lake.cells));
  for (const int s : lake.start) cells.push_back(static_cast<uint32_t>(s));
  for (const int s : lake.order) cells.push_back(static_cast<uint32_t>(s));
  device.queue.WriteBuffer(l.cells, 0, cells.data(), cells.size() * sizeof(uint32_t));
}

void upload_motion(gpu::Device& device, const Lava::Lake& l) {
  constexpr uint32_t side = water::kMeltSide;
  std::vector<uint16_t> texels(size_t{side} * side * 4);
  const auto swell = static_cast<float>(1 / std::max(l.lake.swell_rms, 1e-9));
  for (size_t i = 0; i < l.lake.melt.size(); ++i) {
    texels[i * 4] = float_to_half(l.lake.melt[i][0]);
    texels[i * 4 + 1] = float_to_half(l.lake.melt[i][1]);
    texels[i * 4 + 2] = float_to_half(l.lake.melt[i][2] * swell);
    texels[i * 4 + 3] = 0;
  }
  wgpu::TexelCopyTextureInfo to{};
  to.texture = l.motion;
  wgpu::TexelCopyBufferLayout layout{};
  layout.bytesPerRow = side * 8;
  layout.rowsPerImage = side;
  const wgpu::Extent3D size{side, side, 1};
  device.queue.WriteTexture(&to, texels.data(), texels.size() * 2, &layout, &size);
}

// The step's stamps, the hottest and widest kept when there are too many.
size_t upload_stamps(gpu::Device& device, Lava::Lake& l) {
  std::vector<water::LavaStamp>& from = l.lake.stamps;
  if (from.size() > kLavaStampsMost) {
    std::stable_sort(
        from.begin(), from.end(),
        [](const water::LavaStamp& a, const water::LavaStamp& b) { return a.radius > b.radius; });
    from.resize(kLavaStampsMost);
  }
  std::array<GpuStamp, kLavaStampsMost> rows{};
  for (size_t i = 0; i < from.size(); ++i) {
    put(rows[i].at, from[i].x, from[i].z, from[i].radius, from[i].heat);
    put(rows[i].push, from[i].push, 0, 0, 0);
  }
  const size_t n = from.size();
  if (n > 0) device.queue.WriteBuffer(l.stamps, 0, rows.data(), n * sizeof(GpuStamp));
  from.clear();
  return n;
}

bool open_at(const LavaPool& p, double x, double z) {
  if (x <= p.box[0] || x >= p.box[2] || z <= p.box[1] || z >= p.box[3]) return false;
  if (p.cover == nullptr || p.cover_x <= 0 || p.cover_z <= 0) return true;
  const int i = std::clamp(static_cast<int>((x - p.box[0]) / (p.box[2] - p.box[0]) * p.cover_x), 0,
                           p.cover_x - 1);
  const int k = std::clamp(static_cast<int>((z - p.box[1]) / (p.box[3] - p.box[1]) * p.cover_z), 0,
                           p.cover_z - 1);
  const auto bit = static_cast<uint32_t>(k * p.cover_x + i);
  return ((p.cover[bit / 32] >> (bit % 32)) & 1u) != 0;
}

// Every copy of the tile's point (x, z) inside the pool and in reach of the eye.
template <typename F>
void each_copy(const LavaPool& p, const FrameView& view, double x, double z, F&& f) {
  const double wx = x - p.offset[0], wz = z - p.offset[1];
  const double x0 = std::max(p.box[0], view.eye[0] - kLavaBlobReach);
  const double x1 = std::min(p.box[2], view.eye[0] + kLavaBlobReach);
  const double z0 = std::max(p.box[1], view.eye[2] - kLavaBlobReach);
  const double z1 = std::min(p.box[3], view.eye[2] + kLavaBlobReach);
  const auto least = [](double low, double at) {
    return static_cast<int>(std::ceil((low - at) / kTile));
  };
  for (int i = least(x0, wx); wx + i * kTile < x1; ++i)
    for (int k = least(z0, wz); wz + k * kTile < z1; ++k) f(wx + i * kTile, wz + k * kTile);
}

// Whether a bubble of radius `size` at (x, z) has the room to swell: over its middle, and
// where a floor's edge would cut its flank.
bool swells_free(const LavaPool& p, double x, double z, double size) {
  if (lava_room(p, x, z) < size) return false;
  const double off = 0.7 * size;
  const double ways[4][2] = {{off, 0}, {-off, 0}, {0, off}, {0, -off}};
  return std::none_of(ways, ways + 4, [&](const double(&w)[2]) {
    const double room = lava_room(p, x + w[0], z + w[1]);
    return room > 0 && room < off;  // no room at all is a bank, which hides what is in it
  });
}

void gather_blobs(const Lava::Lake& l, const FrameView& view, double now, LavaPool& p,
                  std::vector<LavaGpuBlob>& out) {
  p.first = static_cast<uint32_t>(out.size());
  for (const water::LavaBubble& b : l.lake.bubbles) {
    const double u = std::clamp((now - b.born) / b.swell, 0.0, 1.0);
    each_copy(p, view, b.x, b.z, [&](double x, double z) {
      if (out.size() >= kLavaBlobsMost || !open_at(p, x, z) || !swells_free(p, x, z, b.size))
        return;
      // It breathes as it swells: gas coming up under it in gulps.
      const double r = b.size * std::sqrt(u) * (1 + 0.05 * std::sin(9 * u * b.swell));
      LavaGpuBlob g{};
      put(g.at, x, p.level - 0.12 * r, z, r);
      put(g.more, u, mark_of(b.seed), now - b.born, 0);
      out.push_back(g);
    });
  }
  for (const water::LavaDrop& d : l.lake.drops) {
    const double s = now - d.t0;
    if (s < 0 || now > d.down) continue;
    const double fx = d.vx * s, fz = d.vz * s;
    const double y = d.vy * s - 0.5 * water::kLavaGravity * s * s;
    each_copy(p, view, d.x, d.z, [&](double x, double z) {
      if (out.size() >= kLavaBlobsMost || !open_at(p, x, z) || !open_at(p, x + fx, z + fz) ||
          !lava_drop_flies(p, d, x, z, s))
        return;
      const double to[3] = {x + fx - view.eye[0], p.level + y - view.eye[1], z + fz - view.eye[2]};
      if (std::hypot(to[0], to[1], to[2]) > kDropSeen * d.size) return;
      LavaGpuBlob g{};
      put(g.at, x + fx, p.level + y, z + fz, d.size);
      put(g.go, d.vx, d.vy - water::kLavaGravity * s, d.vz, 1);
      put(g.more, s / std::max(d.down - d.t0, 1e-3), mark_of(d.seed), s, 0);
      out.push_back(g);
    });
  }
  p.blobs = static_cast<uint32_t>(out.size()) - p.first;
}

void make_skins(const Lava& lava, const gpu::PipelineSet& pipelines, wgpu::ComputePassEncoder& pass,
                FrameRecorder& rec) {
  for (size_t i = 0; i < lava.skin_groups.size(); ++i) {
    const auto mip = static_cast<uint32_t>(i / 2);
    pass.SetPipeline(pipelines.compute(mip > 0  ? lava.p_half
                                       : i == 0 ? lava.p_crust
                                                : lava.p_melt));
    pass.SetBindGroup(0, lava.skin_groups[i]);
    const uint32_t n = (std::max(kLavaSkinSide >> mip, 1u) + 7) / 8;
    pass.DispatchWorkgroups(n, n);
    ++rec.current().dispatches;
  }
}

}  // namespace

double lava_room(const LavaPool& p, double x, double z) {
  constexpr double kOpen = 1e9;
  if (p.tops == nullptr || p.tops_x <= 0 || p.tops_z <= 0) return kOpen;
  const auto cell = [](double at, double low, double high, int n) {
    return std::clamp(static_cast<int>((at - low) / (high - low) * n), 0, n - 1);
  };
  const int i = cell(x, p.box[0], p.box[2], p.tops_x), k = cell(z, p.box[1], p.box[3], p.tops_z);
  const uint8_t top =
      p.tops[static_cast<size_t>(k) * static_cast<size_t>(p.tops_x) + static_cast<size_t>(i)];
  return top == kAirOpen ? kOpen : top * kAirTopStep;
}

bool lava_drop_flies(const LavaPool& p, const water::LavaDrop& d, double x, double z, double s) {
  if (p.tops == nullptr) return true;
  // At moments of its own clock, the one just ahead included, so every frame agrees.
  const int last = static_cast<int>(std::ceil(std::min(s, d.down - d.t0) / kFlightStep));
  for (int k = 0; k <= last; ++k) {
    const double t = k * kFlightStep;
    const double y = d.vy * t - 0.5 * water::kLavaGravity * t * t;
    if (lava_room(p, x + d.vx * t, z + d.vz * t) < y + kDropStands * d.size) return false;
  }
  return true;
}

wgpu::Buffer make_grid_indices(gpu::Device& device, const char* label, uint32_t side) {
  std::vector<uint32_t> idx;
  idx.reserve(size_t{side} * side * 6);
  const uint32_t n = side + 1;
  for (uint32_t y = 0; y < side; ++y) {
    for (uint32_t x = 0; x < side; ++x) {
      const uint32_t a = y * n + x, b = a + 1, c = a + n, d = c + 1;
      idx.insert(idx.end(), {a, c, b, b, c, d});
    }
  }
  wgpu::Buffer buffer =
      make_buffer(device, label, idx.size() * sizeof(uint32_t), wgpu::BufferUsage::Index);
  device.queue.WriteBuffer(buffer, 0, idx.data(), idx.size() * sizeof(uint32_t));
  return buffer;
}

void create_lava(gpu::Device& device, gpu::PipelineSet& pipelines, Lava& lava,
                 const wgpu::BindGroupLayout& frame, const wgpu::BindGroupLayout& body) {
  lava.map_layout =
      make_layout(device, "lava.maps",
                  {Slot::uniform, Slot::storage_shade, Slot::storage_shade, Slot::storage_shade,
                   Slot::texture, Slot::texture, Slot::texture_raw, Slot::sampler, Slot::store_2d},
                  wgpu::ShaderStage::Compute);
  lava.skin_layout = make_layout(device, "lava.skin", {Slot::store_2d, Slot::texture_raw},
                                 wgpu::ShaderStage::Compute);
  lava.draw_layout =
      make_layout(device, "lava",
                  {Slot::uniform, Slot::storage_read, Slot::texture_raw, Slot::texture,
                   Slot::texture, Slot::texture, Slot::texture, Slot::sampler, Slot::storage_read},
                  wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  const auto compute = [&](std::string_view text, const char* entry, std::string_view label,
                           const wgpu::BindGroupLayout& layout) {
    wgpu::ComputePipelineDescriptor cd{};
    cd.label = wgpu::StringView(label);
    cd.layout = make_pipeline_layout(device, label, {layout});
    cd.compute.module = gpu::create_shader(device, text, label);
    cd.compute.entryPoint = entry;
    return pipelines.add_compute(device, cd);
  };
  lava.p_map = compute(wgsl::lava_field, "cs_map", "lava.map", lava.map_layout);
  lava.p_heat = compute(wgsl::lava_field, "cs_heat", "lava.heat", lava.map_layout);
  lava.p_crust = compute(wgsl::lava_skin, "cs_crust", "lava.crust", lava.skin_layout);
  lava.p_melt = compute(wgsl::lava_skin, "cs_melt", "lava.melt", lava.skin_layout);
  lava.p_half = compute(wgsl::lava_skin, "cs_half", "lava.half", lava.skin_layout);

  const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::lava, "lava");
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
  desc.label = "lava.draw";
  desc.layout = make_pipeline_layout(device, "lava.draw", {frame, body, lava.draw_layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.primitive.cullMode = wgpu::CullMode::None;
  desc.depthStencil = &depth;
  desc.fragment = &fragment;
  lava.p_draw = pipelines.add_render(device, desc);
  desc.label = "lava.blobs";
  desc.vertex.entryPoint = "vs_blob";
  fragment.entryPoint = "fs_blob";
  lava.p_blob = pipelines.add_render(device, desc);
  // From inside: a triangle over the screen, whatever the depth.
  depth.depthWriteEnabled = false;
  depth.depthCompare = wgpu::CompareFunction::Always;
  desc.label = "lava.under";
  desc.vertex.entryPoint = "vs_under";
  fragment.entryPoint = "fs_under";
  lava.p_under = pipelines.add_render(device, desc);

  lava.indices = make_grid_indices(device, "lava.indices", kLavaGrid);
  wgpu::SamplerDescriptor sd{};
  sd.label = "lava";
  sd.addressModeU = sd.addressModeV = wgpu::AddressMode::Repeat;
  sd.magFilter = sd.minFilter = wgpu::FilterMode::Linear;
  sd.mipmapFilter = wgpu::MipmapFilterMode::Linear;
  sd.maxAnisotropy = 4;
  lava.skin_sampler = device.device.CreateSampler(&sd);
  const auto usage = wgpu::TextureUsage::StorageBinding | wgpu::TextureUsage::TextureBinding;
  const uint32_t mips = mips_of(kLavaSkinSide);
  lava.crust = make_texture(device, "lava.crust", kLavaSkinSide, kLavaSkinSide, 1,
                            wgpu::TextureFormat::RGBA16Float, usage, mips);
  lava.melt = make_texture(device, "lava.melt", kLavaSkinSide, kLavaSkinSide, 1,
                           wgpu::TextureFormat::RGBA16Float, usage, mips);
  // A mip reads the one over it; the first, which reads none, is given the last.
  for (uint32_t m = 0; m < mips; ++m)
    for (const wgpu::Texture* t : {&lava.crust, &lava.melt})
      lava.skin_groups.push_back(make_group(device, "lava.skin", lava.skin_layout,
                                            {level(*t, m), level(*t, m > 0 ? m - 1 : mips - 1)}));
}

int lava_lake(gpu::Device& device, Lava& lava, double plate, double cover, double life) {
  // Held to what make_lava takes, so a look past it still finds its lake again.
  plate = std::clamp(plate, 0.6, 6.0);
  cover = std::clamp(cover, 0.0, 0.97);
  life = std::max(life, 8.0);
  for (size_t i = 0; i < lava.lakes.size(); ++i) {
    const water::RaftSpec& s = lava.lakes[i].lake.spec;
    if (std::abs(s.plate - plate) < 0.05 && std::abs(s.cover - cover) < 0.02 &&
        std::abs(s.life - life) < 5)
      return static_cast<int>(i);
  }
  Lava::Lake l;
  water::RaftSpec spec;
  spec.plate = plate;
  spec.cover = cover;
  spec.life = life;
  // The colder the lake the less of it shows, and the slower and quieter it is.
  const double lively = std::clamp((1 - cover) / 0.38, 0.1, 1.5);
  spec.speed *= 0.4 + 0.6 * lively;
  spec.temper = lively;
  l.lake = water::make_lava(spec);

  const auto uniform = [&](const char* label) {
    return make_buffer(device, label, sizeof(LavaGpuLake), wgpu::BufferUsage::Uniform);
  };
  l.now = uniform("lava.now");
  l.first = uniform("lava.first");
  l.rest = uniform("lava.rest");
  l.warm = uniform("lava.warm");
  constexpr auto kStorage = wgpu::BufferUsage::Storage;
  l.rafts = make_buffer(device, "lava.rafts", water::kRaftsMost * sizeof(GpuRaft), kStorage);
  l.cells = make_buffer(device, "lava.cells",
                        (2 + l.lake.start.size() + water::kRaftsMost) * sizeof(uint32_t), kStorage);
  l.stamps = make_buffer(device, "lava.stamps", kLavaStampsMost * sizeof(GpuStamp), kStorage);
  l.blobs = make_buffer(device, "lava.blobs", kLavaBlobsMost * sizeof(LavaGpuBlob), kStorage);
  constexpr auto kHalf = wgpu::TextureFormat::RGBA16Float;
  const auto stored = wgpu::TextureUsage::StorageBinding | wgpu::TextureUsage::TextureBinding;
  l.motion = make_texture(device, "lava.motion", water::kMeltSide, water::kMeltSide, 1, kHalf,
                          wgpu::TextureUsage::CopyDst | wgpu::TextureUsage::TextureBinding);
  l.map = make_texture(device, "lava.map", kLavaMapSide, kLavaMapSide, 1, kHalf, stored);
  for (wgpu::Texture& t : l.heats)
    t = make_texture(device, "lava.heat", kLavaHeatSide, kLavaHeatSide, 1, kHalf, stored);

  const wgpu::TextureView motion = l.motion.CreateView(), map = l.map.CreateView();
  const wgpu::TextureView heats[2] = {l.heats[0].CreateView(), l.heats[1].CreateView()};
  // The raft map is written with a skin in its own place among what is read (it reads no map).
  l.map_group = make_group(
      device, "lava.map", lava.map_layout,
      {l.rest, l.rafts, l.cells, l.stamps, motion, heats[0], motion, lava.skin_sampler, map});
  const wgpu::Buffer* kinds[3] = {&l.first, &l.rest, &l.warm};
  for (int k = 0; k < 3; ++k)
    for (int h = 0; h < 2; ++h)
      l.step_groups[k][h] = make_group(device, "lava.heat", lava.map_layout,
                                       {*kinds[k], l.rafts, l.cells, l.stamps, motion, heats[h],
                                        map, lava.skin_sampler, heats[1 - h]});
  for (int h = 0; h < 2; ++h)
    l.draw_groups[h] = make_group(device, "lava", lava.draw_layout,
                                  {l.now, l.rafts, map, heats[h], lava.crust.CreateView(),
                                   lava.melt.CreateView(), motion, lava.skin_sampler, l.blobs});
  lava.lakes.push_back(std::move(l));
  return static_cast<int>(lava.lakes.size()) - 1;
}

std::array<double, 2> lava_offset(double level, double flow_x, double flow_z, double t) {
  const auto key = static_cast<uint32_t>(static_cast<int64_t>(std::llround(level * 100)));
  const double x = mark_of(key + 1) * kTile - std::fmod(flow_x * t, kTile);
  const double z = mark_of(key + 77) * kTile - std::fmod(flow_z * t, kTile);
  return {water::tile_wrap(x), water::tile_wrap(z)};
}

namespace {

// The lake stepped to the frame's time; the steps run.
int step_to(Lava::Lake& l, double time_s) {
  const double behind = time_s - l.epoch - l.lake.t;
  if (!l.started || behind < -1e-6 || behind > kLavaBehind) {
    l.epoch = time_s - l.lake.t;
    l.started = true;
    if (std::abs(behind) > 2) l.cold = true;
  }
  int run = 0;
  while (run < kStepsMost && time_s - l.epoch - l.lake.t >= water::kRaftStep - 1e-9) {
    for (const water::LavaTouch& w : l.wades) water::touch_lava(l.lake, w);
    for (const water::LavaTouch& h : l.hits) water::touch_lava(l.lake, h);
    l.hits.clear();
    water::step_lava(l.lake);
    ++run;
  }
  if (run == kStepsMost) l.epoch = std::max(l.epoch, time_s - l.lake.t);
  l.wades.clear();
  return run;
}

}  // namespace

void prepare_lava(gpu::Device& device, Lava& lava, const FrameView& view,
                  std::span<LavaPool> pools) {
  for (Lava::Lake& l : lava.lakes) l.wanted = false;
  for (const LavaPool& p : pools) lava.lakes[static_cast<size_t>(p.lake)].wanted = true;
  for (size_t at = 0; at < lava.lakes.size(); ++at) {
    Lava::Lake& l = lava.lakes[at];
    const int64_t was = l.lake.steps;
    const int run = step_to(l, view.time_s);
    if (!l.wanted) {
      l.steps = 0;
      // Unseen, its maps rest, and what struck it meanwhile leaves no mark in them.
      l.lake.stamps.clear();
      continue;
    }
    if (l.drawn_at < 0 || std::abs(view.time_s - l.drawn_at) > 2) l.cold = true;
    l.drawn_at = view.time_s;
    if (run > 0 || l.cold) {
      l.steps = std::min(l.steps + run, kStepsMost);
      upload_rafts(device, l);
      if (l.cold || l.lake.steps / kMotionEvery != was / kMotionEvery) upload_motion(device, l);
      const auto stamps = static_cast<double>(run > 0 ? upload_stamps(device, l) : 0);
      write_lake(device, l, l.first, 0, water::kRaftStep, stamps, 0);
      write_lake(device, l, l.rest, 0, water::kRaftStep, 0, 0);
      write_lake(device, l, l.warm, 0, kWarmStep, 0, 0);
    }
    const double ahead = std::clamp(view.time_s - l.epoch - l.lake.t, 0.0, water::kRaftStep);
    l.ahead = ahead;
    std::vector<LavaGpuBlob> blobs;
    for (LavaPool& p : pools)
      if (p.lake == static_cast<int>(at)) gather_blobs(l, view, l.lake.t + ahead, p, blobs);
    if (!blobs.empty())
      device.queue.WriteBuffer(l.blobs, 0, blobs.data(), blobs.size() * sizeof(LavaGpuBlob));
    write_lake(device, l, l.now, ahead, water::kRaftStep, 0, static_cast<double>(blobs.size()));
  }
}

void encode_lava_maps(const Lava& lava, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                      wgpu::CommandEncoder& encoder,
                      const std::function<void(wgpu::ComputePassEncoder&)>& after) {
  const auto due = [](const Lava::Lake& l) { return l.wanted && (l.cold || l.steps > 0); };
  if (!after && std::none_of(lava.lakes.begin(), lava.lakes.end(), due)) {
    rec.idle(encoder, "lava.maps");
    return;
  }
  wgpu::ComputePassEncoder pass = rec.compute(encoder, "lava.maps");
  if (!lava.skins_made) make_skins(lava, pipelines, pass, rec);
  lava.skins_made = true;
  for (const Lava::Lake& l : lava.lakes) {
    if (!due(l)) continue;
    pass.SetPipeline(pipelines.compute(lava.p_map));
    pass.SetBindGroup(0, l.map_group);
    pass.DispatchWorkgroups(kLavaMapSide / 8, kLavaMapSide / 8);
    pass.SetPipeline(pipelines.compute(lava.p_heat));
    const int warm = l.cold ? kWarmSteps : 0;
    for (int k = 0; k < warm + l.steps; ++k) {
      const int kind = k < warm ? kWarm : k == warm ? kFirst : kRest;
      pass.SetBindGroup(0, l.step_groups[kind][l.heat]);
      pass.DispatchWorkgroups(kLavaHeatSide / 8, kLavaHeatSide / 8);
      l.heat = 1 - l.heat;
    }
    rec.current().dispatches += static_cast<uint32_t>(1 + warm + l.steps);
    l.steps = 0;
    l.cold = false;
  }
  if (after) after(pass);
  pass.End();
}

const wgpu::BindGroup& lava_group(const Lava& lava, int lake) {
  const Lava::Lake& l = lava.lakes[static_cast<size_t>(lake)];
  return l.draw_groups[l.heat];
}

}  // namespace ge::render
