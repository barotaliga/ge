// The way out of a moving wall's hall: rules and declarations in way_refuge.hpp.
//
// ge:summary The course of a wall that kills, and the nearest node beside it he gets to
// ge:keywords way_refuge refuge crusher train moving-wall swept-course
// ge:skill shooterbots bots
// ge:test tests/shooterbots_way_refuge_test.cpp
#include "bot/brain/way_refuge.hpp"

#include <cmath>
#include <cstdint>
#include <vector>

#include "ai/path.hpp"
#include "shooter/trace.hpp"

namespace ge::shooterbots {

namespace {

namespace sh = ge::shooter;

constexpr float kDeadly = 100;   // what it takes from who blocks it: more than he has to spare
constexpr float kRefuge_s = 8;   // due at him within this: he leaves now
constexpr float kPass_s = 4;     // due at a place within this: he does not step there
constexpr float kBeside = 8;     // the room kept to its side
constexpr float kWait = 64;      // this near its side he waits for it to go by
constexpr float kFullTurn = 24;  // a course this near an axis is straight along it
constexpr float kStepUp = 18;    // the most he steps up

// A wall on its course along one axis: `front` its leading face, `sign` the way it goes.
struct Course {
  sh::Vec3f lo, hi;  // its box now
  int axis = 0;
  float sign = 1, front = 0, speed = 0;
};

bool course_of(const sh::Edict& e, Course& c) {
  const float vx = e.velocity.x, vy = e.velocity.y;
  c.axis = std::fabs(vx) >= std::fabs(vy) ? 0 : 1;
  const float v = e.velocity[c.axis], across = e.velocity[1 - c.axis];
  if (v == 0 || std::fabs(across) > kFullTurn) return false;
  c.lo = e.absmin;
  c.hi = e.absmax;
  c.sign = v > 0 ? 1.0f : -1.0f;
  c.front = v > 0 ? e.absmax[c.axis] : e.absmin[c.axis];
  c.speed = std::fabs(v);
  return true;
}

bool wall_of(const NavMover& m, const BotView& s, Course& c) {
  if (m.dmg < kDeadly || m.ent <= 0 || m.ent >= s.sv.num_edicts) return false;
  const sh::Edict& e = s.sv.edicts[static_cast<size_t>(m.ent)];
  return !e.free && course_of(e, c);
}

// `at` (an origin) is in the strip it sweeps, ahead of it or behind.
bool in_strip(const Course& c, sh::Vec3f at, float beside = kBeside) {
  // Its top no higher than a step over his feet, it is a floor on its way, no wall: e3m4's two
  // ferries, fled from every time they came in for him.
  if (at.z + sh::kPlayerMins.z + kStepUp >= c.hi.z) return false;
  for (const int k : {1 - c.axis, 2}) {
    const float room = k == 2 ? 0 : beside;
    if (at[k] + sh::kPlayerMaxs[k] + room <= c.lo[k] ||
        at[k] + sh::kPlayerMins[k] - room >= c.hi[k])
      return false;
  }
  return true;
}

// How far its leading face still is from `at`; under 0 past it.
float ahead(const Course& c, sh::Vec3f at) { return c.sign * (at[c.axis] - c.front); }

}  // namespace

int32_t way_refuge(const NavGraph& g, const BotView& s, int me,
                   const std::function<double(int32_t)>& cost,
                   const std::function<int32_t(int32_t)>& prev) {
  const sh::Edict& self = s.sv.edicts[static_cast<size_t>(me)];
  Course c;
  bool due = false;
  for (const NavMover& m : g.movers) {
    if (m.ent == self.groundentity || !wall_of(m, s, c) || !in_strip(c, self.origin, kWait))
      continue;
    const float gap = ahead(c, self.origin);
    // In its way until it is on him; beside it until it has gone by.
    const float gone = in_strip(c, self.origin) ? 0 : c.lo[c.axis] - c.hi[c.axis] - kWait;
    due = gap > gone && gap < c.speed * kRefuge_s;
    if (due) break;
  }
  if (!due) return -1;
  // The nearest place out of the strip whose way there keeps ahead of the wall.
  int32_t best = -1;
  double best_c = 0;
  for (size_t n = 0; n < g.nodes.size(); n++) {
    const auto at = static_cast<int32_t>(n);
    const double far = cost(at);
    if (far == ge::ai::kUnreached || (best >= 0 && far >= best_c) || in_strip(c, g.nodes[n].origin))
      continue;
    bool through = false;
    size_t steps = 0;
    for (int32_t k = prev(at); k >= 0 && !through && steps < g.nodes.size(); k = prev(k), steps++) {
      const sh::Vec3f o = g.nodes[static_cast<size_t>(k)].origin;
      through = in_strip(c, o) && ahead(c, o) <= 0;
    }
    if (through) continue;
    best = at;
    best_c = far;
  }
  return best;
}

void way_wall_links(const NavGraph& g, const BotView& s, std::vector<int32_t>& shut,
                    std::vector<int32_t>& from) {
  for (const NavMover& m : g.movers) {
    Course c;
    if (!wall_of(m, s, c)) continue;
    for (size_t a = 0; a < g.nodes.size(); a++) {
      const NavNode& n = g.nodes[a];
      const bool in = in_strip(c, n.origin);
      const float here = ahead(c, n.origin);
      for (int32_t li = n.first_link; li < n.first_link + n.links; li++) {
        const sh::Vec3f to =
            g.nodes[static_cast<size_t>(g.links[static_cast<size_t>(li)].to)].origin;
        if (!in_strip(c, to)) continue;
        const float there = ahead(c, to);
        const bool past = in && (here > 0) != (there > 0);
        const bool before = there > 0 && there < c.speed * kPass_s && !(in && there >= here);
        if (!past && !before) continue;
        const NavLink& l = g.links[static_cast<size_t>(li)];
        // Ridden, it carries him along: onto it, off it and along its top are its rides.
        if (l.kind == NavKind::ride && l.mover == m.ent) continue;
        if (n.mover == m.ent || g.nodes[static_cast<size_t>(l.to)].mover == m.ent) continue;
        shut.push_back(li);
        from.push_back(static_cast<int32_t>(a));
      }
    }
  }
}

}  // namespace ge::shooterbots
