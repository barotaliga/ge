// A TEAM OF FIGHTERS: four fighters (fighter.hpp) on one side of a team game, each with a mind of
// his own (mind.hpp). The team is a ROSTER and nothing more: who is on the side (as a scoreboard
// shows it: each member's slot and name), so a player knows who not to shoot through and whose
// lines are his team's. Nothing any member believes is shared: what one knows reaches another only
// as a team message (`team_say`, a `say_team` his client sends), read or missed by the other's
// skill.
//
// THE ROLES each member takes, by his own plan every `kPlan_s` (mind.hpp):
// - `hold`: on the key area he claimed (the best armour, the launcher or the quad), fighting from
//   there and chasing no further than `kLeash`;
// - `rush`: the quad believed due within `kRushAhead_s`, and he one of the two believed nearest;
// - `carry`: he has the quad: the key areas swept, the enemy hunted;
// - `free`: the rest: what he lacks, a call for help answered, a point followed.
//
// The rest of the struct is the record a lab draws (the lines said, the counts, the key areas);
// no fighter reads it.
//
// ge:summary A team of fighters: the roster, the roles' names, the lines said and the lab's record
// ge:keywords team teamplay roster roles hold rush carry free key-area 4on4 team-game team_say
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_team_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "bot/brain/fighter.hpp"

namespace ge::shooterbots {

constexpr double kPlan_s = 0.5;          // how often the team's roles are planned
constexpr double kRushAhead_s = 12;      // the quad due within this: the rushers go to wait on it
constexpr double kRushMost_s = 25;       // (`rushhold`) a rush begun held this long at most
constexpr double kRushStrongRun_s = 4;   // (`rushstrong`) the strong's edge to the quad, s of run
constexpr float kRushStrongArmour = 60;  // strong: the launcher and this protection (100 yellow)
constexpr double kQuadLead_s = 15;    // (`quadlead`) the quad's rush no earlier than this before it
constexpr double kRushSpare_s = 2;    // (`rushrun`) a rusher goes its run and this before the quad
constexpr double kRunFar_s = 1e6;     // (`rushrun`) a run the nav does not hold, s
constexpr float kLeash = 700;         // a holder fights no further than this from his area, units
constexpr float kHoldStrong = 110;    // a holder this strong goes to his area; weaker he heals
constexpr float kFireClearance = 40;  // a teammate this near the line of fire holds the shot, units
constexpr double kSayGap_s = 2.5;     // a member says no more than one message this often
constexpr double kRepeat_s = 8;       // the team says the same words again only after this

struct TeamStats {
  int64_t plans = 0, rushes = 0, quads = 0, held_shots = 0, claims = 0, callouts = 0;
  int64_t messages = 0;   // team messages said
  int64_t lost_seen = 0;  // key areas an expert worked out were lost (no mate in them)
  int64_t retakes = 0;    // goes to take a lost area back
  int64_t pushes = 0;     // pushes on the base called (`attack`), and joined
  int64_t joins = 0;
  int64_t fetches = 0,
          fetched = 0;  // trips as the team's taker for its armour (`fetch`), and taken
  int64_t rl_fetches = 0, rl_fetched = 0;  // (`rlfetch`) a launcher's taker's trips, and had
  // and how the others ended: a role (carry, rush), believed taken (due past the lead), the time,
  // death
  int64_t rl_fetch_end[4] = {};
  // (`holdpoint`) holders' plans on their area's item there or due: left to a mate (stood off),
  // taken; and plans in the hold role at all
  int64_t hold_left = 0, hold_taken = 0, hold_plans = 0;
  int64_t fetch_end[5] = {};  // how the others ended: a role, believed gone, the time, death; and
                              // thinks a taker backing off left it to a nearer enemy (not an end)
  int64_t spam_shots = 0;     // rockets fired at a spot enemies come in by
  int64_t hot_camps = 0;      // (`hotcamp`) holding plans spent at a camping spot
  int64_t hot_shots = 0;      // (`hotspam`) of them at a spot from the server's hot file
  // the quad's rushes begun strong (the launcher, kRushStrongArmour); (`rushstrong`) the thinks
  // whose mate came ahead or fell behind by strength
  int64_t rushes_strong = 0, rush_strength_flips = 0;
  int64_t role_commands[kRoles] = {};  // members' commands in each role
};

// One team message: when, by whom (its slot), the words.
struct TeamLine {
  double t = 0;
  int slot = -1;
  std::string text;
};

struct Team {
  // Ordered by size, largest first, so the struct packs tight.
  std::string name;
  // A member's least gap between two team messages, s: `kSayGap_s` where the lines are typed (a
  // server's seated bots); 0 where they are bound keys pressed (`sebot`, docs/sebot.md).
  double say_gap_s = kSayGap_s;
  std::vector<TeamLine> log;      // every message said, in order (for the labs)
  std::vector<Fighter*> members;  // the roster, in slot order (slots and names only are read)
  TeamStats stats;
  uint32_t friends = 0;    // the members' slots as bits
  int32_t hold_item = -1;  // the key areas for the labs' map: the best armour's
  int32_t quad_item = -1;  // and the quad's
  // (the labs' record, decides nothing) when a member last called the push on an enemy
  // launcher's holder (`rlgang`): a mate joining a push within a second of it joins that one
  double gang_call_t = -1e9;
};

// Member `f` says `text` to its team (a `say_team` its client sends), unless it spoke within the
// team's `say_gap_s` or it was sent the same words within `kRepeat_s`; true when said. Nothing on
// no team. A voiced member (`Fighter::voiced`) also queues the line for its squad's voice, with the
// point it is about (`at`, when it names one) that the typed words can only name by place.
bool team_say(Fighter& f, double t, const std::string& text, const sh::Vec3f* at = nullptr);

// The roster's bits and the labs' key areas off the members' items (one map's list).
void team_init(Team& t);
// The lab's count of the commands spent in each role (the roles are each member's own).
void team_count(Team& t);

}  // namespace ge::shooterbots
