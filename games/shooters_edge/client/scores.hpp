// WHAT THE SCORES KEY SHOWS, read off the game playing (menu/scoreboard.hpp,
// menu/level_screens.hpp): a match's players off the listen server's clients (each name, team and
// colours its user info's `name`, `team`, `topcolor` and `bottomcolor`, `*spectator` a
// spectator; the frags its entity's `frags` field; the ping the server's; the minutes since it
// connected; the local player slot 0), `teamplay` the server's cvar, the map's clock since the
// player entered; and a campaign's statistics (the kills, the secrets, the time on the map).
//
// WHICH SCREEN (`scores_screen`): in a campaign, the level's own ending first, else the solo
// scorebar while the key is held; in a match, the players' board while the key is held, and the
// teams' board when the player is dead (the players' board with teamplay off).
//
// ge:summary The scoreboard's rows and the level's statistics read off the listen server
// ge:keywords scores_of level_stats_of scores_screen scoreboard frags ping teamplay spectator
// ge:keywords teammate_in_game teammate
// ge:keywords topcolor bottomcolor tab showscores dead campaign match draw_scores scr_showpause
// ge:skill ui shooter
// ge:test tests/shooters_edge_scores_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/menu/level_screens.hpp"
#include "shooters_edge/menu/scoreboard.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client {

// A match's board: every client playing or watching, by slot.
menu::Scoreboard scores_of(const Listen& l);
// Whether another player on the local player's team is playing (teamplay on, not watching).
bool teammate_in_game(const menu::Scoreboard& board);
// A campaign's statistics now: the time on the map frozen at the level's end.
menu::LevelStats level_stats_of(const Listen& l);

enum class ScoresScreen : uint8_t { none, players, teams, solo };
// What the scores key (`held`, +showscores), the teams' key (`teams_held`, +showteamscores) and
// the game playing show; none in Quake II, whose rules draw its screens.
ScoresScreen scores_screen(const Listen& l, bool held, bool teams_held = false);

// That screen drawn over the game: a campaign's intermission or text, else its solo scorebar
// (and the level's statistics with `level_stats`, `scr_levelstats`); a match's players' board, or
// the teams' board when the player is dead. `board` keeps the board's columns for the session;
// `bar_unit` the status bar's size as the HUD drew it (hud::status_bar_unit), the strip's too.
void draw_scores(ge::ui::DrawList& dl, const Listen& l, const menu::ClassicArt& art, int w, int h,
                 bool held, bool level_stats, menu::BoardView& board, bool teams_held = false,
                 bool show_pause = true, double print_speed = kPrintSpeed, float bar_unit = 0);
// A co-op game joined over the network at its level's end (the program's intermission and
// finale, read from the stream as `ds` keeps them): the intermission's figures, or the finale's
// title and text typed out; false (nothing drawn) at any other time, and for a match. The pause
// picture too while the server has the game paused.
bool draw_joined_level_end(ge::ui::DrawList& dl, const DemoState& ds, const menu::ClassicArt& art,
                           int w, int h, double print_speed = kPrintSpeed);

}  // namespace shooters_edge::client
