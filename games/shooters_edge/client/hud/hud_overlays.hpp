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
// - **The place line** (`place_line`): where the viewer stands, in words, while `hud_element place
//   show` is 1.
//
// ge:summary Feeds the HUD's frag feed and team overlay: death lines, the roster, the team's rows
// ge:keywords hud-overlays frag-feed team-overlay game_obituaries overlay_frame classic_gear
// ge:keywords roster team-rows place-names teaminfo rlg best-weapon
// ge:skill shooter ui
// ge:test tests/shooters_edge_hud_overlays_test.cpp
#pragma once

#include <cstdint>

#include "shooter/team_overlay.hpp"
#include "shooters_edge/client/chat/place_names.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace shooters_edge::client {

class GameScreen;

// The HUD's death lines set to `game`'s (the feed cleared: its lines were another game's).
void game_obituaries(hud::Hud& hud, const profiles::GameProfile& game);
// `hud` with `game`'s death lines, set when the game loaded is another than the last asked for.
hud::Hud& game_hud(hud::Hud& hud, const profiles::GameProfile& game);

// Quake's item bits as a player's gear (games/q1/defs/q1_team_gear.hpp), for a team line that
// carries no words of the server's own.
ge::shooter::TeamGear classic_gear(uint32_t items);

// This frame's roster and, with the overlay on, the team's rows, for a server joined or a
// recording watched (`s`), each player placed by `places`. `team_allowed` false: no rows (a
// competition ruleset while the player plays a match; the window asks the server joined,
// `net::remote_team_overlay_allowed`). `watching` false: no watcher's lines (a server joined to
// play, not to watch: `net::remote_watching`).
void overlay_frame(hud::Hud& hud, const DemoState& s, const PlaceNames& places,
                   bool team_allowed = true, bool watching = true);
// After `own` drew the recording's or the server's HUD (null: no game's own screen did): the
// watcher's two lines emptied where that screen tells them itself (GameScreen::says_watched).
void own_screen_says(hud::Hud& hud, const GameScreen* own);
// `overlay_frame` for the game the window hosts, at `t` (the HUD's clock).
void overlay_frame(hud::Hud& hud, const Listen& l, const PlaceNames& places, double t);

}  // namespace shooters_edge::client
