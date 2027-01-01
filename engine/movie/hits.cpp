// Each death against the shots before it (hits.hpp).
//
// ge:summary The nearest a shot, a flight or a blast comes to the one who dies of it
// ge:keywords movie hit miss nearest ray body blast rocket grenade
// ge:skill movie
// ge:test tests/movie_hits_test.cpp
#include "movie/hits.hpp"

#include <algorithm>
#include <limits>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "movie/moment.hpp"

namespace ge::movie {
namespace {

constexpr double kBefore = 1;     // a shot is its cause for so long, the world's seconds,
constexpr double kSlowest = 600;  // and for as long as a rocket takes there, units a second
constexpr double kJustAfter = 0.1;
constexpr double kBlast = 120;  // as near as a rocket, a grenade or an explosion must be
constexpr double kReach = 100;  // a blow with what is in the hand, between their places
constexpr double kLeast = 32;   // a body's width, units
constexpr double kNever = std::numeric_limits<double>::infinity();

bool bursts(const std::string& name) {
  for (const char* part : {"rocket", "grenade", "explosion", "bfg", "lavaball"})
    if (name.find(part) != std::string::npos) return true;
  return false;
}

struct Body {
  Vec3 feet{0, 0, 0};
  double tall = 0;
  double from(const Vec3& p) const {
    const double up = core::clamp(p.y - feet.y, 0, tall);
    return core::hypot3(p.x - feet.x, p.y - feet.y - up, p.z - feet.z);
  }
};

// How near the way from `a` through `b` comes, and on past it: a shot stops at what it meets.
double passes(const Body& body, const Vec3& a, const Vec3& b) {
  const Vec3 d{b.x - a.x, b.y - a.y, b.z - a.z};
  const double dd = d.x * d.x + d.y * d.y + d.z * d.z;
  if (dd < 1e-9) return body.from(a);
  double near = kNever;
  constexpr int kHeights = 16;  // of the body, each against the whole way
  for (int i = 0; i <= kHeights; i++) {
    const Vec3 p{body.feet.x, body.feet.y + body.tall * i / kHeights, body.feet.z};
    const double along =
        std::max(0.0, ((p.x - a.x) * d.x + (p.y - a.y) * d.y + (p.z - a.z) * d.z) / dd);
    near = std::min(near, body.from({a.x + d.x * along, a.y + d.y * along, a.z + d.z * along}));
  }
  return near;
}

double along_flight(const Body& body, const Flight& f) {
  double near = f.way.empty() ? kNever : body.from(f.way[0]);
  for (size_t i = 1; i < f.way.size(); i++) {
    const Vec3 &a = f.way[i - 1], &b = f.way[i];
    constexpr int kSteps = 8;
    for (int k = 1; k <= kSteps; k++) {
      const double u = double(k) / kSteps;
      near = std::min(near, body.from({core::lerp(a.x, b.x, u), core::lerp(a.y, b.y, u),
                                       core::lerp(a.z, b.z, u)}));
    }
  }
  return near;
}

// The way the one who fires looks, where the line names nobody to fire at.
Vec3 looks(const Plan& plan, int actor, double t, const Vec3& from) {
  const Moment m = moment_at(plan, t);
  for (const ActorMoment& a : m.actors) {
    if (a.actor != actor) continue;
    const double flat = core::libm::cos(a.look_pitch);
    return {from.x + flat * core::libm::sin(a.look_yaw), from.y + core::libm::sin(a.look_pitch),
            from.z + flat * core::libm::cos(a.look_yaw)};
  }
  return from;
}

struct Nearest {
  bool hit = false, shot = false;
  double units = kNever;  // the killer's own nearest shot
};

Nearest nearest(const Plan& plan, int victim, const Death& x) {
  const double tall = plan.actors[size_t(victim)].figure->eyes;
  const double wide = std::max(kLeast, tall * 0.7);
  const Vec3 killer = actor_place(plan, x.by, x.from_s);
  const double far = core::hypot3(killer.x - x.pos.x, killer.y - x.pos.y, killer.z - x.pos.z);
  const double latest = plan.after(x.from_s, kJustAfter);
  Nearest out;
  for (const Happening& h : plan.happenings) {
    if (h.kind == Happening::Kind::trigger || h.from_s > latest) continue;
    const bool fired = h.kind == Happening::Kind::fire;
    if (fired && h.actor != x.by) continue;
    const double ended = h.flies ? std::min(h.to_s, x.from_s) : h.from_s;
    if (plan.since(ended, x.from_s) > kBefore + (fired ? far / kSlowest : 0)) continue;
    // Where the one who dies stood as it was shot, and where the death finds them.
    for (const double t : {std::min(h.from_s, x.from_s), x.from_s}) {
      const Body body{t == x.from_s ? x.pos : actor_place(plan, victim, t), tall};
      double units = kNever;
      if (fired) {
        Vec3 from = actor_place(plan, x.by, h.from_s);
        if (const Figure* f = plan.actors[size_t(x.by)].figure) from.y += f->eyes * 0.8;
        units = passes(body, from, h.aimed ? h.to : looks(plan, x.by, h.from_s, from));
        out.shot = true;
        out.units = std::min(out.units, units);
      } else {
        units = h.flies ? along_flight(body, h.flight) : body.from(h.from);
      }
      if (units <= (!fired || bursts(h.name) ? kBlast : wide)) out.hit = true;
    }
  }
  if (!out.shot && far <= kReach + tall / 2) out.hit = true;
  return out;
}

}  // namespace

std::vector<Miss> misses(const Plan& plan) {
  std::vector<Miss> out;
  for (size_t i = 0; i < plan.actors.size(); i++) {
    const ActorTrack& a = plan.actors[i];
    if (!a.figure) continue;
    for (const Death& x : a.deaths) {
      // What is shot and named kills as it lands, and a recording's players shoot in it.
      if (x.by < 0 || x.by == int(i)) continue;
      const ActorTrack& by = plan.actors[size_t(x.by)];
      if (by.flies || by.player || by.prop) continue;
      const Nearest n = nearest(plan, int(i), x);
      if (n.hit) continue;
      const std::string aim = ": write `" + by.name + " fires at " + a.name + "` before it";
      out.push_back(
          {x.from_s, x.line, a.name,
           "dies from " + by.name +
               (n.shot ? ", but the shot passes " + std::to_string(static_cast<int>(n.units)) +
                             " units from " + a.name
                       : ", who shot nothing at them") +
               aim});
    }
  }
  return out;
}

}  // namespace ge::movie
