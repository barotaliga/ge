// QUAKEWORLD'S COACHES: the engine's coach (engine/server/coach.hpp) on a QuakeWorld server whose
// own program plays, beside captain mode (qw_captains.hpp). A spectator asks `coach <team>` in the
// warmup of a team game (teamplay on, the lobby's warmup), the seated players answer `yes`, and he
// coaches that team: its team chat both ways and his tracking held on its players.
//
// THE TEAMS a QuakeWorld player has are the names in his user info, not seats, so the coach's two
// sides are named here: the first two team names the seated players carry, in slot order, each
// kept while a player carries it or a coach coaches it, so a team keeps its side (and its coach)
// while it plays. `coach 1`, `coach a`, `coach red` and the team's own name all name the first.
//
// THE CHAT: a `say_team` of a coach, or of a player on a team that has one, goes the engine's chat
// route (engine/server/chat.hpp) with the coach on his team: he reads every team line of its
// players, and his own reaches them as "(Coach <name>): <text>". Every other line is left to the
// program.
//
// THE CAMERA: a coach tracking (`ptrack`) a player of the other team is moved on to the next of his
// own team's players at the next frame, and to none when his team has none on the server.
//
// While a coach election is open, a `vote` waits ("A coach election is under way...").
//
// ge:summary QuakeWorld's coaches: the engine's coach over QuakeWorld's team names, chat, tracking
// ge:keywords qw-coach coach coaches uncoach coach-election team-coach qw_coach_line qw_coach_frame
// ge:keywords coach-chat coach-track ptrack say_team
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_coach_test.cpp
#pragma once

#include <array>
#include <string>

#include "console/cvar.hpp"
#include "server/coach.hpp"
#include "server/match.hpp"

namespace shooters_edge::net {

struct QwServer;

struct QwCoach {
  ge::server::Coaches book;
  std::array<std::string, 2> team;  // the first side's and the second side's team name ("": none)
  bool was_warmup = true;           // the lobby's phase last frame was the warmup
};

// What one call needs of the game.
struct QwCoachGame {
  QwServer* qw = nullptr;
  const ge::server::Lobby* lobby = nullptr;   // sv_lobby's (null: no warmup, so no election)
  const ge::console::Cvars* cvars = nullptr;  // the rules' (sv_spectalk, sv_sayteam_to_spec)
  bool team_mode = false;                     // teamplay on
  bool in_match = false;                      // a match or its countdown (the chat's phase)
  bool vote_open = false;                     // another vote is open
  double now = 0;                             // the server's clock, s
  bool (*admin)(const void* ctx, int slot) = nullptr;  // an administrator (the referee's book)
  const void* admin_ctx = nullptr;
};

// A client's line: true when it was the coaches' (said and done).
bool qw_coach_line(QwCoach& c, const QwCoachGame& g, int slot, const std::string& line);
// Once a frame: the sides named, coaches and candidates gone or seated stopped, the election's
// time, the match's start, and each coach's tracking held on his team.
void qw_coach_frame(QwCoach& c, const QwCoachGame& g);
// The team name `slot` coaches ("": none).
std::string qw_coach_team(const QwCoach& c, int slot);

}  // namespace shooters_edge::net
