// WHAT EACH PLAYER IS DOING, AND WHAT THE TEAM IS: read off where players have been, the same way
// for a recorded match (the labels a net learns from, docs/goals/M82.md § M82h) and for a live game
// (what a bot's net is told its teammates are doing).
//
// A PLAYER'S ROLE (`player_roles`) at each moment of his track: HOLDING a key area when over the
// last `RoleRules::window_s` he spent at least `hold_share` of the time within its radius; else
// ROAMING (`hold_drift` and `hold_kills` narrow it to a holder who stays and fights there: low
// net drift over the window, kills made inside the area). Real holders keep moving (they dodge,
// pick up and peek out, measured on recorded 4on4 matches by the se-roles lab), so no speed limit
// is set by default; `hold_speed` adds one for telling a camper from a holder. Areas are the map's
// key items as named places ("ra", "rl", "quad": a game reads them off its entities), so a role
// carries to any map that has the item.
//
// THE TEAM'S PLAN (`team_plan`) at a moment, from its members' roles: two or more members
// holding two or more different areas is CAMP (the two areas held by most); most of the team
// holding one area is TAKE (that area); else FREE. These are the plans the bots already follow
// when a leader types them (team_talk.hpp's `Plan`), so a recorded team's plan and a typed one
// are one meaning.
//
// Pure, deterministic, allocation only for the answer.
//
// ge:summary Players' roles (an area held, or roaming) and the team's plan read off tracks
// ge:keywords roles holding camping area-held team-plan camp take free track key-areas m82h
// ge:skill shooterbots bots
// ge:test tests/shooterbots_roles_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "shooter/vec.hpp"
#include "shooterbots/kit.hpp"
#include "shooterbots/team_talk.hpp"

namespace ge::shooterbots {

struct KeyArea {
  std::string name;  // "ra", "rl", "quad", ...
  Vec3f centre;
  float radius = 512;  // units
};

struct RolePoint {
  double t = 0;  // s
  Vec3f origin;
  int32_t frags = 0;  // the player's score then (read by `RoleRules::hold_kills`)
};

struct RoleRules {
  double window_s = 20;     // how far back a role is judged
  double hold_share = 0.5;  // of that time within the area
  float hold_speed = 0;     // and slower than this there on average, units/s (0: any speed)
  // and drifting slower than this over the window: how far he ends from where he was over the
  // time, so pacing back and forth or circling at the item is near 0 and leaving is not, units/s
  // (0: any drift)
  float hold_drift = 0;
  int hold_kills = 0;  // and this many kills or more inside the area over the window (0: none)
};

// A role: the area held (an index into the areas) or -1 roaming.
using HeldArea = int;

// Each point's role, judged over the window before it (a point early in the track, with less
// than half a window behind it, is roaming: too little seen to say).
std::vector<HeldArea> player_roles(std::span<const RolePoint> track, std::span<const KeyArea> areas,
                                   const RoleRules& rules = {});

struct TeamPlan {
  Plan plan = Plan::free;
  int area = -1, area2 = -1;  // take: area; camp: area and area2 (indices into the areas)
};

// the team's plan from its members' roles at one moment.
TeamPlan team_plan(std::span<const HeldArea> members, int areas);

}  // namespace ge::shooterbots
