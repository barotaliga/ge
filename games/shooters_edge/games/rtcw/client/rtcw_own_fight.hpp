// HOW THE PLAYER'S OWN FIGHT GOES, counted off what a server of Return to Castle Wolfenstein's
// says: the blows that reached him and where from, the hits he landed, the men he put down, the
// rounds in his rifle. Another game's blood on the view, hit beep and medals are given by these
// counts (classic remix's `cr_hurt`, `cr_hitsound`, `cr_awards`; client/remix/remix_voice.hpp).
//
//   rtcw_own_fight_state(fight, ps, release);   // each snapshot's player, never the one run ahead
//   ... fight.hits, fight.blows
//
// - **Every count only rises** while a level lasts. Another player looked through adds nothing by
//   the change itself.
// - **Hits.** A match's player state keeps the harm its owner did to the other side: a frame it
//   rose in is a hit, whatever dealt it. A campaign server of another make keeps no such number, so
//   in the campaign a round of his that struck a body counts (its event names him), and a blade or
//   a blast does not.
// - **Told** are the hits that number tells, in a match and on our campaign's server: the hit
//   marker's (`DemoState::hits`), which shows nothing where none is kept.
// - **Kills** are a match's, off its death lines. The score is no count of them: an objective, a
//   medic's care and a box of ammunition score too.
//
// ge:summary The player's blows, hits and kills in Return to Castle Wolfenstein, for classic remix
// ge:keywords rtcw remix rtcwownfight rtcw_own_fight_state cr_hurt cr_hitsound cr_awards hit-count
// ge:keywords blow-count kill-count damage-direction precise-rounds
// ge:skill shooter classic
// ge:test tests/rtcw_own_fight_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <cstdint>

#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace shooters_edge::client {

struct RtcwOwnFight {
  int32_t blows = 0;   // told with their way
  int32_t hurts = 0;   // from all round: a fall, a drowning
  int32_t cost = 0;    // the newest blow's, health and armour
  float way[3] = {};   // the way it went, one unit long
  int32_t hits = 0;    // he landed
  int32_t told = 0;    // of them, by the harm the server keeps
  int32_t kills = 0;   // of the other side
  int32_t weapon = 0;  // in his hand, by the campaign's numbers
  int32_t rounds = 0;  // in the Mauser, whether or not it is aimed through its scope

  // What the last snapshot had.
  int32_t client = -1, blow_turn = 0, harm = 0;
};

// The player `ps` of one more snapshot of `release` taken into `f`.
void rtcw_own_fight_state(RtcwOwnFight& f, const ge::classic::RtcwPlayerState& ps,
                          ge::classic::RtcwRelease release);

}  // namespace shooters_edge::client
