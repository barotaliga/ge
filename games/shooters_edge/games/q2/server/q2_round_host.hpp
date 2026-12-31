// Quake II's own world as a host of its shots (games/q2/defs/q2_shots.hpp): lines against its map,
// its players and its monsters, its splashes and bubbles, the blow and the mark where a round ends.
//
// ge:summary Quake II's rules as a host of the shared shots: a player's rounds and rail, a
// ge:summary monster's
// ge:keywords q2-round-host player-rounds monster-round q2_shots host rail te_gunshot te_shotgun
// ge:skill shooter
// ge:test tests/shooters_edge_q2_shots_test.cpp
#pragma once

#include "shooters_edge/classic/told_shot.hpp"
#include "shooters_edge/games/q2/defs/q2_shots.hpp"
#include "shooters_edge/games/q2/server/q2_fight_internal.hpp"

namespace shooters_edge::server::detail::q2_fight {

using Axes = gc::Q2Axes<sh::Vec3f>;
using Barrel = gc::Q2Barrel<sh::Vec3f>;

inline Axes axes_of(const sh::ViewAxes& a) { return {a.forward, a.right, a.up}; }

// `aimfix` 1: a player's shots go to the crosshair's own point (muzzle_aim), no fraction dropped.
bool aims_true(const Q2Server& s);
// Whether map entity `e` takes harm and is no monster: a button or a door with health, a pane.
bool breaks(const Q2Server& s, int e);
// The effect a monster's blood is drawn as.
const char* blood_of(const Q2Server& s, int monster);

// What every round of this world shares: `skip` and `skip_entity` are who fires it.
struct RoundWorld {
  Q2Server& s;
  uint32_t skip = 0;
  int skip_entity = -1;
  bool whole = true;  // aims cut to whole degrees; not for a player's with `aimfix` 1

  Line line(sh::Vec3f from, sh::Vec3f to) { return shoot_line(s, from, to, skip, skip_entity); }
  static bool clear(const Line& l) { return l.fraction >= 1; }
  static sh::Vec3f end(const Line& l) { return l.end; }
  float crandom() { return q2_fight::crandom(s); }
  bool liquid(sh::Vec3f at) const;
  gc::Q2Surface<sh::Vec3f> surface(sh::Vec3f from, sh::Vec3f to) const;
  Axes turned(sh::Vec3f from, sh::Vec3f to) const;
  void splash(const gc::Q2Surface<sh::Vec3f>& in);
  void bubbles(sh::Vec3f from, sh::Vec3f to);
};

// Player `slot`'s rounds of weapon `weapon`, `damage` and `kick` each, a wall marked with `mark`.
struct PlayerRounds : RoundWorld {
  int slot, damage, kick, weapon;
  const char* mark;
  const char* sparks = gc::kQ2HitSparks;  // on a body of the map's that doesn't bleed

  PlayerRounds(Q2Server& server, int player, int harm, int push, int held, const char* wall)
      : RoundWorld{server, 1u << player},
        slot(player),
        damage(harm),
        kick(push),
        weapon(held),
        mark(wall) {
    whole = !aims_true(server);
  }
  void strike(const Line& l, sh::Vec3f dir);
  void leave(gc::ShotEnd end, const char* own, const Line& l);
  bool through(const Line& l, sh::Vec3f dir, sh::Vec3f& from);
  void rail_end(sh::Vec3f start, const Line& l);
};

// The round of the monster that is entity `from`, a kill told as `cause`.
struct MonsterRound : RoundWorld {
  int from, damage, kick, cause;

  MonsterRound(Q2Server& server, int monster, int harm, int push, int why)
      : RoundWorld{server, 0, monster}, from(monster), damage(harm), kick(push), cause(why) {}
  void strike(const Line& l, sh::Vec3f dir);
};

}  // namespace shooters_edge::server::detail::q2_fight
