// See fallen.hpp.
//
// ge:summary The dead's bodies: laid down, handed over, struck, torn apart and stepped in the map
// ge:keywords ragdoll fallen lay_down step_fallen burst_fallen meet_figure hand-over mover
// ge:skill shooter assets
// ge:test tests/shooters_edge_fallen_test.cpp
#include "shooters_edge/client/figures/fallen.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#include "bsp/trace.hpp"
#include "detail/vec.hpp"
#include "shooters_edge/client/figures/ragdoll_sweep.hpp"

namespace shooters_edge::client {

namespace rg = ge::ragdoll;
using ge::core::Quat;
using ge::core::Vec3;
using ge::detail::add;
using ge::detail::dot;
using ge::detail::length;
using ge::detail::mul;
using ge::detail::normalized;
using ge::detail::sub;

namespace {

constexpr double kStepS = 1.0 / 120;
constexpr int64_t kMaxStepsAFrame = 30;  // a slow frame drops time rather than steps
constexpr double kClockAheadS = 5;       // a clock this far on is another moment: all is cleared
constexpr double kBornBlowsS = 0.5;      // a body just dead takes the blows of this long before
constexpr double kBurstBlowS = 0.5;      // a blow this recent burst a body its game gibbed
constexpr double kWayWindowS = 0.15;     // a figure's way is measured over this, or longer
constexpr double kMaxSpeed = 8.0;        // m/s: the most a figure's own way lends its body
constexpr double kMoverReachM = 0.15;    // a mover's top this near the feet carries the figure
constexpr double kMoverSlackM = 0.3;     // and the feet this far past its edge in the plan
constexpr double kDropReachM = 100.0;    // how far down a body that died in the air looks for floor
constexpr double kSameSpotM = 0.25;      // a corpse this near where a player lay is his
constexpr double kHandOverS = 0.5;       // and new this soon after he got up again
constexpr double kBurstPush = 0.2;       // of a blow that has thrown him, again as he bursts
constexpr double kPieceSpeed = 12;       // m/s, what no torn piece quite flies at
constexpr double kBlastLift = 0.3;       // a blast near the ground throws up as well as away
constexpr size_t kMostBlows = 32;        // taken in a frame
constexpr double kToldShare = 0.6;       // of a told push, struck at the chest: he turns with it
constexpr double kChestUp = 0.2;         // heights over the middle
constexpr double kToldReachM = 2;        // how near his body that blow is sure to be

Vec3 vec(const double p[3]) { return {p[0], p[1], p[2]}; }

// The map as one body's limbs meet it: in the body's own frame.
struct BodySweep {
  LimbSweep map;
  const Fallen* body = nullptr;
};
rg::Contact sweep_body(void* ctx, const Vec3& from, const Vec3& to, double radius) {
  const auto& s = *static_cast<BodySweep*>(ctx);
  const Fallen& b = *s.body;
  rg::Contact c = sweep_limb(const_cast<LimbSweep*>(&s.map), out_of_body(b, from),
                             out_of_body(b, to), radius * b.scale);
  if (!c.hit) return c;
  c.at = into_body(b, c.at);
  c.normal = mirrored(c.normal);
  return c;
}

LimbSweep map_of(const FallenWorld& w, const Fallen* b) {
  LimbSweep s{w.hull, w.brushes, w.brush_mask, false, 0};
  if (b != nullptr && b->ground) {
    s.ground = true;
    s.ground_y = b->ground_y;
  }
  return s;
}

// The mover a figure whose feet are at `feet` (world m) over (x, z) stands on; null: none.
const FallenMover* on_mover(std::span<const FallenMover> movers, double x, double feet, double z) {
  for (const FallenMover& m : movers)
    if (x >= m.lo[0] - kMoverSlackM && x <= m.hi[0] + kMoverSlackM && z >= m.lo[2] - kMoverSlackM &&
        z <= m.hi[2] + kMoverSlackM && std::abs(m.hi[1] - feet) <= kMoverReachM)
      return &m;
  return nullptr;
}

// A body that died on a mover carried by the move it made since the last step, its own motion kept.
// A mover gone from the frame (out of view) leaves it where it was.
void ride_mover(Fallen& b, std::span<const FallenMover> movers) {
  if (b.mover == 0) return;
  for (const FallenMover& m : movers) {
    if (m.entity != b.mover) continue;
    double moved = 0;
    for (int k = 0; k < 3; k++) {
      const double d = m.lo[k] - b.mover_at[k];
      b.mover_at[k] = m.lo[k];
      b.place[k] += d;  // the whole of its own frame goes along
      if (k == 1) b.ground_y += d;
      moved += std::abs(d);
    }
    if (moved > 1e-6) b.moved++;
    return;
  }
}

// How near the body `at` (own frame) is: the distance to the nearest of its parts' surfaces.
double off_body(const rg::Corpse& c, const Vec3& at) {
  double best = 1e30;
  for (int32_t i = 0; i < c.parts; i++) {
    const rg::Solid& s = c.body->part[size_t(i)];
    if (s.tissue == rg::Tissue::gear) continue;
    const Vec3 l = ge::core::unrotate(c.part[size_t(i)].at.q, sub(at, c.part[size_t(i)].at.p));
    const Vec3 out{std::max(std::abs(l.x) - s.half.x, 0.0), std::max(std::abs(l.y) - s.half.y, 0.0),
                   std::max(std::abs(l.z) - s.half.z, 0.0)};
    best = std::min(best, length(out));
  }
  return best;
}

// The blows in (after, until] struck on `b`, a load of pellets no harder together than the hardest
// of them alone would be. Their damage all told, and the one that did the most.
struct BlowsOn {
  int n = 0;
  double damage = 0, worst = 0;
  const BodyBlow* hardest = nullptr;
};
BlowsOn take_blows(Fallen& b, std::span<const BodyBlow> blows, double after, double until) {
  struct Taken {
    const BodyBlow* blow;
    double share, off;
  };
  std::array<Taken, kMostBlows> taken{};
  size_t n = 0;
  double sum = 0, most = 0;
  BlowsOn on;
  for (const BodyBlow& w : blows) {
    if (w.t <= after || w.t > until || w.speed <= 0 || n == taken.size()) continue;
    const double off = off_body(b.corpse, into_body(b, vec(w.at))) * b.scale;
    if (off > w.reach) continue;
    const double share = w.blast() ? 1 - off / w.reach : 1;
    taken[n++] = {&w, share, off};
    sum += w.speed * share;
    most = std::max(most, w.speed * share);
    const double d = w.blast() ? blast_damage_at(off) : w.damage;
    on.damage += d;
    if (on.hardest == nullptr || d > on.worst) on.hardest = &w, on.worst = d;
  }
  on.n = int(n);
  if (n == 0) return on;
  const double all = sum > most ? most / sum : 1;
  for (size_t i = 0; i < n; i++) {
    const BodyBlow& w = *taken[i].blow;
    rg::Blow k;
    k.kind = w.kind;
    k.at = into_body(b, vec(w.at));
    k.harm = w.harm * taken[i].share;
    const double speed = w.speed * taken[i].share * all / b.scale;
    if (w.blast()) {
      k.push = {0, speed, 0};
      k.reach = w.reach / b.scale;
      // The floor under it turns some of it up: from a little lower than it went off.
      k.at.y -= kBlastLift * b.corpse.height;
    } else {
      k.push = mul(mirrored(vec(w.dir)), speed);
    }
    rg::strike(b.corpse, k);
  }
  return on;
}

void note_joints(Fallen& b) {
  uint32_t torn = 0, hangs = 0;
  for (int32_t i = 0; i < b.corpse.parts; i++) {
    if (b.corpse.joint[size_t(i)].torn) torn |= 1u << i;
    if (b.corpse.joint[size_t(i)].hanging) hangs |= 1u << i;
  }
  if (torn != b.cut || hangs != b.hangs) b.moved++;
  b.cut = torn;
  b.hangs = hangs;
}

// What the last step (or the blows before it) told of `b`, as the world's.
void tell(FallenBodies& f, const Fallen& b, int32_t place, double t) {
  for (int32_t i = 0; i < b.corpse.events_n; i++) {
    const rg::Event& e = b.corpse.events[size_t(i)];
    if (e.kind == rg::Event::rested || e.part < 0) continue;
    FallenEvent& out = f.events.emplace_back();
    out.serial = ++f.event_serial;
    out.kind = e.kind;
    out.place = place;
    out.entity = b.entity;
    out.body = b.serial;
    out.part = e.part;
    out.flesh = b.corpse.body->part[size_t(e.part)].tissue == rg::Tissue::flesh;
    out.t = t;
    const Vec3 at = out_of_body(b, e.at), n = way_out(e.normal);
    const Vec3 v = mul(way_out(b.corpse.part[size_t(e.part)].v), b.scale);
    out.at[0] = at.x, out.at[1] = at.y, out.at[2] = at.z;
    out.normal[0] = n.x, out.normal[1] = n.y, out.normal[2] = n.z;
    out.way[0] = v.x, out.way[1] = v.y, out.way[2] = v.z;
    out.speed = e.speed * b.scale;
  }
}

// No piece flies faster than `most`, and the fast ones are held back the more: a hand light enough
// to be thrown across the map by a blow a trunk takes standing still lands in the same room.
void rein_in(rg::Corpse& c, double most) {
  std::array<Vec3, rg::kMostParts> flies{};
  std::array<double, rg::kMostParts> mass{};
  const auto n = size_t(c.parts);
  for (size_t i = 0; i < n; i++) {
    const auto r = size_t(c.island[i]);
    flies[r] = add(flies[r], mul(c.part[i].v, c.body->part[i].mass));
    mass[r] += c.body->part[i].mass;
  }
  for (size_t i = 0; i < n; i++) {
    const auto r = size_t(c.island[i]);
    const Vec3 v = mul(flies[r], 1 / mass[r]);
    const double keep = 1 / std::sqrt(1 + dot(v, v) / (most * most));
    c.part[i].v = sub(c.part[i].v, mul(v, 1 - keep));
  }
}

// `b` torn apart by `w`, whose damage where it lies is `damage`; it has taken the blow itself
// already when it was one of the map's (`struck`).
void burst_by(Fallen& b, const BodyBlow& w, double damage, bool struck) {
  // A body's worth takes it to pieces; three leave little joined.
  const double force = std::clamp(2.2 + 4.0 * damage / kBlastDamage, 2.5, 7.0);
  Vec3 at = into_body(b, vec(w.at));
  Vec3 push{0, 0, 0};
  if (w.blast()) {
    const double off = off_body(b.corpse, at) * b.scale;
    // What the blow itself has thrown him by is not given twice.
    const double left = struck ? kBurstPush : 1;
    push = {0, left * w.speed * std::max(0.35, 1 - off / std::max(w.reach, 1e-6)) / b.scale, 0};
    at.y -= kBlastLift * b.corpse.height;
  } else {
    // From the side it came from, so the pieces go on along its way.
    const Vec3 way = normalized(mirrored(vec(w.dir)));
    at = sub(at, mul(way, 0.25 * b.corpse.height));
    push = mul(way, std::max(w.speed, 0.06 * damage) / b.scale);
  }
  rg::burst(b.corpse, at, push, force);
  rein_in(b.corpse, kPieceSpeed / b.scale);
  b.burst = true;
  note_joints(b);
}

std::vector<rg::Lying> lying_of(const FallenBodies& f, const double eye[3], double t) {
  std::vector<rg::Lying> out(f.bodies.size());
  for (size_t i = 0; i < f.bodies.size(); i++) {
    const Fallen& b = f.bodies[i];
    rg::Lying& l = out[i];
    l.used = b.used;
    if (!b.used) continue;
    l.resting = rg::resting(b.corpse);
    l.age = t - b.born_t;
    const double tall = std::max(b.corpse.height * b.scale, 0.1);
    l.away = length(sub(fallen_middle(b), vec(eye))) / tall;
  }
  return out;
}

int32_t find(const FallenBodies& f, int entity) {
  if (entity == 0) return -1;
  for (size_t i = 0; i < f.bodies.size(); i++)
    if (f.bodies[i].used && f.bodies[i].entity == entity) return int32_t(i);
  return -1;
}

void let_go(Fallen& b, double t) {
  b.entity = 0;
  b.left_t = t;
}

}  // namespace

Vec3 into_body(const Fallen& b, const Vec3& world) {
  return mirrored(mul(sub(world, vec(b.place)), 1 / b.scale));
}
Vec3 out_of_body(const Fallen& b, const Vec3& own) {
  return add(vec(b.place), mul(mirrored(own), b.scale));
}

void clear_fallen(FallenBodies& f) {
  f.bodies.clear();
  f.events.clear();
  f.ways.clear();
}

void begin_fallen(FallenBodies& f, double t) {
  if (t < f.t - 1e-3 || t > f.t + kClockAheadS) clear_fallen(f);
  f.frame++;
  f.t = t;
  std::erase_if(f.events, [t](const FallenEvent& e) { return t - e.t > kEventKeepS; });
  std::erase_if(f.ways, [&f](const auto& w) { return w.second.seen + 1 < f.frame; });
}

void track_way(FallenBodies& f, int entity, const double at[3], double t) {
  auto [it, fresh] = f.ways.try_emplace(entity);
  FigureWay& w = it->second;
  const double since = t - w.t;
  if (fresh || since < 0 || since > 4 * kWayWindowS) {
    for (int k = 0; k < 3; k++) w.at[k] = at[k];
    w.t = t;
    w.velocity = {0, 0, 0};
  } else if (since >= kWayWindowS) {
    Vec3 v = mul(sub(vec(at), vec(w.at)), 1 / since);
    if (const double s = length(v); s > kMaxSpeed) v = mul(v, kMaxSpeed / s);
    w.velocity = v;
    for (int k = 0; k < 3; k++) w.at[k] = at[k];
    w.t = t;
  }
  w.seen = f.frame;
}

Vec3 way_of(const FallenBodies& f, int entity) {
  const auto it = f.ways.find(entity);
  return it == f.ways.end() ? Vec3{0, 0, 0} : it->second.velocity;
}

int32_t fallen_of(const FallenBodies& f, int entity) { return find(f, entity); }

int32_t meet_figure(FallenBodies& f, const FallenFigure& figure, double t) {
  int32_t at = find(f, figure.entity);
  if (at >= 0) {
    Fallen& b = f.bodies[size_t(at)];
    if (figure.dead && figure.kin == b.kin) {
      b.seen = f.frame;
      for (int k = 0; k < 3; k++) b.entity_at[k] = figure.at[k];
      return at;
    }
    let_go(b, t);  // alive again, or something else now: the body lies on without it
  }
  if (!figure.dead) return -1;
  // The corpse a game leaves where a player who respawned lay is a new entity in the dead player's
  // last frame at the dead player's place: his body is its body.
  for (size_t i = 0; i < f.bodies.size(); i++) {
    Fallen& b = f.bodies[i];
    if (!b.used || b.kin != figure.kin) continue;
    const bool left = b.entity == 0 && t - b.left_t <= kHandOverS;
    const bool waits = b.entity != 0 && b.seen < f.frame;  // his entity is not drawn dead yet
    if (!left && !waits) continue;
    if (length(sub(vec(b.entity_at), vec(figure.at))) > kSameSpotM) continue;
    b.entity = figure.entity;
    b.left_t = -1;
    b.seen = f.frame;
    return int32_t(i);
  }
  return -1;
}

int32_t lay_down(FallenBodies& f, const FallenWorld& world, const Born& born, const double eye[3],
                 double t) {
  if (!world.there() || born.makeup == nullptr || !(born.scale > 0) ||
      born.verts.size() != born.makeup->verts())
    return -1;
  if (f.bodies.empty()) f.bodies.resize(size_t(kFallenPlaces));
  const int32_t place = rg::room_for(lying_of(f, eye, t));
  if (place < 0) return -1;
  Fallen& b = f.bodies[size_t(place)];
  b = Fallen{};
  b.used = true;
  b.serial = ++f.serial;
  b.entity = born.figure.entity;
  b.modelindex = born.figure.modelindex;
  b.kin = born.figure.kin;
  b.look = born.look;
  b.makeup = born.makeup;
  b.scale = born.scale;
  b.seen = f.frame;
  for (int k = 0; k < 3; k++) b.place[k] = b.entity_at[k] = born.figure.at[k];

  const rg::Hide& hide = b.makeup->hide;
  std::array<rg::Placed, rg::kMostParts> now{}, before{};
  const auto parts = size_t(hide.physique.parts);
  const bool moved = born.before.size() == born.verts.size() && born.dt > 1e-3;
  f.verts.resize(born.verts.size());
  if (moved) {
    for (size_t v = 0; v < f.verts.size(); v++) f.verts[v] = into_body(b, born.before[v]);
    rg::place_parts(hide, f.verts, std::span(before).first(parts));
  }
  double feet = 1e30;
  for (size_t v = 0; v < f.verts.size(); v++) {
    f.verts[v] = into_body(b, born.verts[v]);
    feet = std::min(feet, born.verts[v].y);
  }
  rg::place_parts(hide, f.verts, std::span(now).first(parts));
  b.pelt = rg::tie_skin(hide, f.verts, std::span(now).first(parts));
  b.corpse = rg::make_corpse(
      hide.physique, std::span(now).first(parts),
      moved ? std::span<const rg::Placed>(before).first(parts) : std::span<const rg::Placed>{},
      born.dt, mul(mirrored(born.velocity), 1 / b.scale),
      (born.seed != 0 ? born.seed : b.serial) * 2654435761u + 1);

  // On a level ground at its feet's height when it stood on one of the moving brushes (a lift, a
  // door), or when the map shows nothing under it at all (it died with its feet in the floor, where
  // a sweep starts inside it). With the map only further down it died in the air, and falls.
  const Vec3 origin = vec(b.place);
  const LimbSweep map = map_of(world, nullptr);
  const auto floor_within = [&](double reach) {
    return sweep_map(map, origin, Vec3{origin.x, feet - reach, origin.z}, 0).hit;
  };
  const FallenMover* under = on_mover(world.movers, origin.x, feet, origin.z);
  b.ground = under != nullptr || (!floor_within(0.35) && !floor_within(kDropReachM));
  b.ground_y = feet;
  if (under != nullptr && under->entity != 0) {
    b.mover = under->entity;
    for (int k = 0; k < 3; k++) b.mover_at[k] = under->lo[k];
  }
  b.born_t = b.blows_t = t;
  const BlowsOn on = born.blows ? take_blows(b, world.blows, t - kBornBlowsS, t) : BlowsOn{};
  if (on.hardest != nullptr) {
    b.last_blow = *on.hardest;
    b.last_t = on.hardest->t;
  }
  if (on.n == 0) {  // bled out, drowned, fell: he goes down where he stands
    rg::Blow none;
    none.kind = rg::Blow::fall;
    none.at = b.corpse.part[0].at.p;
    rg::strike(b.corpse, none);
  }
  note_joints(b);
  return place;
}

void burst_fallen(FallenBodies& f, const FallenWorld& world, int32_t place, double t) {
  if (place < 0 || size_t(place) >= f.bodies.size() || !f.bodies[size_t(place)].used) return;
  Fallen& b = f.bodies[size_t(place)];
  if (b.burst) return;
  // The hardest blow near it in the last moments did it, counted or not.
  const BodyBlow* by = nullptr;
  double worst = 0;
  for (const BodyBlow& w : world.blows) {
    if (w.t > t || t - w.t > kBurstBlowS || w.speed <= 0) continue;
    const double off = off_body(b.corpse, into_body(b, vec(w.at))) * b.scale;
    if (off > w.reach) continue;
    const double d = w.blast() ? blast_damage_at(off) : w.damage;
    if (by == nullptr || d > worst) by = &w, worst = d;
  }
  BodyBlow up;  // nothing seen to do it: straight up from under it
  if (by == nullptr) {
    up.kind = rg::Blow::blast;
    const Vec3 mid = fallen_middle(b);
    up.at[0] = mid.x, up.at[1] = mid.y - 0.3 * b.corpse.height * b.scale, up.at[2] = mid.z;
    up.speed = 5;
    up.reach = 4;
    by = &up;
  }
  // The game's own word that it is in pieces: at least a grenade's worth.
  burst_by(b, *by, std::max(worst, 0.75 * kBlastDamage), by != &up);
  b.blows_t = std::max(b.blows_t, t);
}

void step_fallen(FallenBodies& f, const FallenWorld& world, const double eye[3], double t) {
  if (!world.there()) return;
  if (std::ranges::none_of(f.bodies, [](const Fallen& b) { return b.used; })) return;
  std::array<int32_t, size_t(kFallenPlaces)> small{};
  for (Fallen& b : f.bodies) {
    if (!b.used) continue;
    ride_mover(b, world.movers);
    if (b.blows_t >= t) continue;
    const BlowsOn on = take_blows(b, world.blows, b.blows_t, t);
    b.blows_t = t;
    if (on.hardest == nullptr) continue;
    b.taken += on.damage;
    b.last_blow = *on.hardest;
    b.last_t = t;
    if (world.burst_damage > 0 && !b.burst && b.taken >= world.burst_damage)
      burst_by(b, b.last_blow, on.damage, true);
    note_joints(b);
  }
  rg::share_steps(lying_of(f, eye, t), rg::kStepBudget, small);
  for (size_t i = 0; i < f.bodies.size(); i++) {
    Fallen& b = f.bodies[i];
    if (!b.used) continue;
    const auto due = int64_t(std::floor((t - b.born_t) / kStepS));
    if (small[i] > 0 && b.steps < due) {
      BodySweep sweep{map_of(world, &b), &b};
      const rg::World around{sweep_body, &sweep};
      rg::CorpseSettings set;
      set.gravity = {0, -world.gravity_m / b.scale, 0};
      set.substeps = small[i];
      const int64_t to = std::min(due, b.steps + kMaxStepsAFrame);
      for (; b.steps < to && !rg::resting(b.corpse); b.steps++) {
        rg::step_corpse(b.corpse, around, set, kStepS);
        tell(f, b, int32_t(i), t);
      }
      b.moved++;
      note_joints(b);
    }
    b.steps = std::max(b.steps, due);  // behind, or at rest: the time is let go
  }
}

void begin_told(FallenBodies& f, double t) {
  for (Fallen& b : f.bodies)
    if (b.used && b.told == nullptr) b = Fallen{};
  f.ways.clear();
  f.frame++;
  f.t = t;
  std::erase_if(f.events, [t](const FallenEvent& e) { return e.t > t || t - e.t > kEventKeepS; });
}

int32_t told_body(FallenBodies& f, int entity, const ToldDeath& d, double t) {
  const int32_t at = find(f, entity);
  if (at < 0) return -1;
  Fallen& b = f.bodies[size_t(at)];
  const bool same = b.told != nullptr && b.told->seed == d.seed &&
                    std::abs(b.born_t - (t - d.since_s)) < 1e-3 &&
                    double(b.steps - 1) * kStepS <= d.since_s + 1e-3;
  if (!same) {  // another death, or the clock went back
    b = Fallen{};
    return -1;
  }
  b.seen = f.frame;
  return at;
}

int32_t lay_told(FallenBodies& f, const FallenWorld& world, Born born, const ToldDeath& d,
                 double t) {
  const bool room =
      f.bodies.empty() || std::ranges::any_of(f.bodies, [](const Fallen& b) { return !b.used; });
  if (!room) return -1;  // none of a film's dead gives way to another: each is asked for again
  const auto way = [](const ge::shooter::Vec3f& v) {
    return mul(Vec3{double(v.x), double(v.z), double(v.y)}, ge::bsp::kUnitM);
  };
  const Vec3 push = way(d.push), velocity = way(d.velocity);
  const double force = length(push), born_t = t - d.since_s;
  FallenWorld alone = world;
  alone.blows = {};
  BodyBlow blow;
  born.seed = d.seed;
  born.velocity = d.gibbed ? Vec3{0, 0, 0} : velocity;
  if (!d.gibbed && force > 1e-3) {
    Vec3 middle{0, 0, 0};
    double low = 1e30, high = -1e30;
    for (const Vec3& v : born.verts)
      middle = add(middle, v), low = std::min(low, v.y), high = std::max(high, v.y);
    middle = mul(middle, 1.0 / double(std::max<size_t>(1, born.verts.size())));
    middle.y += kChestUp * (high - low);
    const Vec3 dir = mul(push, 1 / force);
    blow.kind = rg::Blow::round;
    for (int k = 0; k < 3; k++) {
      blow.at[k] = k == 0 ? middle.x : k == 1 ? middle.y : middle.z;
      blow.dir[k] = k == 0 ? dir.x : k == 1 ? dir.y : dir.z;
    }
    blow.speed = kToldShare * force;
    blow.reach = std::max(kToldReachM, high - low);
    blow.t = born_t;
    alone.blows = {&blow, 1};
    born.velocity = sub(velocity, mul(push, kToldShare));
  }
  const double eye[3] = {born.figure.at[0], born.figure.at[1], born.figure.at[2]};
  const int32_t place = lay_down(f, alone, born, eye, born_t);
  if (place < 0) return -1;
  Fallen& b = f.bodies[size_t(place)];
  if (d.gibbed) {
    alone.blows = {};
    burst_fallen(f, alone, place, born_t);
    // The pieces go every way, and all of them the way he was thrown.
    for (size_t i = 0; i < size_t(b.corpse.parts); i++)
      b.corpse.part[i].v = add(b.corpse.part[i].v, mul(mirrored(velocity), 1 / b.scale));
  }
  b.told = std::make_unique<ToldBody>(ToldBody{d.seed, b.corpse, b.corpse});
  return place;
}

void step_told(FallenBodies& f, const FallenWorld& world, int32_t place, double t) {
  Fallen& b = f.bodies[size_t(place)];
  if (!b.used || b.told == nullptr || !world.there()) return;
  const double due = std::max(0.0, (t - b.born_t) / kStepS);
  const auto past = int64_t(std::floor(due + 1e-6));
  BodySweep sweep{map_of(world, &b), &b};
  const rg::World around{sweep_body, &sweep};
  rg::CorpseSettings set;
  set.gravity = {0, -world.gravity_m / b.scale, 0};
  set.substeps = rg::kFineSteps;
  b.corpse = b.told->now;
  for (; b.steps < past + 1 && !rg::resting(b.corpse); b.steps++) {
    if (b.steps >= past) b.told->was = b.corpse;
    rg::step_corpse(b.corpse, around, set, kStepS);
    tell(f, b, place, std::min(t, b.born_t + double(b.steps + 1) * kStepS));
  }
  if (rg::resting(b.corpse)) b.told->was = b.corpse;
  b.steps = past + 1;
  b.told->now = b.corpse;
  const double share = std::clamp(due - double(past), 0.0, 1.0);
  for (size_t k = 0; k < size_t(b.corpse.parts); k++) {
    const rg::Placed &from = b.told->was.part[k].at, &to = b.told->now.part[k].at;
    rg::Placed& at = b.corpse.part[k].at;
    at.p = add(mul(from.p, 1 - share), mul(to.p, share));
    const double near =
        from.q.x * to.q.x + from.q.y * to.q.y + from.q.z * to.q.z + from.q.w * to.q.w;
    const double a = near < 0 ? share - 1 : 1 - share;
    const Quat q{a * from.q.x + share * to.q.x, a * from.q.y + share * to.q.y,
                 a * from.q.z + share * to.q.z, a * from.q.w + share * to.q.w};
    const double l = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (l > 1e-9) at.q = {q.x / l, q.y / l, q.z / l, q.w / l};
  }
  b.moved++;
  note_joints(b);
}

void end_told(FallenBodies& f) {
  for (Fallen& b : f.bodies)
    if (b.used && b.told != nullptr && b.seen != f.frame) b = Fallen{};
}

Vec3 fallen_middle(const Fallen& b) {
  // The heaviest piece's middle.
  std::array<double, rg::kMostParts> mass{};
  std::array<Vec3, rg::kMostParts> at{};
  size_t best = 0;
  for (size_t i = 0; i < size_t(b.corpse.parts); i++) {
    const auto k = size_t(b.corpse.island[i]);
    const double m = b.corpse.body->part[i].mass;
    mass[k] += m;
    at[k] = add(at[k], mul(b.corpse.part[i].at.p, m));
    if (mass[k] > mass[best]) best = k;
  }
  if (!(mass[best] > 0)) return vec(b.place);
  return out_of_body(b, mul(at[best], 1 / mass[best]));
}

bool fallen_head(const Fallen& b, Vec3& at, Quat& turn) {
  for (size_t i = 0; i < size_t(b.corpse.parts); i++) {
    const rg::Solid& s = b.corpse.body->part[i];
    if (s.kind != rg::PartKind::head) continue;
    const rg::Placed& p = b.corpse.part[i].at;
    // Out of the face, so an eye there is not inside it.
    const Vec3 face = ge::core::unrotate(s.bind_q, b.makeup->hide.skeleton.forward);
    const double out = 1.1 * (std::abs(face.x) * s.half.x + std::abs(face.y) * s.half.y +
                              std::abs(face.z) * s.half.z);
    at = out_of_body(b, add(p.p, ge::core::rotate(p.q, mul(face, out))));
    const Quat was = b.pelt.died[i].q;
    const Quat q = ge::core::multiply(p.q, Quat{-was.x, -was.y, -was.z, was.w});
    turn = {-q.x, -q.y, q.z, q.w};  // the same turn with z the other way
    return true;
  }
  return false;
}

double fallen_speed(const Fallen& b) {
  if (rg::resting(b.corpse)) return 0;
  double most = 0;
  for (size_t i = 0; i < size_t(b.corpse.parts); i++)
    if (!b.corpse.asleep[size_t(b.corpse.island[i])])
      most = std::max(most, length(b.corpse.part[i].v));
  return most * b.scale;
}

}  // namespace shooters_edge::client
