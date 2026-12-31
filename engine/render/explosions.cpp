// The explosions' pass: its buffers and pipeline, the staging (alive, on screen, nearest kept,
// far to near), the encode, and the births turned into particles.
//
// ge:summary Explosions pass definitions: staging and sorting the blasts, the draw, the sparks
// ge:keywords render explosions stage_explosions prepare encode throw_blast spark_particle
// ge:skill render
// ge:test tests/render_explosion_test.cpp
#include "render/explosions.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

#include "core/libm/libm.hpp"
#include "render/blackbody.hpp"
#include "render/explosions.wgsl.hpp"
#include "render/explosions_up.wgsl.hpp"

namespace ge::render {

namespace {

// Where a coarse ray stopped: the nearest depth of its block.
constexpr wgpu::TextureFormat kStopFormat = wgpu::TextureFormat::R32Float;

namespace lm = ge::core::libm;
using BU = wgpu::BufferUsage;

// explosions.wgsl's ExplosionParams.
struct Params {
  float info[4];  // the near plane, m; the steps; the table's last row's luminance, cd/m^2; the
                  // render's pixels to one of the march's
  float table[kBlackbodyRows][4];
};

// The noise's tiles per fireball radius at billow_size 1.
constexpr double kNoiseTiles = 0.3;

// The most one blast throws (a large one at a big scale stops here).
constexpr size_t kMostBirths = 512;

// The most balls a frame's staging weighs before the nearest are kept.
constexpr size_t kStageMost = 128;

}  // namespace

void create_explosions(gpu::Device& device, gpu::PipelineSet& pipelines, Explosions& ex,
                       const wgpu::BindGroupLayout& frame, const ExplosionSettings& settings) {
  ex.settings = settings;
  ex.settings.steps = std::clamp(settings.steps, 2u, 64u);
  blackbody_table(ex.table);
  ex.hot_cd = static_cast<float>(blackbody_cd(kBlackbodyHiK));
  ex.staged.assign(kMaxExplosions, GpuBlast{});
  ex.order.reserve(256);
  ex.params = make_buffer(device, "explosions.params", sizeof(Params), BU::Uniform);
  ex.blasts =
      make_buffer(device, "explosions.blasts", kMaxExplosions * sizeof(GpuBlast), BU::Storage);
  const auto vf = wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment;
  ex.layout =
      make_layout(device, "explosions", {Slot::uniform, Slot::storage_read, Slot::depth}, vf);

  const wgpu::ShaderModule draw = gpu::create_shader(device, wgsl::explosions, "explosions");
  wgpu::BlendState over{};
  over.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::One,
                wgpu::BlendFactor::OneMinusSrcAlpha};
  over.alpha = over.color;
  wgpu::BlendState most{};
  most.color = {wgpu::BlendOperation::Max, wgpu::BlendFactor::One, wgpu::BlendFactor::One};
  most.alpha = most.color;
  wgpu::ColorTargetState colours[2]{};
  colours[0].format = kHdrFormat;
  colours[0].blend = &over;
  colours[1].format = kMotionFormat;
  colours[1].blend = &most;
  colours[1].writeMask = wgpu::ColorWriteMask::Blue;
  wgpu::FragmentState fragment{};
  fragment.module = draw;
  fragment.entryPoint = "fs_main";
  fragment.targetCount = 2;
  fragment.targets = colours;
  // The march clips itself against the depth it reads, so the quad is never depth tested (a
  // ball the floor cuts still shows its upper half, a wall before it hides it pixel by pixel).
  wgpu::DepthStencilState depth{};
  depth.format = kDepthFormat;
  depth.depthWriteEnabled = false;
  depth.depthCompare = wgpu::CompareFunction::Always;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "explosions.draw";
  desc.layout = make_pipeline_layout(device, "explosions.draw", {frame, ex.layout});
  desc.vertex.module = draw;
  desc.vertex.entryPoint = "vs_main";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.depthStencil = &depth;
  desc.fragment = &fragment;
  wgpu::ConstantEntry steps{};
  steps.key = "kSteps";
  steps.value = ex.settings.steps;
  fragment.constantCount = 1;
  fragment.constants = &steps;
  ex.p_draw = pipelines.add_render(device, desc);

  // Coarse: the same march into targets of its own, the fire and where each ray stopped ...
  wgpu::FragmentState coarse_fragment = fragment;
  coarse_fragment.entryPoint = "fs_coarse";
  wgpu::ColorTargetState coarse[2]{};
  coarse[0] = colours[0];
  coarse[1].format = kStopFormat;
  coarse_fragment.targets = coarse;
  wgpu::RenderPipelineDescriptor march = desc;
  march.label = "explosions.coarse";
  march.depthStencil = nullptr;
  march.fragment = &coarse_fragment;
  ex.p_coarse = pipelines.add_render(device, march);
  // ... and laid over the picture by depth.
  ex.up_layout =
      make_layout(device, "explosions.up", {Slot::texture_raw, Slot::texture_raw, Slot::depth},
                  wgpu::ShaderStage::Fragment);
  const wgpu::ShaderModule up = gpu::create_shader(device, wgsl::explosions_up, "explosions_up");
  wgpu::FragmentState up_fragment{};
  up_fragment.module = up;
  up_fragment.entryPoint = "fs_up";
  up_fragment.targetCount = 2;
  up_fragment.targets = colours;
  wgpu::RenderPipelineDescriptor lay{};
  lay.label = "explosions.up";
  lay.layout = make_pipeline_layout(device, "explosions.up", {frame, ex.up_layout});
  lay.vertex.module = up;
  lay.vertex.entryPoint = "vs_full";
  lay.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  lay.depthStencil =
      &depth;  // never tested nor written: it shares its pass with depth-tested draws
  lay.fragment = &up_fragment;
  ex.p_up = pipelines.add_render(device, lay);
}

uint32_t march_block(const ExplosionSettings& settings, uint32_t width) {
  uint32_t n = 1;
  for (const uint32_t from : settings.coarse_from) n += from > 0 && width >= from ? 1 : 0;
  return n;
}

void bind_explosion_targets(gpu::Device& device, Explosions& ex, const FrameTargets& targets) {
  ex.group =
      make_group(device, "explosions", ex.layout, {ex.params, ex.blasts, targets.depth_view});
  ex.coarse = march_block(ex.settings, targets.width);
  ex.fire = ex.stop = {};
  ex.fire_view = ex.stop_view = {};
  ex.up_group = {};
  if (ex.coarse == 1) return;
  const uint32_t w = (targets.width + ex.coarse - 1) / ex.coarse;
  const uint32_t h = (targets.height + ex.coarse - 1) / ex.coarse;
  constexpr auto kUse = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding;
  ex.fire = make_texture(device, "explosions.fire", w, h, 1, kHdrFormat, kUse);
  ex.stop = make_texture(device, "explosions.stop", w, h, 1, kStopFormat, kUse);
  ex.fire_view = ex.fire.CreateView();
  ex.stop_view = ex.stop.CreateView();
  ex.up_group = make_group(device, "explosions.up", ex.up_layout,
                           {ex.fire_view, ex.stop_view, targets.depth_view});
}

namespace {

// One thing the march draws this frame, a blast's ball or a shot's flame, before it is staged.
struct Ball {
  double centre[3];  // world, m
  double radius_m, stretch = 1;
  double axis[3] = {0, 1, 0}, side[3] = {1, 0, 0};
  double core_k, fire, smoke, age_s;
  uint32_t seed, prongs = 0;
  double prong_depth = 0;
  double glow = 1;                // the emission's share of a blackbody's
  float fire_rgb[3] = {0, 0, 0};  // its own colour in place of the heat's; all 0: none
  double billows, fray, billow_size;
  double flow[3] = {0, 0, 0};  // how far its billows have rolled, the noise's tiles
  // A blast's: its half sizes along its axes, how its gas is turned in it, its hot side, a body.
  double axes[3][3], half[3], turn[3][3], hot[3];
  double body[3] = {0, 0, 0}, body_r = 0, body_holds = 0;
  double soot[3] = {0, 0, 0};
  bool thin = false;  // a flame that hides nothing: it only adds its light
  BlastLight light;
};

// A unit quaternion's rotation, by rows.
void rotation(const double q[4], double m[3][3]) {
  const double x = q[0], y = q[1], z = q[2], w = q[3];
  const double r[3][3] = {{1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y)},
                          {2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x)},
                          {2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y)}};
  std::memcpy(m, r, sizeof r);
}

// How long a body goes on holding the gas off where it stood: it does not stay to be looked at.
constexpr double kBodyHoldsS = 0.9;

Ball ball_of(std::span<const Blast> blasts, size_t which, const BlastNature& nature,
             const BlastLook& k, double now_s) {
  const Blast& b = blasts[which];
  const Fireball f = fireball_among(blasts, which, fireball_at(b, nature, k, now_s), now_s);
  Ball o{};
  double lies[3][3], spun[3][3];
  rotation(nature.turn, lies);
  // It turns ever slower as it spends itself.
  const double angle = nature.spin * 1.5 * (1 - lm::exp(-std::max(f.age_s, 0.0) / 1.5));
  const double s = lm::sin(0.5 * angle);
  const double q[4] = {nature.spin_axis[0] * s, nature.spin_axis[1] * s, nature.spin_axis[2] * s,
                       lm::cos(0.5 * angle)};
  rotation(q, spun);
  for (int i = 0; i < 3; ++i) {
    o.half[i] = f.half[i];
    o.hot[i] = nature.hot[i];
    for (int j = 0; j < 3; ++j) {
      o.axes[i][j] = f.axis[i][j];
      for (int n = 0; n < 3; ++n) o.turn[i][j] += lies[i][n] * spun[n][j];
      // Rolling up past where it was as it went off, however it has turned since.
      o.flow[i] -=
          std::max(f.age_s, 0.0) * k.roll * kNoiseTiles / k.billow_size * lies[i][j] * f.axis[j][1];
    }
  }
  if (b.room.felt && b.room.body_r > 0) {
    for (int i = 0; i < 3; ++i) o.body[i] = b.room.body[i];
    o.body_r = b.room.body_r;
    o.body_holds = std::max(1 - f.age_s / kBodyHoldsS, 0.0);
  }
  for (int i = 0; i < 3; ++i) o.centre[i] = f.centre[i];
  o.radius_m = f.radius_m;
  o.core_k = f.core_k;
  o.fire = f.fire;
  o.smoke = f.smoke;
  o.age_s = f.age_s;
  o.seed = b.seed;
  o.billows = k.billows;
  o.fray = k.fray;
  o.billow_size = k.billow_size;
  for (int c = 0; c < 3; ++c) {
    o.soot[c] = k.smoke_albedo * k.smoke_tint[c];
    o.fire_rgb[c] = k.fire_rgb[c];
  }
  o.light = b.light;
  return o;
}

Ball ball_of(const MuzzleFire& m, double now_s) {
  const MuzzleFlame f = flame_at(m.shot, m.pose, now_s);
  const MuzzleLook& k = look_of(m.shot);
  Ball o{};
  for (int i = 0; i < 3; ++i) {
    o.centre[i] = f.centre[i];
    o.axis[i] = f.axis[i];
    o.side[i] = f.side[i];
  }
  o.radius_m = f.radius_m;
  o.stretch = f.stretch;
  o.core_k = f.core_k;
  o.fire = f.fire;
  o.smoke = 0;
  o.age_s = f.age_s;
  o.seed = m.shot.seed;
  o.prongs = k.prongs;
  o.prong_depth = k.prong_depth;
  o.glow = k.glow;
  o.billows = k.billows;
  o.fray = k.fray;
  o.billow_size = k.billow_size;
  o.thin = true;
  o.light = m.light;
  return o;
}

bool alive_at(const MuzzleFire& m, double now_s) {
  const double t = now_s - m.shot.born_s;
  return t >= 0 && t < look_of(m.shot).life_s;
}

// The screen's two ways at staged blast `g`'s centre, as explosions.wgsl's vs_main has them: `side`
// level, `up` square to it and to the way to the eye. False when the eye is at the centre.
bool screen_ways(const GpuBlast& g, double side[3], double up[3], double& d) {
  const double c[3] = {g.centre[0], g.centre[1], g.centre[2]};
  d = std::sqrt(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]);
  if (!(d > 0)) return false;
  const double e[3] = {-c[0] / d, -c[1] / d, -c[2] / d};  // toward the eye
  side[0] = e[2];                                         // (0, 1, 0) x e
  side[1] = 0;
  side[2] = -e[0];
  if (side[0] * side[0] + side[2] * side[2] < 1e-6) {
    side[0] = 0;  // (1, 0, 0) x e
    side[1] = -e[2];
    side[2] = e[1];
  }
  const double sl = std::sqrt(side[0] * side[0] + side[1] * side[1] + side[2] * side[2]);
  for (int k = 0; k < 3; ++k) side[k] /= sl;
  up[0] = e[1] * side[2] - e[2] * side[1];
  up[1] = e[2] * side[0] - e[0] * side[2];
  up[2] = e[0] * side[1] - e[1] * side[0];
  return true;
}

// The half size of the quad along the screen's way `s` that just holds the ellipsoid of `half`
// sizes along `axes`, cut at its centre, `d` from the eye along `to_eye`: the slopes k of the lines
// from the eye that touch it, k^2 (d^2 - C_dd) - 2 k C_sd - C_ss = 0.
double quad_half(const double axes[3][3], const double half[3], const double s[3],
                 const double to_eye[3], double d) {
  double ss = 0, sd = 0, dd = 0;
  for (int i = 0; i < 3; ++i) {
    double as = 0, ad = 0;
    for (int k = 0; k < 3; ++k) {
      as += axes[i][k] * s[k];
      ad += axes[i][k] * to_eye[k];
    }
    ss += half[i] * half[i] * as * as;
    sd += half[i] * half[i] * as * ad;
    dd += half[i] * half[i] * ad * ad;
  }
  const double room = std::max(d * d - dd, 1e-6);
  return d * (std::abs(sd) + std::sqrt(sd * sd + ss * room)) / room;
}

// Grows `lo`..`hi` (render pixels, y down) by staged blast `g`'s quad as explosions.wgsl's
// vs_main draws it: the whole screen when the eye is inside its bound or a corner is behind the
// eye.
void cover(const GpuBlast& g, const CameraMatrices& cam, uint32_t width, uint32_t height,
           double lo[2], double hi[2]) {
  const double w = width, h = height;
  auto all = [&] {
    lo[0] = lo[1] = 0;
    hi[0] = w;
    hi[1] = h;
  };
  double side[3], up[3], d = 0;
  if (g.more[0] > 0.5f || !screen_ways(g, side, up, d)) return all();
  for (int k = 0; k < 4; ++k) {
    const double sx = (k & 1) ? g.edge[2] : -g.edge[2], sy = (k & 2) ? g.edge[3] : -g.edge[3];
    float p[4], q[4];
    for (int i = 0; i < 3; ++i) p[i] = static_cast<float>(g.centre[i] + side[i] * sx + up[i] * sy);
    p[3] = 1;
    transform(cam.view_proj, p, q);
    if (q[3] <= 1e-6f) return all();
    const double x = (q[0] / q[3] * 0.5 + 0.5) * w;
    const double y = (0.5 - q[1] / q[3] * 0.5) * h;
    lo[0] = std::min(lo[0], x);
    lo[1] = std::min(lo[1], y);
    hi[0] = std::max(hi[0], x);
    hi[1] = std::max(hi[1], y);
  }
}

// The farthest the ball's bound reaches from its centre, m.
double bound_of(const Ball& o) {
  if (o.thin) return kBlastBound * o.radius_m * o.stretch;
  return kBlastBound * std::max({o.half[0], o.half[1], o.half[2]});
}

// The ball's own half of the staged blast: the way into it, its hot side, the body in it.
void stage_ball(const Ball& o, GpuBlast& g) {
  for (auto& row : g.ball) std::fill(row, row + 4, 0.0f);
  std::fill(g.body, g.body + 4, 0.0f);
  g.edge[0] = g.edge[1] = 0;
  if (o.thin) return;
  for (int i = 0; i < 3; ++i) {
    for (int j = 0; j < 3; ++j) {
      double m = 0;
      for (int n = 0; n < 3; ++n) m += o.turn[i][n] * o.axes[n][j] / o.half[n];
      g.ball[i][j] = static_cast<float>(m);
    }
    g.ball[i][3] = static_cast<float>(o.hot[i]);
  }
  if (!(o.body_holds > 0)) return;
  double q[3] = {0, 0, 0}, far = 0;
  for (int i = 0; i < 3; ++i) {
    for (int j = 0; j < 3; ++j) q[i] += g.ball[i][j] * (o.body[j] - o.centre[j]);
    far += q[i] * q[i];
  }
  far = std::sqrt(far);
  if (!(far > 0.05)) return;
  for (int i = 0; i < 3; ++i) g.body[i] = static_cast<float>(q[i] / far);
  g.body[3] = static_cast<float>(far);
  g.edge[0] = static_cast<float>(o.body_r / o.radius_m);
  // A blast on the body itself is all round it: there is no far side to shelter.
  g.edge[1] = static_cast<float>(1.6 * o.body_holds * std::clamp((far - 0.1) / 0.4, 0.0, 1.0));
}

}  // namespace

uint32_t add_rect(ScreenRect* rects, uint32_t count, ScreenRect r) {
  for (uint32_t k = 0; k < count;) {
    const ScreenRect& o = rects[k];
    if (r.x0 >= o.x1 || o.x0 >= r.x1 || r.y0 >= o.y1 || o.y0 >= r.y1) {
      ++k;
      continue;
    }
    r = {std::min(r.x0, o.x0), std::min(r.y0, o.y0), std::max(r.x1, o.x1), std::max(r.y1, o.y1)};
    rects[k] = rects[--count];
    k = 0;  // the larger one may meet those it missed
  }
  rects[count] = r;
  return count + 1;
}

void stage_explosions(Explosions& ex, std::span<const Blast> blasts, const FrameView& view,
                      uint32_t width, uint32_t height, std::span<const MuzzleFire> fires) {
  const CameraMatrices cam =
      camera_matrices(view, static_cast<double>(width) / std::max(height, 1u));
  ex.order.clear();
  ex.culled = 0;
  std::array<Ball, kStageMost> balls;
  const auto nb = static_cast<uint32_t>(blasts.size());
  const auto total = static_cast<uint32_t>(blasts.size() + fires.size());
  for (uint32_t i = 0; i < total; ++i) {
    const size_t slot = ex.order.size();
    if (slot == kStageMost) {
      ++ex.culled;
      continue;
    }
    Ball& o = balls[slot];
    if (i < nb) {
      const Blast& b = blasts[i];
      if (view.time_s < b.born_s) continue;
      const BlastNature nature = nature_among(blasts, i);
      const BlastLook made = apply_nature(look_of(b), nature);
      if (view.time_s - b.born_s >= blast_life(b, made)) continue;
      o = ball_of(blasts, i, nature, made, view.time_s);
    } else {
      if (!alive_at(fires[i - nb], view.time_s)) continue;
      o = ball_of(fires[i - nb], view.time_s);
    }
    const double bound = bound_of(o);
    double rel[3];
    for (int k = 0; k < 3; ++k) rel[k] = o.centre[k] - view.eye[k];
    bool seen = true;
    for (const auto& p : cam.planes) {
      if (p[0] * rel[0] + p[1] * rel[1] + p[2] * rel[2] + p[3] < -bound) seen = false;
    }
    if (!seen) {
      ++ex.culled;
      continue;
    }
    const auto d =
        static_cast<float>(std::sqrt(rel[0] * rel[0] + rel[1] * rel[1] + rel[2] * rel[2]));
    ex.order.emplace_back(d, static_cast<uint32_t>(slot));
  }
  // The nearest kMaxExplosions, drawn far to near.
  std::sort(ex.order.begin(), ex.order.end());
  if (ex.order.size() > kMaxExplosions) {
    ex.culled += static_cast<uint32_t>(ex.order.size() - kMaxExplosions);
    ex.order.resize(kMaxExplosions);
  }
  ex.drawn = static_cast<uint32_t>(ex.order.size());
  // What the staged balls cover on the screen (half size lays the fire over that alone).
  ex.rect_count = 0;
  for (uint32_t n = 0; n < ex.drawn; ++n) {
    const auto [dist, i] = ex.order[ex.drawn - 1 - n];
    const Ball& o = balls[i];
    GpuBlast& g = ex.staged[n];
    for (int k = 0; k < 3; ++k) g.centre[k] = static_cast<float>(o.centre[k] - view.eye[k]);
    g.centre[3] = static_cast<float>(o.radius_m);
    g.state[0] = static_cast<float>(o.core_k);
    g.state[1] = static_cast<float>(o.fire);
    g.state[2] = static_cast<float>(o.smoke);
    g.state[3] = static_cast<float>(o.age_s);
    // The seed's own place in the noise's tile, so no two blasts billow alike.
    uint32_t h = o.seed * 0x9e3779b1u + 0x7f4a7c15u;
    for (int k = 0; k < 3; ++k) {
      h ^= h >> 15;
      h *= 0x2c1b3c6du;
      h ^= h >> 12;
      g.look[k] = static_cast<float>((h & 0xffffu) / 65536.0 + o.flow[k]);
    }
    const double bound = bound_of(o);
    g.look[3] = static_cast<float>(bound);
    g.more[0] = dist < bound * 1.02 + 2 * view.near_m ? 1.0f : 0.0f;
    g.more[1] = static_cast<float>(o.prong_depth);
    g.more[2] = static_cast<float>(o.glow);
    g.more[3] = 0;  // the fire's own colour, seven bits each: a whole number a float holds exactly
    for (int c = 2; c >= 0; --c) {
      g.more[3] = g.more[3] * 128 + std::round(127 * std::clamp(o.fire_rgb[c], 0.0f, 1.0f));
    }
    g.shape[0] = static_cast<float>(o.billows);
    g.shape[1] = static_cast<float>(o.fray);
    g.shape[2] = static_cast<float>(kNoiseTiles / o.billow_size);
    g.shape[3] = 0;
    for (int c = 0; c < 3; ++c) g.soot[c] = static_cast<float>(o.soot[c]);
    g.soot[3] = o.thin ? 1.0f : 0.0f;
    for (int k = 0; k < 3; ++k) {
      g.axis[k] = static_cast<float>(o.axis[k]);
      g.side[k] = static_cast<float>(o.side[k]);
    }
    g.axis[3] = static_cast<float>(o.stretch);
    g.side[3] = static_cast<float>(o.prongs);
    for (int c = 0; c < 3; ++c) g.light[c] = o.light.lit[c];
    g.light[3] = static_cast<float>(o.light.sky);
    stage_ball(o, g);
    double side[3], up[3], away = 0;
    if (screen_ways(g, side, up, away)) {
      double to_eye[3], half[3], axes[3][3];
      for (int k = 0; k < 3; ++k) to_eye[k] = -g.centre[k] / away;
      if (o.thin) {
        room_frame(o.axis, o.side, axes);
        half[0] = bound;
        half[1] = half[2] = kBlastBound * o.radius_m;
      } else {
        std::memcpy(axes, o.axes, sizeof axes);
        for (int k = 0; k < 3; ++k) half[k] = kBlastBound * o.half[k];
      }
      g.edge[2] = static_cast<float>(quad_half(axes, half, side, to_eye, away));
      g.edge[3] = static_cast<float>(quad_half(axes, half, up, to_eye, away));
    }
    double lo[2] = {1e30, 1e30}, hi[2] = {-1e30, -1e30};
    cover(g, cam, width, height, lo, hi);
    // Two pixels more each way: the laying over reads the half-size texels round a pixel.
    const double w = width, h_px = height;
    const ScreenRect r{static_cast<uint32_t>(std::clamp(std::floor(lo[0]) - 2, 0.0, w)),
                       static_cast<uint32_t>(std::clamp(std::floor(lo[1]) - 2, 0.0, h_px)),
                       static_cast<uint32_t>(std::clamp(std::ceil(hi[0]) + 2, 0.0, w)),
                       static_cast<uint32_t>(std::clamp(std::ceil(hi[1]) + 2, 0.0, h_px))};
    if (r.x1 > r.x0 && r.y1 > r.y0) ex.rect_count = add_rect(ex.rects, ex.rect_count, r);
  }
}

void prepare_explosions(gpu::Device& device, Explosions& ex, std::span<const Blast> blasts,
                        const FrameView& view, uint32_t width, uint32_t height,
                        std::span<const MuzzleFire> fires) {
  stage_explosions(ex, blasts, view, width, height, fires);
  Params p{};
  p.info[0] = static_cast<float>(view.near_m);
  p.info[1] = static_cast<float>(ex.settings.steps);
  p.info[2] = ex.hot_cd;
  p.info[3] = static_cast<float>(ex.coarse);
  std::memcpy(p.table, ex.table, sizeof p.table);
  device.queue.WriteBuffer(ex.params, 0, &p, sizeof p);
  if (ex.drawn > 0) {
    device.queue.WriteBuffer(ex.blasts, 0, ex.staged.data(), ex.drawn * sizeof(GpuBlast));
  }
}

namespace {

// Whether this frame's fire is marched coarse and laid over the picture in `ex.rects`.
bool marches_coarse(const Explosions& ex) {
  return ex.drawn > 0 && ex.coarse > 1 && ex.rect_count > 0;
}

}  // namespace

void encode_explosion_march(const Explosions& ex, const gpu::PipelineSet& pipelines,
                            FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                            const wgpu::BindGroup& frame) {
  if (!marches_coarse(ex)) return;
  wgpu::RenderPassColorAttachment into[2]{};
  into[0].view = ex.fire_view;
  into[1].view = ex.stop_view;
  for (wgpu::RenderPassColorAttachment& a : into) {
    a.loadOp = wgpu::LoadOp::Clear;
    a.storeOp = wgpu::StoreOp::Store;
    a.clearValue = {0, 0, 0, 0};
  }
  wgpu::RenderPassDescriptor march{};
  march.colorAttachmentCount = 2;
  march.colorAttachments = into;
  wgpu::RenderPassEncoder pass = rec.render(encoder, march, "explosions");
  pass.SetPipeline(pipelines.render(ex.p_coarse));
  pass.SetBindGroup(0, frame);
  pass.SetBindGroup(1, ex.group);
  pass.Draw(6, ex.drawn);
  ++rec.current().draws;
  pass.End();
}

void draw_explosions(const Explosions& ex, const gpu::PipelineSet& pipelines, OverPass& over,
                     const wgpu::BindGroup& frame) {
  if (ex.drawn == 0) return;
  wgpu::RenderPassEncoder& pass = over.open();
  pass.SetBindGroup(0, frame);
  if (!marches_coarse(ex)) {
    pass.SetPipeline(pipelines.render(ex.p_draw));
    pass.SetBindGroup(1, ex.group);
    pass.Draw(6, ex.drawn);
    ++over.rec.current().draws;
    return;
  }
  pass.SetPipeline(pipelines.render(ex.p_up));
  pass.SetBindGroup(1, ex.up_group);
  for (uint32_t k = 0; k < ex.rect_count; ++k) {
    const ScreenRect& r = ex.rects[k];
    pass.SetScissorRect(r.x0, r.y0, r.x1 - r.x0, r.y1 - r.y0);
    pass.Draw(3);
    ++over.rec.current().draws;
  }
  pass.SetScissorRect(0, 0, over.targets.width, over.targets.height);  // the next kind's
}

void encode_explosions(const Explosions& ex, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                       wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                       const wgpu::BindGroup& frame) {
  encode_explosion_march(ex, pipelines, rec, encoder, frame);
  OverPass over{rec, encoder, targets, marches_coarse(ex) ? "explosions.up" : "explosions"};
  draw_explosions(ex, pipelines, over, frame);
  over.end();
}

Particle spark_particle(const Spark& s) {
  Particle p{};
  for (int k = 0; k < 3; ++k) {
    p.p[k] = static_cast<float>(s.p[k]);
    p.v[k] = static_cast<float>(s.v[k]);
  }
  p.life = static_cast<float>(s.life_s);
  p.size = static_cast<float>(s.size_m);
  p.kelvin = static_cast<float>(s.kelvin);
  p.cool_s = static_cast<float>(s.cool_s);
  switch (s.kind) {
    case SparkKind::spark:  // a white-hot speck: streaked, no colour of its own but its glow
      p.drag = 0.6f;
      p.fall = 1;
      p.streak = 0.03f;
      p.albedo = 0.05f;
      p.opacity = 0.9f;
      break;
    case SparkKind::debris:  // a dark chunk on its arc, some still glowing
      p.drag = 0.25f;
      p.fall = 1;
      p.streak = 0.01f;
      p.albedo = 0.08f;
      p.opacity = 1;
      break;
    case SparkKind::chip:  // a fragment of a surface on its arc, of the surface's shade
      p.drag = 0.4f;
      p.fall = 1;
      p.streak = 0.012f;
      p.albedo = 0.4f;
      p.opacity = 1;
      break;
    case SparkKind::grit:  // fine dust: slowed fast by the air, drifting down
      p.drag = 4;
      p.fall = 0.15f;
      p.streak = 0.02f;
      p.albedo = 0.5f;
      p.opacity = 0.45f;
      break;
    case SparkKind::drop:  // a splash's bead: a bright streak, half clear
      p.drag = 0.5f;
      p.fall = 1;
      p.streak = 0.035f;
      p.albedo = 0.85f;
      p.opacity = 0.6f;
      break;
  }
  if (s.albedo >= 0) p.albedo = static_cast<float>(s.albedo);
  return p;
}

size_t throw_blast(Particles& particles, const Blast& blast) {
  std::array<Spark, kMostBirths> sparks{};
  const size_t n = blast_births(blast, sparks);
  std::array<Particle, kMostBirths> births{};
  for (size_t i = 0; i < n; ++i) births[i] = spark_particle(sparks[i]);
  emit_particles(particles, std::span<const Particle>(births.data(), n));
  return n;
}

size_t throw_shot(Particles& particles, const Shot& shot, const MuzzlePose& pose_at_shot) {
  std::array<Spark, kMostBirths> sparks{};
  const size_t n = shot_births(shot, pose_at_shot, sparks);
  std::array<Particle, kMostBirths> births{};
  for (size_t i = 0; i < n; ++i) births[i] = spark_particle(sparks[i]);
  emit_particles(particles, std::span<const Particle>(births.data(), n));
  return n;
}

size_t throw_impact(Particles& particles, const Impact& hit) {
  std::array<Spark, kMostBirths> sparks{};
  const size_t n = impact_births(hit, sparks);
  std::array<Particle, kMostBirths> births{};
  for (size_t i = 0; i < n; ++i) births[i] = spark_particle(sparks[i]);
  emit_particles(particles, std::span<const Particle>(births.data(), n));
  return n;
}

namespace {
constexpr double kFlashEdgeLux = 1.0;  // the flash's light where its reach ends, lx
constexpr double kFlashReach = 4.0;    // its reach at most, a share of the look's range
}  // namespace

size_t flash_lights(std::span<const Blast> blasts, double now_s, std::vector<LocalLight>& out) {
  size_t n = 0;
  for (const Blast& b : blasts) {
    const Flash f = flash_at(b, now_s);
    if (!(f.candela > 0) || !(f.range_m > 0)) continue;
    LocalLight l;
    for (int k = 0; k < 3; ++k) {
      l.position[k] = f.at[k];
      l.colour[k] = f.colour[k];
    }
    l.candela = static_cast<float>(f.candela);
    // Out to where it has fallen to kFlashEdgeLux, never short of the look's range nor past
    // kFlashReach of it: a fixed range would end a white-hot flash in a lit dome with a hard rim.
    l.range_m = static_cast<float>(
        std::clamp(std::sqrt(f.candela / kFlashEdgeLux), f.range_m, kFlashReach * f.range_m));
    l.radius_m = static_cast<float>(f.radius_m);
    out.push_back(l);
    n++;
  }
  return n;
}

}  // namespace ge::render
