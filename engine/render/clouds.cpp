// The cloud's noise made and read on the CPU, the frame block's rows, the noise's texture, and the
// cloud pass's pipeline, group and encode.
//
// ge:summary The cloud's noise, its rows in the frame block, its texture and its pass
// ge:keywords render clouds cloud-noise value-noise fbm quantile cut cloud_rows encode_clouds
// ge:skill render
// ge:test tests/render_clouds_test.cpp
#include "render/clouds.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

#include "core/libm/libm.hpp"
#include "core/parallel.hpp"
#include "render/bakes.hpp"
#include "render/clouds.wgsl.hpp"

namespace ge::render {

namespace {

constexpr int kN = kCloudNoiseSize;

// An integer lattice point's value, 0..1: a 32-bit mix of its wrapped coordinates and octave.
double lattice(int x, int y, int z, int period, uint32_t octave) {
  const auto wrap = [period](int v) {
    return static_cast<uint32_t>(((v % period) + period) % period);
  };
  uint32_t h =
      wrap(x) * 0x8da6b343u ^ wrap(y) * 0xd8163841u ^ wrap(z) * 0xcb1ab31fu ^ octave * 0x165667b1u;
  h ^= h >> 15;
  h *= 0x2c1b3c6du;
  h ^= h >> 12;
  h *= 0x297a2d39u;
  h ^= h >> 15;
  return static_cast<double>(h >> 8) / 16777216.0;
}

double quintic(double t) { return t * t * t * (t * (t * 6 - 15) + 10); }

// Value noise of `period` cells across the tile at the tile point (u, v, w), 0..1.
double value_noise(double u, double v, double w, int period, uint32_t octave) {
  const double x = u * period, y = v * period, z = w * period;
  const double fx = std::floor(x), fy = std::floor(y), fz = std::floor(z);
  const int ix = static_cast<int>(fx), iy = static_cast<int>(fy), iz = static_cast<int>(fz);
  const double tx = quintic(x - fx), ty = quintic(y - fy), tz = quintic(z - fz);
  double c[2][2];
  for (int j = 0; j < 2; ++j)
    for (int k = 0; k < 2; ++k) {
      const double a = lattice(ix, iy + j, iz + k, period, octave);
      const double b = lattice(ix + 1, iy + j, iz + k, period, octave);
      c[j][k] = a + (b - a) * tx;
    }
  const double c0 = c[0][0] + (c[1][0] - c[0][0]) * ty;
  const double c1 = c[0][1] + (c[1][1] - c[0][1]) * ty;
  return c0 + (c1 - c0) * tz;
}

// The tile's kN^3 texels from `at(u, v, w)`, stretched so the lowest is 0 and the highest 255.
// Slices of z run side by side (every texel a pure function of its place), and the stretch reads
// the whole field after, so the bytes are the same for any number of workers.
template <class At>
std::vector<uint8_t> make_volume(At at) {
  std::vector<double> f(size_t{kN} * kN * kN);
  core::parallel_bands(size_t{kN}, core::default_workers(), [&](size_t z0, size_t z1) {
    for (size_t z = z0; z < z1; ++z)
      for (int y = 0; y < kN; ++y)
        for (int x = 0; x < kN; ++x) {
          const double u = (x + 0.5) / kN, v = (y + 0.5) / kN;
          const double w = (static_cast<double>(z) + 0.5) / kN;
          f[(z * kN + static_cast<size_t>(y)) * kN + static_cast<size_t>(x)] = at(u, v, w);
        }
  });
  double lo = 1e9, hi = -1e9;
  for (const double n : f) {
    lo = std::min(lo, n);
    hi = std::max(hi, n);
  }
  std::vector<uint8_t> out(f.size());
  for (size_t i = 0; i < f.size(); ++i)
    out[i] = static_cast<uint8_t>(std::lround((f[i] - lo) / (hi - lo) * 255.0));
  return out;
}

std::vector<uint8_t> make_noise() {
  // Three octaves at 8, 16 and 32 cells across the tile, each half the last.
  return make_volume([](double u, double v, double w) {
    double sum = 0, weight = 1, total = 0;
    for (uint32_t o = 0; o < 3; ++o) {
      sum += weight * value_noise(u, v, w, kCloudTileCells << o, o);
      total += weight;
      weight *= 0.5;
    }
    return sum / total;
  });
}

// Cellular (Worley) noise of `period` cells across the tile at the tile point (u, v, w), 0..1:
// one minus the distance to the nearest of the cells' points (one a cell, placed by the lattice's
// hash), over the cell's span. 1 at a point, falling to the boundaries between them: a billow.
double cell_noise(double u, double v, double w, int period, uint32_t octave) {
  const double x = u * period, y = v * period, z = w * period;
  const int ix = static_cast<int>(std::floor(x)), iy = static_cast<int>(std::floor(y)),
            iz = static_cast<int>(std::floor(z));
  double best = 9;
  for (int dz = -1; dz <= 1; ++dz)
    for (int dy = -1; dy <= 1; ++dy)
      for (int dx = -1; dx <= 1; ++dx) {
        const int cx = ix + dx, cy = iy + dy, cz = iz + dz;
        const double px = cx + lattice(cx, cy, cz, period, octave + 11);
        const double py = cy + lattice(cx, cy, cz, period, octave + 23);
        const double pz = cz + lattice(cx, cy, cz, period, octave + 37);
        const double d2 = (px - x) * (px - x) + (py - y) * (py - y) + (pz - z) * (pz - z);
        best = std::min(best, d2);
      }
  return std::max(0.0, 1.0 - std::sqrt(best));
}

std::vector<uint8_t> make_detail() {
  // Billows at 4, 8 and 16 cells across the tile, each half the last.
  return make_volume([](double u, double v, double w) {
    double sum = 0, weight = 1, total = 0;
    for (uint32_t o = 0; o < 3; ++o) {
      sum += weight * cell_noise(u, v, w, 4 << o, o);
      total += weight;
      weight *= 0.5;
    }
    return sum / total;
  });
}

// How many texels hold each byte, from the top: `above[b]` texels hold more than b.
const std::array<double, 256>& share_above() {
  static const std::array<double, 256> table = [] {
    std::array<double, 257> count{};
    for (uint8_t b : cloud_noise()) count[b] += 1;
    std::array<double, 256> above{};
    double sum = 0;
    for (int b = 255; b >= 0; --b) {
      above[static_cast<size_t>(b)] = sum / static_cast<double>(cloud_noise().size());
      sum += count[static_cast<size_t>(b)];
    }
    return above;
  }();
  return table;
}

double frac(double x) { return x - std::floor(x); }

// cloud_rows' drift and age within the tile, the shader's wind.z and wind.w. A warped layer's
// drift is kept within kWarpTiles tiles, the period of its reads at sevenths of the tile's scale.
double drift_in_tile(const CloudLayer& l) {
  const double tiles = l.drift_m / (l.cell_m * std::max(l.stretch, 1e-3) * kCloudTileCells);
  if (l.warp <= 0) return frac(tiles);
  return frac(tiles / kWarpTiles) * kWarpTiles;
}
double age_in_tile(const CloudLayer& l) { return frac(l.evolve / kCloudTileCells); }

// The layer's tile point (u, v) at age `w` pushed by its WARP (the shader's `cloud_warped`): reads
// of the noise set off from the column's own, at the tile's scale and at three sevenths of it,
// moving the point up to `warp` cells. The coarse read repeats only every kWarpTiles tiles, so
// the tile's cells, pushed a different way in each tile, never repeat across the sky; the
// drift is kept within those tiles, so its wrap stays seamless.
void warped(const CloudLayer& l, double& u, double& v, double w) {
  const double warp = std::clamp(l.warp, 0.0, 4.0);
  if (warp <= 0) return;
  constexpr double kCoarse = 3.0 / kWarpTiles;
  const double a = 0.5 * cloud_noise_at(u + 0.19, v + 0.53, w + 0.61) +
                   0.5 * cloud_noise_at(u * kCoarse + 0.41, v * kCoarse + 0.07, w + 0.29);
  const double b = 0.5 * cloud_noise_at(u + 0.67, v + 0.11, w + 0.83) +
                   0.5 * cloud_noise_at(u * kCoarse + 0.13, v * kCoarse + 0.89, w + 0.47);
  const double k = 2 * warp / kCloudTileCells;
  u += (a - 0.5) * k;
  v += (b - 0.5) * k;
}

// The noise a layer's column is cut from (the shader's `cloud_column_noise`): a warped layer's
// blended with a read at five sevenths of the tile's scale and spread back to the noise's range,
// so one tile's cells are never the next one's.
double column_noise(const CloudLayer& l, double u, double v, double w) {
  const double n = cloud_noise_at(u, v, w);
  if (l.warp <= 0) return n;
  constexpr double kFine = 5.0 / kWarpTiles;
  constexpr double kSpread = 1.4072;  // 1 / sqrt(0.55^2 + 0.45^2)
  const double m = cloud_noise_at(u * kFine + 0.23, v * kFine + 0.61, w + 0.37);
  return std::clamp(0.5 + (0.55 * n + 0.45 * m - 0.5) * kSpread, 0.0, 1.0);
}

}  // namespace

const std::vector<uint8_t>& cloud_noise() {
  static const std::vector<uint8_t> noise = make_noise();
  return noise;
}

const std::vector<uint8_t>& cloud_detail() {
  static const std::vector<uint8_t> detail = make_detail();
  return detail;
}

double cloud_noise_at(double u, double v, double w) {
  const std::vector<uint8_t>& n = cloud_noise();
  // As a linear sampler with repeat reads it: texel centres at (i + 0.5) / size.
  const double x = u * kN - 0.5, y = v * kN - 0.5, z = w * kN - 0.5;
  const double fx = std::floor(x), fy = std::floor(y), fz = std::floor(z);
  const double tx = x - fx, ty = y - fy, tz = z - fz;
  auto at = [&](double i, double j, double k) {
    const auto wrap = [](double c) {
      const int r = static_cast<int>(c) % kN;
      return static_cast<size_t>(r < 0 ? r + kN : r);
    };
    return n[(wrap(k) * kN + wrap(j)) * kN + wrap(i)] / 255.0;
  };
  double c[2][2];
  for (int j = 0; j < 2; ++j)
    for (int k = 0; k < 2; ++k) {
      const double a = at(fx, fy + j, fz + k), b = at(fx + 1, fy + j, fz + k);
      c[j][k] = a + (b - a) * tx;
    }
  const double c0 = c[0][0] + (c[1][0] - c[0][0]) * ty;
  const double c1 = c[0][1] + (c[1][1] - c[0][1]) * ty;
  return c0 + (c1 - c0) * tz;
}

double cloud_cut(double cover) {
  // The byte value with `cover` of the texels above it, between bytes by the share's slope.
  const double want = std::clamp(cover, 0.0, 1.0);
  if (want <= 0) return 1.0;
  if (want >= 1) return 0.0;
  const std::array<double, 256>& above = share_above();
  for (size_t b = 0; b < 255; ++b) {
    const double a0 = above[b], a1 = above[b + 1];
    if (a1 <= want && want <= a0) {
      const double t = a0 > a1 ? (a0 - want) / (a0 - a1) : 0.0;
      return (static_cast<double>(b) + t) / 255.0;
    }
  }
  return 0.0;
}

double cloud_column(const CloudLayer& l, double x, double z) {
  const double hc = core::libm::cos(l.heading), hs = core::libm::sin(l.heading);
  const double across = x * hc - z * hs, along = x * hs + z * hc;
  const double scale = 1.0 / (l.cell_m * kCloudTileCells);
  double u = across * scale, v = along * scale / std::max(l.stretch, 1e-3) - drift_in_tile(l);
  const double w = age_in_tile(l);
  warped(l, u, v, w);
  const double n = column_noise(l, u, v, w);
  const double cut = cloud_cut(l.cover);
  double c = std::clamp((n - cut) / std::max(std::min(1.0 - cut, kColumnRamp), 1e-3), 0.0, 1.0);
  const double patch = std::clamp(l.patch, 0.0, 1.0);
  if (patch > 0) {
    // A warped layer's islands at two sevenths of the tile's scale: they repeat only every
    // kWarpTiles tiles.
    const double k = l.warp > 0 ? 2.0 / kWarpTiles : 0.25;
    const double m = cloud_noise_at(u * k, v * k, w + 0.5);
    c *= 1 + (std::clamp((m - 0.5) * 4 + 0.5, 0.0, 1.0) - 1) * patch;
  }
  return c;
}

double cloud_thickness(const CloudLayer& l, double x, double z, double c) {
  const double thin = std::clamp(l.thin, 0.0, 1.0);
  if (thin >= 1) return 1;
  const double hc = core::libm::cos(l.heading), hs = core::libm::sin(l.heading);
  const double across = x * hc - z * hs, along = x * hs + z * hc;
  const double scale = 1.0 / (l.cell_m * kCloudTileCells);
  double u = across * scale, v = along * scale / std::max(l.stretch, 1e-3) - drift_in_tile(l);
  warped(l, u, v, age_in_tile(l));
  const double k = 1.0 / std::max(l.thick_cells, 0.25);
  const double m = cloud_noise_at(u * k + 0.37, v * k + 0.71, age_in_tile(l) + 0.25);
  const double bias = std::clamp(l.thick_bias, -1.0, 1.0);
  const double t = std::clamp((m - 0.5) * 2.5 + 0.5 + bias + 0.5 * (c - 1), 0.0, 1.0);
  return thin + (1 - thin) * t * t * (3 - 2 * t);
}

double cloud_cast(const CloudLayer& l, double x, double z) {
  const double c = cloud_column(l, x, z);
  return c > 0 ? c * cloud_thickness(l, x, z, c) : 0.0;
}

void cloud_rows(const Clouds& clouds, float info[4], float rows[][4]) {
  const int n = std::clamp(clouds.count, 0, kCloudLayers);
  info[0] = static_cast<float>(n);
  info[1] = static_cast<float>(std::clamp(clouds.steps, 0.25, 1.0));
  info[2] = info[3] = 0;
  for (int i = 0; i < kCloudLayers * kCloudRows; ++i)
    rows[i][0] = rows[i][1] = rows[i][2] = rows[i][3] = 0;
  for (int i = 0; i < n; ++i) {
    const CloudLayer& l = clouds.layers[i];
    const size_t r = static_cast<size_t>(i) * kCloudRows;
    float* v0 = rows[r];
    float* v1 = rows[r + 1];
    float* v2 = rows[r + 2];
    float* v3 = rows[r + 3];
    float* v4 = rows[r + 4];
    float* v5 = rows[r + 5];
    v0[0] = static_cast<float>(l.base_m);
    v0[1] = static_cast<float>(std::max(l.top_m, l.base_m + 1.0));
    v0[2] = static_cast<float>(cloud_cut(l.cover));
    v0[3] = static_cast<float>(1.0 / std::max(l.cell_m, 1.0));
    v1[0] = static_cast<float>(core::libm::cos(l.heading));
    v1[1] = static_cast<float>(core::libm::sin(l.heading));
    v1[2] = static_cast<float>(drift_in_tile(l));
    v1[3] = static_cast<float>(age_in_tile(l));
    v2[0] = static_cast<float>(1.0 / std::max(l.stretch, 1e-3));
    v2[1] = static_cast<float>(std::clamp(l.dome, 0.0, 1.0));
    v2[2] = static_cast<float>(std::max(l.density, 0.0));
    v2[3] = static_cast<float>(std::max(l.shadow_tau, 0.0));
    v3[0] = static_cast<float>(std::clamp(l.anvil, 0.0, 1.0));
    v3[1] = static_cast<float>(std::clamp(l.erode, 0.0, 1.0));
    v3[2] = static_cast<float>(std::clamp(l.fibre, 0.0, 1.0));
    v3[3] = static_cast<float>(std::clamp(l.patch, 0.0, 1.0));
    v4[0] = static_cast<float>(std::clamp(l.drop_um, 1.0, 200.0));
    v4[1] = static_cast<float>(std::clamp(l.drop_spread, 0.0, 0.6));
    v4[2] = static_cast<float>(std::clamp(l.halo, 0.0, 1.0));
    v4[3] = static_cast<float>(std::clamp(l.deck, 0.0, 1.0));
    v5[0] = static_cast<float>(std::clamp(l.thin, 0.0, 1.0));
    v5[1] = static_cast<float>(1.0 / std::max(l.thick_cells, 0.25));
    v5[2] = static_cast<float>(std::clamp(l.thick_bias, -1.0, 1.0));
    v5[3] = static_cast<float>(std::clamp(l.warp, 0.0, 4.0));
  }
}

namespace {

// The column's noise in red, the billows in green, into `texture`.
void write_cloud_noise(const wgpu::Queue& queue, const wgpu::Texture& texture) {
  const auto n = static_cast<uint32_t>(kN);
  const std::vector<uint8_t>& col = cloud_noise();
  const std::vector<uint8_t>& bil = cloud_detail();
  std::vector<uint8_t> texels(col.size() * 2);
  for (size_t i = 0; i < col.size(); ++i) {
    texels[i * 2] = col[i];
    texels[i * 2 + 1] = bil[i];
  }
  wgpu::TexelCopyTextureInfo dst{};
  dst.texture = texture;
  wgpu::TexelCopyBufferLayout layout{};
  layout.bytesPerRow = n * 2;
  layout.rowsPerImage = n;
  const wgpu::Extent3D size{n, n, n};
  queue.WriteTexture(&dst, texels.data(), texels.size(), &layout, &size);
}

}  // namespace

CloudNoise create_cloud_noise(gpu::Device& device, bool fill_now) {
  CloudNoise c;
  const auto n = static_cast<uint32_t>(kN);
  c.texture = make_texture(device, "clouds.noise", n, n, n, wgpu::TextureFormat::RG8Unorm,
                           wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst);
  c.queue = device.queue;
  c.filled = fill_now;
  if (fill_now) write_cloud_noise(c.queue, c.texture);
  c.view = c.texture.CreateView();
  wgpu::SamplerDescriptor sd{};
  sd.label = "render.linear_repeat";
  sd.addressModeU = sd.addressModeV = sd.addressModeW = wgpu::AddressMode::Repeat;
  sd.magFilter = sd.minFilter = wgpu::FilterMode::Linear;
  c.sampler = device.device.CreateSampler(&sd);
  return c;
}

bool fill_cloud_noise(CloudNoise& noise, bool wait) {
  if (noise.filled) return true;
  if (!wait && !cloud_noise_baked()) return false;
  write_cloud_noise(noise.queue, noise.texture);
  noise.filled = true;
  return true;
}

namespace {

// A full-screen pipeline of the cloud's shader: `entry` into `targets`, premultiplied over the
// first target when `over`.
uint32_t add_cloud_pipeline(gpu::Device& device, gpu::PipelineSet& pipelines,
                            const wgpu::ShaderModule& module, std::string_view label,
                            const char* entry, const wgpu::PipelineLayout& layout,
                            std::initializer_list<wgpu::TextureFormat> formats, bool over,
                            int grain = 2) {
  // Premultiplied over what is there: the cloud's light added, the rest kept by its
  // transmittance.
  wgpu::BlendState blend{};
  blend.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::One,
                 wgpu::BlendFactor::OneMinusSrcAlpha};
  blend.alpha = blend.color;
  std::array<wgpu::ColorTargetState, 2> colour{};
  size_t n = 0;
  for (wgpu::TextureFormat f : formats) {
    colour[n].format = f;
    if (over && n == 0) colour[n].blend = &blend;
    ++n;
  }
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = entry;
  fragment.targetCount = n;
  fragment.targets = colour.data();
  wgpu::ConstantEntry grain_constant{};
  grain_constant.key = "kGrain";
  grain_constant.value = grain;
  fragment.constantCount = 1;
  fragment.constants = &grain_constant;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = label;
  desc.layout = layout;
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.fragment = &fragment;
  return pipelines.add_render(device, desc);
}

// One full-screen triangle into `targets`, kept or cleared.
void draw_full(FrameRecorder& rec, wgpu::CommandEncoder& encoder, std::string_view name,
               std::initializer_list<wgpu::TextureView> targets, bool load,
               const wgpu::RenderPipeline& pipeline, const wgpu::BindGroup& frame,
               const wgpu::BindGroup& group) {
  std::array<wgpu::RenderPassColorAttachment, 2> colour{};
  size_t n = 0;
  for (const wgpu::TextureView& v : targets) {
    colour[n].view = v;
    colour[n].loadOp = load ? wgpu::LoadOp::Load : wgpu::LoadOp::Clear;
    colour[n].storeOp = wgpu::StoreOp::Store;
    ++n;
  }
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = n;
  desc.colorAttachments = colour.data();
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, name);
  pass.SetPipeline(pipeline);
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, group);
  pass.Draw(3);
  ++rec.current().draws;
  pass.End();
}

}  // namespace

void create_clouds(gpu::Device& device, gpu::PipelineSet& pipelines, CloudPass& clouds,
                   const wgpu::BindGroupLayout& frame) {
  clouds.layout = make_layout(device, "clouds.depth", {Slot::depth}, wgpu::ShaderStage::Fragment);
  clouds.up_layout =
      make_layout(device, "clouds.quarter", {Slot::depth, Slot::texture, Slot::texture_raw},
                  wgpu::ShaderStage::Fragment);
  const wgpu::ShaderModule draw = gpu::create_shader(device, wgsl::clouds, "clouds");
  const wgpu::PipelineLayout full =
      make_pipeline_layout(device, "clouds.draw", {frame, clouds.layout});
  clouds.p_draw = add_cloud_pipeline(device, pipelines, draw, "clouds.draw", "fs_main", full,
                                     {kHdrFormat}, true);
  clouds.march_layout =
      make_layout(device, "clouds.history",
                  {Slot::depth, Slot::texture, Slot::texture_raw, Slot::texture, Slot::texture_raw},
                  wgpu::ShaderStage::Fragment);
  const wgpu::PipelineLayout march =
      make_pipeline_layout(device, "clouds.march", {frame, clouds.march_layout});
  const wgpu::PipelineLayout up =
      make_pipeline_layout(device, "clouds.upsample", {frame, clouds.up_layout});
  for (int grain = 1; grain <= 2; ++grain) {
    const std::string at = grain == 2 ? "" : ".every";
    clouds.p_fresh[grain - 1] =
        add_cloud_pipeline(device, pipelines, draw, "clouds.fresh" + at, "fs_fresh", full,
                           {kHdrFormat, wgpu::TextureFormat::RG32Float}, false, grain);
    clouds.p_march[grain - 1] =
        add_cloud_pipeline(device, pipelines, draw, "clouds.march" + at, "fs_march", march,
                           {kHdrFormat, wgpu::TextureFormat::RGBA32Float}, false, grain);
    clouds.p_upsample[grain - 1] =
        add_cloud_pipeline(device, pipelines, draw, "clouds.upsample" + at, "fs_upsample", up,
                           {kHdrFormat}, true, grain);
  }
}

int cloud_grain(const Clouds& clouds) { return !clouds.quarter && clouds.spread ? 1 : 2; }

void bind_cloud_targets(gpu::Device& device, CloudPass& clouds, const FrameTargets& targets,
                        int grain) {
  clouds.grain = grain == 1 ? 1 : 2;
  const auto g = static_cast<uint32_t>(clouds.grain);
  clouds.quarter_width = std::max(1u, (targets.width + g - 1) / g);
  clouds.quarter_height = std::max(1u, (targets.height + g - 1) / g);
  const auto usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding;
  for (int k = 0; k < 2; ++k) {
    clouds.quarter[k] = make_texture(device, "clouds.quarter", clouds.quarter_width,
                                     clouds.quarter_height, 1, kHdrFormat, usage);
    clouds.quarter_dist[k] =
        make_texture(device, "clouds.quarter_dist", clouds.quarter_width, clouds.quarter_height, 1,
                     wgpu::TextureFormat::RGBA32Float, usage);
    clouds.quarter_view[k] = clouds.quarter[k].CreateView();
    clouds.quarter_dist_view[k] = clouds.quarter_dist[k].CreateView();
  }
  const uint32_t fw = (clouds.quarter_width + 1) / 2, fh = (clouds.quarter_height + 1) / 2;
  clouds.fresh = make_texture(device, "clouds.fresh", fw, fh, 1, kHdrFormat, usage);
  clouds.fresh_dist =
      make_texture(device, "clouds.fresh_dist", fw, fh, 1, wgpu::TextureFormat::RG32Float, usage);
  clouds.fresh_view = clouds.fresh.CreateView();
  clouds.fresh_dist_view = clouds.fresh_dist.CreateView();
  clouds.group = make_group(device, "clouds.depth", clouds.layout, {targets.depth_view});
  for (int k = 0; k < 2; ++k) {
    clouds.march_group[k] =
        make_group(device, "clouds.history", clouds.march_layout,
                   {targets.depth_view, clouds.quarter_view[1 - k], clouds.quarter_dist_view[1 - k],
                    clouds.fresh_view, clouds.fresh_dist_view});
    clouds.up_group[k] =
        make_group(device, "clouds.quarter", clouds.up_layout,
                   {targets.depth_view, clouds.quarter_view[k], clouds.quarter_dist_view[k]});
  }
}

void encode_clouds(const CloudPass& clouds, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                   wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                   const wgpu::BindGroup& frame, const FrameView& view,
                   const FrameUniforms& block) {
  // A pass with nothing to do: an empty compute pass keeps its row without loading and storing a
  // target.
  // Marched into the target (at a quarter, or every pixel spread over frames, on targets bound at
  // its grain), or every pixel each frame; spread as fill_uniforms decided it (cloud_info.z: with
  // the last frame's camera).
  const bool on_target = view.clouds.count > 0 && (view.clouds.quarter || view.clouds.spread) &&
                         cloud_grain(view.clouds) == clouds.grain;
  const bool spread = on_target && block.cloud_info[2] > 0;
  if (!spread) rec.compute(encoder, "clouds.fresh").End();
  if (!on_target) rec.compute(encoder, "clouds.march").End();
  if (view.clouds.count <= 0) {
    rec.compute(encoder, "clouds").End();
    return;
  }
  const size_t g = static_cast<size_t>(clouds.grain - 1);
  if (spread)
    draw_full(rec, encoder, "clouds.fresh", {clouds.fresh_view, clouds.fresh_dist_view}, false,
              pipelines.render(clouds.p_fresh[g]), frame, clouds.group);
  if (on_target) {
    const size_t k = view.frame & 1;
    draw_full(rec, encoder, "clouds.march", {clouds.quarter_view[k], clouds.quarter_dist_view[k]},
              false, pipelines.render(clouds.p_march[g]), frame, clouds.march_group[k]);
    draw_full(rec, encoder, "clouds", {targets.hdr_view}, true,
              pipelines.render(clouds.p_upsample[g]), frame, clouds.up_group[k]);
  } else {
    draw_full(rec, encoder, "clouds", {targets.hdr_view}, true, pipelines.render(clouds.p_draw),
              frame, clouds.group);
  }
}

}  // namespace ge::render
