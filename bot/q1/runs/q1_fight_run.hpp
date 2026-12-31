// A DEATHMATCH OF FIGHTERS on the baseline mod: the mod compiled from its QC sources
// (server/baseline_mod.hpp) runs on the mod server over the test arena with its door, its plat and
// every item, "deathmatch 1", and each client slot is a fighter (fighter.hpp) with its own aim
// skill, sending one packet a server frame (its three newest commands) like any client. The nav
// graph is built once off the arena's world with the door and the plat as its movers.
//
// THE REPORT: each player's path, frags, deaths, shots, pickups, weapon switches and the commands
// spent in each mode and with each weapon; where each death happened; the frag log; and a digest a
// frame (the mod server's loop state folded with every player's origin), so a run that agrees on
// every frame replays to the bit.
//
// ge:summary A deathmatch of fighters on the baseline mod over the arena, and what it scored
// ge:keywords fight-run run_fight deathmatch fighters frags deaths baseline-mod arena report
// ge:skill shooter bots
// ge:test tests/shooters_edge_fight_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "bot/brain/fighter.hpp"
#include "shooters_edge/bots/bot_table.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"

namespace shooters_edge::bots {

namespace sb = ge::shooterbots;

struct FightOptions {
  std::vector<sb::AimSkill> skills = {sb::AimSkill::expert, sb::AimSkill::average,
                                      sb::AimSkill::average, sb::AimSkill::novice};
  std::vector<sb::Temper> tempers;  // fighter k's temperament (missing: balanced)
  // Fighter k's traits over its skill's and temperament's preset ("aim_rl=9/timing=3",
  // shooterbots/traits.hpp; missing or empty: the preset).
  std::vector<std::string> traits;
  std::string features;        // every fighter's over its skill's preset (shooterbots/features.hpp)
  int frames = 9000;           // server frames of 13 ms (about two minutes)
  uint32_t seed = 1;           // the mod's generator; fighter k's hands seed + 31 k
  ge::ai::Why* why = nullptr;  // decisions recorded for one fighter (its slot is the agent)
  // Called after each fighter's command is made (`frame`, the slot, the fighter, the server
  // before the frame runs, the command): a lab's trace (se-bots --trace). Reads only.
  std::function<void(int, int, const Fighter&, const server::QcServer&, const sh::MoveCmd&)> watch;
};

struct FightPlayer {
  std::string name;
  sb::AimSkill skill = sb::AimSkill::average;
  sb::Temper temper = sb::Temper::balanced;
  sb::Traits traits;            // what it played with
  std::vector<sh::Vec3f> path;  // a frame a point
  std::vector<uint8_t> mode;    // a frame its FightMode (255 while dead)
  std::vector<float> frags_at;  // a frame its frags
  float frags = 0;
  int deaths = 0;
  // The items the SERVER saw it take: an item's model gone in a frame, put down to the player
  // nearest it within 96 units (a box's corner and a frame at a run). `stats.pickups` is what
  // its client believes it took, read against this.
  int took = 0;
  FighterStats stats;
};

struct FightDeath {
  int frame = 0;
  int victim = 0;  // the slot
  sh::Vec3f at;
  int32_t weapon = 0;  // the weapon bit the victim held the frame before (0 unknown)
  bool own = false;    // its frags fell with it: killed by itself or the world
};

// An item as the fighters know it (the map's text matched to the server's entity), for a picture.
struct FightItem {
  std::string name;
  sh::Vec3f at;
};

struct FightReport {
  bool ok = false;
  std::string error;  // why it did not run, with the next step
  int frames = 0;
  std::vector<FightPlayer> players;
  std::vector<FightDeath> deaths;
  std::vector<std::string> frag_log;
  std::vector<uint64_t> digests;
  uint64_t final_digest = 0;
  int64_t faults = 0;
  std::vector<FightItem> items;
  sh::Vec3f lo, hi;  // the nav grid's bounds (for a picture)
};

FightReport run_fight(const FightOptions& opt);

}  // namespace shooters_edge::bots
