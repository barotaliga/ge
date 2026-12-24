// The step: what each ball of the body is about to meet, the small steps through it, and which
// pieces have come to rest.
//
// THE WORLD IS ASKED ONCE A STEP, not once a small step: a part's surroundings change slowly. A
// part whose whole reach meets nothing on its way asks one question. One that is close asks one
// for each ball, from where the ball last was in the clear to where it will be, so nothing a joint
// pulls through a wall stays there. A ball lying still on something keeps what it knows and looks
// again now and then.
//
// REST. A piece is still when all its parts are slow, none of its muscles holds and it bears on
// something. It then stops outright and costs nothing until something wakes it. One that lies on
// the ground and only stirs takes half the small steps.
//
// ge:summary The corpse's step: world sweeps, small steps, landing and rest by piece
// ge:keywords ragdoll step_corpse sweep touch broad-phase rest sleep island landed event
// ge:skill assets
// ge:test tests/ragdoll_corpse_test.cpp
#include <algorithm>
#include <cmath>

#include "ragdoll/corpse.hpp"
#include "ragdoll/corpse_solve.hpp"
#include "ragdoll/turn.hpp"

namespace ge::ragdoll {

namespace {

using detail::add;
using detail::cross;
using detail::dot;
using detail::length;
using detail::mad;
using detail::mul;
using detail::normalized;
using detail::sub;

constexpr double kLying = 0.6;  // heights/s: no part of a body lying down is faster

// heights/s: a limb nothing holds up that sinks faster is falling.
constexpr double kFalls = 0.05;
constexpr double kFallS = 1.5;      // and how long a body that lies waits for one
constexpr double kStillIn = 0.003;  // heights: deeper in the floor than this it may not stop

constexpr double kSquats = 0.27;  // heights: a chest this far over what bears it is not lying
constexpr double kSits = 0.15;    // nor one this far over it with his back
constexpr double kUpright = 0.4;  // up by more than this (a sine)
constexpr double kSquatS = 4;     // for so long it is tipped
constexpr double kBeastS = 1;     // and a beast on its folded legs for so long
constexpr double kTips = 0.5;     // by this share of its weight at first
constexpr double kTipsGrow = 8;   // and so much more of that each second

constexpr double kArchS = 0.6;     // so long after landing nothing props his trunk up
constexpr double kArchSlow = 1.5;  // heights/s: unless he slides along faster than this

bool is_core(PartKind k) { return k == PartKind::belly || k == PartKind::chest; }

bool is_trunk(PartKind k) { return is_core(k) || k == PartKind::neck || k == PartKind::head; }

struct Around {
  const World* world;
  Vec3 down;      // unit, the way gravity pulls
  double margin;  // how much further than its way a ball looks
  double dt;
};

void meet_surface(Corpse& c, size_t part, std::array<Touch, 2>& ts, const Contact& hit,
                  const Vec3& centre, const Vec3& v) {
  Touch* slot = nullptr;
  for (Touch& t : ts)
    if (t.on && dot(t.normal, hit.normal) > 0.95) slot = &t;
  const bool known = slot != nullptr;
  if (slot == nullptr) slot = !ts[0].on ? &ts[0] : !ts[1].on ? &ts[1] : &ts[c.steps & 1];
  const double inside = dot(sub(hit.at, centre), hit.normal);
  // A surface looked at again is the same one: what presses the ball into it has not been let in.
  const bool same =
      known || (slot->age > 0 && dot(slot->normal, hit.normal) > 0.95 &&
                std::abs(dot(sub(slot->at, hit.at), hit.normal)) < 0.2 * c.body->part[part].ball_r);
  const double kept = same ? slot->sunk : 0;
  slot->on = true;
  slot->at = hit.at;
  slot->normal = hit.normal;
  slot->age = 0;
  // Found inside: it is let out at its own pace, not thrown out.
  slot->sunk = inside > 0 ? (same ? std::min(kept, inside) : inside) : 0;
  const double fast = -dot(v, hit.normal);
  if (!known && fast > 0.9 * c.height && c.time - c.landed_at[part] > 0.12 &&
      c.events_n < kMaxEvents) {
    c.landed_at[part] = c.time;
    Event e;
    e.kind = Event::landed;
    e.part = static_cast<int32_t>(part);
    e.at = mad(hit.at, hit.normal, -c.body->part[part].ball_r);
    e.normal = hit.normal;
    e.speed = fast;
    c.events[static_cast<size_t>(c.events_n++)] = e;
  }
}

void look_round(Corpse& c, const Around& a, size_t i) {
  const Solid& s = c.body->part[i];
  const FleshPart& f = c.part[i];
  const World& w = *a.world;
  bool any = false;
  for (int32_t b = 0; b < s.balls; ++b)
    for (const Touch& t : c.touch[i * kPartBalls + static_cast<size_t>(b)]) any = any || t.on;
  const double fast = length(f.v) + length(f.w) * s.reach;
  if (!any && c.steps > 0) {
    const Vec3 to = add(mad(f.at.p, f.v, a.dt), mul(a.down, a.margin));
    const Contact hit = w.sweep(w.ctx, c.clear_p[i], to, s.reach + fast * a.dt * 0.25);
    if (!hit.hit) {
      c.clear_p[i] = f.at.p;
      for (int32_t b = 0; b < s.balls; ++b)
        c.clear[i * kPartBalls + static_cast<size_t>(b)] =
            add(f.at.p, turn_vec(f.at.q, s.ball[static_cast<size_t>(b)]));
      return;
    }
  }
  for (int32_t b = 0; b < s.balls; ++b) {
    const size_t k = i * kPartBalls + static_cast<size_t>(b);
    std::array<Touch, 2>& ts = c.touch[k];
    const Vec3 off = turn_vec(f.at.q, s.ball[static_cast<size_t>(b)]);
    const Vec3 centre = add(f.at.p, off);
    const Vec3 v = speed_at(f, off);
    const double way = length(v) * a.dt;
    const bool on = ts[0].on || ts[1].on;
    if (on && way < 0.03 * s.ball_r && std::max(ts[0].age, ts[1].age) < 6) {
      for (Touch& t : ts) ++t.age;
      continue;
    }
    const Vec3 to = add(mad(centre, v, a.dt), mul(a.down, a.margin));
    std::array<bool, 2> kept{false, false};
    for (size_t t = 0; t < 2; ++t) {
      // A surface it is on stays until it has left it or slid off what it was seen to be.
      if (!ts[t].on) continue;
      const Vec3 gone = sub(centre, ts[t].at);
      const double out = dot(gone, ts[t].normal);
      const double along = length(mad(gone, ts[t].normal, -out));
      kept[t] = out < 0.5 * s.ball_r && along < 0.25 * s.ball_r && ts[t].age < 6;
      ++ts[t].age;
    }
    // From outside every surface it is known to be inside of.
    Vec3 from = c.clear[k];
    Contact hit = w.sweep(w.ctx, from, to, s.ball_r);
    for (size_t t = 0; t < 2; ++t) ts[t].on = ts[t].on && kept[t];
    if (!hit.hit) {
      // Look the way it leans, in case the surface it is on is not under it.
      c.clear[k] = centre;
      continue;
    }
    meet_surface(c, i, ts, hit, centre, v);
    c.clear[k] = mad(hit.at, hit.normal, 1e-4 * c.height);
    // What is left of its way, along that surface: a second one makes a corner.
    Vec3 left = sub(to, hit.at);
    left = mad(left, hit.normal, -dot(left, hit.normal));
    if (length(left) > 0.05 * s.ball_r) {
      const Contact next = w.sweep(w.ctx, c.clear[k], add(c.clear[k], left), s.ball_r);
      if (next.hit && dot(next.normal, hit.normal) < 0.95) meet_surface(c, i, ts, next, centre, v);
      const Vec3 out = sub(centre, hit.at);
      // The ball itself is the better place when it is in the clear.
      c.clear[k] = dot(out, hit.normal) > 0 && !next.hit ? centre : c.clear[k];
    }
  }
  c.clear_p[i] = f.at.p;
}

void settle(Corpse& c, const CorpseSettings& set, double dt) {
  const auto n = static_cast<size_t>(c.parts);
  std::array<double, kMostParts> fastest{}, energy{}, mass{};
  std::array<bool, kMostParts> borne{}, pulled{}, trunk{};
  c.down.fill(false);
  for (size_t i = 0; i < n; ++i)
    trunk[static_cast<size_t>(c.island[i])] |= is_core(c.body->part[i].kind);
  for (size_t i = 0; i < n; ++i) {
    const auto r = static_cast<size_t>(c.island[i]);
    const Solid& s = c.body->part[i];
    const double v = length(c.part[i].v) + 0.6 * length(c.part[i].w) * s.reach;
    fastest[r] = std::max(fastest[r], v / c.height);
    energy[r] += s.mass * v * v / (c.height * c.height);
    mass[r] += s.mass;
    borne[r] = borne[r] || c.touching[i];
    c.down[r] |= c.touching[i] && (!trunk[r] || is_core(s.kind));
    // What lies on something is pressed flat there, so it rolls hard and not for long.
    const double spin = length(c.part[i].w);
    if (c.touching[i] && spin > 1e-9)
      c.part[i].w = mul(c.part[i].w, std::max(0.0, 1 - dt * (2 + 10 / spin)));
    const Muscle& m = c.nerves.muscle[i];
    pulled[r] = pulled[r] || (!c.joint[i].torn && m.tone > 0.02);
    // Nor does it stop while the floor still lets it out.
    for (int32_t b = 0; b < s.balls; ++b)
      for (const Touch& t : c.touch[i * kPartBalls + static_cast<size_t>(b)])
        pulled[r] = pulled[r] || (t.on && t.sunk > kStillIn * c.height && c.lain_s[r] < 1);
  }
  // A limb that nothing holds up is still on its way down, however still the rest of him lies.
  std::array<bool, kMostParts> held{}, falls{};
  for (size_t i = n; i-- > 1;) {
    held[i] = held[i] || c.touching[i];
    if (c.body->part[i].parent < 0 || c.joint[i].torn) continue;
    held[static_cast<size_t>(c.body->part[i].parent)] |= held[i];
    falls[static_cast<size_t>(c.island[i])] |=
        !held[i] && dot(c.part[i].v, set.gravity) > kFalls * c.height * length(set.gravity);
  }
  // For a moment after he lands nothing props his trunk up, unless he slides along. After that he
  // lies on his limbs, and lies there as on his back: else a beast on its legs would slip on.
  const bool landed = c.nerves.landed >= 0, late = landed && c.time - c.nerves.landed > kArchS;
  const auto root = static_cast<size_t>(c.island[0]);
  if (late && borne[root] && !c.squats) c.down[root] = true;
  const Vec3 up = mul(set.gravity, -1 / std::max(length(set.gravity), 1e-9));
  const Vec3 along = mad(c.part[0].v, up, -dot(c.part[0].v, up));
  c.arched = landed && !late && !c.down[root] && length(along) < kArchSlow * c.height;
  c.lying = true;
  for (size_t r = 0; r < n; ++r) {
    if (c.island[r] != static_cast<int32_t>(r) || c.asleep[r]) continue;
    if (!borne[r] || fastest[r] > kLying) c.lying = false;
    const double mean = std::sqrt(energy[r] / mass[r]);
    // The longer it has lain, the more of a stir is only its own weight working in its joints.
    c.lain_s[r] = borne[r] && mean < 0.5 ? c.lain_s[r] + dt : 0;
    if (!borne[r] || pulled[r] || (c.squats && r == 0)) {
      c.still_s[r] = 0;
      continue;
    }
    const double creep = (4 + 4 * c.lain_s[r]) * set.rest_speed;
    if (mean < set.rest_speed && fastest[r] < 5 * set.rest_speed)
      c.still_s[r] += dt;
    else if (mean < creep && !(falls[r] && c.lain_s[r] < kFallS))
      c.still_s[r] += 0.5 * dt;  // creeping: it is stopped in the end
    else
      c.still_s[r] = 0;
    // Flesh lying down soaks up the last of its own motion.
    const double calm = 1 - std::min(1.0, mean / std::max(10 * set.rest_speed, creep));
    if (calm > 0) {
      const double keep = 1 / (1 + (14 * calm + 80 * c.still_s[r]) * dt);
      for (size_t i = 0; i < n; ++i)
        if (c.island[i] == static_cast<int32_t>(r) && (held[i] || c.lain_s[r] > kFallS))
          c.part[i].v = mul(c.part[i].v, keep), c.part[i].w = mul(c.part[i].w, keep);
    }
    if (c.still_s[r] < set.rest_s) continue;
    c.asleep[r] = true;
    for (size_t i = 0; i < n; ++i)
      if (c.island[i] == static_cast<int32_t>(r)) c.part[i].v = c.part[i].w = {0, 0, 0};
    if (c.events_n < kMaxEvents) {
      Event e;
      e.kind = Event::rested;
      e.part = static_cast<int32_t>(r);
      e.at = c.part[r].at.p;
      c.events[static_cast<size_t>(c.events_n++)] = e;
    }
  }
}

// The way across what bears a body along which it is the narrowest, a unit vector square to `up`:
// {0, 0, 0} when it stands on a point.
Vec3 narrow_way(const Corpse& c, const Vec3& mid, const Vec3& up) {
  const Vec3 one =
      normalized(std::abs(up.x) < 0.8 ? mad({1, 0, 0}, up, -up.x) : mad({0, 0, 1}, up, -up.z));
  const Vec3 two = cross(up, one);
  double aa = 0, bb = 0, ab = 0;
  for (size_t i = 0; i < static_cast<size_t>(c.parts); ++i) {
    if (!c.touching[i] || c.island[i] != c.island[0]) continue;
    for (int32_t b = 0; b < c.body->part[i].balls; ++b) {
      const std::array<Touch, 2>& ts = c.touch[i * kPartBalls + static_cast<size_t>(b)];
      if (!ts[0].on && !ts[1].on) continue;
      const Vec3 at = sub(ts[ts[0].on ? 0 : 1].at, mid);
      const double x = dot(at, one), y = dot(at, two);
      aa += x * x, bb += y * y, ab += x * y;
    }
  }
  // The lesser axis of the spread (aa ab; ab bb), by the row that does not vanish.
  const double half = 0.5 * (aa - bb), far = std::sqrt(half * half + ab * ab);
  const Vec3 way = half > 0 ? add(mul(one, -ab), mul(two, half + far))
                            : add(mul(one, far - half), mul(two, -ab));
  return length(way) > 1e-9 ? normalized(way) : Vec3{0, 0, 0};
}

// A dead man does not squat or kneel. One whose folded legs happen to carry him in balance is
// tipped over them the narrow way, to the side his weight is on, as the least thing would do; the
// pull is over his trunk and grows until he goes. A beast is tipped too while no part of its trunk
// is down, for a moment: it may lie on its legs. On what holds him up in earnest (a wall, a stair)
// he is left alone after a while. It is the one push a dead body gets that is not a blow, a fall or
// a floor (`squats` tells); his joints and feet hold nothing meanwhile.
Vec3 topples(Corpse& c, const Vec3& gravity, double dt) {
  c.squats = false;
  const bool stands = c.body->stands;
  if (c.squat_s > (stands ? kSquatS : kBeastS)) return {0, 0, 0};
  const auto n = static_cast<size_t>(c.parts);
  const Vec3 up = normalized(mul(gravity, -1));
  // Only what bears the piece his trunk is in counts, not a leg or a gun torn off, and his own seat
  // before his limbs: one who lies over an edge or on stairs has his feet far below him.
  double low = 1e30, seat = 1e30, under_n = 0;
  size_t chest = n;
  Vec3 under{0, 0, 0};
  bool leans = false;  // his chest or his head lies on something
  for (size_t i = 0; i < n; ++i) {
    const PartKind k = c.body->part[i].kind;
    if (k == PartKind::chest) chest = i;
    if (!c.touching[i] || c.island[i] != c.island[0]) continue;
    const double foot = dot(c.part[i].at.p, up) - 0.5 * c.body->part[i].half.x;
    if (is_core(k) || i == 0) seat = std::min(seat, foot);
    leans = leans || (is_trunk(k) && k != PartKind::belly);
    low = std::min(low, foot);
    under = add(under, c.part[i].at.p), under_n += 1;
  }
  if (chest >= n || under_n < 1 || c.island[chest] != c.island[0]) return {0, 0, 0};
  const bool seated = seat < 1e30;  // some of his trunk is down
  if (c.touching[chest] || (!stands && seated)) return {0, 0, 0};
  const FleshPart& f = c.part[chest];
  const double high = (dot(f.at.p, up) - (seated ? seat : low)) / c.height;
  const Vec3 back = sub(f.at.p, c.part[0].at.p);
  const bool sits = stands && !leans && high > kSits && dot(back, up) > kUpright * length(back);
  if ((high < kSquats && !sits) || length(f.v) > 0.5 * c.height) return {0, 0, 0};
  c.squats = true;
  c.squat_s += dt;
  if (length(c.squat_way) < 0.5) {  // the way is kept once he has begun to go
    const Vec3 mid = mul(under, 1 / under_n);
    Vec3 off{0, 0, 0};
    for (size_t i = 0; i < n; ++i)
      if (c.island[i] == c.island[0])
        off = mad(off, sub(c.part[i].at.p, mid), c.body->part[i].mass);
    const Vec3 way = narrow_way(c, mid, up);
    c.squat_way = length(way) < 0.5   ? normalized(mad(off, up, -dot(off, up)))
                  : dot(off, way) < 0 ? mul(way, -1)
                                      : way;
  }
  return mul(c.squat_way, kTips * (1 + kTipsGrow * c.squat_s) * length(gravity));
}

void step_it(Corpse& c, const World& world, const CorpseSettings& set, double dt) {
  run_nerves(c);
  c.time += dt;
  const auto n = static_cast<size_t>(c.parts);
  if (resting(c)) return;
  const Vec3 tip = topples(c, set.gravity, dt);  // by what bore it in the last step
  const double g = length(set.gravity);
  Around a;
  a.world = &world;
  a.down = g > 0 ? mul(set.gravity, 1 / g) : Vec3{0, -1, 0};
  a.margin = 0.01 * c.height + g * dt * dt;
  a.dt = dt;
  for (size_t i = 0; i < n; ++i) {
    if (c.asleep[static_cast<size_t>(c.island[i])]) continue;
    if (world.sweep != nullptr) look_round(c, a, i);
    c.touching[i] = false;
    c.joint[i].pull = 0;
    // What the pose had past a joint's range, and limbs inside each other, ease out.
    const double ease = 1 / (1 + dt / 0.12);
    for (size_t k = 0; k < 3; ++k) {
      c.joint[i].spare_lo[k] *= ease;
      c.joint[i].spare_hi[k] *= ease;
    }
    for (int32_t b = 0; b < c.body->part[i].balls; ++b)
      for (Touch& t : c.touch[i * kPartBalls + static_cast<size_t>(b)])
        t.sunk = std::max(0.0, t.sunk - 0.2 * c.height * dt);
  }
  for (size_t k = 0; k < static_cast<size_t>(c.pairs); ++k) {
    const size_t one = c.pair[k][0], two = c.pair[k][1];
    c.pair_spare[k] *= 1 / (1 + dt / 0.5);
    const double far = c.body->part[one].reach + c.body->part[two].reach +
                       (length(sub(c.part[one].v, c.part[two].v)) + 0.5 * c.height) * dt;
    const Vec3 gap = sub(c.part[two].at.p, c.part[one].at.p);
    c.pair_near[k] = dot(gap, gap) < far * far;
  }
  // A body that lies there needs no finer steps than its slow joints ask for.
  const int32_t small = std::max(c.lying ? set.substeps / 2 : set.substeps, 1);
  for (int32_t k = 0; k < small; ++k) small_step(c, set, dt / small, tip);
  settle(c, set, dt);
  ++c.steps;
}

}  // namespace

void step_corpse(Corpse& c, const World& world, const CorpseSettings& set, double dt) {
  // What the last step told goes; what a blow since then did is told with this step's.
  const int32_t kept = std::max(c.events_n - c.told, 0);
  for (int32_t i = 0; i < kept; ++i)
    c.events[static_cast<size_t>(i)] =
        c.events[static_cast<size_t>(i) + static_cast<size_t>(c.told)];
  c.events_n = kept;
  c.told = 0;
  if (c.parts <= 0 || dt <= 0) return;
  step_it(c, world, set, dt);
  c.told = c.events_n;
}

}  // namespace ge::ragdoll
