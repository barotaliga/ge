// The campaign's fittings that show or shine: what a map puts up for the eye and the ear, most of
// it drawn by the client from one entity or one config text, with the server only saying whether
// it is there. Single player.
//
// - **Glows** (`corona`) and **lights** (`dlight`): a colour, and for a light a string of levels it
//   runs through (a letter a tenth of a second, `a` dark), its loop of sound, where it starts in
//   the string. Used, they come and go; a light may go again by itself after one run.
// - **Alarm boxes** (`alarm_box`): a switch on the wall. On, the lights it names run and wail
//   everywhere; boxes of one team go on and off together. Shot, it bursts, falls still and stays
//   so.
// - **Coils** (`shooter_tesla`): bolts drawn from it to a spot it names. They hurt nobody here.
// - **Searchlights** (`misc_spotlight`), which a shot puts out; **jets of flame**
//   (`props_flamethrower`), which burn from one use to the next; **puffs of dust** (`props_dust`).
// - **Snow and bubbles** (`misc_snow*`, `misc_bubbles*`): a column as deep as the way is clear,
//   told on and off as the player comes to see it and stops.
// - **The scene behind the sky** (`props_skyportal`), and the **stand-ins** (`misc_vis_dummy`)
//   which, when seen, have what they name sent.
//
// ge:summary Return to Castle Wolfenstein's lights, glows, alarms, coils, snow and sky scene
// ge:keywords rtcw corona dlight alarm_box shooter_tesla misc_spotlight props_flamethrower
// ge:keywords props_dust misc_snow misc_bubbles props_skyportal misc_vis_dummy light-style
// ge:skill shooter
// ge:test tests/rtcw_game_lights_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "shooters_edge/games/rtcw/server/rtcw_spawn.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;

// Single player's entity types, events and texts these tell their clients by.
inline constexpr int32_t kRtcwTypeCoil = 13, kRtcwTypeSearchlight = 14, kRtcwTypeAlarm = 16,
                         kRtcwTypeGlow = 17, kRtcwTypeFlameJet = 39;
inline constexpr int32_t kRtcwSpEventWrecked = 85, kRtcwSpEventSnowOn = 105,
                         kRtcwSpEventSnowOff = 106, kRtcwSpEventDust = 131;
inline constexpr int32_t kRtcwSpTextSkyScene = 30, kRtcwSpTextParticles = 736,
                         kRtcwSpTextLights = 880, kRtcwSpTextSplines = 1072;
// An entity whose fire is lit.
inline constexpr int32_t kRtcwFlagFiring = 0x100;

struct RtcwFitting {
  int32_t entity = 0;
  int32_t due_ms = -1;   // level ms it next acts by itself (-1: it does not)
  int32_t since_ms = 0;  // a jet's: level ms its flame was last fed
  int32_t health = 0;    // left; 0: no blow does anything to it
  int32_t sound = 0;     // a light's loop, by number
  int32_t offset = 0;    // where in its levels a light starts
  bool settled = false;  // what it names has been looked up, and its text told
  bool on = true;        // an alarm's: it still works; snow's: the player sees it
  std::string levels;    // a light's
};

struct RtcwFittings {
  std::vector<RtcwFitting> all;
  int32_t used = 0;
};

// Entity `e.number` set up from its spawn; false when it is no fitting.
bool rtcw_fitting_spawn(RtcwGameRules& r, const RtcwSpEntity& e);
// The fitting `entity` used on behalf of the client `user` (-1: nobody's); false when it is none.
bool rtcw_fitting_use(RtcwGameRules& r, int32_t entity, int32_t user);
// The alarm box `entity` pressed by the player in `slot`; false when it is none.
bool rtcw_fitting_ahead(RtcwGameRules& r, int32_t entity, int32_t slot);
// Whether a blow can do something to `entity`.
bool rtcw_fitting_frail(const RtcwGameRules& r, int32_t entity);
// A blow at `entity`; true when it is one of those.
bool rtcw_fitting_harm(RtcwGameRules& r, int32_t entity, int32_t attacker, int32_t damage);
// Each frame: what is due.
void rtcw_fittings_frame(RtcwGameRules& r);

}  // namespace shooters_edge::server
