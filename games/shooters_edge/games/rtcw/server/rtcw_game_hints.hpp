// WHAT THE PLAYER IS TOLD HE LOOKS AT in Return to Castle Wolfenstein's campaign: the icon under
// the crosshair (`cursor_hint`, defs/rtcw_sp_hints.hpp) and the number that goes with it.
//
// - Looked up ten times a second (`rtcw_hints_look`, after the player's move), along the line he
//   looks: each thing within the reach that suits it, a door from as far as it can be used, a
//   friend from far off, for the client holds its fire at one.
// - A thing's kind says the hint; a use area shows what it works; a map's `cursorhint` key says
//   another, or none.
// - **The way out** is an unseen brush that ends the level: looked at, it says whether it can be
//   left yet, and the mission's figures are sent anew for the page that opens then.
// - **The knife** behind a man's back: while that hint shows, a stab kills (rtcw_game_arms.hpp).
// - Through a scope only what is worth knowing from afar is said.
//
// ge:summary Return to Castle Wolfenstein's cursor hints in the campaign: what is looked at
// ge:keywords rtcw cursor-hint cursorhint exit noexit endmap crosshair knife-from-behind friendly
// ge:keywords rtcw_hints_look rtcw_look_ahead
// ge:skill shooter
// ge:test tests/rtcw_game_hints_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "shooters_edge/games/rtcw/server/rtcw_entity.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;

// What lies ahead of the eye of the player in `slot`, leaning or not, no further than `reach`,
// among things of `contents`.
RtcwTrace rtcw_look_ahead(const RtcwGameRules& r, int32_t slot, float reach, int32_t contents);
// The same, past the entity `past` and not past the player's own body, which no line from its eye
// enters.
RtcwTrace rtcw_look_past(const RtcwGameRules& r, int32_t slot, float reach, int32_t contents,
                         int32_t past);

// The first thing still there that `name` names, -1: none.
int32_t rtcw_hint_meant(const RtcwGameRules& r, std::string_view name);

// The hint of the player in `slot` looked up anew once it is due.
void rtcw_hints_look(RtcwGameRules& r, int32_t slot);

}  // namespace shooters_edge::server
