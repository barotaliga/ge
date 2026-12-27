// THE GAME A SOLO PLAYER PLAYS, WHATEVER IT IS (`SoloHost`): it shows how the level stands, plays
// one command, writes a saved game and reads one back, puts him somewhere when it can, and says
// when the level lets him go or calls the game lost. Over it a level is played from start to exit
// with saves, by the engine's level run (engine/play/level_run.hpp): solo_game.hpp makes the host
// and the player one of its games, and holds the numbers.
//
// `solo_run` is that in one call, for a test or a lab with one level to play: whether he got out,
// and if not, at which step and why; where he died, how often and by whom; his trail.
//
// `solo_reach` lists what can be got to from where he stands, and what shuts off the rest: the
// first thing to read before a plan is written.
//
// ge:summary A game as the solo player sees it (the host), a level in one call, what is in reach
// ge:keywords solo run campaign level-play save load retry death stuck trail golden host report
// ge:keywords solo_run solo_host solo_report solo_reach reachable what-shuts-it-off
// ge:skill shooterbots bots labs
// ge:test tests/shooterbots_solo_run_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "shooterbots/solo_player.hpp"

namespace ge::shooterbots {

enum class SoloEnd : uint8_t { plays_on, out, lost };

struct SoloHost {
  void* ctx = nullptr;
  // How the level stands now. The view's spans live until the next call of any of these.
  bool (*look)(void* ctx, SoloView& out) = nullptr;
  // One command of his, `msec` long, and the level with it.
  bool (*play)(void* ctx, const SoloKeys& keys, int msec) = nullptr;
  // False: not now (a scene, a fall the game does not save in).
  bool (*save)(void* ctx, std::vector<uint8_t>& out) = nullptr;
  bool (*load)(void* ctx, const std::vector<uint8_t>& from) = nullptr;
  SoloEnd (*end)(void* ctx) = nullptr;
  std::string (*fault)(void* ctx) = nullptr;  // why one of them failed (may be null)
  // Puts him at `at`, still, for a run begun part way in (may be null: this game can not).
  bool (*place)(void* ctx, Vec3f at) = nullptr;
};

struct SoloRules {
  int msec = 14;           // a command's length: the game's own frame
  float saves_every = 12;  // s
  float quiet = 1.2f;      // s since a foe was seen, before a save
  float well = 0.3f;       // of his health: with less, only a won fight is kept
  int tries = 3;           // of one save
  int loads = 300;
  float step_s = 240;     // at one step with nothing new set going (solo_game.hpp `solo_rules`)
  float played_s = 3600;  // the longest way through the level, on its own clock
  size_t from_step = 0;   // begun part way in, where he stands: the plan's step
  bool trail = false;     // his places kept, for a picture
  // Told once a second and at every turn of events, for a log (may be null).
  void (*say)(void* ctx, const std::string& line) = nullptr;
  void* say_ctx = nullptr;
};

struct SoloDeaths {  // in one place
  size_t step = 0;
  Vec3f at;
  std::string by;  // the class of the foe he was at, or what hurt him last
  int times = 0;
};

struct SoloReport {
  bool out = false;
  std::string why_not;
  size_t steps = 0, of = 0;
  float level_s = 0;   // the level's clock at the end, from his first turn
  float played_s = 0;  // with all that was played in vain
  int loads = 0, saves = 0, stuck = 0;
  float health = 0;
  uint64_t trail_hash = 0;
  std::vector<SoloDeaths> deaths;  // the most first
  std::vector<Vec3f> trail;        // of the run that got through: a load takes back what it undid
  std::vector<Vec3f> died;
};

SoloReport solo_run(const SoloHost& host, const SoloPlan& plan, const SoloRules& rules = {},
                    const SoloHabits& habits = {});

struct SoloReached {
  int32_t thing = kSoloNobody;
  std::string what;  // its class, name and target
  bool found = false;
  float seconds = 0;
  std::vector<std::string> shut_by;  // when not found: the things in between, his side first
};
std::vector<SoloReached> solo_reach(const SoloView& view, SoloGround& ground);

}  // namespace ge::shooterbots
