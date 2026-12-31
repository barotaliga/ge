// THE RECORDED CASES OF QUAKE III ARENA'S WEAPONS AND ITEMS: a few thousand seeded questions put
// to the weapons' steps (q3_arms.hpp), the trajectories (q3_trajectory.hpp), the body
// (q3_body.hpp) and the item table (q3_items.hpp): every item row, whether a player may grab each
// item in every state, the touch box, trajectories of every kind at times before, within and after
// their run, the muzzle, bullets' ends by the game's random numbers, the shotgun's pattern for
// seeds, each missile's launch, bounces that carry on and that come to rest, blows of every kind
// on players in armour, in the battle suit, shielded and pushed, blasts at every distance,
// pickups of every item in every way, and seconds of regeneration and decay.
//
// A case is a plain record (a kind, whole numbers, floats, a player state) and so is its answer,
// so the runner is a parameter: the steps themselves (`q3_arms_run`), or anything else that
// claims to answer the same, which is how they are held to a reference. A recording is text: a
// line a case, floats in hex, with a hash of the player state the case left.
//
// ge:summary Quake III Arena's weapons' and items' recorded cases: seeded questions, the recording
// ge:keywords q3 q3-arms q3-body cases recording runner golden seeded pellets bullet launch bounce
// ge:keywords hurt blast pickup grab trajectory item-rows q3_arms_recording q3_arms_run
// ge:skill classic shooter testing
// ge:test tests/classic_q3_arms_test.cpp
#pragma once

#include "shooters_edge/games/q3/defs/q3_built.hpp"

#include <cstdint>
#include <string>
#include <vector>

#include "shooters_edge/games/q3/defs/q3_state.hpp"

namespace ge::classic {

// What a case asks. The numbers are part of the recording's contract with a runner.
enum Q3ArmsKind : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kQ3CaseItemCount = 10,     // answer: the number of item rows
  kQ3CaseItem = 11,          // in_i[0] a row; text: its strings; out_i: kind, tag, quantity
  kQ3CaseGrab = 12,          // in_i: game type, row, dropped; answer: may the player grab it
  kQ3CaseTouch = 13,         // in_f[0..2] the item's place; answer: does the player's box touch it
  kQ3CaseTrajectory = 14,  // in_i: kind, time, duration, at; in_f: base, delta; out_f: place, rate
  kQ3CaseMuzzle = 15,      // in_f[0..2] the place; out_f: forward, right, up, the muzzle
  kQ3CaseBullet = 16,      // in_i[0] the seed; in_f: spread, muzzle; out_f the end; out_i[0] next
  kQ3CasePellets = 17,     // in_i[0] the seed; in_f: origin, forward; out_f: the aim, eleven ends
  kQ3CaseLaunch = 18,      // in_i: weapon, now; in_f: muzzle, aim; out: the trajectory
  kQ3CaseBounce = 19,      // in_i: kind, time, duration, before, now, flags; in_f: base, delta,
  // fraction, place, normal; out: the trajectory, out_i[3] the hit's moment
  kQ3CaseHurt = 20,    // in_i: damage, flags, means, aimed, by self, by another, its most health,
                       // noclip, unpushed, shielded; in_f: dir, push scale; out_i: take, armour,
                       // push, suit, landed
  kQ3CaseBlast = 21,   // in_f: origin, box min, box max, damage, radius; answer: points; out_f[0]
  kQ3CasePickup = 22,  // in_i: row, count, dropped, game type, now, health; out_i: return, health
  kQ3CaseSecond = 23,  // in_i[0] health; out_i: health, regenerated
  kQ3CaseSnapTowards = 24,  // in_f: v, to; out_f: v cut
};

struct Q3ArmsCase {
  int32_t kind = 0;
  int32_t in_i[32] = {};
  float in_f[32] = {};
  Q3PlayerState ps{};
};

struct Q3ArmsAnswer {
  int32_t answer = 0;
  int32_t out_i[32] = {};
  float out_f[64] = {};
  Q3PlayerState ps{};  // the case's, as the step left it
  std::string text;    // an item row's strings: class, pickup name, sound, icon, two models, sounds
};

// What answers a case: `q3_arms_run` by default.
struct Q3ArmsRunner {
  void* ctx = nullptr;
  void (*run)(void* ctx, const Q3ArmsCase& c, Q3ArmsAnswer& a) = nullptr;
};

// The cases, the same every call.
std::vector<Q3ArmsCase> q3_arms_cases();

// A case answered by the steps themselves.
void q3_arms_run(const Q3ArmsCase& c, Q3ArmsAnswer& a);

// Every case answered by `runner` (null `run`: the steps themselves), a line a case.
std::vector<std::string> q3_arms_recording(Q3ArmsRunner runner = {});

}  // namespace ge::classic
