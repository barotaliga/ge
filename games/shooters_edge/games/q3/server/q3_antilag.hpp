// QUAKE III ARENA'S LAG COMPENSATION (sv_antilag, off unless set; genres/shooter/antilag.hpp is
// the shared half): with it on, a player's lines are traced against the others where his screen
// showed them.
//
// - **The moment.** A move command names the level time its player's screen was drawn at, so a shot
//   goes back to exactly that, never more than `sv_antilag_max` ms (500; 0: as far as the
//   history goes). At or past the newest frame everyone is met where he is.
// - **The history.** Every living player's place and box at the end of each server frame
//   (`q3_lag_keep`). One who dies, watches, comes back or is teleported has no past from before
//   it (`q3_lag_forget`).
// - **Which lines.** Those of one shot being fired: `Q3LagScope` stands around the firing
//   (q3_weapons.cpp), and `q3_shot_trace` rewinds while it does. That is every hitscan weapon's
//   lines, the gauntlet's reach and the lines of another game's weapons worn in the slots. What
//   flies (rockets, grenades, plasma) meets everyone where he is.
// - **Cover** (`sv_antilag_cover`, on): whoever has reached cover from the gun since is not hit.
// - A bot's shots are never rewound (it aims at where players are), nor are those of a player
//   whose info has `cl_antilag 0`. A bot is met in its past like anyone.
// - A mod's own compiled rules trace for themselves: none of this reaches them.
//
// ge:summary Quake III Arena's lag compensation: a command's moment, the history, a shot rewound
// ge:keywords q3 q3-antilag antilag lag-compensation sv_antilag sv_antilag_max sv_antilag_cover
// ge:keywords cl_antilag rewind hitscan q3_lag_keep q3_lag_forget lag-scope
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_antilag_test.cpp
#pragma once

#include "shooter/antilag.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"

namespace shooters_edge::server {

// Keeps where every living player is, at a server frame's end; nothing is kept while it is off.
void q3_lag_keep(Q3Game& g);
// Client `n` is somewhere else now, with no way there: he has no past.
void q3_lag_forget(Q3Game& g, int32_t n);

// While one stands, the lines `by` shoots are rewound to the moment his command names.
class Q3LagScope {
 public:
  Q3LagScope(Q3Game& g, const Q3Ent& by);
  ~Q3LagScope();
  Q3LagScope(const Q3LagScope&) = delete;
  Q3LagScope& operator=(const Q3LagScope&) = delete;

 private:
  Q3Game& g_;
};

// The players as a rewind reads and moves them (sh::antilag_rewind's bodies). One taken out of the
// space, as a rail does with those it has gone through, stays out.
struct Q3LagBodies {
  Q3Game& g;
  int count() const { return g.level.max_clients; }
  bool meets(int n) const;
  sh::AntilagPlace at(int n) const;
  void put(int n, const sh::AntilagPlace& p) const;
  // Whether a line from `from` reaches player `n` where he is now, through the level alone.
  bool clear(int n, sh::Vec3f from, int32_t pass) const;
};

}  // namespace shooters_edge::server
