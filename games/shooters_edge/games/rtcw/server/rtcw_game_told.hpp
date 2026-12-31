// The things Return to Castle Wolfenstein's rules tell every client who can see the place: a round
// striking a wall, a body falling. Each is an entity of its own that carries one event, sent for a
// second and then gone; its number rests a second more before it carries another, so no client
// mistakes the new one for the old.
//
// Events, entity types and texts are named by the campaign's numbers in both games; what is told
// in multiplayer carries multiplayer's (defs/rtcw_numbers.hpp). `rtcw_set_text` alone takes the
// number as it is.
//
// ge:summary Return to Castle Wolfenstein's event entities: one event told at a place, a second
// ge:summary long, their numbers rested and used again
// ge:keywords rtcw event-entity temp-entity told impact obituary entity-number reuse
// ge:skill shooter net
// ge:test tests/rtcw_game_harm_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/rtcw/server/rtcw_entity.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;

// An entity whose type is this or more carries the event it is above it by.
inline constexpr int32_t kRtcwTypeEvents = 40;

// Single player's events that are told this way.
inline constexpr int32_t kRtcwSpEventFleshHit = 70, kRtcwSpEventWallHit = 71,
                         kRtcwSpEventBladeHit = 72, kRtcwSpEventBladeMiss = 73,
                         kRtcwSpEventVenom = 75, kRtcwSpEventObituary = 86;

struct RtcwTold {
  int32_t entity = 0;
  int32_t since = 0;  // level ms it was told, or fell silent
  bool heard = true;  // still being sent
  bool lent = false;  // it is a missile's until given back
};

// `event` told at `at` (cut to whole units): the entity, linked, for the caller to say the rest on.
RtcwEnt& rtcw_tell(RtcwGameRules& r, sh::Vec3f at, int32_t event);
// A number for a longer life (a missile's), its entity cleared and not yet linked; and its end.
RtcwEnt& rtcw_borrow(RtcwGameRules& r);
void rtcw_give_back(RtcwGameRules& r, int32_t entity);
// `event` said by `e` itself; and, each frame, its words forgotten a second after the last.
void rtcw_tell_on(RtcwGameRules& r, RtcwEnt& e, int32_t event, int32_t parm);
void rtcw_hush(RtcwGameRules& r, RtcwEnt& e);
// Each frame: what has been told for a second falls silent.
void rtcw_told_frame(RtcwGameRules& r);

// `event` said by the player in `slot`, to itself and those who see it.
void rtcw_tell_player(RtcwGameRules& r, int32_t slot, int32_t event, int32_t parm);
// The campaign's entity type `type` as this game numbers it.
int32_t rtcw_type_of(const RtcwGameRules& r, int32_t type);

// Config text `n`, sent to the clients when it changes.
void rtcw_set_text(RtcwGameRules& r, int32_t n, std::string text);
// The campaign's text `n`, wherever this game keeps it (nowhere: it goes unsaid).
void rtcw_say_text(RtcwGameRules& r, int32_t n, std::string text);
// The number a client loads the file `name` by, from the texts after `first`; 0 with none left.
int32_t rtcw_file_number(RtcwGameRules& r, int32_t first, std::string_view name,
                         int32_t most = 256);

}  // namespace shooters_edge::server
