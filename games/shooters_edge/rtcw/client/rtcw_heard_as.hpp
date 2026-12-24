// RETURN TO CASTLE WOLFENSTEIN HEARD AS ANOTHER CLASSIC GAME (classic remix's `cr_sounds` q1, q2 or
// q3): which sound of that game plays the part of one of this game's. The announcer of Quake III
// Arena (`cr_announcer q3`) is told how a match stands from here too.
//
//   rtcw_heard_as("misc/am_pkup.wav", "q1")            // "weapons/lock4.wav"
//   rtcw_heard_as("player/multi/pain25_1.wav", "q2")   // "player/male/pain25_1.wav"
//   rtcw_heard_as("player/footsteps/step1.wav", "q1")  // "": Quake's men walk without a sound
//
// - **What is paired** is what every player of a match does or picks up: steps, jumps, falls, pain,
//   death, water, and the things that lie on a map. A voice is any man's of this game, told by what
//   he cries and not by whose folder it is in.
// - **What stays** is a weapon's own sounds (a weapon is lent whole, its sounds with it, by
//   `cr_items`), the words of the two sides' announcers and the sounds of the map.
//
// ge:summary Return to Castle Wolfenstein's match sounds paired with the older games',
// ge:summary for cr_sounds
// ge:keywords rtcw remix cr_sounds sound-swap rtcw_heard_as pickup-sound pain-sound footsteps
// ge:keywords cr_announcer rtcw_voice_standing count-down time-limit
// ge:skill audio classic
// ge:test tests/rtcw_heard_as_test.cpp
#pragma once

#include "shooters_edge/rtcw/defs/rtcw_built.hpp"

#include <string_view>

namespace shooters_edge::client {

struct DemoState;
struct VoiceStanding;

// The sound of `game` ("q1", "q2", "q3") heard for `name`, a file of this game's under `sound/`;
// "" where that game makes none, `name` where nothing is paired with it.
std::string_view rtcw_heard_as(std::string_view name, std::string_view game);

// How the match of the frame `s` stands for the player it follows, for another game's announcer.
// False when `s` is no match of this game's.
bool rtcw_voice_standing(const DemoState& s, VoiceStanding& out);

}  // namespace shooters_edge::client
