// Quake III Arena's missile flown ahead (q3_missile_ahead.hpp).
//
// ge:summary Quake III Arena's missile flown ahead through the world by its own frames and bounces
// ge:keywords q3 missile-ahead foresee-grenade predict-burst grenade-flight
// ge:skill shooter bots
// ge:test tests/shooters_edge_q3_tricks_test.cpp
#include "shooters_edge/games/q3/server/q3_missile_ahead.hpp"

#include <algorithm>

#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kFrameLeast = 8, kFrameMost = 100, kFrameUsual = 50;

// The step the match runs at, by its last one.
int32_t frame_of(const Q3Game& g) {
  const int32_t last = g.level.time - g.level.previous_time;
  return last > 0 ? std::clamp(last, kFrameLeast, kFrameMost) : kFrameUsual;
}

Q3ForeseenBurst fly(Q3Game& g, gc::Q3Trajectory path, sh::Vec3f from, bool bounces, bool part,
                    const gc::Q3OtherBounce* other, int32_t pass, int32_t mask, int32_t life_ms) {
  Q3ForeseenBurst end;
  const int32_t step = frame_of(g), start = g.level.time;
  int32_t before = start;
  sh::Vec3f at = from;
  while (true) {
    const int32_t now = std::min(before + step, start + life_ms);
    const gc::Q3Trace hit = q3_trace(g.space, g.ents, at, {}, {}, gc::q3_at(path, now), pass, mask);
    if (!hit.start_solid && !hit.all_solid) at = hit.end;
    if (hit.fraction < 1) {
      if ((hit.surface_flags & gc::kQ3SurfNoImpact) != 0) return end;
      if (end.lands_ms == 0) end.lands_ms = std::max(now - start, 1);
      const bool thing =
          hit.entity >= 0 && hit.entity < gc::kQ3EntityWorld && g.ents[hit.entity].take_damage;
      if (!bounces || thing) {
        end.bursts = true;
        end.place = at;
        end.hit = hit.entity;
        end.after_ms = now - start;
        return end;
      }
      const int32_t touched = gc::q3_hit_ms(before, now, hit.fraction);
      path = other != nullptr ? gc::q3_other_bounce(path, touched, now, at, hit.normal, *other)
                              : gc::q3_bounce(path, touched, now, at, hit.normal, part);
      at = gc::q3_vec(path.base);
    }
    if (now >= start + life_ms) {
      end.bursts = true;
      end.place = at;
      end.after_ms = life_ms;
      return end;
    }
    before = now;
  }
}

}  // namespace

Q3ForeseenBurst q3_missile_ahead(Q3Game& g, gc::Q3Trajectory path, int32_t weapon, int32_t owner,
                                 int32_t life_ms) {
  const bool bounces = gc::q3_missile(weapon).bounces;
  return fly(g, path, gc::q3_vec(path.base), bounces, true, nullptr, owner, gc::kQ3MaskShot,
             life_ms);
}

Q3ForeseenBurst q3_missile_ahead(Q3Game& g, const Q3Ent& missile) {
  const bool part = (missile.s.flags & gc::kQ3EfBounceHalf) != 0;
  const bool bounces = part || (missile.s.flags & gc::kQ3EfBounce) != 0;
  return fly(g, missile.s.pos, missile.r.origin, bounces, part, missile.other_bounce,
             q3_missile_pass(missile), missile.clip_mask,
             std::max(missile.next_think - g.level.time, 0));
}

}  // namespace shooters_edge::server
