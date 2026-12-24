// The living sheet: which levels have one, their windows, walls, rings and steps, and the passes.
//
// ge:summary The water sheets placed round the eye, their rings and steps staged, their passes
// ge:keywords render water sheet place window torus rings steps warm-up walls bake passes
// ge:skill render water
// ge:test tests/render_water_sheet_test.cpp
#include "render/water_sheet.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <initializer_list>

#include "core/libm/libm.hpp"
#include "render/water.hpp"
#include "render/water_net.wgsl.hpp"
#include "render/water_plan.wgsl.hpp"
#include "render/water_sheet.wgsl.hpp"
#include "render/water_sheet_mip.wgsl.hpp"
#include "render/water_sheet_out.wgsl.hpp"
#include "wind/precip.hpp"

namespace ge::render {

namespace {

namespace lm = core::libm;
constexpr double kPi = 3.14159265358979323846;
constexpr uint64_t kSlabBytes = uint64_t{kSheetTexels} * kSheetTexels * 16;
constexpr uint32_t kSlabs = 6;
constexpr uint32_t kSlopeLayers = 4;  // the pictures before the net's
constexpr uint32_t kNetLayers = 3;    // the net's, then as many of the sea's alone
constexpr uint32_t kNetSlices = 12;   // wgsl/water_net_slices.wgsl's depths and heights
constexpr int kWarmSteps = 10;        // a cut's: the last second run up
// THE PACE: frames shorter than this, s, share a step of the water, and a throw of its light (and a
// step of a farther level); the second of each for water drawn for less (`WaterQuality::reflect`
// off).
constexpr double kSheetPace[2] = {1 / 65.0, 1 / 45.0};
constexpr double kNetPace[2] = {1 / 40.0, 1 / 25.0};
constexpr double kFarFrom = 10;        // m: a level this far off is stepped
constexpr double kFarPace = 1 / 25.0;  // no oftener than this, s
constexpr double kCutAfter = 1.0;      // s: a clock further on than this is a cut
constexpr double kPoolLoss = 0.25;     // 1/s: how fast a walled pool forgets what was stirred in it
constexpr double kOpenLoss = 0.05;     // open water, whose waves run off instead
constexpr double kStillAfter[2] = {30, 120};  // s past the last ring a walled pool, open water,
                                              // is level again
constexpr double kSheerBack = 0.92;           // what a standing wall gives back of a wave
constexpr double kShoreBack = 0.15;           // what a shore does
constexpr double kRoomKey = 1.0;              // how much of a room's light falls as one lamp's
constexpr double kPlanSlack = 0.11;  // how far the window moves before its walls' map is baked
                                     // again, of the map's side

// water_net.wgsl's bindings `cs_throw` and `cs_gather` read.
constexpr uint32_t kThrowReads = 0b110111, kGatherReads = 0b101101;

uint64_t mixed(uint64_t h, uint64_t v) {
  h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
  return h * 0xff51afd7ed558ccdull;
}
uint64_t mixed(uint64_t h, double v) { return mixed(h, std::bit_cast<uint64_t>(v)); }

uint64_t key_of(const water::Ring& r) {
  return mixed(mixed(mixed(mixed(0, r.x), r.z), r.t0), r.volume);
}

void put(float* to, std::initializer_list<double> values) {
  for (const double v : values) *to++ = static_cast<float>(v);
}

// How far the eye is from a body's surface, m (0 over it at its level).
double far_from(const WaterGpuBody& b, const double eye[3]) {
  const double dx = std::max({b.box[0] - eye[0], 0.0, eye[0] - b.box[2]});
  const double dz = std::max({b.box[1] - eye[2], 0.0, eye[2] - b.box[3]});
  const double dy = eye[1] - b.info[0];
  return std::sqrt(dx * dx + dy * dy + dz * dz);
}

// The bodies of one level that want a sheet.
struct Pool {
  std::vector<int> bodies;
  int nearest = -1;
  double far = 1e300;
};

std::vector<Pool> pools_of(const Water& water, const FrameView& view, int eye_in) {
  std::vector<Pool> pools;
  for (int i = 0; i < static_cast<int>(water.bodies.size()); ++i) {
    const Water::Slot& slot = water.bodies[static_cast<size_t>(i)];
    if (slot.hidden) continue;
    const double level = slot.staged.info[0];
    auto pool = std::find_if(pools.begin(), pools.end(), [&](const Pool& p) {
      return std::fabs(water.bodies[static_cast<size_t>(p.bodies[0])].staged.info[0] - level) <
             0.01;
    });
    if (pool == pools.end()) pool = pools.insert(pools.end(), Pool{});
    pool->bodies.push_back(i);
    // Only one that may be seen is worth a sheet: the eye's own (its light is on the bed whether
    // the surface is in view or not), one seen from over its level, one the eye looks up at from
    // under the water it reaches down into, and one hung over the air the eye is in.
    if (i != eye_in) {
      if (!slot.seen) continue;
      if (view.eye[1] < level && !(eye_in >= 0 ? view.eye[1] > slot.floor : slot.draw.open_below))
        continue;
    }
    const double far = i == eye_in ? -1 : far_from(slot.staged, view.eye);
    if (far < pool->far) {
      pool->far = far;
      pool->nearest = i;
    }
  }
  std::erase_if(pools, [](const Pool& p) { return p.nearest < 0; });
  std::stable_sort(pools.begin(), pools.end(),
                   [](const Pool& a, const Pool& b) { return a.far < b.far; });
  return pools;
}

void make_sheet(gpu::Device& device, WaterSheets& sheets, WaterSheet& s, uint32_t index) {
  if (s.work) return;
  using U = wgpu::BufferUsage;
  using T = wgpu::TextureUsage;
  s.work = make_buffer(device, "water.sheet.work", kSlabs * kSlabBytes, U::Storage);
  s.pieces = make_buffer(device, "water.sheet.walls", size_t{kPlanWalls} * 16, U::Storage);
  s.plan = make_texture(device, "water.sheet.plan", kPlanTexels, kPlanTexels, 1,
                        wgpu::TextureFormat::RGBA16Float, T::StorageBinding | T::TextureBinding);
  const wgpu::TextureView plan = s.plan.CreateView();
  s.roofs = make_texture(device, "water.sheet.roofs", kPlanTexels, kPlanTexels, 1,
                         wgpu::TextureFormat::RG32Float, T::TextureBinding | T::CopyDst);
  for (size_t i = 0; i < s.uniforms.size(); ++i) {
    s.uniforms[i] = make_buffer(device, "water.sheet.step", sizeof(SheetStep), U::Uniform);
    s.step_groups[i] =
        make_group(device, "water.sheet.step", sheets.step_layout, {s.uniforms[i], s.work, plan});
  }
  const auto level = [&](uint32_t mip, uint32_t count = 1, uint32_t layer = 0,
                         uint32_t layers = kSheetLayers) {
    wgpu::TextureViewDescriptor vd{};
    vd.dimension = wgpu::TextureViewDimension::e2DArray;
    vd.baseMipLevel = mip;
    vd.mipLevelCount = count;
    vd.baseArrayLayer = index * kSheetLayers + layer;
    vd.arrayLayerCount = layers;
    return sheets.pictures.CreateView(&vd);
  };
  // The passes past the steps read the last one's uniform, written to the first as well.
  s.out_group = make_group(device, "water.sheet.out", sheets.out_layout,
                           {s.uniforms[0], s.work, level(0), plan, s.roofs.CreateView()});
  s.throw_group = make_group(
      device, "water.net.throw", sheets.throw_layout,
      {s.uniforms[0], level(0, 4), sheets.landed, level(0), sheets.sampler, plan}, kThrowReads);
  s.gather_group = make_group(
      device, "water.net.gather", sheets.gather_layout,
      {s.uniforms[0], level(0), sheets.landed, level(0), sheets.sampler, plan}, kGatherReads);
  s.far_group = make_group(device, "water.net.far", sheets.gather_layout,
                           {s.uniforms[0], level(0), sheets.landed, level(1), sheets.sampler, plan},
                           kGatherReads);
  s.plan_group =
      make_group(device, "water.plan", sheets.plan_layout, {s.uniforms[0], s.pieces, plan});
  for (uint32_t i = 0; i < s.mip_groups.size(); ++i) {
    // The sea's own net begins at the first mip: its first halvings are of that one.
    const uint32_t from = i % 2 * 3 + (i == 4 ? 1 : 0);
    const uint32_t layer = i < 2 ? 0 : i < 4 ? kSlopeLayers : kSlopeLayers + kNetLayers;
    const uint32_t layers = i < 2 ? kSlopeLayers : kNetLayers;
    const auto at = [&](uint32_t m) { return level(from + m, 1, layer, layers); };
    s.mip_groups[i] =
        make_group(device, "water.sheet.mip", sheets.mip_layout, {at(0), at(1), at(2), at(3)});
  }
}

// The sheet that carries `pool`: the one that already has a body of it, else the one longest
// unused, laid anew.
WaterSheet& sheet_for(WaterSheets& sheets, const Pool& pool,
                      std::array<bool, kWaterSheets>& taken) {
  const auto take = [&](size_t i) -> WaterSheet& {
    taken[i] = true;
    return sheets.at[i];
  };
  for (size_t i = 0; i < sheets.at.size(); ++i) {
    if (taken[i]) continue;
    for (const int b : sheets.at[i].bodies) {
      if (std::find(pool.bodies.begin(), pool.bodies.end(), b) != pool.bodies.end()) return take(i);
    }
  }
  size_t oldest = sheets.at.size();
  for (size_t i = 0; i < sheets.at.size(); ++i) {
    if (!taken[i] && (oldest == sheets.at.size() || sheets.at[i].time < sheets.at[oldest].time))
      oldest = i;
  }
  sheets.at[oldest].time = -1e300;
  return take(oldest);
}

// The window's centre: the eye brought over the water, far enough in that the window holds as
// much of it as it can; and how wide the wide scale is.
void centre_over(const Water& water, const Pool& pool, const double eye[3], WaterSheet& s) {
  const float* near = water.bodies[static_cast<size_t>(pool.nearest)].staged.box;
  double box[4] = {near[0], near[1], near[2], near[3]};
  for (const int i : pool.bodies) {
    const float* b = water.bodies[static_cast<size_t>(i)].staged.box;
    if (b[0] > near[2] + 1 || b[2] < near[0] - 1 || b[1] > near[3] + 1 || b[3] < near[1] - 1)
      continue;
    box[0] = std::min<double>(box[0], b[0]);
    box[1] = std::min<double>(box[1], b[1]);
    box[2] = std::max<double>(box[2], b[2]);
    box[3] = std::max<double>(box[3], b[3]);
  }
  for (int a = 0; a < 2; ++a) {
    const double lo = box[a], hi = box[a + 2];
    const double in = std::min(0.5 * (hi - lo), 0.4 * kSheetTexels * kSheetFine);
    s.centre[a] = std::clamp(eye[size_t{2} * static_cast<size_t>(a)], lo + in, hi - in);
  }
  // The wide scale's texel: the finest whose window holds the water from side to side.
  const double across = std::max(box[2] - box[0], box[3] - box[1]);
  s.wide = kSheetWide;
  while (s.wide < 0.9 * kSheetWidest && 0.8 * kSheetTexels * s.wide < across) s.wide *= 2;
}

SheetRing ring_of(const water::Ring& r) {
  SheetRing out;
  out.t0 = r.t0;
  put(out.gpu.at, {r.x, r.z, 0, r.volume});
  put(out.gpu.more, {r.size, r.shortest, r.crater, r.depth});
  put(out.gpu.lean, {r.lean_x, r.lean_z, r.reach, r.edge > 0 ? 1.0 : 0.0});
  return out;
}

// Whether some of its water lies past where the fine window is read whole.
bool past_window(const Water& water, const WaterSheet& s) {
  constexpr double kWhole = 0.8 * 0.5 * kSheetTexels * kSheetFine;  // water_sheet_read.wgsl's
  return std::any_of(s.bodies.begin(), s.bodies.end(), [&](int i) {
    const float* b = water.bodies[static_cast<size_t>(i)].staged.box;
    return b[0] < s.centre[0] - kWhole || b[2] > s.centre[0] + kWhole ||
           b[1] < s.centre[1] - kWhole || b[3] > s.centre[1] + kWhole;
  });
}

// The rings its bodies have been handed that the sheet has not set off yet.
void gather_rings(WaterSheet& s, const Water& water) {
  std::vector<uint64_t> alive;
  bool changed = false;
  for (const int i : s.bodies) {
    for (const water::Ring& r : water.bodies[static_cast<size_t>(i)].alive) {
      const uint64_t key = key_of(r);
      alive.push_back(key);
      if (std::binary_search(s.given.begin(), s.given.end(), key)) continue;
      // Two bodies of one pool may be handed the same ring.
      if (std::find(alive.begin(), alive.end() - 1, key) != alive.end() - 1) continue;
      s.waiting.push_back(ring_of(r));
      changed = true;
    }
  }
  std::sort(alive.begin(), alive.end());
  s.given = std::move(alive);
  if (changed) {
    std::stable_sort(s.waiting.begin(), s.waiting.end(),
                     [](const SheetRing& a, const SheetRing& b) { return a.t0 < b.t0; });
  }
}

// The walls' map: its pieces again when a body changed, its bake again when the window has moved
// off it.
void place_walls(gpu::Device& device, WaterSheet& s, const Water& water) {
  uint64_t key = 0;
  for (const int i : s.bodies) key = mixed(key, water.bodies[static_cast<size_t>(i)].outline_key);
  const bool other = key != s.walls_key;
  std::vector<const water::Body*> bodies;
  bodies.reserve(s.bodies.size());
  for (const int i : s.bodies) bodies.push_back(&water.bodies[static_cast<size_t>(i)].outline);
  if (other) {
    s.walls_key = key;
    s.walls = plan_walls(bodies, s.level);
    s.boxes = hull_boxes(bodies);
    s.roofed = false;
    if (s.walls.walls.size() > size_t{kPlanWalls}) s.walls.walls.clear();
    if (!s.walls.walls.empty())
      device.queue.WriteBuffer(s.pieces, 0, s.walls.walls.data(),
                               s.walls.walls.size() * sizeof(PlanWall));
  }
  if (s.walls.walls.empty()) return;
  // As fine as the wide scale asks: a pool's to the hand's width, a lake's shore more loosely.
  const double texel = kPlanTexel * s.wide / kSheetWide, side = kPlanTexels * texel;
  double want[2];
  bool off = other || texel != s.plan_texel;
  s.plan_texel = texel;
  s.plan_whole = true;
  for (int a = 0; a < 2; ++a) {
    const double lo = s.walls.box[a], hi = s.walls.box[a + 2];
    const bool whole = hi - lo < side - 2;
    s.plan_whole = s.plan_whole && whole;
    want[a] = whole ? 0.5 * (lo + hi) : s.centre[a];
    if (std::fabs(want[a] - (s.plan_corner[a] + 0.5 * side)) > kPlanSlack * side) off = true;
  }
  if (!off) return;
  for (int a = 0; a < 2; ++a) s.plan_corner[a] = want[a] - 0.5 * side;
  s.plan_dirty = true;
  const WaterRoofs roofs =
      plan_roofs(bodies, s.boxes, s.level, s.plan_corner, texel, static_cast<int>(kPlanTexels));
  s.roofed = roofs.any;
  if (!roofs.any) return;
  wgpu::TexelCopyTextureInfo dst{};
  dst.texture = s.roofs;
  wgpu::TexelCopyBufferLayout layout{};
  layout.bytesPerRow = uint32_t{2 * sizeof(float)} * kPlanTexels;
  layout.rowsPerImage = kPlanTexels;
  const wgpu::Extent3D extent{kPlanTexels, kPlanTexels, 1};
  device.queue.WriteTexture(&dst, roofs.depths.data(), roofs.depths.size() * sizeof(float), &layout,
                            &extent);
}

// THE NET'S FOCUS (water_net.wgsl's `lens`): how far each slice's light moves and how much of the
// surface moves it. The light over a slice is a net of threads where the way it goes times the
// surface's rms curvature is about one: under it a faint web, past it a blur. So each slice takes
// the surface eased by as many halvings as bring it there, and water too still for a net of its own
// is helped to one: the whole surface up to `kRing` times, the sea's part alone (which a swimmer's
// rings are not in, or they would throw a blot) up to `kHelp`.
void focus(SheetStep& u, const std::array<bool, kNetSlices>& slices) {
  constexpr double kSharp = 1.25, kHelp = 30, kRing = 2.5, kDeepest = 3;
  // The rms curvature (1/m) of the surface eased `level` halvings: the sea's bands and the stir.
  const auto curved = [&](double level) {
    const double ease = level > 0 ? 0.65 * kSheetFine * lm::exp(0.6931471805599453 * level) : 0;
    double sum = 0;
    for (const float* band : {u.sea, u.wind}) {
      constexpr int kParts = 24;
      const double part = (band[2] - band[1]) / kParts;
      for (int i = 0; i < kParts; ++i) {
        const double k = lm::exp(band[1] + (i + 0.5) * part);
        if (k < 2 * kPi / (2.6 * kSheetFine))
          sum += band[0] * part * k * k * lm::exp(-k * k * ease * ease);
      }
    }
    for (const double k : {6.0, 13.0})
      sum += 0.5 * u.ripple[2] * u.ripple[2] * k * k * lm::exp(-k * k * ease * ease);
    return std::sqrt(sum);
  };
  constexpr int kLevels = 13;
  double bent[kLevels];
  for (int i = 0; i < kLevels; ++i) bent[i] = curved(kDeepest * i / (kLevels - 1));
  for (int i = 0; i < 12; ++i) {
    // The way a unit of slope moves the light, m: a quarter of the depth, twice the height.
    const double way = i < 8 ? 0.25 * 0.35 * lm::pow(1.55, i) / std::max(-double{u.light[1]}, 0.2)
                             : -2 * 0.3 * lm::pow(2.2, i - 8);
    int at = 0;
    while (at + 1 < kLevels && std::fabs(way) * bent[at] > kSharp) ++at;
    const double help = std::clamp(kSharp / std::max(std::fabs(way) * bent[at], 1e-9), 0.05, kHelp);
    const double ring = std::min(help, kRing);
    put(u.lens[i], {way * ring / kSheetFine, kDeepest * at / (kLevels - 1),
                    way * (help - ring) / kSheetFine, slices[i] ? 1.0 : 0.0});
  }
}

// Which slices of the net (wgsl/water_net_slices.wgsl) anything reads: the depths down to the first
// under the water's floor, seen through its surface or from in it; the heights where its light runs
// over the room, the eye over it. An eye under another water's reads none of this one's.
std::array<bool, kNetSlices> slices_of(const Water& water, const Water::Slot& slot, double depth,
                                       const FrameView& view, bool in) {
  std::array<bool, kNetSlices> out{};
  const bool over = !in && view.eye[1] >= slot.staged.info[0];
  if (!water.quality.sunlight || (!in && !over)) return out;
  for (int i = 0; i < 8; ++i) out[static_cast<size_t>(i)] = 0.35 * lm::pow(1.55, i - 1) < depth;
  // The shafts read the fourth whatever the depth (wgsl/water_sheet_read.wgsl's kShaftSlice).
  if (in) out[3] = true;
  for (int i = 8; i < 12; ++i) out[static_cast<size_t>(i)] = water.quality.dapples && over;
  return out;
}

double depth_of(const Water::Slot& slot) {
  return slot.floor > -1e299 ? slot.staged.info[0] - slot.floor : slot.outline.depth;
}

// What a step's uniform holds but its clock, its rings and its rain.
SheetStep stage_step(const WaterSheet& s, const Water::Slot& slot, const Water& water,
                     const FrameView& view) {
  SheetStep u{};
  put(u.window, {s.centre[0], s.centre[1], kSheetFine, s.wide});
  const double depth = depth_of(slot);
  u.clock[2] = slot.staged.sun[1];
  u.clock[3] = static_cast<float>(std::clamp(depth, 0.3, 50.0));
  const double viscosity = slot.staged.wake[3] > 0 ? slot.staged.wake[3] : water::kPondViscosity;
  put(u.loss, {s.walls.sheer ? kPoolLoss : kOpenLoss, viscosity,
               s.walls.sheer ? kSheerBack : kShoreBack, s.roofed ? 1.0 : 0.0});
  const double held = s.walls.walls.empty() ? 0 : s.plan_whole ? 1 : 2;
  put(u.plan, {s.plan_corner[0], s.plan_corner[1], s.plan_texel, held});
  // The sea: the chop's slope variance spread evenly over the log of its lengths, as chop_waves'.
  const double seed = slot.draw.seed % 65536u;
  const double lo = lm::log(2 * kPi / 1.2), hi = lm::log(2 * kPi / slot.draw.chop_shortest);
  const double chop = water.quality.chop ? slot.draw.chop : 0;
  put(u.sea, {hi > lo ? chop * chop / (hi - lo) : 0.0, lo, hi, seed});
  const double span = slot.wind_band[2] - slot.wind_band[1];
  put(u.wind, {span > 0 ? slot.wind_band[0] / span : 0.0, slot.wind_band[1], slot.wind_band[2],
               slot.outline.waves.sea.toward});
  put(u.ripple,
      {kSheetRipple[0], kSheetRipple[1], slot.staged.air[1], slot.staged.sun[1] * view.time_s});
  // THE KEY LIGHT: the sun where it reaches the water, else a lamp somewhere over the room.
  double down[3] = {0.17, -1, 0.11};
  double soft = 0.015;
  if (slot.staged.sun[0] > 0.02 && view.sun_elevation > 0.02) {
    const double e = std::max(view.sun_elevation, 0.05), n = 1 / 1.333;
    down[0] = -lm::cos(e) * lm::sin(view.sun_azimuth) * n;
    down[2] = -lm::cos(e) * lm::cos(view.sun_azimuth) * n;
    down[1] = -std::sqrt(1 - down[0] * down[0] - down[2] * down[2]);
    soft = 0.007;
  }
  const double len = std::sqrt(down[0] * down[0] + down[1] * down[1] + down[2] * down[2]);
  put(u.light, {down[0] / len, down[1] / len, down[2] / len, soft});
  focus(u, s.slices);
  return u;
}

// The slabs a step writes. A sea with no waves of its own has no ripples: their slab stays level.
uint32_t slabs_of(const WaterSheet& s) { return s.sea[0] > 0 || s.sea[4] > 0 || s.fresh ? 3 : 2; }

// What the last body in it stirred up may still run on it.
bool rings_on(const WaterSheet& s) {
  return s.time - s.stirred <= kStillAfter[s.walls.sheer ? 0 : 1];
}

// Nothing runs on it: no sea of its own, and no ring. A step then has no waves to turn: only its
// stir is drawn anew.
bool still(const WaterSheet& s) { return slabs_of(s) == 2 && !rings_on(s); }

void write_steps(gpu::Device& device, WaterSheet& s, SheetStep u, const Water::Slot& slot,
                 const FrameView& view) {
  const double from = s.fresh ? view.time_s - kWarmSteps * kSheetStep : s.time;
  const double dt = (view.time_s - from) / std::max(s.steps, 1);
  put(u.rain, {wind::drops_per_m2s(view.weather.rain, 2.0) * slot.staged.rough[3],
               wind::mean_drop_over(view.weather.rain, 2.0), std::fmod(view.time_s, 3600.0), 0});
  put(u.was, {s.fresh ? s.centre[0] : s.was[0], s.fresh ? s.centre[1] : s.was[1]});
  for (int i = 0; i < s.steps; ++i) {
    const double now = i + 1 == s.steps ? view.time_s : from + (i + 1) * dt;
    u.clock[0] = static_cast<float>(now - kSheetRound * std::floor(now / kSheetRound));
    u.clock[1] = static_cast<float>(dt);
    int n = 0;
    for (; n < kSheetRings && n < static_cast<int>(s.waiting.size()); ++n) {
      const SheetRing& r = s.waiting[static_cast<size_t>(n)];
      if (r.t0 > now) break;
      u.rings[n] = r.gpu;
      u.rings[n].at[2] = static_cast<float>(now - r.t0);
    }
    if (n > 0) s.stirred = view.time_s;
    s.waiting.erase(s.waiting.begin(), s.waiting.begin() + n);
    u.info[0] = static_cast<float>(n);
    u.info[1] = static_cast<float>(s.walls.walls.size());
    u.info[2] = static_cast<float>(slabs_of(s));
    // The pictures' passes read the first uniform, so the last step runs off it.
    const size_t to = i + 1 == s.steps ? 0 : static_cast<size_t>(i) + 1;
    device.queue.WriteBuffer(s.uniforms[to], 0, &u, sizeof u);
    put(u.was, {s.centre[0], s.centre[1]});
  }
}

void step_sheet(gpu::Device& device, WaterSheet& s, const Water& water, const Pool& pool,
                const FrameView& view, int eye_in, double pace, bool borrowed) {
  const Water::Slot& slot = water.bodies[static_cast<size_t>(pool.nearest)];
  s.bodies = pool.bodies;
  s.level = slot.staged.info[0];
  s.was[0] = s.centre[0];
  s.was[1] = s.centre[1];
  const double wide = s.wide;
  centre_over(water, pool, view.eye, s);
  place_walls(device, s, water);
  double depth = 0;  // the deepest of its bodies'
  for (const int i : s.bodies)
    depth = std::max(depth, depth_of(water.bodies[static_cast<size_t>(i)]));
  const std::array<bool, kNetSlices> slices =
      slices_of(water, slot, depth, view, pool.nearest == eye_in);
  const bool other_slices = slices != s.slices;
  s.slices = slices;
  const SheetStep u = stage_step(s, slot, water, view);
  const double jump = 0.25 * kSheetTexels * kSheetFine, dt = view.time_s - s.time;
  s.fresh = dt < 0 || dt > kCutAfter || s.wide != wide ||
            std::fabs(s.centre[0] - s.was[0]) > jump || std::fabs(s.centre[1] - s.was[1]) > jump ||
            !std::equal(std::begin(u.sea), std::end(u.sea), s.sea) ||
            !std::equal(std::begin(u.wind), std::end(u.wind), s.sea + 4);
  if (s.fresh) {
    std::memcpy(s.sea, u.sea, sizeof u.sea);
    std::memcpy(s.sea + 4, u.wind, sizeof u.wind);
    s.given.clear();
    s.waiting.clear();
    s.stirred = -1e300;
  }
  gather_rings(s, water);
  s.steps = s.fresh ? kWarmSteps : static_cast<int>(std::ceil(dt / kSheetStep - 1e-6));
  // A SHORT FRAME LEAVES THE FIELD AS IT STANDS: a step is exact whatever its length, and the water
  // moves a few millimetres in `pace`.
  s.shown = true;
  std::memcpy(s.key, u.light, sizeof s.key);
  if (!s.fresh && dt > 0 && dt < pace - 1e-6 && !s.plan_dirty && !other_slices) {
    s.steps = 0;
    s.net = false;
    s.centre[0] = s.was[0];
    s.centre[1] = s.was[1];
    return;
  }
  // What changed at a standing clock (its walls, the rain, a ring) takes a step of no time to be
  // seen.
  const bool changed =
      s.plan_dirty || other_slices || !s.waiting.empty() || s.rain != view.weather.rain;
  s.rain = view.weather.rain;
  s.steps = std::clamp(s.steps, changed ? 1 : 0, kSheetSteps);
  write_steps(device, s, u, slot, view);
  s.time = view.time_s;
  // Its light moves less than a texel in kNetPace.
  s.net = s.steps > 0 && s.slices[0] &&
          (s.fresh || changed ||
           std::fabs(s.time - s.net_time) >= kNetPace[water.quality.reflect ? 0 : 1] - 1e-6);
  if (!s.net) return;
  s.net_time = s.time;
  // Past the window the net comes round again: with nothing but the sea in it, that is the sea. A
  // ring in it would be thrown on the bed every ten metres, so there the sea's own is read.
  s.apart = rings_on(s) && (borrowed || past_window(water, s));
}

}  // namespace

void create_water_sheets(gpu::Device& device, gpu::PipelineSet& pipelines, WaterSheets& sheets) {
  constexpr auto kCompute = wgpu::ShaderStage::Compute;
  const auto layout = [&](std::string_view label, std::initializer_list<Slot> slots) {
    return make_layout(device, label, slots, kCompute);
  };
  sheets.step_layout =
      layout("water.sheet.step", {Slot::uniform, Slot::storage, Slot::texture_raw});
  sheets.out_layout =
      layout("water.sheet.out", {Slot::uniform, Slot::storage_shade, Slot::store_layers,
                                 Slot::texture_raw, Slot::texture_raw});
  sheets.throw_layout = make_layout(device, "water.net.throw",
                                    {Slot::uniform, Slot::texture_array, Slot::storage,
                                     Slot::store_layers, Slot::sampler, Slot::texture_raw},
                                    kCompute, kThrowReads);
  sheets.gather_layout = make_layout(device, "water.net.gather",
                                     {Slot::uniform, Slot::texture_array, Slot::storage,
                                      Slot::store_layers, Slot::sampler, Slot::texture_raw},
                                     kCompute, kGatherReads);
  sheets.mip_layout = layout("water.sheet.mip", {Slot::texture_array, Slot::store_layers,
                                                 Slot::store_layers, Slot::store_layers});
  sheets.plan_layout = layout("water.plan", {Slot::uniform, Slot::storage_shade, Slot::store_2d});

  const auto add = [&](const wgpu::ShaderModule& module, const char* entry, const char* label,
                       const wgpu::BindGroupLayout& group,
                       std::initializer_list<wgpu::ConstantEntry> constants = {}) {
    wgpu::ComputePipelineDescriptor cd{};
    cd.label = label;
    cd.layout = make_pipeline_layout(device, label, {group});
    cd.compute.module = module;
    cd.compute.entryPoint = entry;
    cd.compute.constantCount = constants.size();
    cd.compute.constants = constants.begin();
    return pipelines.add_compute(device, cd);
  };
  const wgpu::ShaderModule step = gpu::create_shader(device, wgsl::water_sheet, "water.sheet");
  sheets.p_walls = add(step, "cs_walls", "water.sheet.walls", sheets.step_layout);
  sheets.p_waves = add(step, "cs_waves", "water.sheet.waves", sheets.step_layout);
  sheets.p_rows = add(step, "cs_rows", "water.sheet.rows", sheets.step_layout);
  sheets.p_sea = add(step, "cs_sea", "water.sheet.sea", sheets.step_layout);
  sheets.p_out = add(gpu::create_shader(device, wgsl::water_sheet_out, "water.sheet.out"), "cs_out",
                     "water.sheet.out", sheets.out_layout);
  sheets.p_mip = add(gpu::create_shader(device, wgsl::water_sheet_mip, "water.sheet.mip"),
                     "cs_main", "water.sheet.mip", sheets.mip_layout);
  const wgpu::ShaderModule net = gpu::create_shader(device, wgsl::water_net, "water.net");
  sheets.p_clear = add(net, "cs_clear", "water.net.clear", sheets.gather_layout);
  sheets.p_throw = add(net, "cs_throw", "water.net.throw", sheets.throw_layout);
  sheets.p_gather = add(net, "cs_gather", "water.net.gather", sheets.gather_layout);
  sheets.p_throw_far = add(net, "cs_throw_far", "water.net.throw_far", sheets.throw_layout);
  sheets.p_gather_far = add(net, "cs_gather_far", "water.net.gather_far", sheets.gather_layout);
  sheets.p_plan = add(gpu::create_shader(device, wgsl::water_plan, "water.plan"), "cs_main",
                      "water.plan", sheets.plan_layout);

  wgpu::TextureDescriptor td{};
  td.label = "water.sheets";
  td.usage = wgpu::TextureUsage::StorageBinding | wgpu::TextureUsage::TextureBinding;
  td.size = {kSheetTexels, kSheetTexels, kWaterSheets * kSheetLayers};
  td.format = wgpu::TextureFormat::RGBA16Float;
  td.mipLevelCount = kSheetMips;
  sheets.pictures = device.device.CreateTexture(&td);
  wgpu::TextureViewDescriptor vd{};
  vd.dimension = wgpu::TextureViewDimension::e2DArray;
  sheets.view = sheets.pictures.CreateView(&vd);
  wgpu::SamplerDescriptor sd{};
  sd.label = "water.sheets";
  sd.addressModeU = sd.addressModeV = wgpu::AddressMode::Repeat;
  sd.magFilter = sd.minFilter = wgpu::FilterMode::Linear;
  sd.mipmapFilter = wgpu::MipmapFilterMode::Linear;
  sd.maxAnisotropy = 4;
  sheets.sampler = device.device.CreateSampler(&sd);
  sheets.landed = make_buffer(device, "water.net.landed",
                              uint64_t{kNetSlices} * kSheetTexels * kSheetTexels * 4,
                              wgpu::BufferUsage::Storage);
}

void place_water_sheets(gpu::Device& device, Water& water, const FrameView& view, int eye_in) {
  WaterSheets& sheets = water.sheets;
  for (WaterSheet& s : sheets.at) {
    s.shown = s.plan_dirty = false;
    s.steps = 0;
  }
  std::array<bool, kWaterSheets> taken{};
  const std::vector<Pool> pools = pools_of(water, view, eye_in);
  int first = -1;
  bool net = false;  // the nearest one's is thrown this frame
  const size_t cheap = water.quality.reflect ? 0 : 1;
  const size_t held = std::min(pools.size(), size_t{kWaterSheets});
  for (size_t p = 0; p < held; ++p) {
    const Pool& pool = pools[p];
    WaterSheet& s = sheet_for(sheets, pool, taken);
    const auto index = static_cast<uint32_t>(&s - sheets.at.data());
    make_sheet(device, sheets, s, index);
    // The ones behind the nearest are stepped less often, and between the frames its light is
    // thrown.
    double pace = first < 0 ? kSheetPace[cheap] : (net ? 2 : 1) * kNetPace[cheap];
    if (pool.far > kFarFrom) pace = std::max(pace, kFarPace);
    step_sheet(device, s, water, pool, view, eye_in, pace, p == 0 && held < pools.size());
    if (first < 0) {
      first = static_cast<int>(index);
      net = s.net;
    }
  }
  // What each body reads: its own level's sheet, or the nearest one's sea alone.
  for (int i = 0; i < static_cast<int>(water.bodies.size()); ++i) {
    Water::Slot& slot = water.bodies[static_cast<size_t>(i)];
    WaterGpuBody& b = slot.staged;
    int at = -1;
    for (int k = 0; k < kWaterSheets; ++k) {
      const WaterSheet& s = sheets.at[static_cast<size_t>(k)];
      if (s.shown && std::find(s.bodies.begin(), s.bodies.end(), i) != s.bodies.end()) at = k;
    }
    const bool own = at >= 0;
    if (!own) at = std::max(first, 0);
    const WaterSheet& s = sheets.at[static_cast<size_t>(at)];
    put(b.sheet, {s.centre[0], s.centre[1], double(at) * kSheetLayers,
                  !own       ? 0.0
                  : s.roofed ? 2.0
                             : 1.0});
    put(b.cells, {kSheetFine, s.wide, kSheetRipple[0], kSheetRipple[1]});
    std::copy(std::begin(s.sea), std::begin(s.sea) + 3, std::begin(b.chop));
    b.chop[3] = s.apart ? 1.0f : 0.0f;
    std::copy(std::begin(s.sea) + 4, std::begin(s.sea) + 7, std::begin(b.wind));
    // The net's light: the sun's own share is worked out a pixel; a room's lamp is a share of it.
    const bool sun = s.key[3] < 0.01f;
    b.wind[3] = !water.quality.sunlight ? 0.0f
                : sun                   ? 1.0f
                : b.emission[3] > 0     ? static_cast<float>(-kRoomKey)
                                        : 0.0f;
    std::copy(std::begin(s.key), std::end(s.key), std::begin(b.key));
  }
}

void encode_water_sheets(const Water& water, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                         wgpu::CommandEncoder& encoder) {
  const WaterSheets& sheets = water.sheets;
  constexpr uint32_t kGroups = kSheetTexels / 8;
  if (std::none_of(sheets.at.begin(), sheets.at.end(),
                   [](const WaterSheet& s) { return s.shown && s.steps > 0; })) {
    rec.idle(encoder, "water.sheet");
    return;
  }
  // One pass for them all: a pass's end is a stop of the GPU, and there is work for a millisecond's
  // tenth.
  wgpu::ComputePassEncoder pass = rec.compute(encoder, "water.sheet");
  const auto run = [&](uint32_t pipeline, const wgpu::BindGroup& group, uint32_t x, uint32_t y,
                       uint32_t z = 1) {
    pass.SetPipeline(pipelines.compute(pipeline));
    pass.SetBindGroup(0, group);
    pass.DispatchWorkgroups(x, y, z);
    rec.current().dispatches += 1;
  };
  for (const WaterSheet& s : sheets.at) {
    if (!s.shown || s.steps == 0) continue;
    if (s.plan_dirty) run(sheets.p_plan, s.plan_group, kPlanTexels / 8, kPlanTexels / 8);
    if (s.fresh) run(sheets.p_sea, s.step_groups[0], kGroups, kGroups);
    for (int i = 0; i < (still(s) ? 0 : s.steps); ++i) {
      const wgpu::BindGroup& group =
          s.step_groups[i + 1 == s.steps ? 0 : static_cast<size_t>(i) + 1];
      run(sheets.p_walls, group, kSheetTexels, 1);
      run(sheets.p_waves, group, kSheetTexels / 2 + 1, 1);
      run(sheets.p_rows, group, kSheetTexels, slabs_of(s));
    }
    run(sheets.p_out, s.out_group, kGroups, kGroups);
    const auto halve = [&](size_t of, uint32_t layers) {
      run(sheets.p_mip, s.mip_groups[of], kSheetTexels / 16, kSheetTexels / 16, layers);
      run(sheets.p_mip, s.mip_groups[of + 1], kSheetTexels / 128, kSheetTexels / 128, layers);
    };
    halve(0, kSlopeLayers);
    if (s.net) {
      run(sheets.p_clear, s.gather_group, kGroups, kGroups);
      run(sheets.p_throw, s.throw_group, kGroups, kGroups);
      run(sheets.p_gather, s.gather_group, kGroups, kGroups);
    }
    if (s.net || s.fresh) halve(2, kNetLayers);
    if (s.net && s.apart) {
      // Its texels are a quarter as many: the counters' first quarter emptied holds them.
      run(sheets.p_clear, s.gather_group, kGroups, kGroups / 4);
      run(sheets.p_throw_far, s.throw_group, kGroups, kGroups);
      run(sheets.p_gather_far, s.far_group, kGroups / 2, kGroups / 2);
      run(sheets.p_mip, s.mip_groups[4], kSheetTexels / 32, kSheetTexels / 32, kNetLayers);
      run(sheets.p_mip, s.mip_groups[5], kSheetTexels / 128, kSheetTexels / 128, kNetLayers);
    }
  }
  pass.End();
}

}  // namespace ge::render
