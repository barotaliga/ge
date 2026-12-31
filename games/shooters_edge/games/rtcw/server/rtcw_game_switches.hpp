// The campaign's switches: the things of a map with no body of their own that set other things
// off, by name, when used, touched or in their own time. Single player.
//
// - **Used by name** (`rtcw_switch_use`): a relay passes the use on (to one team only, to one
// target
//   picked by the dice, or only with or without a key); a delay does so after its wait; a counter
//   at its last count; a lock sets the key of what it names; a kill takes what it names away and
//   puts named characters to sleep; a speaker sounds, or starts and stops its loop; a hidden wall
//   comes and goes; the fog changes; smoke, a rumble, a timer and a place that hurts turn on and
//   off.
// - **Touched** (`rtcw_switches_touched`): a body whose box meets a trigger's brushes sets it off;
//   one place hurts, one throws the body, one holds the door it names open, one tells a character's
//   script. The dead touch nothing.
// - **Used by hand** (`rtcw_switch_ahead`): an unseen use area before a player, on or off.
// - **In its own time** (`rtcw_switches_frame`).
//
// Waits are seconds as the map gives them, with a spread either way. A map whose spread is no less
// than its wait gets a spread of the wait less a hundred seconds, as the original has it: such a
// timer runs at no steady pace.
//
// ge:summary Return to Castle Wolfenstein's switches: relays, delays, triggers, speakers, smoke
// ge:keywords rtcw target_relay target_delay target_kill target_lock target_speaker target_counter
// ge:keywords target_script_trigger target_smoke target_rumble target_fog func_static func_timer
// ge:keywords trigger_multiple trigger_once trigger_always trigger_hurt trigger_push ai_trigger
// ge:keywords func_invisible_user trigger_aidoor trigger_deathcheck
// ge:skill shooter
// ge:test tests/rtcw_game_switches_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "shooter/vec.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_spawn.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;

// Single player's events and entity types these tell their clients by.
inline constexpr int32_t kRtcwSpEventSoundAll = 69, kRtcwSpEventSmoke = 95;
inline constexpr int32_t kRtcwTypeSpeaker = 7, kRtcwTypeRumble = 37;
inline constexpr int32_t kRtcwSpTextFog = 29;

struct RtcwSwitch {
  int32_t entity = 0;
  bool on = false;       // it runs (smoke, a timer, a rumble), it hurts, or it may be used
  bool spent = false;    // it has done all it ever does
  int32_t due_ms = -1;   // level ms it next acts by itself (-1: it does not)
  int32_t rest_ms = 0;   // level ms before which it does not act again
  int32_t began_ms = 0;  // a rumble's start, or when a place that hurts goes for good (0: never)
  int32_t user = -1;     // on whose behalf it acts next
  int32_t left = 0;      // uses, or puffs of smoke, before it is done (a counter's, a smoke's)
  int32_t key = 0;       // a relay's (rtcw_game_doors.hpp's keys)
  int32_t sound = 0, start_sound = 0, end_sound = 0;  // by number
  float wait = 0, spread = 0;                         // seconds
};

struct RtcwSwitches {
  std::vector<RtcwSwitch> all;
  int32_t used = 0;     // uses answered
  int32_t touched = 0;  // triggers set off by a body
};

// The speed that throws a thing from the middle of `entity` so that it peaks at what `entity`
// names; false when there is nothing there, or no way up or down to it.
bool rtcw_throw_to(const RtcwGameRules& r, int32_t entity, ge::shooter::Vec3f& speed);

// Entity `e.number` (its brush model linked) set up from its spawn; false when it is no switch.
bool rtcw_switch_spawn(RtcwGameRules& r, const RtcwSpEntity& e);
// The switch `entity` used on behalf of the client `user` (-1: nobody's); false when it is none.
bool rtcw_switch_use(RtcwGameRules& r, int32_t entity, int32_t user);
// The use area `entity` used by the hand or the foot of the player in `slot`; false when it is
// none.
bool rtcw_switch_ahead(RtcwGameRules& r, int32_t entity, int32_t slot);
// The client in `slot` has moved: the triggers its box meets.
void rtcw_switches_touched(RtcwGameRules& r, int32_t slot);
// Each frame: what is due; and what the campaign's scripts called.
void rtcw_switches_frame(RtcwGameRules& r);

}  // namespace shooters_edge::server
