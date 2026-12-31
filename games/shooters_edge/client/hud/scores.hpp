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

#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/window/controls.hpp"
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
// `bar_unit` the status bar's size as the HUD drew it (hud::status_bar_unit), the strip's too
// (below 0: no strip, the board alone, and a campaign's figures on the level card).
void draw_scores(ge::ui::DrawList& dl, const Listen& l, const menu::ClassicArt& art, int w, int h,
                 bool held, bool level_stats, menu::BoardView& board, bool teams_held = false,
                 bool show_pause = true, double print_speed = kPrintSpeed, float bar_unit = 0);
// A co-op game joined over the network at its level's end (the program's intermission and
// finale, read from the stream as `ds` keeps them): the intermission's figures, or the finale's
// title and text typed out; false (nothing drawn) at any other time, and for a match. The pause
// picture too while the server has the game paused.
bool draw_joined_level_end(ge::ui::DrawList& dl, const DemoState& ds, const menu::ClassicArt& art,
                           int w, int h, double print_speed = kPrintSpeed);

// A DEMO WATCHED OR A GAME JOINED: the scores key off what the stream carries. Whether it is a
// match (the server's `deathmatch`, else more than one client); its players' board (each named
// slot's frags, team, colours, ping, packet loss and minutes on the server, the recording's own
// slot marked).
bool watched_match(const DemoState& ds);
menu::Scoreboard scores_of(const DemoState& ds);
// What it shows: while `held` (or `teams_held`) a single-player game's solo strip, a match's
// players' or teams' board; unasked, while the player himself is dead (never one a watcher
// follows) and at a match's end, the teams' board (the players' with teamplay off). None at a
// single-player level's end, whose screens are its own, and in a game that draws its own board
// (Quake II's layouts, a module's view).
ScoresScreen watched_scores_screen(const DemoState& ds, bool held, bool teams_held = false);
// That screen drawn: the solo strip (its kills and secrets, the level's clock and title), or the
// board with its strip; `level_stats` (scr_levelstats) adds the solo level card, as on a map
// played here.
void draw_watched_scores(ge::ui::DrawList& dl, const DemoState& ds, const menu::ClassicArt& art,
                         int w, int h, bool held, bool teams_held, menu::BoardView& board,
                         float bar_unit = 0, bool level_stats = false);
// Both over a watched stream, a demo or a game joined: the level's end (the intermission, the
// finale), else what the score keys (`keys`: +showscores, +showteamscores) hold up; a spectator
// following nobody has his strip in the bar's place (menu::draw_spectator_bar). `scores_on`
// false (scr_draw2d 0 or 3, as on a map played here): the score keys hold nothing up.
// `level_stats` (scr_levelstats): a single-player stream's level card, as on a map played here.
void draw_watched_screens(ge::ui::DrawList& dl, const DemoState& ds, const menu::ClassicArt& art,
                          int w, int h, double print_speed, const ControlSettings& keys,
                          menu::BoardView& board, float bar_unit, bool scores_on = true,
                          bool level_stats = false);

}  // namespace shooters_edge::client
