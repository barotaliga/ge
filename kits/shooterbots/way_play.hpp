// A WAY PLAYED OUT BY THE PLAYER'S OWN MOVE: found (way.hpp), followed by the keys (way_feet.hpp),
// and every command run through `player_move` over the same solids, so a way that a body's sweeps
// found is held to what the move really does. When the feet lose it a new one is asked for from
// where he is, as a bot would. For tests and labs; a bot has its own frame to do this in.
//
// ge:summary A found way played to its goal by the player's real move, asking anew when it is lost
// ge:keywords way play prove player_move replay lost retry goal-reached way_play way_played
// ge:skill shooterbots bots
// ge:test tests/shooterbots_way_feet_test.cpp
#pragma once

#include <vector>

#include "shooter/pmove.hpp"
#include "shooter/world.hpp"
#include "shooterbots/way.hpp"

namespace ge::shooterbots {

struct WayPlayed {
  bool found = false;        // there was a way at all
  bool reached = false;      // and he got there
  double way_s = 0;          // the first way's own measure of it
  float played_s = 0;        // what it took him
  int asked = 0;             // ways asked for: 1 when the first one served
  float hurt = 0;            // by falls
  Way first, last;           // the first way, and the one he was on at the end
  std::vector<Vec3f> trail;  // his origin after every command, when asked for
};

struct WayPlaySettings {
  float limit_s = 120;
  int asks = 12;  // the most ways asked for
  int msec = 13;
  float health = 100;
  bool trail = false;
};

WayPlayed way_play(WaySearch& search, const WayLevel& level, const WayWalker& body,
                   const MoveWorld& world, const MoveSettings& set, Vec3f from, const WayGoal& goal,
                   const WayPlaySettings& how = {});

}  // namespace ge::shooterbots
