// QUAKE III ARENA'S SCOREBOARD AS A LIST: the board the scores key holds up, and that comes up by
// itself on a death and at a level's end, worked out from the scores the server sent into the
// same pictures, lines and figures on the 640 by 480 field the HUD is made of (q3_hud.hpp). Pure:
// a test or a lab runs it with nothing loaded.
//
// From the top: who fragged the player (after a death), the player's place and score (or which
// team leads), four column heads, then a line a player: a marker (a flag carried, a bot's skill, a
// handicap, a tournament's wins and losses), the head, and score, ping, minutes and name. Up to
// seven players get tall lines with big heads; more than that, short lines, seventeen at most. A
// free for all lists the players then the watchers; a team game the leading team, the other, then
// the watchers, each team over a band of its colour. The player's own line is lit in the colour
// of their place, and is added under the rest when the list had no room for it.
//
// While the key is held (or the player is dead, or the level ended) the board is solid; the key
// let go, it fades over a fifth of a second. A death's board goes at once on the next life.
//
// ge:summary Quake III Arena's scoreboard as pictures, lines and figures on the 640x480 field
// ge:keywords q3 scoreboard scores-key place-words team-bands ping fragged-by fade own-line ready
// ge:keywords q3_scoreboard_layout q3_place_words bot-skill handicap wins-losses
// ge:keywords watcher-board tourney-board q3_watcher_board_layout motd giant-letters
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_scoreboard_test.cpp
#pragma once

#include <array>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/q3/hud/q3_hud.hpp"

namespace shooters_edge::hud {

inline constexpr int kQ3BoardFadeMs = 200;

// One player's line, as the server's scores and the player's own settings give it.
struct Q3BoardRow {
  int client = 0;
  int score = 0, ping = 0, minutes = 0;  // ping -1: still connecting,
                                         // -2: watching, and nobody told it
  int team = 0;                          // 0 free, 1 red, 2 blue, 3 watching
  std::string name, head_model, head_icon;
  int bot_skill = 0;         // 1..5 a bot's, 0 a person
  int handicap = 100;        // percent; shown when under 100
  int wins = 0, losses = 0;  // a tournament's
  int flag = 0;              // carried: 0 none, 1 red, 2 blue, 3 neutral
  bool ready = false;        // pressed on at a level's end
  bool muted = false;        // by the player whose screen it is (hud/mute_sign.hpp)
};

struct Q3BoardInput {
  int time = 0;                  // ms, the clock `let_go` is on
  std::vector<Q3BoardRow> rows;  // best first, as the server sent them
  int client = 0;                // whose screen
  int own_team = 0, own_score = 0;
  int rank = 0;  // the player's place from 0, among players
  bool tied = false;
  int game_type = 0;            // 0 free for all, 1 tournament, 3 team, 4 capture the flag
  int red = 0, blue = 0;        // the teams' scores
  std::string_view fragged_by;  // who, after a death; "" no line
  bool key = false;             // the scores key is down
  bool forced = false;          // the player is dead, or the level ended
  int let_go = 0;               // ms: when the key was let go or the level ended; 0 never
  bool warm_up = false;
  // For who shows the board outside a match (the hub): every line however many, no minutes
  // when nobody told them (the names move up to the ping).
  bool whole = false, tells_minutes = true;
  bool icons = true, icons_3d = true;
  std::array<std::string_view, 4> flag_model{}, flag_icon{};  // by `flag`
};

// The board added to `out` in drawing order; false (and nothing added) when it is not up.
bool q3_scoreboard_layout(const Q3BoardInput& in, std::vector<Q3HudOp>& out);

// THE WATCHER'S BOARD: a watcher who chose the scores (`team scoreboard`) sees, in place of the
// view, black with giant white letters (32 by 48, shadowed, one colour): the server's message of
// the day (`Scoreboard` without one) centred at the top, the server's clock as `m:ss` under it,
// then from 160 down, 64 apart, each player in the match (a team game: `Red Team` and `Blue
// Team`) at the left with the score ending at 632. The scores are asked again every 2 s.
void q3_watcher_board_layout(const Q3BoardInput& in, std::string_view motd, int clock_ms,
                             std::vector<Q3HudOp>& out);

// A place in words: "1st" in blue, "2nd" in red, "3rd" in yellow (colour marks), "4th", "11th",
// "22nd" ...; `rank` counts from 1. Tied: "Tied for " before it.
std::string q3_place_words(int rank, bool tied);

}  // namespace shooters_edge::hud
