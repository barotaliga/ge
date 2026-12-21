// THE WARM-UP SHOW: what a player does on a server that waits for its match. He runs laps, hops,
// turns round in the air to hop backwards, and jumps the map's rocket jumps one after another; he
// arms himself first and tops up his health between jumps, and fights whoever comes by.
//
// `warmup_plan`, before the fighter's command, hands the fighter its way as its `objective`
// (fighter.hpp: a goal set from outside, taken before any item):
// - with the launcher, rockets and the health for the blast (the fighter's own jumper says so):
//   a rocket jump of the nav's drawn from those it can get to, first its takeoff, then its landing,
//   and a lap, by turns;
// - on a map with none, laps: a dry node `kLapFar` or more away;
// - hurt, or with no launcher, nothing: the fighter goes for its items as in a match, for `kArm_s`
//   at most, then laps for `kLaps_s` (a map may have no launcher).
// A goal reached, or not reached in `kGoal_s`, makes way for the next. A foe in hand (any mode but
// roaming) is fought by the fighter alone.
//
// `warmup_command`, after it, turns the view round on some hops: the view swings to face back over
// `kSwing_s`, the keys turned under it (`turn_axes`) so the flight is the same, and swings back as
// the hop ends. Never with a shot in it or a foe about. Every `kPlayGap_s` at most, on a lap with
// the launcher (asked for when it is not up), a rocket jump for the fun of it: the shot down behind
// him, with the jump, where nothing is low overhead and no lava or slime is near.
//
// The match on (`waits` false): the objective is let go at once and the bot plays.
//
// ge:summary The warm-up show: before a match the bots hop, turn backwards and rocket jump about
// ge:keywords warmup warm-up show standby lobby pre-match hop backwards rocket-jump laps
// ge:keywords warmup_plan warmup_command lobby_waits objective
// ge:skill bots shooterbots
// ge:test tests/bot_warmup_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "bot/brain/fighter.hpp"
#include "core/prng.hpp"
#include "shooter/pmove.hpp"

namespace sebot::brain {

struct WarmupShow {
  bool on = false;       // the show has the bot's way now
  int32_t from = -1;     // a rocket jump's takeoff, gone to first (-1: none, or passed)
  int32_t goal = -1;     // the lap's node, or the rocket jump's landing
  bool rocket = false;   // the goal is a rocket jump's
  double goal_t = 0;     // when it was drawn, s
  double arm_t = -1;     // since when it goes for its items, s (-1: it does not)
  double draw_t = 0;     // no goal drawn before
  double play_t = 0;     // no rocket jump for the fun of it before
  double ask_t = 0;      // nor the launcher asked for
  double lap_until = 0;  // laps till then, though unarmed
  bool turned = false;   // this hop is flown facing back
  bool hopping = false;  // the last command was a hop's
  float swing = 0;       // how far round the view is, degrees
  ge::core::Rng rng{1};
  std::vector<int32_t> picks;  // scratch: what a draw is made from
  // Counted for the reports.
  int laps = 0, play_jumps = 0, back_hops = 0;
};

// `t` the server's clock, s; `at` where the bot stands; `waits` the server's lobby waits.
void warmup_plan(WarmupShow& w, ge::shooterbots::Fighter& f, ge::shooter::Vec3f at, float health,
                 bool waits, double t);
void warmup_command(WarmupShow& w, const ge::shooterbots::Fighter& f, ge::shooter::Vec3f at,
                    bool onground, float health, double t, int msec, ge::shooter::MoveCmd& cmd);

// Its part of a bot's line in the report ("" with nothing shown yet); `rocket_jumps` the pilot's.
std::string warmup_report(const WarmupShow& w, int rocket_jumps);

}  // namespace sebot::brain
