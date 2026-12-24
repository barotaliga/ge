// THE PILOT AS A SERVER SLOT'S COMMAND SOURCE (pilot.hpp `PilotBot`, `pilot_source`): each
// command its sense read off the server's world as the player's client holds it (its own place,
// the movers where they stand, the other players near), its next goal taken when it arrives, and
// one `pilot_step`.
//
// ge:summary The pilot as a server slot's command source: its sense off the world, goals in turn
// ge:keywords pilot_source pilot-bot command-source sense movers other-players goals cmd-source
// ge:skill shooterbots bots
// ge:test tests/shooterbots_pilot_test.cpp
#include <cstddef>
#include <span>

#include "bot/brain/pilot.hpp"
#include "shooter/server.hpp"

#include "shooterbots/kit.hpp"

namespace ge::shooterbots {

namespace {

constexpr int32_t kNoWayRest_ms = 250;  // a goal with no way to it is looked for again after this
constexpr float kNoWayStir = 8;      // unless he has moved further than this from where he looked
constexpr float kOthersReach = 400;  // the players within this of the feet go in the walk's flight

MoveCmd pilot_next(void* ctx, const Server& sv, int slot, int msec) {
  PilotBot& b = *static_cast<PilotBot*>(ctx);
  Pilot& p = b.pilot;
  const Edict& me = sv.edicts[static_cast<size_t>(slot) + 1];
  PilotSense s;
  s.origin = me.origin;
  s.velocity = me.velocity;
  s.onground = (me.flags & kFlagOnGround) != 0;
  s.waterlevel = me.waterlevel;
  s.maxspeed = me.maxspeed > 0 ? me.maxspeed : 320;
  b.now.resize(p.g->movers.size());
  for (size_t i = 0; i < b.now.size(); i++) {
    const NavMover& m = p.g->movers[i];
    const Edict& e = sv.edicts[static_cast<size_t>(m.ent)];
    b.now[i] = m;
    // Where the mover stands now; one the player's client was not sent this frame (outside its
    // visibility set: a free slot in a client's world) is taken as the graph planned it.
    if (!e.free) {
      b.now[i].absmin = e.absmin;
      b.now[i].absmax = e.absmax - Vec3f{0, 0, m.rim};  // (an elevator: its floor)
    }
  }
  s.movers = b.now;
  s.world = b.world;
  // The other players alive within reach of a walk's flight, as many as there is room for (a free
  // slot is one the client was not sent this frame).
  size_t others = 0;
  if (p.set.ahead && p.set.ahead_bodies) {
    for (int i = 1; i <= sv.set.maxclients && i < static_cast<int>(sv.edicts.size()); i++) {
      const Edict& e = sv.edicts[static_cast<size_t>(i)];
      if (i == slot + 1 || e.free || e.health <= 0) continue;
      const float dx = e.origin.x - me.origin.x, dy = e.origin.y - me.origin.y;
      const float dz = e.origin.z - me.origin.z;
      if (dx * dx + dy * dy > kOthersReach * kOthersReach || dz > 96 || dz < -96) continue;
      if (others < b.others.size()) b.others[others++] = {e.origin, e.velocity};
    }
  }
  s.others = std::span<const OtherBox>(b.others.data(), others);
  size_t monsters = 0;
  for (size_t i = static_cast<size_t>(sv.set.maxclients) + 1;
       i < sv.edicts.size() && monsters < b.monsters.size(); i++) {
    const Edict& e = sv.edicts[i];
    const bool monster =
        (e.flags & shooter::kFlagMonster) != 0 || e.solid == shooter::kSolidSlidebox;
    if (e.free || !monster || e.solid == shooter::kSolidNot || e.health <= 0) continue;
    const float dx = e.origin.x - me.origin.x, dy = e.origin.y - me.origin.y;
    if (dx * dx + dy * dy > kOthersReach * kOthersReach) continue;
    b.monsters[monsters++] = {e.origin, e.velocity};
  }
  s.monsters = std::span<const OtherBox>(b.monsters.data(), monsters);
  s.grenade_ready = b.grenade_ready;
  s.rocket_ready = b.rocket_ready;
  s.aimed = b.aimed;
  if (b.retarget >= 0) {
    for (int32_t& d : p.barred) d = -1;
    p.cut = p.failed;
    if (!pilot_retarget(p, b.retarget, s)) {
      p.mode = PilotMode::idle;
    } else if (b.then >= 0 && pilot_chain(p, b.then, b.then_at)) {
      b.goals.assign(1, b.then);
      b.next_goal = 0;
    }
    b.retarget = -1;
    b.then = -1;
  }
  // Stood on the same spot, the one goal no way led to is looked for again after kNoWayRest_ms, not
  // at every command: the search that finds none reads all he can reach (two partners behind their
  // leader's shut door took ten times the rest of the match's time). In the air, on a lift or
  // walking he looks at once: the next command's floor may have a way.
  const Vec3f stir = s.origin - b.no_way_at;
  const bool resting = p.mode == PilotMode::idle && b.goals.size() == 1 &&
                       b.goals.front() == b.no_way_to && b.no_way_ms < kNoWayRest_ms &&
                       s.onground && dot(stir, stir) < kNoWayStir * kNoWayStir;
  b.no_way_ms += msec;
  if ((p.mode == PilotMode::idle || p.mode == PilotMode::arrived) && !b.goals.empty() && !resting) {
    b.no_way_to = b.goals.front();
    b.no_way_ms = 0;
    b.no_way_at = s.origin;
    if (p.mode == PilotMode::arrived) b.arrivals++;
    for (int32_t& d : p.barred) d = -1;
    p.cut = p.failed;
    if (p.recipe >= 0) p.stats.recipe_ends[static_cast<size_t>(RecipeEnd::goal)]++;
    p.recipe = -1;
    for (size_t tries = 0; tries < b.goals.size(); tries++) {
      const int32_t goal = b.goals[b.next_goal];
      b.next_goal = (b.next_goal + 1) % b.goals.size();
      if (pilot_go(p, goal, s)) {
        b.no_way_to = -1;
        if (b.then >= 0 && pilot_chain(p, b.then, b.then_at)) {
          b.goals.assign(1, b.then);
          b.next_goal = 0;
        }
        break;
      }
    }
    b.then = -1;
  }
  ai::Why* why = b.why ? b.why->follow(slot, b.command) : nullptr;
  b.command++;
  return pilot_step(p, s, msec, why);
}

}  // namespace

CmdSource pilot_source(PilotBot& b) { return {&b, pilot_next}; }

}  // namespace ge::shooterbots
