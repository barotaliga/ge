// THE FRAG FEED AND THE TEAM OVERLAY FED (hud/layout.hpp draws them): what the window gives the
// HUD's two opt-in tables each frame.
//
// - **The death lines** (`game_obituaries`): the game loaded's own words for a death, as the
//   feed's templates: the profile's server words (Quake's and QuakeWorld's), else the game
//   module's (`ClientModule::obituaries`, Quake II's). Called when the window opens and when the
//   player picks another game.
// - **The roster and the team's rows**, once a frame: of a server joined or a recording watched
//   (`overlay_frame` over the `DemoState`: the names and teams it was told, the team lines its
//   server sent, each player's place by the map's place names), or of the game the window hosts
//   (over the `Listen`: every player read off the server itself).
// - **A classic line's gear** (`classic_gear`): a team line with the first eight fields alone
//   carries Quake's item bits; the best weapons' word, the armour's class and the powerups' letters
//   are read off them.
//
// ge:summary Feeds the HUD's frag feed and team overlay: death lines, the roster, the team's rows
// ge:keywords hud-overlays frag-feed team-overlay game_obituaries overlay_frame classic_gear
// ge:keywords roster team-rows place-names teaminfo rlg best-weapon
// ge:skill shooter ui
// ge:test tests/shooters_edge_hud_overlays_test.cpp
#pragma once

#include <cstdint>

#include "shooter/team_overlay.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/client/place_names.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/q1/net/qw_remote_rulesets.hpp"

namespace shooters_edge::client {

// The HUD's death lines set to `game`'s (the feed cleared: its lines were another game's).
void game_obituaries(hud::Hud& hud, const profiles::GameProfile& game);
// `hud` with `game`'s death lines, set when the game loaded is another than the last asked for.
hud::Hud& game_hud(hud::Hud& hud, const profiles::GameProfile& game);

// Quake's item bits as a player's gear (q1/defs/q1_team_gear.hpp), for a team line that carries
// no words of the server's own.
ge::shooter::TeamGear classic_gear(uint32_t items);

// This frame's roster and, with the overlay on, the team's rows, for a server joined or a
// recording watched (`s`), each player placed by `places`. `team_allowed` false: no rows (a
// competition ruleset while the player plays a match).
void overlay_frame(hud::Hud& hud, const DemoState& s, const PlaceNames& places,
                   bool team_allowed = true);
// The same for the frame drawn in the window: `joined` the server joined when the frame is its
// own (the rows only where its ruleset allows them), null for a recording.
void overlay_frame(hud::Hud& hud, const DemoState& s, const PlaceNames& places,
                   const net::Remote* joined);
// The same for the game the window hosts, at `t` (the HUD's clock).
void overlay_frame(hud::Hud& hud, const Listen& l, const PlaceNames& places, double t);

}  // namespace shooters_edge::client
