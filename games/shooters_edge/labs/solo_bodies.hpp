// WHAT EVERY SOLO HOST HANDS THE WAY SEARCH, for the `campaign-play` lab: the solids of the level
// as they stand this moment, the same without those that only stand shut, the zones, the carries,
// and what has moved since. A game's host (solo_q1.hpp, solo_q2.hpp) clears it each look and tells
// it each mover once, in the words of `shut`, `opens`, `moving` and `floor`; it holds no rule of a
// game.
//
// - A door that stands shut for him is a wall, but one the search may look through, and a bar.
// - One that opens as he comes is no wall: a zone he goes through, slower.
// - One on the move is no wall either; that it moves is what the search is told, not where it is.
// - Anything else that stands is a floor and a wall where it is.
// - A lift is a carry from its foot to each floor beside its top, wherever it is at the moment.
//
// Header-only, beside the labs (a lab's helper never goes into a library: the labs skill).
//
// ge:summary The level as a solo host tells it to the way search: solids, bars, zones, carries
// ge:keywords lab campaign-play solo-host movers door bar zone lift carry moved-things solo_bodies
// ge:skill shooterbots labs
// ge:test tests/shooters_edge_solo_q1_test.cpp
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "shooter/pmove.hpp"
#include "shooterbots/solo_run.hpp"
#include "shooterbots/way_world.hpp"

namespace shooters_edge::labs {

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

struct SoloBodies {
  using Vec3f = sh::Vec3f;

  sb::WayWalker body;
  sh::MoveWorld world, unbarred;
  std::vector<sb::SoloThing> things;
  std::vector<sb::WayZone> zones;
  std::vector<sb::WayCarry> carries;
  std::vector<sb::WayThing> moved;
  int left_out = 0;  // solids past the most a move takes

  // `at`: where he is.
  void clear(Vec3f at) {
    at_ = at;
    things.clear();
    zones.clear();
    carries.clear();
    moved.clear();
    world.count = unbarred.count = 0;
    left_out = 0;
  }

  // The level of what has been told since `clear`.
  sb::WayLevel level() {
    way_.world = &world;
    way_.unbarred = &unbarred;
    way_.body = body;
    sb::WayLevel l = way_.level();
    l.zones = zones;
    l.carries = carries;
    l.things = moved;
    return l;
  }

  // `bars`: only until it opens.
  void solid(const sh::Solid& s, bool bars) {
    if (world.count >= sh::kMaxSolids) {
      left_out++;
      return;
    }
    world.solids[world.count++] = s;
    if (!bars && unbarred.count < sh::kMaxSolids) unbarred.solids[unbarred.count++] = s;
  }
  void zone(const sb::SoloThing& t, sb::WayZoneKind kind, float seconds) {
    zones.push_back({t.lo, t.hi, seconds, t.id, kind});
  }

  // One he is inside of, as a lift's cage worked like a door, shuts nothing off from him.
  void shut(const sb::SoloThing& t, const sh::Solid& s) {
    if (at_.x > t.lo.x && at_.x < t.hi.x && at_.y > t.lo.y && at_.y < t.hi.y && at_.z > t.lo.z &&
        at_.z < t.hi.z) {
      floor(t, s);
      return;
    }
    solid(s, true);
    zone(t, sb::WayZoneKind::bar, 0);
    moved.push_back({t.id, t.lo, t.hi, 1});
  }
  void opens(const sb::SoloThing& t, float seconds) {
    zone(t, sb::WayZoneKind::open, seconds);
    moved.push_back({t.id, t.lo, t.hi, 2});
  }
  // `home`: its box when it rests; `coming`: it opens.
  void moving(const sb::SoloThing& t, Vec3f home_lo, Vec3f home_hi, bool coming) {
    zone(t, sb::WayZoneKind::open, coming ? 1.f : 2.5f);
    moved.push_back({t.id, home_lo, home_hi, 2});
  }
  void floor(const sb::SoloThing& t, const sh::Solid& s) {
    solid(s, false);
    moved.push_back({t.id, t.lo, t.hi, 1});
  }
  // Off somewhere: it is no floor till it rests.
  void away(int32_t id) { moved.push_back({id, {}, {}, 2}); }

  // How high in the lift `s` he stands: its top, or the floor of one with a cage round it.
  float stands_in(const sh::Solid& s, Vec3f lo, Vec3f hi) {
    alone_.count = 1;
    alone_.solids[0] = s;
    const Vec3f middle = (lo + hi) * 0.5f;
    const int tries = static_cast<int>(std::ceil((hi.z - lo.z) / 8));
    for (int i = 0; i < tries; i++) {
      const float z = lo.z + 8 * static_cast<float>(i);
      const Vec3f at{middle.x, middle.y, z - body.mins.z};
      const sh::HullTrace down =
          sh::player_trace(alone_, at, at - Vec3f{0, 0, 16}, body.mins, body.maxs);
      if (!down.startsolid && down.fraction < 1) return down.endpos.z + body.mins.z;
    }
    return hi.z;
  }

  // From the lift's foot to the floor beside its top, on each side that has one; `hi` and `top`
  // are where he stands on it.
  void carry(int e, Vec3f lo, Vec3f hi, float top, float seconds) {
    constexpr float kHop = 44;  // units: off its top onto a ledge, just under his highest jump
    const float half = body.half(), past = half + 6;
    sb::WayCarry c;
    const Vec3f middle = (lo + hi) * 0.5f;
    for (int k = 0; k < 2; k++) {
      const float in = std::min(8.f, (hi[k] - lo[k]) * 0.4f) + half;
      c.lo[k] = std::min(lo[k] + in, middle[k]);
      c.hi[k] = std::max(hi[k] - in, middle[k]);
    }
    c.lo.z = hi.z - 8;
    c.hi.z = hi.z + 24;
    c.thing = e;
    for (int side = 0; side < 4; side++) {
      const int k = side / 2;
      // Level with its top, a step or a hop up from it, by the middle of the side or nearer an end.
      for (int look = 0; look < 9; look++) {
        const float over = look % 3 == 0 ? 2.f : look % 3 == 1 ? body.step + 2 : kHop;
        const float along = look < 3 ? 0.5f : look < 6 ? 0.f : 1.f;
        Vec3f up{middle.x, middle.y, top - body.mins.z + over};
        up[1 - k] = c.lo[1 - k] + (c.hi[1 - k] - c.lo[1 - k]) * along;
        up[k] = side % 2 == 0 ? c.hi[k] : c.lo[k];
        Vec3f off = up;
        off[k] = side % 2 == 0 ? hi[k] + past : lo[k] - past;
        if (sh::player_trace(world, up, off, body.mins, body.maxs).fraction < 1) continue;
        const sh::HullTrace floor =
            sh::player_trace(world, off, off - Vec3f{0, 0, over + body.step}, body.mins, body.maxs);
        if (floor.startsolid || floor.fraction >= 1) continue;
        c.to = floor.endpos;
        c.seconds = seconds + std::fabs(off[k] - middle[k]) / body.run;
        carries.push_back(c);
        break;
      }
    }
  }

 private:
  sb::WayWorld way_;
  sh::MoveWorld alone_;
  Vec3f at_;
};

}  // namespace shooters_edge::labs
