// Moving water drawn: the channels' ribbons, the flow regions' grids, the sheets' curtains, the
// mist and the spray, and the stream draw's uploads.
//
// ge:summary Moving water's meshes, spray births and uploads
// ge:keywords render water river channel flow waterfall curtain foam spray mist mesh upload
// ge:skill render water
// ge:test tests/render_water_test.cpp
#include "render/water_stream.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "core/size.hpp"
#include "render/water.hpp"

namespace ge::render {

namespace {

namespace lm = core::libm;
constexpr double kPi = 3.14159265358979323846;
constexpr int kAcross = 9;      // a ribbon's vertices bank to bank
constexpr int kCurtain = 12;    // a curtain's segments from the lip to the landing
constexpr double kWet = 0.005;  // m: a flow cell shallower than this is not drawn

StreamVertex vertex(double x, double y, double z, double foam, double vx, double vz, double along,
                    int tag) {
  return StreamVertex{{static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)},
                      static_cast<float>(foam),
                      {static_cast<float>(vx), static_cast<float>(vz)},
                      static_cast<float>(along),
                      static_cast<float>(tag)};
}

void quad(StreamMesh& m, uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
  m.indices.insert(m.indices.end(), {a, c, b, b, c, d});
}

// A channel's ribbon: rows every `step` m down its centreline, kAcross vertices bank to bank,
// each where `sample` puts the surface and with its current.
void channel(const water::World& world, int index, double t, double step, StreamMesh& m) {
  const water::Body& body = world.bodies[static_cast<size_t>(index)];
  const std::vector<water::ChannelPoint>& c = body.channel;
  if (c.size() < 2) return;
  uint32_t prev = 0;
  bool first = true;
  for (size_t i = 0; i + 1 < c.size(); ++i) {
    const double ex = c[i + 1].x - c[i].x, ez = c[i + 1].z - c[i].z;
    const double len = std::sqrt(ex * ex + ez * ez);
    if (len <= 0) continue;
    const int rows = std::max(1, static_cast<int>(std::ceil(len / step)));
    // The across direction, the mean of this segment's and its neighbours' so a bend has no
    // gap or fold.
    for (int r = first ? 0 : 1; r <= rows; ++r) {
      const double u = static_cast<double>(r) / rows;
      double tx = ex / len, tz = ez / len;
      const size_t j = r == 0 && i > 0 ? i - 1 : (r == rows && i + 2 < c.size() ? i + 1 : i);
      if (j != i) {
        const double fx = c[j + 1].x - c[j].x, fz = c[j + 1].z - c[j].z;
        const double fl = std::sqrt(fx * fx + fz * fz);
        if (fl > 0) {
          tx += fx / fl;
          tz += fz / fl;
          const double tl = std::sqrt(tx * tx + tz * tz);
          tx /= tl;
          tz /= tl;
        }
      }
      const double cx = c[i].x + ex * u, cz = c[i].z + ez * u;
      const double half = 0.5 * core::lerp(c[i].width, c[i + 1].width, u) * 0.98;
      const double level = core::lerp(c[i].level, c[i + 1].level, u);
      const uint32_t row = static_cast<uint32_t>(m.vertices.size());
      for (int a = 0; a < kAcross; ++a) {
        const double o = half * (2.0 * a / (kAcross - 1) - 1);
        const double x = cx + tz * o, z = cz - tx * o;
        const water::Sample s = water::sample(world, x, level, z, t);
        const bool ours = s.body == index;
        const double y = ours ? s.surface : level;
        const double vx = ours ? s.vx : 0, vz = ours ? s.vz : 0;
        const double depth = ours ? s.surface - s.bed : 0;
        const double speed = std::sqrt(vx * vx + vz * vz);
        const double foam = 0.55 * core::smoothstep(2.5, 5.0, speed) *
                            (1 - core::smoothstep(0.2, 1.5, depth) * 0.5);
        m.vertices.push_back(vertex(x, y, z, foam, vx, vz, depth, index * 2));
      }
      if (!first || r > 0) {
        for (int a = 0; a + 1 < kAcross; ++a) quad(m, prev + a, prev + a + 1, row + a, row + a + 1);
      }
      prev = row;
    }
    first = false;
  }
}

// A flow region's wet cells, a vertex at each cell's centre and two triangles between four wet
// ones; foam where the water is supercritical and round where a sheet lands.
void flow_grid(const water::World& world, int index, StreamMesh& m) {
  const water::Body& body = world.bodies[static_cast<size_t>(index)];
  const water::Flow& f = world.flows[static_cast<size_t>(body.flow)];
  const water::FlowGrid& g = f.grids[f.tier];
  const double area = g.cell * g.cell;
  std::vector<uint32_t> at(static_cast<size_t>(g.nx) * g.nz, UINT32_MAX);
  for (int k = 0; k < g.nz; ++k) {
    for (int i = 0; i < g.nx; ++i) {
      const size_t c = static_cast<size_t>(k) * g.nx + i;
      const double h = static_cast<double>(g.vol[c]) * water::kQuantum / area;
      if (h < kWet) continue;
      const double x = f.spec.x0 + (i + 0.5) * g.cell, z = f.spec.z0 + (k + 0.5) * g.cell;
      const double vx = g.qx[c] / h, vz = g.qz[c] / h;
      const double speed = std::sqrt(vx * vx + vz * vz);
      double foam = 0.8 * core::smoothstep(0.9, 1.6, speed / std::sqrt(f.spec.gravity * h));
      for (const water::Fall& fall : f.falls) {
        const double d = core::hypot(x - fall.land_x, z - fall.land_z);
        foam += 1 - core::smoothstep(0.5 * g.cell, 4 * g.cell, d);
      }
      at[c] = static_cast<uint32_t>(m.vertices.size());
      m.vertices.push_back(vertex(x, g.bed[c] + h, z, std::min(foam, 1.0), vx, vz, h, index * 2));
    }
  }
  for (int k = 0; k + 1 < g.nz; ++k) {
    for (int i = 0; i + 1 < g.nx; ++i) {
      const size_t c = static_cast<size_t>(k) * g.nx + i;
      const uint32_t a = at[c], b = at[c + 1], d = at[c + g.nx], e = at[c + g.nx + 1];
      if (a == UINT32_MAX || b == UINT32_MAX || d == UINT32_MAX || e == UINT32_MAX) continue;
      quad(m, a, b, d, e);
    }
  }
  // The curtains: each sheet's path from its lip to its landing, as wide as the lip.
  for (const water::Fall& fall : f.falls) {
    const double v = std::sqrt(fall.vx * fall.vx + fall.vz * fall.vz);
    if (v <= 0 || fall.time <= 0) continue;
    const double ax = -fall.vz / v, az = fall.vx / v;
    const double half = 0.55 * g.cell;
    const double lip = ax * fall.x + az * fall.z;  // the across coordinate, world-continuous
    const uint32_t base = static_cast<uint32_t>(m.vertices.size());
    double along = 0, px = fall.x, py = fall.y, pz = fall.z;
    for (int s = 0; s <= kCurtain; ++s) {
      const double tau = fall.time * s / kCurtain;
      const double x = fall.x + fall.vx * tau, z = fall.z + fall.vz * tau;
      const double y = fall.y - 0.5 * f.spec.gravity * tau * tau;
      along += core::hypot3(x - px, y - py, z - pz);
      px = x;
      py = y;
      pz = z;
      const double speed = std::sqrt(v * v + f.spec.gravity * tau * f.spec.gravity * tau);
      for (const double side : {-1.0, 1.0}) {
        m.vertices.push_back(vertex(x + ax * half * side, y, z + az * half * side,
                                    lip + half * side, speed, 0, along, index * 2 + 1));
      }
      if (s > 0) {
        const uint32_t r = base + 2 * static_cast<uint32_t>(s);
        quad(m, r - 2, r - 1, r, r + 1);
      }
    }
  }
}

Particle drop(double x, double y, double z, double vx, double vy, double vz, double life,
              double size, double drag, double fall, double opacity) {
  Particle p{};
  p.p[0] = static_cast<float>(x);
  p.p[1] = static_cast<float>(y);
  p.p[2] = static_cast<float>(z);
  p.v[0] = static_cast<float>(vx);
  p.v[1] = static_cast<float>(vy);
  p.v[2] = static_cast<float>(vz);
  p.life = static_cast<float>(life);
  p.size = static_cast<float>(size);
  p.drag = static_cast<float>(drag);
  p.fall = static_cast<float>(fall);
  p.streak = 0.04f;
  p.albedo = 0.95f;
  p.opacity = static_cast<float>(opacity);
  return p;
}

}  // namespace

void build_water_streams(const water::World& world, double t, StreamMesh& out, double step) {
  out.vertices.clear();
  out.indices.clear();
  const int n = std::min(static_cast<int>(world.bodies.size()), kStreamBodies);
  for (int i = 0; i < n; ++i) {
    const water::Body& body = world.bodies[static_cast<size_t>(i)];
    if (body.kind == water::Kind::channel) channel(world, i, t, step, out);
    if (body.kind == water::Kind::flow) flow_grid(world, i, out);
  }
}

void waterfall_spray(const water::Flow& flow, double dt, core::Rng& rng,
                     std::vector<Particle>& out) {
  const double cell = flow.grids[flow.tier].cell;
  for (const water::Fall& fall : flow.falls) {
    // About 60 drops for every cubic metre landing, at least the chance of one.
    const double want = 60 * fall.discharge * dt;
    int n = static_cast<int>(want);
    if (core::chance(rng, want - n)) ++n;
    const double impact = std::sqrt(2 * flow.spec.gravity * std::max(fall.y - fall.land_y, 0.0));
    for (int i = 0; i < n; ++i) {
      const double a = core::range(rng, 0, 2 * kPi);
      const double out_speed = core::range(rng, 0.1, 0.35) * impact;
      const bool mist = core::chance(rng, 0.6);
      const double x = fall.land_x + core::range(rng, -0.5, 0.5) * cell;
      const double z = fall.land_z + core::range(rng, -0.5, 0.5) * cell;
      // One draw a statement, here and below: the order a call's arguments are worked out in is the
      // compiler's.
      const double life = core::range(rng, mist ? 2.0 : 0.8, mist ? 4.0 : 1.6);
      const double up = core::range(rng, 0.15, 0.45) * impact;
      out.push_back(drop(x, fall.land_y + 0.1, z, out_speed * lm::cos(a), up,
                         out_speed * lm::sin(a), life, mist ? 0.5 : 0.08, mist ? 1.5 : 0.3,
                         mist ? 0.08 : 1.0, mist ? 0.18 : 0.7));
    }
  }
}

void splash_spray(const water::Splash& splash, core::Rng& rng, std::vector<Particle>& out,
                  const SprayLook& look) {
  if (!splash.entering || splash.speed <= 0) return;
  const double whole = core::clamp(splash.speed * splash.size * 40, 4, 80);
  const int n = std::max(1, static_cast<int>(whole * look.share));
  for (int i = 0; i < n; ++i) {
    const double a = core::range(rng, 0, 2 * kPi);
    const double up = core::range(rng, 0.3, 0.8) * splash.speed;
    const double side = core::range(rng, 0.1, 0.4) * splash.speed;
    const double r = core::range(rng, 0.6, 1.0) * splash.size;
    Particle p =
        drop(splash.x + r * lm::cos(a), splash.y, splash.z + r * lm::sin(a), side * lm::cos(a), up,
             side * lm::sin(a), core::range(rng, 0.7, 1.4), look.size, 0.3, 1.0, look.opacity);
    p.albedo = static_cast<float>(look.albedo);
    for (int c = 0; c < 3; ++c) p.tint[c] = look.tint[c];
    p.glow = static_cast<float>(look.glow);
    p.streak = static_cast<float>(look.streak);
    out.push_back(p);
  }
}

namespace {

// A ring's lean as a unit direction, its share, and the crater's drawn-out centre (entry.hpp).
struct Lean {
  double share = 0, ux = 1, uz = 0, x = 0, z = 0, along = 0;
};
Lean lean_of(const water::Entry& entry) {
  const water::Ring& ring = entry.ring;
  Lean l;
  l.share = core::hypot(ring.lean_x, ring.lean_z);
  l.x = ring.x;
  l.z = ring.z;
  l.along = entry.radius > 0 ? entry.radius : ring.size;
  if (l.share <= 0) return l;
  l.ux = ring.lean_x / l.share;
  l.uz = ring.lean_z / l.share;
  l.x += 0.5 * ring.reach * l.ux;
  l.z += 0.5 * ring.reach * l.uz;
  l.along += 0.5 * ring.reach;
  return l;
}

// An angle round the rim, `a` 0 straight ahead: more of them ahead the more the ring leans (drawn
// by rejection against 1 + lean cos a).
double rim_angle(const Lean& l, core::Rng& rng) {
  for (int i = 0; i < 16; ++i) {
    const double a = core::range(rng, -kPi, kPi);
    if (core::range(rng, 0, 1 + l.share) <= 1 + l.share * lm::cos(a)) return a;
  }
  return 0;
}

}  // namespace

namespace {

// A drop thrown up at `up` m/s, slowed by `drag`: when it is back down at the surface, s (the
// ballistic time, a little shorter for the drag), and how far it carries across in that time per
// m/s it was thrown across, m.
struct Flight {
  double time = 0, carry = 0;
};
Flight flight_of(double up, double drag) {
  Flight f;
  f.time = 2 * up / water::kGravity / (1 + drag * up / (3 * water::kGravity));
  f.carry = drag > 0 ? (1 - lm::exp(-drag * f.time)) / drag : f.time;
  return f;
}

// One drop of spray off a splash: a fine grain streaked by its motion, gone as it comes back
// down to the surface, where (when `landed` takes it) it sets off its own small ring.
void spray_drop(const water::Entry& entry, double x, double z, double vx, double up, double vz,
                double size, double opacity, std::vector<Particle>& out,
                std::vector<water::Ring>* landed) {
  constexpr double kDrag = 0.3;
  const Flight f = flight_of(up, kDrag);
  Particle p = drop(x, entry.y, z, vx, up, vz, f.time * 1.05 + 0.02, size, kDrag, 1.0, opacity);
  p.streak = static_cast<float>(kSprayStreak);
  p.floor_y = static_cast<float>(entry.y - 0.02);
  out.push_back(p);
  if (landed == nullptr || landed->size() >= kSprayRingsMost) return;
  water::Ring r;
  r.x = x + vx * f.carry;
  r.z = z + vz * f.carry;
  r.t0 = entry.ring.t0 + f.time;
  r.volume = kSprayRingM3 * (size / kSprayDropM) * (size / kSprayDropM) * (size / kSprayDropM);
  r.size = kSprayRingM;
  r.body = entry.ring.body;
  r.life = kSprayRingLife;
  r.edge = 1;
  landed->push_back(r);
}

}  // namespace

void entry_spray(const water::Entry& entry, core::Rng& rng, std::vector<Particle>& out,
                 std::vector<water::Ring>* landed) {
  const Lean l = lean_of(entry);
  const double rim = entry.radius > 0 ? entry.radius : entry.ring.size;
  // Every kth drop rings the water where it lands, at most kSprayRingsMost of them.
  const int every = std::max(1, entry.drops / static_cast<int>(kSprayRingsMost));
  for (int i = 0; i < entry.drops; ++i) {
    const double a = rim_angle(l, rng);
    const double ca = lm::cos(a), sa = lm::sin(a);
    // The rim's point and its outward direction on the plan, the lean's frame turned to the world.
    const double r = core::range(rng, 0.85, 1.05);
    const double fx = l.along * ca, fz = rim * sa;
    const double px = l.x + r * (fx * l.ux - fz * l.uz), pz = l.z + r * (fx * l.uz + fz * l.ux);
    const double ox = ca * l.ux - sa * l.uz, oz = ca * l.uz + sa * l.ux;
    std::vector<water::Ring>* rings = i % every == 0 ? landed : nullptr;
    const double size = core::range(rng, 0.4, 1.0) * kSprayDropM;
    if (entry.radius > 0) {
      // The crown: a sheet thrown up off the rim, steep (60 to 80 degrees), the fastest
      // highest, the side ahead taller and flung on along the run; drawn as the drops it tears
      // into, many and fine and streaked, so together they read as the sheet.
      const double tall = 1 + l.share * ca;
      const double s = core::range(rng, 0.3, 1.0) * entry.speed * tall;
      const double steep = core::range(rng, 1.05, 1.4);
      const double up = s * lm::sin(steep), side = s * lm::cos(steep);
      const double on = entry.ahead * core::range(rng, 0.3, 1.0) * 0.5 * (1 + ca);
      spray_drop(entry, px, pz, side * ox + on * l.ux, up, side * oz + on * l.uz, size,
                 core::range(rng, 0.5, 0.8), out, rings);
    } else {
      // The curtain off a body coming out: drops falling back off it near where it rose.
      const double life = core::range(rng, 0.3, 0.6);
      const double y = entry.y + core::range(rng, 0.05, 0.6);
      Particle p = drop(px, y, pz, 0.0, 0.0, 0.0, life, size, 0.2, 1.0, 0.7);
      p.v[0] = static_cast<float>(0.15 * entry.speed * ox);
      p.v[2] = static_cast<float>(0.15 * entry.speed * oz);
      p.streak = static_cast<float>(kSprayStreak);
      p.floor_y = static_cast<float>(entry.y - 0.02);
      out.push_back(p);
    }
  }
  // A faint fine mist off the crown, drifting: a few, never balls of white.
  const int mist = entry.drops / 12;
  for (int i = 0; i < mist; ++i) {
    const double a = rim_angle(l, rng);
    const double ca = lm::cos(a), sa = lm::sin(a);
    const double ox = ca * l.ux - sa * l.uz, oz = ca * l.uz + sa * l.ux;
    const double fx = l.along * ca, fz = rim * sa;
    const double s = core::range(rng, 0.1, 0.3) * entry.speed;
    const double on = 0.5 * entry.ahead * core::range(rng, 0.2, 0.6);
    const double size = core::range(rng, 0.03, 0.06);
    const double life = core::range(rng, 0.6, 1.2);
    Particle p = drop(l.x + fx * l.ux - fz * l.uz, entry.y + 0.05, l.z + fx * l.uz + fz * l.ux,
                      s * ox + on * l.ux, s, s * oz + on * l.uz, life, size, 2.0, 0.15, 0.12);
    p.grow = 0.04f;
    out.push_back(p);
  }
}

void jet_spray(const water::Entry& entry, core::Rng& rng, std::vector<Particle>& out,
               std::vector<water::Ring>* landed) {
  if (entry.jet_speed <= 0) return;
  const Lean l = lean_of(entry);
  // The jet: a narrow column thrown straight up the crater's middle, breaking into drops at its
  // top, so many fine drops close round its axis.
  const int n = std::max(16, entry.drops / 3);
  const int every = std::max(1, n / static_cast<int>(kSprayRingsMost / 2));
  for (int i = 0; i < n; ++i) {
    const double a = core::range(rng, 0, 2 * kPi);
    const double r = core::range(rng, 0, 0.12) * entry.radius;
    const double up = core::range(rng, 0.4, 1.0) * entry.jet_speed;
    const double side = core::range(rng, 0, 0.08) * entry.jet_speed;
    const double opacity = core::range(rng, 0.5, 0.8);
    const double size = core::range(rng, 0.5, 1.0) * kSprayDropM;
    spray_drop(entry, l.x + r * lm::cos(a), l.z + r * lm::sin(a), side * lm::cos(a), up,
               side * lm::sin(a), size, opacity, out, i % every == 0 ? landed : nullptr);
  }
}

void prepare_water_streams(gpu::Device& device, Water& water, const StreamMesh& mesh,
                           const water::World& world) {
  Water::Streams& s = water.streams;
  s.count = static_cast<uint32_t>(mesh.indices.size());
  if (s.count == 0) return;
  const uint64_t vbytes = mesh.vertices.size() * sizeof(StreamVertex);
  const uint64_t ibytes = mesh.indices.size() * sizeof(uint32_t);
  bool regroup = false;
  if (vbytes > s.vertex_bytes) {
    s.vertex_bytes = std::max<uint64_t>(vbytes * 3 / 2, 4096);
    s.vertices =
        make_buffer(device, "water.stream.vertices", s.vertex_bytes, wgpu::BufferUsage::Storage);
    regroup = true;
  }
  if (ibytes > s.index_bytes) {
    s.index_bytes = std::max<uint64_t>(ibytes * 3 / 2, 4096);
    s.indices =
        make_buffer(device, "water.stream.indices", s.index_bytes, wgpu::BufferUsage::Index);
  }
  device.queue.WriteBuffer(s.vertices, 0, mesh.vertices.data(), core::to_size(vbytes));
  device.queue.WriteBuffer(s.indices, 0, mesh.indices.data(), core::to_size(ibytes));
  // Each body's optics, four rows a body (water_stream.wgsl's StreamBody).
  std::vector<float> optics(size_t{kStreamBodies} * 16, 0.0f);
  const int n = std::min(static_cast<int>(world.bodies.size()), kStreamBodies);
  for (int i = 0; i < n; ++i) {
    const water::Optics& o = world.bodies[static_cast<size_t>(i)].optics;
    const water::Rgb rows[4] = {o.c, o.kd, o.deep, o.emission};
    for (int r = 0; r < 4; ++r) {
      float* at = &optics[static_cast<size_t>(i) * 16 + static_cast<size_t>(r) * 4];
      at[0] = static_cast<float>(rows[r].r);
      at[1] = static_cast<float>(rows[r].g);
      at[2] = static_cast<float>(rows[r].b);
      if (r == 2) at[3] = water.quality.screen ? 0.0f : 1.0f;
    }
  }
  device.queue.WriteBuffer(s.optics, 0, optics.data(), optics.size() * sizeof(float));
  if ((regroup || !s.group) && water.scene.colour_view) {
    s.group = make_group(device, "water.stream", s.layout,
                         {s.optics, s.vertices, water.scene.colour_view, water.scene.depth_view});
  }
}

}  // namespace ge::render
