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
#include "brush/trace.hpp"
#include "detail/vec.hpp"
#include "shooter/brush_contents.hpp"
#include "shooters_edge/app/corpse_burst.hpp"
#include "shooters_edge/app/figure_frames.hpp"
#include "shooters_edge/client/ragdoll_gore.hpp"
#include "shooters_edge/client/ragdoll_rigs.hpp"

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
constexpr double kBurstBlowS = 0.5;    // a blow this recent burst a body its server gibbed
constexpr double kBlastLift = 0.5;     // the push's share turned upward (the floor throws it up)
constexpr double kBornBlowsS = 0.5;    // a body just dead takes the blows of this long before
constexpr double kWayWindowS = 0.15;   // s: a figure's way is measured over this, or longer
constexpr double kMaxSpeed = 8.0;      // m/s: the most a figure's own way lends its body
constexpr double kMoverReachM = 0.15;  // a mover's top this near the feet carries the figure
constexpr double kMoverSlackM = 0.3;   // and the feet this far past its edge in the plan
constexpr double kDropReachM = 100.0;  // how far down a body that died in the air looks for the map
// A body is dense and soft: it lands dead, without a bounce, and its flesh soaks up the fall. From
// the moment it lies on the ground (touching it, and no part higher than kLyingHigh of its height
// above it) the body as a whole slides on only while ground friction
// (kGripG of gravity) has not yet eaten the speed it came down with, so a fast fall slides a little
// and a slow one stops where it lands. It rests once no point is faster than kRestSpeed for
// kRestS, and at the latest kRestLatestS after it landed. The motion of its parts against each
// other the engine's body damps itself (ragdoll::Settings::tissue_per_s).
constexpr double kGripG = 0.8;
constexpr double kLyingHigh =
    0.5;  // lying: no point higher above the ground than this share of its height
constexpr double kRestSpeed = 0.15;  // m/s
constexpr double kRestS = 0.1;
constexpr double kRestLatestS = 1.0;
constexpr double kGroundUp = 0.5;  // a surface whose normal is at least this far up holds a body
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
  ge::brush::BrushTracer* brushes = nullptr;
  uint32_t mask = 0;  // the brushes' contents that stop it
  bool ground = false;
  double ground_y = 0;
};

// A line through the map, in map units: where it stops, the plane it met (facing the start) and
// whether it began inside a solid. The point hull and the brushes answer alike.
struct MapLine {
  bool start_solid = true;
  float fraction = 1;
  sh::Vec3f end{};
  sh::Vec3f normal{};
};

MapLine map_line(const sh::Hull* hull, ge::brush::BrushTracer* brushes, uint32_t mask,
                 const sh::Vec3f& a, const sh::Vec3f& b) {
  MapLine m;
  if (hull != nullptr) {
    const sh::HullTrace tr = sh::trace_hull(*hull, a, b);
    m.start_solid = tr.startsolid || tr.allsolid;
    m.fraction = tr.fraction;
    m.end = tr.endpos;
    m.normal = tr.plane.normal;
  } else if (brushes != nullptr) {
    const float from[3] = {a.x, a.y, a.z}, to[3] = {b.x, b.y, b.z}, zero[3] = {0, 0, 0};
    const ge::brush::Trace tr = brushes->trace(from, to, zero, zero, int(mask));
    m.start_solid = tr.start_solid || tr.all_solid;
    m.fraction = tr.fraction;
    m.end = {tr.end[0], tr.end[1], tr.end[2]};
    m.normal = {tr.plane.n[0], tr.plane.n[1], tr.plane.n[2]};
  }
  return m;
}

rg::Contact sweep_map(const Sweep& w, const Vec3& from, const Vec3& to, double radius) {
  rg::Contact c;
  const Vec3 d = sub(to, from);
  const double len = length(d);
  const Vec3 way = len > 1e-9 ? mul(d, 1 / len) : Vec3{0, -1, 0};
  const Vec3 end = add(to, mul(way, radius));
  MapLine tr = map_line(w.hull, w.brushes, w.mask, to_map(from), to_map(end));
  if (tr.start_solid) {
    // On or into a surface (a foot on the floor it stood on, a limb sunk into it): from above, so
    // it comes out on top.
    const Vec3 above = add(from, Vec3{0, radius + kLiftOutM, 0});
    tr = map_line(w.hull, w.brushes, w.mask, to_map(above), to_map(end));
  }
  if (tr.start_solid || tr.fraction >= 1) {
    // Nothing in its way, but a ball sliding along a floor moves across it, not into it: what lies
    // within its radius straight below is touched all the same (the floor that holds it and drags
    // on it).
    tr = map_line(w.hull, w.brushes, w.mask, to_map(to), to_map(add(to, Vec3{0, -radius, 0})));
    if (tr.start_solid || tr.fraction >= 1) return {};
  }
  const Vec3 n = ge::detail::normalized(to_world(tr.normal));
  c.hit = true;
  c.normal = n;
  // `to` put back out of the plane by the radius: straight out along its normal, so the surface
  // stops the ball's way into it and adds nothing along it.
  const double off = dot(n, sub(to, to_world(tr.end)));
  c.at = add(to, mul(n, std::max(0.0, radius - off)));
  return c;
}

rg::Contact sweep(void* ctx, const Vec3& from, const Vec3& to, double radius) {
  const auto* w = static_cast<const Sweep*>(ctx);
  rg::Contact c = sweep_map(*w, from, to, radius);
  if (!w->ground) return c;
  const double floor = w->ground_y + radius;
  if (to.y >= floor || from.y < floor - radius) return c;  // above it, or already under it
  // Where the way down crosses the ground, unless the map stopped it first.
  const double share =
      from.y - to.y > 1e-9 ? std::clamp((from.y - floor) / (from.y - to.y), 0.0, 1.0) : 0.0;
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
// they give no more than the hardest of them alone would, shared by the size of each. What reached
// it: how many, their damage all told (a blast's by how near its heart the body lay) and the
// hardest one's way (a round's) or heart (a blast's).
struct BlowsOn {
  size_t n = 0;
  double damage = 0;
  const LimpBlow* hardest = nullptr;
};
BlowsOn blows_on(rg::Body& body, std::span<const LimpBlow> blows, double after, double until) {
  struct Push {
    Vec3 at, impulse;
  };
  std::array<Push, 32> pushes{};
  BlowsOn on;
  double total = 0, hardest = 0, worst = -1;
  for (const LimpBlow& b : blows) {
    if (b.t <= after || b.t > until || on.n == pushes.size()) continue;
    Push p;
    if (!push_of(b, body, p.at, p.impulse)) continue;
    pushes[on.n++] = p;
    const double s = length(p.impulse);
    total += s;
    hardest = std::max(hardest, b.blast ? s : b.speed);
    const double d =
        b.blast ? effects::blast_damage_at(length(sub(p.at, Vec3{b.at[0], b.at[1], b.at[2]})))
                : b.damage;
    on.damage += std::max(0.0, d);
    if (d > worst) {
      worst = d;
      on.hardest = &b;
    }
  }
  const double share = total > hardest && total > 0 ? hardest / total : 1;
  for (size_t i = 0; i < on.n; i++) rg::strike(body, pushes[i].at, mul(pushes[i].impulse, share));
  return on;
}

void drop(Ragdolls& r, size_t i) {
  const Ragdoll& b = r.bodies[i];
  auto it = r.used.find(b.model);
  if (it != r.used.end()) it->second &= ~(1u << b.slot);
  if (b.cap_slot != ~0u) r.caps_used &= ~(1u << b.cap_slot);
  r.bodies.erase(r.bodies.begin() + std::ptrdiff_t(i));
}

// The body a corpse new this frame takes over: one of the same model whose entity stood just where
// the corpse stands, and has left it (the player respawned) or is not drawn yet this frame (it
// will be drawn alive). The corpse a game leaves on a respawn is a new entity with the dead
// player's model and last death frame at the dead player's place; without this it would stand
// up in that frame again.
std::vector<Ragdoll>::iterator handed_over(Ragdolls& r, const RagdollIn& in) {
  constexpr double kSameSpotM = 0.25;
  const auto best = std::find_if(r.bodies.begin(), r.bodies.end(), [&](const Ragdoll& b) {
    // The same figure: its model, or another of the same shape (the player drawn with the weapon
    // he holds, his corpse without it). It keeps drawing in its own model's spare frames.
    if (b.burst || b.gore || b.shape != in.shape) return false;
    if (b.left_t < 0 && b.seen >= r.frame) return false;  // its own entity, drawn dead this frame
    const double d[3] = {b.entity_at[0] - in.pose->position[0],
                         b.entity_at[1] - in.pose->position[1],
                         b.entity_at[2] - in.pose->position[2]};
    return d[0] * d[0] + d[1] * d[1] + d[2] * d[2] <= kSameSpotM * kSameSpotM;
  });
  if (best == r.bodies.end()) return best;
  best->entity = in.entity;
  best->left_t = -1;
  return best;
}

std::string stem(std::string_view name) {
  std::string s;
  for (char c : name) s.push_back(char(std::tolower(static_cast<unsigned char>(c))));
  while (!s.empty() && std::isdigit(static_cast<unsigned char>(s.back())) != 0) s.pop_back();
  return s;
}

// The number a frame's name ends with (death7: 7, death136: 136); -1 when none.
int64_t frame_number(std::string_view name) {
  size_t i = name.size();
  while (i > 0 && std::isdigit(static_cast<unsigned char>(name[i - 1])) != 0) i--;
  if (i == name.size() || name.size() - i > 9) return -1;
  int64_t n = 0;
  for (size_t k = i; k < name.size(); k++) n = n * 10 + (name[k] - '0');
  return n;
}

// A figure's way, kept while it is drawn: the speed from where it stood kWayWindowS ago (a gap
// in the drawing, a warp: from here again), capped at kMaxSpeed.
void track_way(Ragdolls& r, int entity, const double at[3], double t) {
  auto [it, fresh] = r.ways.try_emplace(entity);
  FigureWay& w = it->second;
  const double since = t - w.t;
  if (fresh || w.seen + 1 < r.frame || since < 0 || since > 4 * kWayWindowS) {
    for (int k = 0; k < 3; k++) w.at[k] = at[k];
    w.t = t;
    w.velocity = {0, 0, 0};
  } else if (since >= kWayWindowS) {
    Vec3 v{(at[0] - w.at[0]) / since, (at[1] - w.at[1]) / since, (at[2] - w.at[2]) / since};
    const double s = length(v);
    if (s > kMaxSpeed) v = mul(v, kMaxSpeed / s);
    w.velocity = v;
    for (int k = 0; k < 3; k++) w.at[k] = at[k];
    w.t = t;
  }
  w.seen = r.frame;
}

// What a body starts from: the figure's mesh as it stands on the frame its death began (world
// m), the way it faces and its speed.
struct BodyStart {
  const rg::Shape* shape = nullptr;
  const rg::Rig* rig = nullptr;  // its bones from its frames (`shape` the rig's), or null
  std::span<const Vec3> verts;
  std::span<const uint32_t> tris;
  Vec3 origin, up, forward;
  Vec3 velocity;  // m/s
  // The blows of the last moments before its death still push it; not when `velocity` is the
  // game's own, which holds them already.
  bool born_blows = true;
};

// The one of `movers` a figure whose feet are at `feet` (world m) over (`x`, `z`) stands on: its
// top within a few centimetres of the feet and the point inside its plan; null: none.
const LimpMover* on_mover(std::span<const LimpMover> movers, double x, double feet, double z) {
  for (const LimpMover& m : movers)
    if (x >= m.lo[0] - kMoverSlackM && x <= m.hi[0] + kMoverSlackM && z >= m.lo[2] - kMoverSlackM &&
        z <= m.hi[2] + kMoverSlackM && std::abs(m.hi[1] - feet) <= kMoverReachM)
      return &m;
  return nullptr;
}

// A body that died on a mover carried by the move it made since the last step: every point and
// its last place shifted alike (its own motion kept), its ground with them, the body woken. A
// mover gone from the frame (out of view) leaves it where it was.
void ride_mover(Ragdoll& b, std::span<const LimpMover> movers) {
  if (b.mover == 0) return;
  for (const LimpMover& m : movers) {
    if (m.entity != b.mover) continue;
    const Vec3 d{m.lo[0] - b.mover_at[0], m.lo[1] - b.mover_at[1], m.lo[2] - b.mover_at[2]};
    for (int k = 0; k < 3; k++) b.mover_at[k] = m.lo[k];
    if (std::abs(d.x) + std::abs(d.y) + std::abs(d.z) < 1e-6) return;
    rg::Body& body = b.body;
    for (int32_t i = 0; i < body.points; i++) {
      body.at[size_t(i)] = add(body.at[size_t(i)], d);
      body.last[size_t(i)] = add(body.last[size_t(i)], d);
    }
    b.ground_y += d.y;
    b.written = 0;
    return;
  }
}

Ragdoll start_body(const RagdollWorld& world, const BodyStart& s, double t,
                   std::vector<Vec3>& scratch) {
  rg::Frame frame;
  frame.origin = s.origin;
  frame.up = s.up;
  frame.forward = s.forward;
  rg::Settings settings;
  settings.gravity = {0, -world.gravity_m, 0};
  Ragdoll b;
  b.shape = s.shape;
  b.body = figure_body(*s.shape, s.rig, s.verts, s.tris, frame, s.velocity, settings, kMinRadiusM,
                       b.skin);
  b.normal_sign = winding_sign(s.verts, s.tris, scratch);
  b.place[0] = s.origin.x;
  b.place[1] = s.origin.y;
  b.place[2] = s.origin.z;
  // It lies on a level ground at its feet's height when it stood on one of the moving brushes (a
  // lift, a door: the map holds none of them), or when the map shows nothing under it at all (it
  // died with its feet in the floor, where a sweep starts inside it). With nothing of the map under
  // its feet but the map further down, it died in the air (a scrag shot down, a player killed
  // mid-jump) and falls: taken for a lift whenever the map was not right under its feet, a dead
  // scrag hung where it died.
  double feet = 1e30;
  for (const Vec3& v : s.verts) feet = std::min(feet, v.y);
  b.ground_y = feet;
  const Sweep map_only{world.hull, world.brushes, world.brush_mask, false, 0};
  const bool near = sweep_map(map_only, s.origin, Vec3{s.origin.x, feet - 0.35, s.origin.z}, 0).hit;
  const bool further =
      sweep_map(map_only, s.origin, Vec3{s.origin.x, feet - kDropReachM, s.origin.z}, 0).hit;
  const LimpMover* under = on_mover(world.movers, s.origin.x, feet, s.origin.z);
  b.ground = under != nullptr || (!near && !further);
  if (under != nullptr && under->entity != 0) {
    b.mover = under->entity;
    for (int k = 0; k < 3; k++) b.mover_at[k] = under->lo[k];
  }
  b.born_t = t;
  b.blows_t = t;
  if (s.born_blows) (void)blows_on(b.body, world.blows, t - kBornBlowsS, t);
  return b;
}

}  // namespace

size_t ragdoll_own_points(const Ragdoll& b, std::array<int32_t, rg::kMaxPoints>& own) {
  size_t n = 0;
  for (int32_t i = 0; i < b.body.points; i++)
    if (b.own_points == 0 || (b.own_points >> i & 1u) != 0) own[n++] = i;
  return n;
}

namespace {

// After a step: a body that has touched ground soaks up its fall and comes to rest (the constants
// above).
void settle(Ragdoll& b) {
  rg::Body& body = b.body;
  const double dt = body.s.dt_s;
  if (body.points <= 0) return;
  std::array<int32_t, rg::kMaxPoints> own{};
  const auto n = int32_t(ragdoll_own_points(b, own));
  bool down = false;
  double ground = 0, top = 0;
  for (int32_t j = 0; j < n; j++) {
    const auto k = size_t(own[size_t(j)]);
    top = j == 0 ? body.at[k].y : std::max(top, body.at[k].y);
    if (body.touch_n[k].y < kGroundUp) continue;
    ground = down ? std::min(ground, body.touch_at[k].y) : body.touch_at[k].y;
    down = true;
  }
  // A piece lies once it touches the ground: it is too small a part of the body's height to stand.
  const bool lying = down && (b.gore || top - ground < kLyingHigh * body.height);
  if (!lying && b.ground_s == 0) return;  // still standing or falling: the body has not landed
  b.ground_s += dt;
  Vec3 mean{0, 0, 0};
  for (int32_t j = 0; j < n; j++) {
    const auto k = size_t(own[size_t(j)]);
    mean = add(mean, sub(body.at[k], body.last[k]));
  }
  mean = mul(mean, 1.0 / n);
  // The whole body's slide along the ground loses kGripG of gravity's speed a second while it lies.
  Vec3 slide = mean;
  if (down) {
    const Vec3 flat{mean.x, 0, mean.z};
    const double way = length(flat);
    const double lose = kGripG * -body.s.gravity.y * dt * dt;
    const Vec3 kept = way > lose ? mul(flat, (way - lose) / way) : Vec3{0, 0, 0};
    slide = Vec3{kept.x, mean.y, kept.z};
  }
  double fastest = 0;
  for (int32_t j = 0; j < n; j++) {
    const auto k = size_t(own[size_t(j)]);
    const Vec3 v = add(slide, sub(sub(body.at[k], body.last[k]), mean));
    body.last[k] = sub(body.at[k], v);
    fastest = std::max(fastest, length(v) / dt);
  }
  b.rest_s = fastest < kRestSpeed ? b.rest_s + dt : 0;
  if (b.rest_s >= kRestS || b.ground_s >= kRestLatestS) {
    body.asleep = true;
    for (int32_t i = 0; i < body.points; i++) body.last[size_t(i)] = body.at[size_t(i)];
  }
}

// The blows since the last frame, then the steps up to `t`. The damage they did is taken toward
// its burst (v_ragdoll_gibs); the blow that bursts it is kept in `blew`.
void run_body(Ragdoll& b, const RagdollWorld& world, double t, BlowsOn* blew = nullptr) {
  const BlowsOn on = blows_on(b.body, world.blows, b.blows_t, t);
  if (on.n > 0) {
    b.ground_s = b.rest_s = 0;  // moving again
    b.taken += on.damage;
    if (on.hardest != nullptr) {
      b.last_blow = *on.hardest;
      b.last_damage = on.damage;
      b.last_t = t;
    }
    if (blew != nullptr) *blew = on;
  }
  b.blows_t = std::max(b.blows_t, t);
  ride_mover(b, world.movers);
  Sweep ways{world.hull, world.brushes, world.brush_mask, b.ground, b.ground_y};
  const rg::World hull_world{sweep, &ways};
  const int64_t due = int64_t(std::floor((t - b.born_t) / b.body.s.dt_s));
  int64_t ran = 0;
  while (b.steps < due && ran < kMaxStepsAFrame) {
    if (b.body.asleep) {
      b.steps = due;
      break;
    }
    rg::step_body(b.body, hull_world);
    settle(b);
    b.steps++;
    ran++;
    b.written = 0;
  }
  if (b.steps < due) b.steps = due;  // behind: the time is let go
}

// A body new at `t` from the figure `in` as it stands this frame, in a free spare-frame slot of
// its model; the end when none is free. `born_blows`: the blows of the last moments push it.
std::vector<Ragdoll>::iterator new_body(Ragdolls& r, const RagdollWorld& world, const RagdollIn& in,
                                        double t, bool born_blows) {
  const uint32_t n = in.mesh->vertex_count();
  uint32_t& used = r.used[in.model];
  uint32_t slot = 0;
  while (slot < kRagdollBodies && (used & (1u << slot)) != 0) slot++;
  if (slot == kRagdollBodies) return r.bodies.end();
  const gr::MorphPose& p = *in.pose;
  if (std::max(p.frame_a, p.frame_b) >= in.spare) return r.bodies.end();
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
  const auto tracked = r.ways.find(in.entity);
  const Vec3 velocity = tracked == r.ways.end() ? Vec3{0, 0, 0} : tracked->second.velocity;
  const BodyStart start{in.shape,
                        in.rig,
                        r.verts,
                        in.mesh->indices,
                        origin,
                        ge::core::rotate(q, Vec3{0, 1, 0}),
                        ge::core::rotate(q, Vec3{1, 0, 0}),  // the file's +x, the way it faces
                        velocity,
                        born_blows};
  Ragdoll b = start_body(world, start, t, r.normals);
  b.entity = in.entity;
  b.modelindex = in.modelindex;
  b.model = in.model;
  b.shape = in.shape;
  b.mesh = in.mesh;
  b.spare = in.spare;
  b.base = in.base;
  b.slot = slot;
  used |= 1u << slot;
  r.bodies.push_back(std::move(b));
  return r.bodies.end() - 1;
}

// `b` burst by the blows `blew` at `t`: noted for the effects (Ragdolls::bursts).
void note_burst(Ragdolls& r, Ragdoll& b, const BlowsOn& blew, double t) {
  b.burst = true;
  RagdollBurst out;
  out.serial = ++r.burst_serial;
  out.entity = b.entity;
  out.modelindex = b.modelindex;
  out.t = t;
  out.damage = blew.damage;
  const LimpBlow& h = *blew.hardest;
  out.blast = h.blast;
  for (int k = 0; k < 3; k++) {
    out.dir[k] = h.dir[k];
    out.centre[k] = h.at[k];
  }
  const rg::Body& body = b.body;
  const double dt = body.s.dt_s > 0 ? body.s.dt_s : 1.0 / 120;
  for (int32_t i = 0; i < body.points; i++) {
    const Vec3& p = body.at[size_t(i)];
    const Vec3 v = mul(sub(p, body.last[size_t(i)]), 1 / dt);
    out.at.insert(out.at.end(), {p.x, p.y, p.z});
    out.vel.insert(out.vel.end(), {v.x, v.y, v.z});
  }
  r.bursts.push_back(std::move(out));
}

// Its pose into a spare frame (and its caps', torn), unless both already hold it.
void write_frame(ge::gpu::Device* device, const gr::Morph* morph, Ragdolls& r, Ragdoll& b) {
  if (b.written >= 2) return;
  b.flip ^= 1u;
  b.written++;
  const uint32_t bn = b.mesh->vertex_count();
  r.verts.resize(bn);
  rg::pose_skin(b.body, b.skin, r.verts, {});
  normals_of(r.verts, b.mesh->indices, b.normal_sign, r.normals);
  r.packed.resize(size_t(bn) * 4);
  std::vector<float>& cpu = b.mesh->positions[b.spare + b.slot * 2 + b.flip];
  for (uint32_t v = 0; v < bn; v++) {
    const float at[3] = {float(r.verts[v].x - b.place[0]), float(r.verts[v].y - b.place[1]),
                         float(r.verts[v].z - b.place[2])};
    const float nr[3] = {float(r.normals[v].x), float(r.normals[v].y), float(r.normals[v].z)};
    gr::pack_morph_vertex(at, nr, &r.packed[size_t(v) * 4]);
    for (int k = 0; k < 3; k++) cpu[size_t(v) * 3 + size_t(k)] = at[k];
  }
  if (device != nullptr && morph != nullptr && morph->vertices) {
    const uint64_t frame = b.spare + b.slot * 2 + b.flip;
    device->queue.WriteBuffer(morph->vertices, (b.base + frame * bn) * 16, r.packed.data(),
                              size_t(bn) * 16);
  }
  if (b.gore) write_caps(device, morph, r, b, b.flip);
}

// `r.bodies[i]` burst by `blew` at `t`: torn from its own model (r_gore), else noted for the
// effects to throw the game's pieces.
void burst_or_tear(Ragdolls& r, size_t i, const RagdollWorld& world, const BlowsOn& blew,
                   double t) {
  // The blow copied first: it may be the body's own (its last), and tearing moves the bodies.
  const LimpBlow hardest = *blew.hardest;
  BlowsOn kept = blew;
  kept.hardest = &hardest;
  const bool torn = world.gore && tear_ragdoll(r, i, hardest, blew.damage, t);
  note_burst(r, r.bodies[i], kept, t);
  r.bursts.back().gore = torn;
}

}  // namespace

void mark_slug_blows(std::span<LimpBlow> blows, std::span<const SlugLine> slugs) {
  for (LimpBlow& b : blows) {
    if (b.blast || b.beam) continue;
    const Vec3 at{b.at[0], b.at[1], b.at[2]};
    for (const SlugLine& g : slugs) {
      if (std::abs(g.t - b.t) > kSlugSameS) continue;
      const Vec3 from{g.from[0], g.from[1], g.from[2]};
      const Vec3 way = sub(Vec3{g.to[0], g.to[1], g.to[2]}, from);
      const double len = length(way);
      if (len < 1e-6) continue;
      const Vec3 dir = mul(way, 1 / len);
      const double along = std::clamp(dot(sub(at, from), dir), 0.0, len);
      if (length(sub(at, add(from, mul(dir, along)))) > kSlugReachM) continue;
      b.beam = true;
      b.dir[0] = dir.x, b.dir[1] = dir.y, b.dir[2] = dir.z;
      b.damage = std::max(b.damage, kSlugDamage);
      break;
    }
  }
}

LimpBlow round_blow(effects::BloodBy by, int count, const double at[3], const double dir[3],
                    double t) {
  LimpBlow b;
  for (int k = 0; k < 3; k++) {
    b.at[k] = at[k];
    b.dir[k] = dir[k];
  }
  b.t = t;
  b.reach = kRoundReachM;
  b.damage = effects::blow_damage(by, count);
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
      b.beam = true;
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
  b.damage = effects::kBlastDamage;
  return b;
}

const rg::Shape* ragdoll_shape_of(std::string_view path) {
  struct Row {
    std::string_view path;
    const rg::Shape& (*shape)();
  };
  static constexpr Row kRows[] = {
      {"progs/player.mdl", rg::biped},
      {"progs/vwplayer.mdl", rg::biped},  // a player carrying the weapon he holds
      {"progs/soldier.mdl", rg::biped},
      {"progs/enforcer.mdl", rg::biped},
      {"progs/knight.mdl", rg::biped},
      {"progs/hknight.mdl", rg::biped},
      {"progs/ogre.mdl", rg::biped},
      {"progs/shambler.mdl", rg::biped},
      {"progs/demon.mdl", rg::biped},
      {"progs/dog.mdl", rg::quadruped},
      {"progs/fish.mdl", rg::chain},
      {"progs/wizard.mdl", rg::lump},
      {"progs/shalrath.mdl", rg::lump},
      {"progs/tarbaby.mdl", rg::lump},
      // Quake II's: the players' three, the monsters on two legs, the parasite and the stalker
      // on four, the hovering technician and icarus a lump.
      {"players/male/tris.md2", rg::biped},
      {"players/female/tris.md2", rg::biped},
      {"players/cyborg/tris.md2", rg::biped},
      {"models/monsters/soldier/tris.md2", rg::biped},
      {"models/monsters/infantry/tris.md2", rg::biped},
      {"models/monsters/gunner/tris.md2", rg::biped},
      {"models/monsters/berserk/tris.md2", rg::biped},
      {"models/monsters/gladiatr/tris.md2", rg::biped},
      {"models/monsters/medic/tris.md2", rg::biped},
      {"models/monsters/bitch/tris.md2", rg::biped},
      {"models/monsters/brain/tris.md2", rg::biped},
      {"models/monsters/tank/tris.md2", rg::biped},
      {"models/monsters/mutant/tris.md2", rg::biped},
      {"models/monsters/insane/tris.md2", rg::biped},
      {"models/monsters/gekk/tris.md2", rg::biped},
      {"models/monsters/parasite/tris.md2", rg::quadruped},
      {"models/monsters/stalker/tris.md2", rg::quadruped},
      {"models/monsters/float/tris.md2", rg::lump},
      {"models/monsters/hover/tris.md2", rg::lump},
  };
  for (const Row& row : kRows)
    if (row.path == path) return &row.shape();
  return nullptr;
}

std::vector<uint8_t> death_steps(std::span<const std::string> names) {
  std::vector<uint8_t> out(names.size(), 0);
  std::string last;
  int64_t last_n = -1;
  uint8_t step = 0;
  for (size_t i = 0; i < names.size(); i++) {
    if (models::frame_kind(names[i]) != models::FrameKind::death) {
      step = 0;
      last.clear();
      continue;
    }
    // A run goes on while the stem holds and the number counts up by one: death136 then death201
    // are two deaths (a hundred a death), death9 then death10 one.
    const std::string s = stem(names[i]);
    const int64_t n = frame_number(names[i]);
    const bool next = s == last && (n < 0 || last_n < 0 || n == last_n + 1);
    step = next && step < 255 ? uint8_t(step + 1) : uint8_t(1);
    last = s;
    last_n = n;
    out[i] = step;
  }
  return out;
}

std::vector<uint8_t> death_lengths(std::span<const std::string> names) {
  const std::vector<uint8_t> steps = death_steps(names);
  std::vector<uint8_t> out(steps.size(), 0);
  for (size_t i = steps.size(); i-- > 0;) {
    if (steps[i] == 0) continue;
    // The run's last frame names its length; each frame before it in the run takes it.
    out[i] = i + 1 < steps.size() && steps[i + 1] == steps[i] + 1 ? out[i + 1] : steps[i];
  }
  return out;
}

uint8_t limp_step(double share, uint8_t length) {
  if (length <= 1 || !(share > 0)) return 1;
  const double s = share >= 1 ? 1 : share;
  // Rounded to the nearest step: twice the steps, one more, halved.
  const int twice = static_cast<int>(s * (length - 1) * 2);
  return static_cast<uint8_t>(1 + (twice + 1) / 2);
}

void begin_ragdolls(Ragdolls& r, double t) {
  r.frame++;
  r.dt = t - r.t;
  r.t = t;
  for (size_t i = r.bodies.size(); i-- > 0;) {
    const Ragdoll& b = r.bodies[i];
    const bool left = b.left_t >= 0;
    if (b.gore ? (b.torn_t > t || t - b.torn_t > kGoreKeepS || b.seen + 1 < r.frame)
        : left ? (b.left_t > t || t - b.left_t > kHandOverS)
               : b.seen + 1 < r.frame)
      drop(r, i);
  }
  std::erase_if(r.bursts, [t](const RagdollBurst& b) { return b.t > t || t - b.t > kBurstKeepS; });
  std::erase_if(r.ways, [&r](const auto& w) { return w.second.seen + 1 < r.frame; });
  std::erase_if(r.alive, [&r](const auto& a) { return a.second.frame + 1 < r.frame; });
}

void burst_ragdolls_now(Ragdolls& r, const RagdollWorld& world, double t) {
  // r_gore's gib kills: a body begun where the figure last stood alive, taking the blows of the
  // moment before as the ones that burst it.
  std::vector<int> due(world.burst_now.begin(), world.burst_now.end());
  for (const int entity : world.gore_kills) {
    const auto a = r.alive.find(entity);
    if (!world.gore || a == r.alive.end() || a->second.frame + 1 < r.frame) continue;
    if (std::any_of(r.bodies.begin(), r.bodies.end(),
                    [entity](const Ragdoll& b) { return b.entity == entity; }))
      continue;
    RagdollAlive alive = a->second;
    alive.in.pose = &alive.pose;
    r.alive.erase(a);
    const auto made = new_body(r, world, alive.in, t, false);
    if (made == r.bodies.end()) continue;
    made->blows_t = t - kBurstBlowS;
    made->look = alive.look;
    made->has_look = alive.has_look;
    made->seen = r.frame;
    due.push_back(entity);
  }
  for (const int entity : due) {
    auto found = std::find_if(r.bodies.begin(), r.bodies.end(),
                              [entity](const Ragdoll& b) { return b.entity == entity; });
    if (found == r.bodies.end() || found->burst) continue;
    Ragdoll& b = *found;
    BlowsOn blew;
    run_body(b, world, t, &blew);
    LimpBlow up;  // nothing seen to burst it: a burst's least, straight up
    if (blew.hardest == nullptr && b.last_t >= 0 && t - b.last_t <= kBurstBlowS) {
      blew.hardest = &b.last_blow;
      blew.damage = b.last_damage;
    } else if (blew.hardest == nullptr) {
      up.dir[1] = 1;
      up.t = t;
      up.damage = effects::kCorpseBurstDamage;
      blew.hardest = &up;
      blew.damage = up.damage;
    }
    burst_or_tear(r, size_t(found - r.bodies.begin()), world, blew, t);
  }
}

bool ragdoll_falling(const Ragdolls& r, int entity) {
  return std::any_of(r.bodies.begin(), r.bodies.end(),
                     [entity](const Ragdoll& b) { return b.entity == entity; });
}

bool ragdoll_killed_outright(const Ragdolls& r, int entity, int modelindex) {
  const auto a = r.alive.find(entity);
  return a != r.alive.end() && a->second.frame == r.frame && a->second.in.modelindex != modelindex;
}

void clear_ragdolls(Ragdolls& r) {
  r.bodies.clear();
  r.ways.clear();
  r.used.clear();
  r.bursts.clear();
  r.alive.clear();
  r.caps_used = 0;
}

bool ragdoll_pose(ge::gpu::Device* device, const gr::Morph* morph, Ragdolls& r,
                  const RagdollWorld& world, const RagdollIn& in, double t, gr::MorphPose& pose) {
  if (in.shape == nullptr || in.mesh == nullptr || in.pose == nullptr ||
      (world.hull == nullptr && world.brushes == nullptr))
    return false;
  track_way(r, in.entity, in.pose->position, t);
  const uint32_t n = in.mesh->vertex_count();
  if (n == 0 || in.mesh->positions.size() < size_t(in.spare) + kRagdollFrames) return false;
  auto found = std::find_if(r.bodies.begin(), r.bodies.end(),
                            [&in](const Ragdoll& b) { return b.entity == in.entity; });
  if (found != r.bodies.end() && found->gore && (found->shape != in.shape || in.step == 0)) {
    found->entity = 0;  // torn: its pieces lie on whatever the entity does now
    found = r.bodies.end();
  } else if (found != r.bodies.end() && in.step == 0 && !found->burst) {
    // Alive again: the body waits a moment for the corpse the game leaves where it lay.
    found->entity = 0;
    found->left_t = t;
    found = r.bodies.end();
  } else if (found != r.bodies.end() && (found->shape != in.shape || in.step == 0)) {
    drop(r, size_t(found - r.bodies.begin()));  // gibbed
    found = r.bodies.end();
  }
  if (found == r.bodies.end() && in.step >= 1) found = handed_over(r, in);
  if (found == r.bodies.end() && in.step == 0 && world.gore) {  // alive: kept for a gib kill
    RagdollAlive& a = r.alive[in.entity];
    a.in = in;
    a.pose = *in.pose;
    a.in.pose = &a.pose;
    a.in.drawn = nullptr;
    a.frame = r.frame;
  }
  if (found == r.bodies.end()) {
    // Before its start the death animation plays; seen first well past it, it dies as animated.
    if (in.step < in.start || in.step > in.start + 2) return false;
    found = new_body(r, world, in, t, true);
    if (found == r.bodies.end()) return false;
  }
  Ragdoll& b = *found;
  b.seen = r.frame;
  for (int k = 0; k < 3; k++) b.entity_at[k] = in.pose->position[k];
  if (in.drawn != nullptr) *in.drawn = b.model;  // a corpse handed over draws the body's own
  if (b.burst) {  // gone to pieces: nothing of it drawn until it is dropped
    pose = gr::MorphPose{};
    pose.scale = 0;
    return true;
  }
  BlowsOn blew;
  run_body(b, world, t, &blew);
  if (world.burst_damage > 0 && b.taken >= world.burst_damage && blew.hardest != nullptr) {
    burst_or_tear(r, size_t(found - r.bodies.begin()), world, blew, t);
    pose = gr::MorphPose{};
    pose.scale = 0;
    return true;
  }
  write_frame(device, morph, r, b);
  pose = gr::MorphPose{};
  for (int k = 0; k < 3; k++) pose.position[k] = b.place[k];
  pose.frame_a = pose.frame_b = b.spare + b.slot * 2 + b.flip;
  return true;
}

bool ragdoll_points(Ragdolls& r, const RagdollWorld& world, const LimpPoints& in, double t,
                    std::vector<Vec3>& verts, std::vector<Vec3>& normals) {
  if (in.shape == nullptr || in.verts.empty() ||
      (world.hull == nullptr && world.brushes == nullptr))
    return false;
  const double origin[3] = {in.origin.x, in.origin.y, in.origin.z};
  track_way(r, in.entity, origin, t);
  auto found = std::find_if(r.bodies.begin(), r.bodies.end(),
                            [&in](const Ragdoll& b) { return b.entity == in.entity; });
  if (found != r.bodies.end() &&
      (found->model != in.key || found->skin.verts.size() != in.verts.size() || in.step == 0)) {
    drop(r, size_t(found - r.bodies.begin()));  // gibbed, respawned or another look
    found = r.bodies.end();
  }
  if (found == r.bodies.end()) {
    if (in.step < 1 || in.step > 2) return false;  // seen first well into its death
    const auto whole =
        std::count_if(r.bodies.begin(), r.bodies.end(), [](const Ragdoll& b) { return !b.gore; });
    if (size_t(whole) >= kRagdollBodies) return false;
    Vec3 velocity{0, 0, 0};
    if (in.has_velocity) {
      velocity = in.velocity;
      const double s = length(velocity);
      if (s > kMaxSpeed) velocity = mul(velocity, kMaxSpeed / s);
    } else if (const auto tracked = r.ways.find(in.entity); tracked != r.ways.end()) {
      velocity = tracked->second.velocity;
    }
    const BodyStart start{in.shape, nullptr,    in.verts, in.tris,         in.origin,
                          in.up,    in.forward, velocity, !in.has_velocity};
    Ragdoll b = start_body(world, start, t, r.normals);
    b.entity = in.entity;
    b.model = in.key;
    r.bodies.push_back(std::move(b));
    found = r.bodies.end() - 1;
  }
  Ragdoll& b = *found;
  b.seen = r.frame;
  run_body(b, world, t);
  verts.resize(in.verts.size());
  rg::pose_skin(b.body, b.skin, verts, {});
  normals_of(verts, in.tris, b.normal_sign, normals);
  return true;
}

void ragdoll_normals(std::span<const Vec3> verts, std::span<const uint32_t> tris, float sign,
                     std::vector<Vec3>& normals) {
  normals_of(verts, tris, sign, normals);
}

void step_gore_points(Ragdolls& r, const RagdollWorld& world, double t, size_t most) {
  const auto points_piece = [](const Ragdoll& b) { return b.gore && b.mesh == nullptr; };
  const auto pieces = size_t(std::count_if(r.bodies.begin(), r.bodies.end(), points_piece));
  if (pieces > most) {
    // The oldest go first: the pieces are numbered as they are torn.
    std::vector<uint64_t> numbers;
    for (const Ragdoll& b : r.bodies)
      if (points_piece(b)) numbers.push_back(b.piece);
    std::nth_element(numbers.begin(), numbers.begin() + std::ptrdiff_t(pieces - most),
                     numbers.end());
    const uint64_t keep_from = numbers[pieces - most];
    for (size_t i = r.bodies.size(); i-- > 0;)
      if (points_piece(r.bodies[i]) && r.bodies[i].piece < keep_from) drop(r, i);
  }
  for (Ragdoll& b : r.bodies) {
    if (!b.gore || b.mesh != nullptr || b.gore_ran == r.frame) continue;
    b.gore_ran = r.frame;
    b.seen = r.frame;
    if (world.hull != nullptr || world.brushes != nullptr) run_body(b, world, t);
  }
}

void note_ragdoll_look(Ragdolls& r, int entity, const gr::MorphDraw& look) {
  if (const auto a = r.alive.find(entity); a != r.alive.end() && a->second.frame == r.frame) {
    a->second.look = look;
    a->second.has_look = true;
  }
  for (Ragdoll& b : r.bodies)
    if (b.entity == entity && entity != 0) {
      b.look = look;
      b.has_look = true;
    }
}

void step_gore(ge::gpu::Device* device, const gr::Morph* morph, Ragdolls& r,
               const RagdollWorld& world, double t, std::vector<gr::MorphDraw>& draws) {
  for (Ragdoll& b : r.bodies) {
    if (!b.gore || !b.has_look || b.gore_ran == r.frame) continue;
    b.gore_ran = r.frame;
    b.seen = r.frame;
    if (world.hull != nullptr || world.brushes != nullptr) run_body(b, world, t);
    write_frame(device, morph, r, b);
    // Drawn as the body it was torn from was, in its own frame and about its own place.
    gr::MorphDraw g = b.look;
    g.model = b.model;
    g.now = gr::MorphPose{};
    for (int k = 0; k < 3; k++) g.now.position[k] = b.place[k];
    g.now.frame_a = g.now.frame_b = b.spare + b.slot * 2 + b.flip;
    g.last = b.last_drawn.scale > 0 ? b.last_drawn : g.now;
    b.last_drawn = g.now;
    g.warp = gr::MorphWarp{};
    g.alpha = 1;
    if (draws.size() < gr::kMaxMorphDraws) draws.push_back(g);
    if (b.cap_slot == ~0u || r.cap_model == ~0u || draws.size() >= gr::kMaxMorphDraws) continue;
    gr::MorphDraw cap = g;  // its caps: flesh lit as its skin is
    cap.model = r.cap_model;
    cap.skin = gr::kOwnSkin;
    cap.slot = gr::kNoSlot;
    cap.burn = gr::MorphBurn{};
    cap.blood = gr::MorphBlood{};
    cap.now.frame_a = cap.now.frame_b = b.cap_slot * 2 + b.flip;
    cap.last = cap.now;
    if (g.last.frame_a != g.now.frame_a)
      cap.last.frame_a = cap.last.frame_b = b.cap_slot * 2 + (b.flip ^ 1u);
    for (int k = 0; k < 3; k++) cap.last.position[k] = g.last.position[k];
    draws.push_back(cap);
  }
}

}  // namespace shooters_edge::client
