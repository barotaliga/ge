// The way through a campaign map (way_through.hpp): a monster stood in it that is no target of his,
// hit until it is out of the way.
//
// ge:summary A monster in his way that he does not fight: turned to and hit until the way is clear
// ge:keywords way_body doorway zombie blocked knocked-down crowd stand-in-the-way
// ge:skill shooterbots bots
// ge:test tests/shooterbots_way_body_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "bot/brain/fighter.hpp"
#include "shooter/usercmd.hpp"

namespace ge::shooterbots {

struct WayBody {
  int ent = -1;             // the one he is at (-1: none)
  double since = 0;         // when it was first met
  double seen_t = -1e9;     // and last met
  double struck_since = 0;  // the one he is at has stood up to him since
  double left_until = -1;   // one given up on: its ground is kept out of his routes till then
  ge::shooter::Vec3f left_at;
  int64_t commands = 0;  // spent on them
};

// The monster between him and his route's next stops, within `kWayBodyNear` and alive and solid
// (one lying down is walked over); -1 none. `next` and the stop after it are the route's.
int way_body_ahead(const BotView& s, int me, const sh::Vec3f* stops, int n);

// One is in the way and he fights nothing else (three zombies in e4m5's doorway, which nothing he
// carries kills, kept him before it for thirteen minutes): he turns to it at a person's pace, goes
// at it and strikes, and once it lies there he walks on. True when the keys are taken. One that
// will not lie down is given up on after a while, and his way goes elsewhere for a time (e3m3: he
// stood on a spike trap's plate, whose spikes roused the zombie again before each fall, and struck
// it for ten minutes with an axe; round it, or off for shells, is what a person does).
bool way_body(WayBody& b, Fighter& f, const BotView& s, int me, double t, sh::MoveCmd& cmd);
// Every link onto the ground of the one given up on, added to those `shut` to him while it lasts.
void way_shut_body(const WayBody& b, const NavGraph& g, double t, std::vector<NavExtraLink>& shut);

}  // namespace ge::shooterbots
