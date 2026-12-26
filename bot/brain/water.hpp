// THE FIGHTER IN THE WATER: its air, the dive it swims and when it gives one up, and the way it
// swims this command. The fighter (fighter.hpp) steers along the answer.
// - AIR: the time its head has been under. Past `kAir_s`, under OPEN water (nothing solid between
//   its head and the water's top within `kSurfaceLook`, straight up or up a gap to the side within
//   `kAirReach`: `air_near`), it swims straight up, takes a breath at
//   the surface for `kBreathe_s` and goes on as it was going: a person comes up for air, he does
//   not give his swim up. Not out by the rise's time and `kRiseSlack_s` (a ledge's lip, a grate),
//   it gives the rise up for `kSurfaceRetry_s` and takes the shorter way out. Under a ceiling, a
//   walk along a pool's floor turns up and out by the map's swim field (drowning starts at 12 s),
//   unless a campaign's way he swims has air ahead within the breath he has left (`air_ahead_s`;
//   jail4's flooded pipe, 14 s long, was turned back from half-way every time).
// - A DIVE (an item in a pocket only the water reaches, swum on the item's own field) is given up
//   when it has been in the water `kDiveLate_s` longer than its swim's planned time (held under a
//   ledge it cannot climb, or lost), or when it is short of air and the way back out is shorter
//   than the way on. That item's dive is then not tried for `kDiveRetry_s` (`best_item` reads
//   `Fighter::dive_off`), and the map's swim field takes it up. Recorded as the `dive` decision.
//
// Deterministic: a pure function of the fighter's state, the server and the time.
//
// ge:summary The fighter in the water: its air, a dive swum or given up, the way to swim
// ge:keywords water swim dive air drowning give-up dive_off dive-wet-s under_since water_way
// ge:keywords swim-field pool-floor stall shoot_lid secret-door
// ge:skill shooterbots bots
// ge:test tests/bot_water_test.cpp
#pragma once

#include "bot/brain/fighter.hpp"

namespace ge::shooterbots {

constexpr double kAir_s = 6;  // under this long, the shorter way out of the water (drowning at 12)
constexpr double kBreathe_s = 1;       // up for air: this long at the surface, then on
constexpr float kSurfaceLook = 320;    // open water's top looked for this far over the head, units
constexpr float kRise = 100;           // a swimmer rises about this fast, units/s
constexpr double kRiseSlack_s = 2;     // out of the water this long past the rise's time, or not
constexpr double kSurfaceRetry_s = 6;  // a rise given up is not tried again for this long
constexpr float kSwim = 150;           // a swimmer gets on about this fast, units/s
constexpr double kBreath_s = 12;       // drowning starts once the head has been under this long
constexpr int kGaspShare = 2;          // of his health, one part of so many spent on a way worth it
constexpr float kAirReach = 128;       // air up a gap this far to the side of the head is found too
constexpr double kDiveMost_s = 8;      // no dive whose swim is longer than this
constexpr double kDiveLate_s = 3;      // a dive this far behind its swim's time is given up
constexpr double kDiveRetry_s = 30;    // and not tried again for this long

// Whether a body with its head at `head` rises `up` units with nothing solid over its corners.
template <class Contents>
bool body_rises(const Contents& contents, sh::Vec3f head, float up) {
  constexpr float kHalf = 15;  // the player's box, a unit in from its sides
  for (int corner = 0; corner < 4; corner++) {
    const float x = head.x + ((corner & 1) != 0 ? kHalf : -kHalf);
    const float y = head.y + ((corner & 2) != 0 ? kHalf : -kHalf);
    for (int step = 0; step * 8 <= static_cast<int>(up); step++)
      if (contents(sh::Vec3f{x, y, head.z + static_cast<float>(step * 8)}) == sh::kContentsSolid)
        return false;
  }
  return true;
}

// The nearest air over the water about a swimmer whose head is at `head`: straight up, else up
// a column within `kAirReach` to the side (rings of 16 units, eight ways round) that the head
// reaches through water, nothing solid between. `contents(p)` reads the world's contents at a
// point (sh::kContents*). False when there is none: no air within reach, or a ceiling everywhere.
// A narrow gap beside a flooded way's ceiling drowned bots that looked only straight up. The column
// has his body's width: a point's way up the edge of jail4's round shaft held him against the
// pipe's ceiling beside it, his shoulder under the rock.
template <class Contents>
bool air_near(const Contents& contents, sh::Vec3f head, sh::Vec3f& at) {
  constexpr float kWays[8][2] = {{1, 0},  {0.7071f, 0.7071f},   {0, 1},  {-0.7071f, 0.7071f},
                                 {-1, 0}, {-0.7071f, -0.7071f}, {0, -1}, {0.7071f, -0.7071f}};
  float best = 1e30f;
  for (int ring = 0; ring * 16 <= static_cast<int>(kAirReach); ring++) {
    const auto r = static_cast<float>(ring * 16);
    for (int w = 0; w < (ring == 0 ? 1 : 8); w++) {
      const sh::Vec3f side{head.x + kWays[w][0] * r, head.y + kWays[w][1] * r, head.z};
      bool open = true;  // the way across at the head's height: through water or air
      for (int k = 1; k <= ring && open; k++) {
        const float u = static_cast<float>(k * 16) / r;
        open = contents(sh::Vec3f{head.x + (side.x - head.x) * u, head.y + (side.y - head.y) * u,
                                  head.z}) != sh::kContentsSolid;
      }
      if (!open || r >= best) continue;
      for (int step = 1; step * 8 <= static_cast<int>(kSurfaceLook); step++) {
        const auto up = static_cast<float>(step * 8);
        if (r + up >= best) break;
        const sh::Vec3f p{side.x, side.y, side.z + up};
        const int c = contents(p);
        if (c == sh::kContentsSolid) break;  // a ceiling over this column
        if (c == sh::kContentsEmpty) {
          if (!body_rises(contents, side, up)) break;
          best = r + up;
          at = p;
          break;
        }
      }
    }
  }
  return best < 1e30f;
}

// Whether a player at `origin`, wet to `waterlevel`, stands or swims in lava or slime. Every step
// there costs health, so the shortest way out (the swim field's, proven by the move) goes before
// any route or goal: with none planned he trod slime at a ledge's foot until he died.
bool in_harm(const BotView& s, sh::Vec3f origin, int waterlevel);

// In the water to the waist or over with no way on: up, and held at its top, where the ways out
// begin (power2's pool: fallen in, he lay on its bed among what burns there until he died). False,
// `cmd` untouched, on a way, or not in the water.
bool afloat(const Fighter& f, const BotView& s, int me, ge::shooter::MoveCmd& cmd);

// One command's look at the water for player entity `me` at time `t`, `msec` long: the air clock,
// the dive kept or given up (on `why` when non-null). True with `way` the point to swim at when it
// dives or swims out this command. Call every command, alive or dead.
bool water_way(Fighter& f, const ge::shooterbots::BotView& s, int me, double t, int msec,
               ge::ai::Why* why, sh::Vec3f& way);

// How long past `kBreath_s` a campaign's swimmer with `health` goes on without air, s: drowning
// takes 2, 4, 6... a second, n (n + 1) in n seconds, and he spends half of what he has (jail4's
// pipe takes 17.4 s; a third let him go on for 17, and he turned back in it time after time).
inline double gasp_s(float health) {
  int n = 0;
  while (static_cast<float>((n + 1) * (n + 2) * kGaspShare) <= health) n++;
  return n;
}

// How long the swim along `route` from its place `k` on takes, from `from`, till his head is in air
// again, s; -1: no air on the rest of it, nor out of its end by the map's swim field `out` (a goal
// under a pool's top). `contents(p)` as `air_near`'s.
template <class Contents>
float air_ahead_s(const Contents& contents, const NavGraph& g, const std::vector<int32_t>& route,
                  size_t k, sh::Vec3f from, const SwimField* out = nullptr) {
  constexpr float kHead =
      54;  // a swim node's cell and the head over it: air there, he rises into it
  float way = 0;
  for (size_t n = k; n < route.size(); n++) {
    const sh::Vec3f at = g.nodes[static_cast<size_t>(route[n])].origin;
    way += sh::length(at - from);
    from = at;
    if (contents(sh::Vec3f{at.x, at.y, at.z + kHead}) == sh::kContentsEmpty) return way / kSwim;
  }
  const int32_t on = out != nullptr && k < route.size() ? swim_steps(*out, from) : -1;
  return on < 0 ? -1 : (way + static_cast<float>(on) * out->cell) / kSwim;
}

// Whether his head has been under past `kAir_s`, or he is on his way up for a breath: the way to
// air comes before any errand.
inline bool short_of_air(const Fighter& f, double t) {
  return f.surfacing || (f.under_since >= 0 && t - f.under_since > kAir_s);
}

// THE LID OVER HIM: short of air (`short_of_air`), and a wall a shot opens has slid shut over his
// head behind him (e2m1's secret shaft closes five seconds after it is shot open: he swam up
// against it until he drowned). He looks up at it (`lid_look`, before the hand's step) and once
// his view is there shoots it open again (`shoot_lid`; true when it fires).
bool under_lid(const Fighter& f, const ge::shooterbots::BotView& s, int me, double t);
void lid_look(Fighter& f, const ge::shooterbots::BotView& s, int me, double t);
// A gun up that is safe to fire at arm's length: false while he still changes to one (never a
// rocket while he holds another gun).
bool gun_for_close(Fighter& f, const ge::shooterbots::BotView& s, int me, double t,
                   sh::MoveCmd& cmd);
bool shoot_lid(Fighter& f, const ge::shooterbots::BotView& s, int me, double t, sh::MoveCmd& cmd);

}  // namespace ge::shooterbots
