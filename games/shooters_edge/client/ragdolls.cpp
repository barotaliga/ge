// ge:summary Shooter's Edge's limp bodies at death (v_ragdoll): who falls, the blows, the drawing
// ge:keywords ragdoll ragdolls v_ragdoll limp-body corpse blow spare-frames hull-sweep
// ge:skill shooter morph
// ge:test tests/shooters_edge_ragdolls_test.cpp
#include "shooters_edge/client/ragdolls.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>

#include "brush/map.hpp"
#include "detail/vec.hpp"
#include "shooters_edge/app/figure_frames.hpp"

namespace shooters_edge::client {

namespace rg = ge::ragdoll;
namespace gr = ge::render;
namespace sh = ge::shooter;
using ge::core::Vec3;
using ge::detail::add;
using ge::detail::cross;
using ge::detail::dot;
using ge::detail::length;
using ge::detail::mul;
using ge::detail::sub;

namespace {

constexpr double kRoundReachM = 1.0;   // a round's blow reaches a body this near where it struck
constexpr double kBlastReachM = 4.0;   // an explosion's push: a rocket's splash and a bit
constexpr double kBlastSpeed = 9.0;    // m/s at the blast's heart
constexpr double kBlastLift = 0.5;     // the push's share turned upward (the floor throws it up)
constexpr double kBornBlowsS = 0.5;    // a body just dead takes the blows of this long before
constexpr double kMaxSpeed = 8.0;      // m/s: the most a figure's own way lends its body
constexpr int64_t kMaxStepsAFrame = 30;  // a slow frame drops time rather than steps
constexpr double kMinRadiusM = 0.02;
constexpr double kLiftOutM = 0.3;  // how far under a surface a point is brought back up from

// World m to the map's units, z up (brush/map.hpp's `to_engine` the other way); and back.
sh::Vec3f to_map(const Vec3& e) {
  const double u = ge::brush::kUnitM;
  return {float(e.x / u), float(e.z / u), float(e.y / u)};
}
Vec3 to_world(const sh::Vec3f& q) {
  const double u = ge::brush::kUnitM;
  return {double(q.x) * u, double(q.z) * u, double(q.y) * u};
}

// A ball of `radius` from `from` to `to` through the map's point hull: the trace runs on past
// `to` by the radius, and where it meets a plane the ball stops the radius off it. A point that
// starts in solid moves freely, so a limb fitted into a wall can come out of it.
//
// A figure that died on something that moves (a lift, a bridge: the map's brush models, which the
// world's hull does not hold) lies on a level GROUND at the height its feet were, met the same way.
struct Sweep {
  const sh::Hull* hull = nullptr;
  bool ground = false;
  double ground_y = 0;
};

rg::Contact sweep_hull(const sh::Hull* hull, const Vec3& from, const Vec3& to, double radius) {
  rg::Contact c;
  const Vec3 d = sub(to, from);
  const double len = length(d);
  const Vec3 way = len > 1e-9 ? mul(d, 1 / len) : Vec3{0, -1, 0};
  const Vec3 end = add(to, mul(way, radius));
  sh::HullTrace tr = sh::trace_hull(*hull, to_map(from), to_map(end));
  if (tr.startsolid) {
    // On or into a surface (a foot on the floor it stood on, a limb sunk into it): from above, so
    // it comes out on top.
    const Vec3 above = add(from, Vec3{0, radius + kLiftOutM, 0});
    tr = sh::trace_hull(*hull, to_map(above), to_map(end));
  }
  if (tr.startsolid || tr.allsolid || tr.fraction >= 1) return c;
  const Vec3 n = ge::detail::normalized(to_world(tr.plane.normal));
  c.hit = true;
  c.normal = n;
  // `to` put back out of the plane by the radius: straight out along its normal, so the surface
  // stops the ball's way into it and adds nothing along it.
  const double off = dot(n, sub(to, to_world(tr.endpos)));
  c.at = add(to, mul(n, std::max(0.0, radius - off)));
  return c;
}

rg::Contact sweep(void* ctx, const Vec3& from, const Vec3& to, double radius) {
  const auto* w = static_cast<const Sweep*>(ctx);
  rg::Contact c = sweep_hull(w->hull, from, to, radius);
  if (!w->ground) return c;
  const double floor = w->ground_y + radius;
  if (to.y >= floor || from.y < floor - radius) return c;  // above it, or already under it
  // Where the way down crosses the ground, unless the map stopped it first.
  const double share = from.y - to.y > 1e-9 ? std::clamp((from.y - floor) / (from.y - to.y), 0.0, 1.0)
                                            : 0.0;
  const Vec3 at = add(from, mul(sub(to, from), share));
  if (c.hit && length(sub(c.at, from)) <= length(sub(at, from))) return c;
  c.hit = true;
  c.normal = {0, 1, 0};
  c.at = {to.x, floor, to.z};
  return c;
}

// The vertices' normals from the triangles round each, turned outward by `sign`.
void normals_of(std::span<const Vec3> v, std::span<const uint32_t> tris, float sign,
                std::vector<Vec3>& out) {
  out.assign(v.size(), Vec3{0, 0, 0});
  for (size_t i = 0; i + 2 < tris.size(); i += 3) {
    const uint32_t a = tris[i], b = tris[i + 1], c = tris[i + 2];
    if (a >= v.size() || b >= v.size() || c >= v.size()) continue;
    const Vec3 n = cross(sub(v[b], v[a]), sub(v[c], v[a]));
    out[a] = add(out[a], n);
    out[b] = add(out[b], n);
    out[c] = add(out[c], n);
  }
  for (Vec3& n : out) {
    const double l = length(n);
    n = l > 1e-12 ? mul(n, sign / l) : Vec3{0, 1, 0};
  }
}

// The way the triangles wind: +1 when their normals point away from the middle of the mesh.
float winding_sign(std::span<const Vec3> v, std::span<const uint32_t> tris,
                   std::vector<Vec3>& scratch) {
  normals_of(v, tris, 1, scratch);
  Vec3 mid{0, 0, 0};
  for (const Vec3& p : v) mid = add(mid, p);
  if (!v.empty()) mid = mul(mid, 1.0 / double(v.size()));
  double out = 0;
  for (size_t i = 0; i < v.size(); i++) out += dot(scratch[i], sub(v[i], mid));
  return out < 0 ? -1.0f : 1.0f;
}

// `b`'s push on `body`; false when it does not reach it.
bool push_of(const LimpBlow& b, const rg::Body& body, Vec3& at, Vec3& impulse) {
  const Vec3 from{b.at[0], b.at[1], b.at[2]};
  double nearest = 1e30;
  Vec3 near{0, 0, 0};
  for (int32_t i = 0; i < body.points; i++) {
    const double d = length(sub(body.at[size_t(i)], from));
    if (d < nearest) {
      nearest = d;
      near = body.at[size_t(i)];
    }
  }
  if (nearest > b.reach) return false;
  if (!b.blast) {
    at = near;
    impulse = mul(Vec3{b.dir[0], b.dir[1], b.dir[2]}, b.speed);
    return true;
  }
  const Vec3 centre = rg::centre_of(body);
  Vec3 way = sub(centre, from);
  const double l = length(way);
  way = l > 1e-6 ? mul(way, 1 / l) : Vec3{0, 1, 0};
  way = ge::detail::normalized(add(way, Vec3{0, kBlastLift, 0}));
  const double share = 1 - std::min(1.0, nearest / b.reach);
  at = near;
  impulse = mul(way, b.speed * share);
  return true;
}

// The blows in (after, until] on `body`. A load of pellets comes as many blows at once: together
// they give no more than the hardest of them alone would, shared by the size of each.
void blows_on(rg::Body& body, std::span<const LimpBlow> blows, double after, double until) {
  struct Push {
    Vec3 at, impulse;
  };
  std::array<Push, 32> pushes{};
  size_t n = 0;
  double total = 0, hardest = 0;
  for (const LimpBlow& b : blows) {
    if (b.t <= after || b.t > until || n == pushes.size()) continue;
    Push p;
    if (!push_of(b, body, p.at, p.impulse)) continue;
    pushes[n++] = p;
    const double s = length(p.impulse);
    total += s;
    hardest = std::max(hardest, b.blast ? s : b.speed);
  }
  const double share = total > hardest && total > 0 ? hardest / total : 1;
  for (size_t i = 0; i < n; i++) rg::strike(body, pushes[i].at, mul(pushes[i].impulse, share));
}

void drop(Ragdolls& r, size_t i) {
  const Ragdoll& b = r.bodies[i];
  auto it = r.used.find(b.model);
  if (it != r.used.end()) it->second &= ~(1u << b.slot);
  r.bodies.erase(r.bodies.begin() + std::ptrdiff_t(i));
}

std::string stem(std::string_view name) {
  std::string s;
  for (char c : name) s.push_back(char(std::tolower(static_cast<unsigned char>(c))));
  while (!s.empty() && std::isdigit(static_cast<unsigned char>(s.back())) != 0) s.pop_back();
  return s;
}

}  // namespace

LimpBlow round_blow(effects::BloodBy by, int count, const double at[3], const double dir[3],
                double t) {
  LimpBlow b;
  for (int k = 0; k < 3; k++) {
    b.at[k] = at[k];
    b.dir[k] = dir[k];
  }
  b.t = t;
  b.reach = kRoundReachM;
  using By = effects::BloodBy;
  switch (by) {
    case By::pellet:
      b.speed = std::min(3.0, 0.5 * std::max(count, 1));
      break;
    case By::nail:
      b.speed = 1.0;
      break;
    case By::blade:
      b.speed = 1.2;
      break;
    case By::arc:
      b.speed = 0.4;
      break;
    case By::blast:
      b.speed = 3.0;
      break;
    case By::drip:
      b.speed = 0;
      break;
    case By::any:
      b.speed = 1.2;
      break;
  }
  return b;
}

LimpBlow blast_blow(const double at[3], double t) {
  LimpBlow b;
  for (int k = 0; k < 3; k++) b.at[k] = at[k];
  b.t = t;
  b.blast = true;
  b.speed = kBlastSpeed;
  b.reach = kBlastReachM;
  return b;
}

const rg::Shape* ragdoll_shape_of(std::string_view path) {
  struct Row {
    std::string_view path;
    const rg::Shape& (*shape)();
  };
  static constexpr Row kRows[] = {
      {"progs/player.mdl", rg::biped},  {"progs/soldier.mdl", rg::biped},
      {"progs/enforcer.mdl", rg::biped}, {"progs/knight.mdl", rg::biped},
      {"progs/hknight.mdl", rg::biped}, {"progs/ogre.mdl", rg::biped},
      {"progs/shambler.mdl", rg::biped}, {"progs/demon.mdl", rg::biped},
      {"progs/dog.mdl", rg::quadruped},  {"progs/fish.mdl", rg::chain},
      {"progs/wizard.mdl", rg::lump},    {"progs/shalrath.mdl", rg::lump},
      {"progs/tarbaby.mdl", rg::lump},
  };
  for (const Row& row : kRows)
    if (row.path == path) return &row.shape();
  return nullptr;
}

std::vector<uint8_t> death_steps(std::span<const std::string> names) {
  std::vector<uint8_t> out(names.size(), 0);
  std::string last;
  uint8_t step = 0;
  for (size_t i = 0; i < names.size(); i++) {
    if (models::frame_kind(names[i]) != models::FrameKind::death) {
      step = 0;
      last.clear();
      continue;
    }
    const std::string s = stem(names[i]);
    step = s == last && step < 255 ? uint8_t(step + 1) : uint8_t(1);
    last = s;
    out[i] = step;
  }
  return out;
}

void begin_ragdolls(Ragdolls& r, double t) {
  r.frame++;
  r.dt = t - r.t;
  r.t = t;
  for (size_t i = r.bodies.size(); i-- > 0;)
    if (r.bodies[i].seen + 1 < r.frame) drop(r, i);
}

bool ragdoll_falling(const Ragdolls& r, int entity) {
  return std::any_of(r.bodies.begin(), r.bodies.end(),
                     [entity](const Ragdoll& b) { return b.entity == entity; });
}

void clear_ragdolls(Ragdolls& r) {
  r.bodies.clear();
  r.used.clear();
}

bool ragdoll_pose(ge::gpu::Device* device, const gr::Morph* morph, Ragdolls& r,
                  const RagdollWorld& world, const RagdollIn& in, double t, gr::MorphPose& pose) {
  if (in.shape == nullptr || in.mesh == nullptr || in.pose == nullptr || world.hull == nullptr)
    return false;
  const uint32_t n = in.mesh->vertex_count();
  if (n == 0 || in.mesh->positions.size() < size_t(in.spare) + kRagdollFrames) return false;
  auto found = std::find_if(r.bodies.begin(), r.bodies.end(),
                            [&in](const Ragdoll& b) { return b.entity == in.entity; });
  if (found != r.bodies.end() &&
      (found->modelindex != in.modelindex || found->model != in.model || in.step == 0)) {
    drop(r, size_t(found - r.bodies.begin()));  // gibbed, respawned or another skin
    found = r.bodies.end();
  }
  if (found == r.bodies.end()) {
    if (in.step < 1 || in.step > 2) return false;  // seen first well into its death
    uint32_t& used = r.used[in.model];
    uint32_t slot = 0;
    while (slot < kRagdollBodies && (used & (1u << slot)) != 0) slot++;
    if (slot == kRagdollBodies) return false;
    const gr::MorphPose& p = *in.pose;
    if (std::max(p.frame_a, p.frame_b) >= in.spare) return false;
    // The mesh as it stands this frame, in the world.
    const std::vector<float>& fa = in.mesh->positions[p.frame_a];
    const std::vector<float>& fb = in.mesh->positions[p.frame_b];
    const ge::core::Quat q{p.rotation[0], p.rotation[1], p.rotation[2], p.rotation[3]};
    const Vec3 origin{p.position[0], p.position[1], p.position[2]};
    r.verts.resize(n);
    for (uint32_t v = 0; v < n; v++) {
      const size_t k = size_t(v) * 3;
      const double f = p.blend;
      const Vec3 local{(fa[k] + (fb[k] - fa[k]) * f) * p.scale,
                       (fa[k + 1] + (fb[k + 1] - fa[k + 1]) * f) * p.scale,
                       (fa[k + 2] + (fb[k + 2] - fa[k + 2]) * f) * p.scale};
      r.verts[v] = add(origin, ge::core::rotate(q, local));
    }
    rg::Frame frame;
    frame.origin = origin;
    frame.up = ge::core::rotate(q, Vec3{0, 1, 0});
    frame.forward = ge::core::rotate(q, Vec3{1, 0, 0});  // the file's +x, the way it faces
    const rg::Fit fit = rg::fit_shape(*in.shape, r.verts, frame);
    // Its own way at death, from where it was drawn a frame ago.
    Vec3 velocity{0, 0, 0};
    if (in.last != nullptr && r.dt > 1e-4 && r.dt < 0.25) {
      velocity = mul(Vec3{p.position[0] - in.last->position[0],
                          p.position[1] - in.last->position[1],
                          p.position[2] - in.last->position[2]},
                     1 / r.dt);
      const double s = length(velocity);
      if (s > kMaxSpeed) velocity = mul(velocity, kMaxSpeed / s);
    }
    rg::Settings settings;
    settings.gravity = {0, -world.gravity_m, 0};
    Ragdoll b;
    b.entity = in.entity;
    b.modelindex = in.modelindex;
    b.model = in.model;
    b.slot = slot;
    b.body = rg::make_body(*in.shape, fit, velocity, settings);
    for (int32_t i = 0; i < b.body.points; i++)
      b.body.radius[size_t(i)] = std::max(b.body.radius[size_t(i)], kMinRadiusM);
    b.skin = rg::bind_skin(b.body, r.verts, {});
    b.normal_sign = winding_sign(r.verts, in.mesh->indices, r.normals);
    for (int k = 0; k < 3; k++) b.place[k] = p.position[k];
    // Nothing of the map under its feet: it stood on something that moves; it lies at that height.
    double feet = 1e30;
    for (const Vec3& v : r.verts) feet = std::min(feet, v.y);
    const Vec3 below{origin.x, feet - 0.05, origin.z};
    b.ground_y = feet;
    b.ground = !sweep_hull(world.hull, origin, add(below, Vec3{0, -0.3, 0}), 0).hit;
    b.born_t = t;
    b.blows_t = t;
    blows_on(b.body, world.blows, t - kBornBlowsS, t);
    used |= 1u << slot;
    r.bodies.push_back(std::move(b));
    found = r.bodies.end() - 1;
  }
  Ragdoll& b = *found;
  b.seen = r.frame;
  // The blows since the last frame, then the steps up to now.
  blows_on(b.body, world.blows, b.blows_t, t);
  b.blows_t = std::max(b.blows_t, t);
  Sweep ways{world.hull, b.ground, b.ground_y};
  const rg::World hull_world{sweep, &ways};
  const int64_t due = int64_t(std::floor((t - b.born_t) / b.body.s.dt_s));
  int64_t ran = 0;
  while (b.steps < due && ran < kMaxStepsAFrame) {
    if (b.body.asleep) {
      b.steps = due;
      break;
    }
    rg::step_body(b.body, hull_world);
    b.steps++;
    ran++;
    b.written = 0;
  }
  if (b.steps < due) b.steps = due;  // behind: the time is let go
  // Its pose into a spare frame, unless both already hold it.
  if (b.written < 2) {
    b.flip ^= 1u;
    b.written++;
    r.verts.resize(n);
    rg::pose_skin(b.body, b.skin, r.verts, {});
    normals_of(r.verts, in.mesh->indices, b.normal_sign, r.normals);
    r.packed.resize(size_t(n) * 4);
    std::vector<float>& cpu = in.mesh->positions[in.spare + b.slot * 2 + b.flip];
    for (uint32_t v = 0; v < n; v++) {
      const float at[3] = {float(r.verts[v].x - b.place[0]), float(r.verts[v].y - b.place[1]),
                           float(r.verts[v].z - b.place[2])};
      const float nr[3] = {float(r.normals[v].x), float(r.normals[v].y), float(r.normals[v].z)};
      gr::pack_morph_vertex(at, nr, &r.packed[size_t(v) * 4]);
      for (int k = 0; k < 3; k++) cpu[size_t(v) * 3 + size_t(k)] = at[k];
    }
    if (device != nullptr && morph != nullptr && morph->vertices) {
      const uint64_t frame = in.spare + b.slot * 2 + b.flip;
      device->queue.WriteBuffer(morph->vertices, (in.base + frame * n) * 16, r.packed.data(),
                                size_t(n) * 16);
    }
  }
  pose = gr::MorphPose{};
  for (int k = 0; k < 3; k++) pose.position[k] = b.place[k];
  pose.frame_a = pose.frame_b = in.spare + b.slot * 2 + b.flip;
  return true;
}

}  // namespace shooters_edge::client
