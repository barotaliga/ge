// HOW MOVING BRUSHES LOOK AND SOUND in Return to Castle Wolfenstein's single player.
//
// - **Looks** (`rtcw_mover_look`): the model drawn in a brush's place (`model2`: a truck, a plane),
//   the light it gives (`light`, `color`), and a scripted mover's size.
// - **Door noises**: a door's `type` names the family its noises come from, `door<type>_open` and
//   the like; one with no type makes none. It says one as it sets out, a droning one while it
//   moves, one as it comes to its end, and one when it is found locked. Used softly it has its own
//   four; a swinging one has two more for a kick. One that starts open says them the other way
//   round. A swinging door shutting is told only while the player's place sees its own; nothing is
//   told of doors opening in the level's first four seconds. A button only clicks.
//
// The doors (rtcw_game_doors.hpp) say what they did (`RtcwDoors::heard`); this finds the words.
//
// - **A scene's orders** (`rtcw_scene_told`): what the level's scripts left to pass on: a thing's
//   looping sound, words for every client, the track to follow, the mission's figures; and the
//   sounds bodies and scripted things ask for, each heard from the one that made it. The settings a
//   script names stay in the scene for the level's end.
//
// ge:summary Return to Castle Wolfenstein's movers as seen and heard: models, light, door noises
// ge:keywords rtcw mover model2 modelscale door-sound func_door type locked loop-sound button
// ge:skill shooter
// ge:test tests/rtcw_game_movers_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/server/rtcw_spawn.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;

// What a client is told of a mover drawn at a size of its own: this for its density.
inline constexpr int32_t kRtcwMoverScaled = 36;

// The moving brush `e` as its spawn has it seen; nothing for any other class.
void rtcw_mover_look(RtcwGameRules& r, const RtcwSpEntity& e);
// The size its spawn asks a model to be drawn at, each way.
void rtcw_spawn_size(const RtcwSpEntity& e, float (&each)[3]);
// Every noise the level's doors can make, known to the clients from the start.
void rtcw_door_noises_known(RtcwGameRules& r);
// What the doors did since the last call told, and old words forgotten.
void rtcw_door_noises(RtcwGameRules& r);

// Config text of the track that follows the one playing.
inline constexpr int32_t kRtcwSpTextNextTrack = 25;

// Either release: the sounds asked for by bodies' clips and scripts told, by who makes them.
void rtcw_sounds_told(RtcwGameRules& r);
// Single player: what the level's scripts left in `campaign.scene` passed on.
void rtcw_scene_told(RtcwGameRules& r);

}  // namespace shooters_edge::server
