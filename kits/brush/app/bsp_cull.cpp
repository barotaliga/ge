// ge:summary The world's cull: chunks, the eye's PVS bits, the dispatches and counts
// ge:keywords bsp cull r_cull pvs frustum indirect chunk scan readback
// ge:skill brush render
#include "brush/app/bsp_cull.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <functional>
#include <limits>

#include "brush/app/bsp_cull.wgsl.hpp"
#include "brush/app/face_reach.hpp"

namespace ge::brush::app {

namespace r = ge::render;
using BU = wgpu::BufferUsage;

namespace {

constexpr uint32_t kStatsAt = kCullDraws * 5;  // words before the counters (bsp_cull.wgsl)
constexpr uint32_t kStats = 4;

// The point `v` turned by the quaternion `q` about the origin, into `w`.
void turned_point(const std::array<float, 4>& q, const float v[3], float w[3]) {
  // v + 2w(u x v) + 2u x (u x v), u the quaternion's vector part
  const float t[3] = {2 * (q[1] * v[2] - q[2] * v[1]), 2 * (q[2] * v[0] - q[0] * v[2]),
                      2 * (q[0] * v[1] - q[1] * v[0])};
  w[0] = v[0] + q[3] * t[0] + (q[1] * t[2] - q[2] * t[1]);
  w[1] = v[1] + q[3] * t[1] + (q[2] * t[0] - q[0] * t[2]);
  w[2] = v[2] + q[3] * t[2] + (q[0] * t[1] - q[1] * t[0]);
}

// The box `lo`..`hi` turned by `q` about the origin: the box round its eight corners turned.
void turned_box(const std::array<float, 4>& q, float lo[3], float hi[3]) {
  float nlo[3] = {1e30f, 1e30f, 1e30f}, nhi[3] = {-1e30f, -1e30f, -1e30f};
  for (int corner = 0; corner < 8; ++corner) {
    const float v[3] = {corner & 1 ? hi[0] : lo[0], corner & 2 ? hi[1] : lo[1],
                        corner & 4 ? hi[2] : lo[2]};
    float w[3];
    turned_point(q, v, w);
    for (int k = 0; k < 3; ++k) nlo[k] = std::min(nlo[k], w[k]), nhi[k] = std::max(nhi[k], w[k]);
  }
  for (int k = 0; k < 3; ++k) lo[k] = nlo[k], hi[k] = nhi[k];
}

// A face's one side: when the run `first`..`first + count` of `ids` (into `scene`'s vertices) lies
// in one plane
// and every triangle winds the same way round it (clockwise seen from the front, as the renderer
// winds them), that plane in `plane` (its front's normal, minus the distance) and true; false for
// a curved or folded run.
bool one_side(const Scene& scene, std::span<const uint32_t> ids, uint32_t first, uint32_t count,
              float plane[4]) {
  if (count < 3) return false;
  double n[3] = {0, 0, 0};
  const auto pos = [&](uint32_t i) { return scene.vertices[ids[i]].pos; };
  for (uint32_t i = first; i + 2 < first + count; i += 3) {
    const float *a = pos(i), *b = pos(i + 1), *c = pos(i + 2);
    const double u[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    const double v[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    n[0] += u[1] * v[2] - u[2] * v[1];
    n[1] += u[2] * v[0] - u[0] * v[2];
    n[2] += u[0] * v[1] - u[1] * v[0];
  }
  const double len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
  if (!(len > 1e-12)) return false;
  for (double& k : n) k /= len;
  const float* o = pos(first);
  const double d = n[0] * o[0] + n[1] * o[1] + n[2] * o[2];
  double reach = 0;
  for (uint32_t i = first; i < first + count; ++i)
    for (int k = 0; k < 3; ++k) reach = std::max(reach, double(std::fabs(pos(i)[k] - o[k])));
  const double off = 1e-4 * reach + 1e-6;  // how far off the plane a corner may lie
  for (uint32_t i = first; i < first + count; ++i) {
    const float* p = pos(i);
    if (std::fabs(n[0] * p[0] + n[1] * p[1] + n[2] * p[2] - d) > off) return false;
  }
  for (uint32_t i = first; i + 2 < first + count; i += 3) {
    const float *a = pos(i), *b = pos(i + 1), *c = pos(i + 2);
    const double u[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    const double v[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    const double t[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2],
                         u[0] * v[1] - u[1] * v[0]};
    if (t[0] * n[0] + t[1] * n[1] + t[2] * n[2] < 0) return false;  // wound the other way
  }
  // Clockwise seen from the front: the front's normal is against the corners' turn.
  for (int k = 0; k < 3; ++k) plane[k] = float(-n[k]);
  plane[3] = float(d);
  return true;
}

// Chunk `i` where its brush model stands now.
GpuChunk chunk_now(const BspCull& c, uint32_t i) {
  const uint32_t mi = c.model[i];
  GpuChunk g = c.placed[i];
  if (mi == 0 || mi >= c.moves.size()) return g;
  if (mi < c.turns.size() && c.turns[mi][3] != 1.0f) turned_box(c.turns[mi], g.lo, g.hi);
  for (int k = 0; k < 3; ++k) g.lo[k] += c.moves[mi][size_t(k)], g.hi[k] += c.moves[mi][size_t(k)];
  return g;
}

// The box every light of `lights` ends within.
struct Reached {
  std::array<float, 3> lo, hi;
  explicit Reached(std::span<const std::array<float, 4>> lights) {
    lo.fill(std::numeric_limits<float>::max());
    hi.fill(std::numeric_limits<float>::lowest());
    for (const auto& [x, y, z, reach] : lights) {
      const std::array<float, 3> at = {x, y, z};
      for (size_t k = 0; k < at.size(); ++k) {
        lo[k] = std::min(lo[k], at[k] - reach);
        hi[k] = std::max(hi[k], at[k] + reach);
      }
    }
  }
  bool meets(const GpuChunk& g) const {
    bool apart = false;
    for (size_t k = 0; k < lo.size(); ++k) apart |= g.lo[k] > hi[k] || g.hi[k] < lo[k];
    return !apart;
  }
};

// Which of the `n` (32 at most) solid faces from `first` on have a box a light (x y z, its reach)
// comes to, a bit each: light_reaches_face's, their planes not asked.
uint32_t near_light(const std::array<std::vector<float>, 6>& sides, uint32_t first, uint32_t n,
                    const std::array<float, 4>& light) {
  std::array<float, 32> d2 = {};
  for (size_t k = 0; k < 3; ++k) {
    const float *lo = sides[k].data() + first, *hi = sides[k + 3].data() + first;
    const float at = light[k];
    for (uint32_t i = 0; i < n; ++i) {
      const float d = std::max(std::max(lo[i] - at, at - hi[i]), 0.0f);
      d2[i] += d * d;
    }
  }
  const float most = light[3] * light[3];
  uint32_t bits = 0;
  for (uint32_t i = 0; i < n; ++i) bits |= uint32_t(d2[i] <= most) << i;
  return bits;
}

// The bits of the solid faces' classes (FaceClass), for those in the set: the sky's row a mask over
// the set's, the moment's a face at a time.
void sort_by_light(BspCull& c, const CullAsks& asks) {
  const size_t words = (size_t{c.chunks} + 31) / 32;
  const std::span<uint32_t> rows(c.bits);
  const std::span<const uint32_t> set = rows.first(words);
  if (asks.sky)
    std::ranges::transform(set, c.sky_seen, rows.subspan(2 * words).begin(), std::bit_and{});
  if (asks.moment.empty()) return;
  const Reached all(asks.moment);
  const auto lit_by = [](const std::array<float, 4>& l, const GpuChunk& g) {
    return light_reaches_face(l.data(), l[3], g.lo, g.hi, g.info[1] == 1 ? g.plane : nullptr);
  };
  for (const auto& light : asks.moment) {
    for (uint32_t first = 0; first < c.solid; first += 32) {
      const uint32_t word = first / 32;
      if ((set[word] & ~rows[words + word]) == 0) continue;  // none in the set still unlit
      const uint32_t near = near_light(c.sides, first, std::min(c.solid - first, 32u), light);
      for (uint32_t ask = near & set[word] & ~rows[words + word]; ask != 0; ask &= ask - 1)
        if (lit_by(light, c.placed[first + uint32_t(std::countr_zero(ask))]))
          rows[words + word] |= ask & (~ask + 1);
    }
  }
  for (const uint32_t i : c.moving) {
    const uint32_t word = i / 32, bit = 1u << (i % 32);
    if ((set[word] & bit) == 0) continue;
    const GpuChunk g = chunk_now(c, i);
    if (all.meets(g) &&
        std::ranges::any_of(asks.moment, [&](const auto& light) { return lit_by(light, g); }))
      rows[words + word] |= bit;
  }
}

}  // namespace

bool seen_both_sides(const Scene& scene, uint32_t surface) {
  if (surface >= scene.map.surfaces.size()) return false;
  const uint32_t t = scene.map.surfaces[surface].texture;
  return t < scene.both_sides.size() && scene.both_sides[t] != 0;
}

void create_bsp_cull(gpu::Device& device, gpu::PipelineSet& pipelines, BspCull& c,
                     const Scene& scene, const std::vector<std::array<uint32_t, 4>>& chunk_of,
                     std::span<const uint32_t> sorted, std::span<const std::array<float, 4>> cones,
                     const wgpu::Buffer& src, const wgpu::BindGroupLayout& frame) {
  // Which surfaces are the world's own (model 0): the rest are the brush models'.
  const Map& m = scene.map;
  c.into_water.clear();  // a new map's own, made when first asked
  c.into_water_made = false;
  std::vector<uint8_t> own(m.surfaces.size(), 0);
  std::vector<uint32_t> model_of(m.surfaces.size(), 0);
  if (!m.models.empty()) {
    const Model& w = m.models[0];
    for (uint32_t k = 0; k < w.surface_count && w.first_surface + k < own.size(); ++k)
      own[w.first_surface + k] = 1;
    for (size_t mi = 1; mi < m.models.size(); ++mi) {
      const Model& md = m.models[mi];
      for (uint32_t k = 0; k < md.surface_count && md.first_surface + k < own.size(); ++k)
        model_of[md.first_surface + k] = uint32_t(mi);
    }
  } else {
    std::fill(own.begin(), own.end(), uint8_t{1});
  }
  std::vector<GpuChunk> chunks;
  chunks.reserve(chunk_of.size());
  c.surface.clear();
  c.world.clear();
  c.model.clear();
  c.total = 0;
  for (size_t at = 0; at < chunk_of.size(); ++at) {
    const auto& [first, count, kind, surface] = chunk_of[at];
    GpuChunk g{};
    for (int k = 0; k < 3; ++k) g.lo[k] = 1e30f, g.hi[k] = -1e30f;
    for (uint32_t i = first; i < first + count && i < sorted.size(); ++i) {
      const DrawVertex& v = scene.vertices[sorted[i]];
      for (int k = 0; k < 3; ++k) {
        g.lo[k] = std::min(g.lo[k], v.pos[k]);
        g.hi[k] = std::max(g.hi[k], v.pos[k]);
      }
    }
    g.first = first;
    g.count = count;
    g.info[0] = kind;
    // Only the world's solid faces and its liquids' standing ones (a map draws a curtain's two
    // sides as two faces): a model's turn moves its planes, a pool is seen from both sides, a sky
    // or a see-through face is drawn as its map's own rules say, and a grate's material shows its
    // back.
    const bool world = surface < own.size() && own[surface];
    const bool turns_away = world && (kind == kSolid || fall_of(Kind(kind)) != Kind(kind)) &&
                            !seen_both_sides(scene, surface);
    if (turns_away && one_side(scene, sorted, first, count, g.plane)) {
      g.info[1] = 1;
    } else if (turns_away && at < cones.size() && cones[at][3] < 1.0f) {
      for (int k = 0; k < 4; ++k) g.plane[k] = cones[at][k];
      g.info[1] = 2;
    }
    chunks.push_back(g);
    c.surface.push_back(surface);
    c.world.push_back(surface < own.size() ? own[surface] : 0);
    c.model.push_back(surface < model_of.size() ? model_of[surface] : 0);
    c.total = std::max(c.total, first + count);
  }
  c.chunks = uint32_t(chunks.size());
  {
    std::vector<uint8_t> sky(m.surfaces.size(), 0);
    for (size_t i = 0; i < chunks.size(); ++i)
      if (chunks[i].info[0] == uint32_t(kSky) && c.surface[i] < sky.size()) sky[c.surface[i]] = 1;
    const std::vector<uint8_t> seen = faces_seeing_sky(m, sky);
    c.solid = 0;
    c.sky_seen.assign((chunks.size() + 31) / 32, 0);
    for (size_t i = 0; i < chunks.size() && chunks[i].info[0] == uint32_t(kSolid); ++i, ++c.solid)
      if (c.surface[i] >= seen.size() || seen[c.surface[i]] != 0)
        c.sky_seen[i / 32] |= 1u << (i % 32);
  }
  for (std::vector<float>& side : c.sides) side.assign(c.solid, 0);
  c.moving.clear();
  for (uint32_t i = 0; i < c.solid; ++i) {
    const bool still = c.model[i] == 0;
    if (!still) c.moving.push_back(i);
    for (size_t k = 0; k < 3; ++k) {
      c.sides[k][i] = still ? chunks[i].lo[k] : std::numeric_limits<float>::max();
      c.sides[k + 3][i] = still ? chunks[i].hi[k] : std::numeric_limits<float>::lowest();
    }
  }
  c.placed = chunks;
  c.moves.assign(std::max<size_t>(m.models.size(), 1), {0, 0, 0, 0});
  c.turns.assign(c.moves.size(), {0, 0, 0, 1});
  c.moved_models.assign(c.moves.size(), 0);
  c.moved = false;
  const size_t n = std::max<size_t>(chunks.size(), 1);
  c.chunk_buf = r::make_buffer(device, "bsp.cull.chunks", n * sizeof(GpuChunk), BU::Storage);
  if (!chunks.empty())
    device.queue.WriteBuffer(c.chunk_buf, 0, chunks.data(), chunks.size() * sizeof(GpuChunk));
  c.pvs = r::make_buffer(device, "bsp.cull.pvs", 3 * ((n + 31) / 32) * 4, BU::Storage);
  c.dst = r::make_buffer(device, "bsp.cull.indices", std::max<size_t>(c.total, 3) * 4,
                         BU::Storage | BU::Index);
  c.words = r::make_buffer(device, "bsp.cull.words", n * 8, BU::Storage);  // size, drawn
  c.args = r::make_buffer(device, "bsp.cull.args", uint64_t{kStatsAt + kStats} * 4,
                          BU::Storage | BU::Indirect | BU::CopySrc);
  c.params = r::make_buffer(device, "bsp.cull.params", 16, BU::Uniform);
  c.args_reset.assign(kStatsAt + kStats, 0);

  using r::Slot;
  const auto cs = wgpu::ShaderStage::Compute;
  c.layout = r::make_layout(device, "bsp.cull",
                            {Slot::uniform, Slot::storage_shade, Slot::storage_shade,
                             Slot::storage_shade, Slot::storage, Slot::storage, Slot::storage},
                            cs);
  const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::bsp_cull, "bsp.cull");
  wgpu::ComputePipelineDescriptor cd{};
  cd.layout = r::make_pipeline_layout(device, "bsp.cull", {frame, c.layout});
  cd.compute.module = module;
  const auto add = [&](const char* label, const char* entry) {
    cd.label = label;
    cd.compute.entryPoint = entry;
    return pipelines.add_compute(device, cd);
  };
  c.p_test = add("bsp.cull.test", "test");
  c.p_scan = add("bsp.cull.scan", "scan");
  c.p_copy = add("bsp.cull.copy", "copy");
  c.src = src;  // the renderer made it with Storage use
  c.group = r::make_group(device, "bsp.cull", c.layout,
                          {c.params, c.chunk_buf, c.pvs, c.src, c.dst, c.words, c.args});
  c.seen.clear();
  for (BspCull::Set& set : c.sets) set.held = false;
  c.bits.assign(3 * ((n + 31) / 32), 0);
}

namespace {

// The set (`seen`, the first row of `bits`, `in_set`): the one kept when it is this frame's.
void make_set(BspCull& c, const Scene& scene, const float p[3], bool pvs,
              std::span<const uint8_t> areas, bool into_water, bool no_world) {
  const Map& m = scene.map;
  BspCull::SetKey& k = c.asked;
  k.leaf = pvs ? c.eye_leaf : ~0u;
  k.also = pvs && !m.leaves.empty() ? second_view_leaf(m, p, c.eye_leaf) : ~0u;
  k.pvs = pvs;
  k.into_water = into_water;
  k.no_world = no_world;
  k.areas.assign(areas.begin(), areas.end());
  k.removed.resize(c.moves.size());
  for (size_t mi = 0; mi < c.moves.size(); ++mi) k.removed[mi] = c.moves[mi][3] > 0.5f;
  BspCull::Set& set = c.sets[pvs ? 1 : 0];
  if (!set.held || !(k == set.of)) {
    if (m.leaves.empty() || (!pvs && areas.empty())) {
      set.seen.assign(m.surfaces.size(), 1);
    } else {
      if (into_water && pvs && !c.into_water_made) {
        see_into_water(m, &c.into_water);
        c.into_water_made = true;
      }
      potentially_visible(
          m, k.leaf, &set.seen, areas, k.also,
          into_water ? std::span<const uint8_t>(c.into_water) : std::span<const uint8_t>{});
    }
    set.bits.assign(c.bits.size() / 3, 0u);
    set.in_set = 0;
    for (uint32_t i = 0; i < c.chunks; ++i) {
      const uint32_t s = c.surface[i];
      const uint32_t mi = c.model[i];
      if (mi > 0 && mi < k.removed.size() && k.removed[mi] != 0) continue;
      if (c.world[i] && no_world) continue;
      if (!c.world[i] || (s < set.seen.size() && set.seen[s])) {
        set.bits[i / 32] |= 1u << (i % 32);
        ++set.in_set;
      }
    }
    std::swap(set.of, c.asked);
    set.held = true;
  }
  c.seen.assign(set.seen.begin(), set.seen.end());
  // The lights' rows start empty: what reaches a face changes every frame.
  std::fill(std::ranges::copy(set.bits, c.bits.begin()).out, c.bits.end(), 0u);
  c.in_set = set.in_set;
}

// The boxes of the brush models moved since the last frame, where they stand now. Faces near one
// another in the list go in one write, those between them as they are: a write costs the same
// whatever it holds, and a map's doors and lifts have hundreds of faces.
void write_moved(gpu::Device& device, BspCull& c) {
  constexpr uint32_t kGap = 32;  // the most faces between two written to join them
  std::vector<GpuChunk> run;
  uint32_t first = 0;
  const auto flush = [&] {
    if (!run.empty())
      device.queue.WriteBuffer(c.chunk_buf, uint64_t{first} * sizeof(GpuChunk), run.data(),
                               run.size() * sizeof(GpuChunk));
    run.clear();
  };
  for (uint32_t i = 0; i < c.chunks; ++i) {
    const uint32_t mi = c.model[i];
    if (mi == 0 || mi >= c.moves.size() || c.moved_models[mi] == 0) continue;
    if (!run.empty() && i - (first + uint32_t(run.size())) > kGap) flush();
    if (run.empty()) first = i;
    for (uint32_t k = first + uint32_t(run.size()); k <= i; ++k) run.push_back(chunk_now(c, k));
  }
  flush();
  std::ranges::fill(c.moved_models, uint8_t{0});
  c.moved = false;
}

}  // namespace

void prepare_bsp_cull(gpu::Device& device, BspCull& c, const Scene& scene, const double eye[3],
                      bool pvs, std::span<const uint8_t> areas, bool into_water, CullAsks asks) {
  const bool facing_only = asks.facing_only;
  // The eye in the file's units (brush/map.hpp's `to_engine`, undone).
  const float p[3] = {float(eye[0] / kUnitM), float(eye[2] / kUnitM), float(eye[1] / kUnitM)};
  const Map& m = scene.map;
  c.eye_leaf = m.leaves.empty() ? 0 : leaf_at(m, p);
  make_set(c, scene, p, pvs, areas, into_water, asks.no_world);
  if (!asks.moment.empty() || asks.sky) sort_by_light(c, asks);
  if (c.moved) write_moved(device, c);
  device.queue.WriteBuffer(c.pvs, 0, c.bits.data(), c.bits.size() * 4);
  device.queue.WriteBuffer(c.args, 0, c.args_reset.data(), c.args_reset.size() * 4);
  // z: 1 the faces facing the eye only, 2 no frustum.
  const uint32_t params[4] = {c.chunks, std::max(c.total, 3u),
                              (facing_only ? 1u : 0u) | (asks.no_frustum ? 2u : 0u), 0};
  device.queue.WriteBuffer(c.params, 0, params, sizeof params);
}

bool kinds_may_show(const BspCull& c, const Scene& scene, uint32_t kinds, const float planes[5][4],
                    const double eye[3]) {
  const Map& m = scene.map;
  if (c.eye_leaf >= m.leaves.size() || m.leaves[c.eye_leaf].cluster < 0) return true;
  for (uint32_t i = c.solid; i < c.chunks; ++i) {
    if ((kinds >> c.placed[i].info[0] & 1u) == 0 || (c.bits[i / 32] >> (i % 32) & 1u) == 0)
      continue;
    const GpuChunk g = chunk_now(c, i);
    if (box_may_show(planes, eye, g.lo, g.hi)) return true;
  }
  return false;
}

void encode_bsp_cull(const BspCull& c, const gpu::PipelineSet& pipelines, r::FrameRecorder& rec,
                     wgpu::CommandEncoder& encoder, const wgpu::BindGroup& frame) {
  const uint32_t groups = std::max((c.chunks + 63) / 64, 1u);
  // The scan reads what the test wrote, the copy what the scan wrote: one pass, each dispatch
  // done before the next.
  wgpu::ComputePassEncoder pass = rec.compute(encoder, "bsp.cull");
  if (c.chunks > 0) {
    pass.SetBindGroup(0, frame);
    pass.SetBindGroup(1, c.group);
    for (const uint32_t step : {c.p_test, c.p_scan, c.p_copy}) {
      pass.SetPipeline(pipelines.compute(step));
      pass.DispatchWorkgroups(step == c.p_scan ? 1 : groups);
      ++rec.current().dispatches;
    }
  }
  pass.End();
}

CullStats read_bsp_cull(gpu::Device& device, const BspCull& c) {
  constexpr uint64_t kAt = uint64_t{kStatsAt} * 4, kBytes = uint64_t{kStats} * 4;
  wgpu::BufferDescriptor desc{};
  desc.label = "bsp.cull.readback";
  desc.size = kBytes;
  desc.usage = BU::MapRead | BU::CopyDst;
  wgpu::Buffer rb = device.device.CreateBuffer(&desc);
  wgpu::CommandEncoder encoder = device.device.CreateCommandEncoder();
  encoder.CopyBufferToBuffer(c.args, kAt, rb, 0, kBytes);
  wgpu::CommandBuffer commands = encoder.Finish();
  device.queue.Submit(1, &commands);
  uint32_t v[kStats] = {};
  gpu::wait(device, rb.MapAsync(wgpu::MapMode::Read, 0, kBytes, wgpu::CallbackMode::WaitAnyOnly,
                                [](wgpu::MapAsyncStatus, wgpu::StringView) {}));
  if (const void* p = rb.GetConstMappedRange(0, kBytes)) std::memcpy(v, p, kBytes);
  rb.Unmap();
  CullStats s;
  s.chunks = c.chunks;
  s.pvs = v[0];
  s.frustum = v[1];
  s.drawn = v[2];
  s.away = v[3];
  return s;
}

void bsp_set_edges(const BspCull& c, const Scene& scene, const double eye[3], bool culled,
                   std::vector<float>* points) {
  points->clear();
  uint32_t last = UINT32_MAX;
  for (uint32_t i = 0; i < c.chunks && i < c.surface.size(); ++i) {
    const uint32_t s = c.surface[i];
    if (s == last || c.placed[i].info[0] == uint32_t(kSky)) continue;  // a patch's next piece
    if (culled && (c.bits[i / 32] & (1u << (i % 32))) == 0) continue;
    const uint32_t mi = c.model[i];
    if (!culled && mi > 0 && mi < c.moves.size() && c.moves[mi][3] > 0.5f) continue;  // removed
    if (s >= scene.face_runs.size()) continue;
    last = s;
    const uint32_t first = scene.face_runs[s][0], count = scene.face_runs[s][1];
    const bool moves = mi > 0 && mi < c.moves.size();
    const bool turns = moves && mi < c.turns.size() && c.turns[mi][3] != 1.0f;
    for (uint32_t t = first; t + 2 < first + count && t + 2 < scene.indices.size(); t += 3) {
      float at[3][3];
      for (int k = 0; k < 3; ++k) {
        const float* p = scene.vertices[scene.indices[t + uint32_t(k)]].pos;
        float q[3] = {p[0], p[1], p[2]};
        if (turns) turned_point(c.turns[mi], p, q);
        for (int a = 0; a < 3; ++a)
          at[k][a] = float(double(q[a]) + (moves ? c.moves[mi][size_t(a)] : 0.0f) - eye[a]);
      }
      for (int k = 0; k < 3; ++k) {
        points->insert(points->end(), at[k], at[k] + 3);
        points->insert(points->end(), at[(k + 1) % 3], at[(k + 1) % 3] + 3);
      }
      if (points->size() / 3 >= kMostLinePoints) return;
    }
  }
}

}  // namespace ge::brush::app
