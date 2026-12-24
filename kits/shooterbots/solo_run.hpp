// A LEVEL PLAYED FROM START TO EXIT BY THE SOLO PLAYER (solo_player.hpp), saving and loading as a
// person would, over whatever game answers as its host. For labs and tests, and for a game that
// wants its campaign watched.
//
// THE HOST (`SoloHost`) shows how the level stands, plays one command, writes a saved game and
// reads one back, and says when the level lets him go or calls the game lost.
//
// SAVES. The first is made as he enters. Another is made in a quiet moment: nobody seen for a
// little, well enough, on the ground, with breath to spare, some seconds after the last, and never
// while the host calls the level as good as lost (`SoloView::doomed`). As soon as the foe of a
// `slay` step is dead he saves too, whoever else is about and with hardly any health. When he dies
// the newest is loaded. One that has been died from `tries` times is given up for the one before
// it, and the longer nothing gets better the further back he goes; the first is never given up.
// Each load is played a little otherwise, and no two alike. What of the level killed him, or shut
// him in, and no foe, the run keeps through the loads and tells him of (`SoloPlayer::heed`), and it
// gives such a save up after two tries: what the level does, it does again.
//
// STUCK. The time spent at each step is counted by the run, through every load, so that dying over
// and over in one place is not taken for getting on. Too long at a step: back to before the step
// began, twice at the most.
//
// WHAT A RUN SAYS (`SoloReport`): whether he got out, and if not, at which step and why; where he
// died, how often and by whom, for that is what the next one to look at the level needs; and a
// hash of his trail, by which a run is told from another. The hash and the
// getting out are told apart: a change to the rules moves the one and should not touch the other.
//
// `solo_reach` lists what can be got to from where he stands, and what shuts off the rest: the
// first thing to read before a plan is written.
//
// ge:summary A single-player level played to its exit with saves and loads, any game as host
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
};

struct SoloRules {
  int msec = 14;
  float saves_every = 12;  // s
  float quiet = 1.2f;      // s since a foe was seen
  float well = 0.3f;       // of his health
  float dived = 0.35f;     // of his breath: spent more than that, nothing is saved
  int tries = 3;           // of one save
  int loads = 300;
  float step_s = 240;     // played at one step with nothing new set going, loads and all
  float played_s = 3600;  // in the level, loads and all
  float dead_s = 0.4f;    // he lies so long before a load
  size_t from_step = 0;   // begun part way in: the plan's step
  bool trail = false;     // his places kept, for a picture
  float trail_every = 0.2f;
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
  size_t ways = 0, places = 0;  // looked for; known at the end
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
