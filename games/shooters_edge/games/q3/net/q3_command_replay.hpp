// A QUAKE III ARENA PLAYER'S RECORDED COMMANDS RUN AGAIN THROUGH THE MOVE: what a trainer does with
// a server's recording (engine/replay/commands.hpp's track, filled by q3_serve.cpp's `arrived`).
// A keyframe holds every player's whole state (q3_tv.hpp); from there the player's commands, as
// the track keeps them, are made back into the game's commands and run through the very move the
// server runs (games/q3/defs/q3_move.hpp) over the level. Where nothing else touched the player (no
// hit pushed him, no teleporter, no lift, nobody stood in his way) he lands on the place, the speed
// and the time each later frame of the recording shows, to the bit.
//
// THE TIME: the track keeps each command's length as the time since that player's command before
// (`msec`), so a command's own time is the time of the state the replay stands on plus its length.
// The first command after a keyframe follows the one the keyframe's state ran last
// (`command_time`). The server holds a command's time to its clock's window (one second behind,
// 200 ms ahead); the replay is handed the clock (`now_ms`, the server's time when the command was
// run) to do the same.
//
// THE VIEW: the track keeps the angles as degrees, each exactly a command's 16-bit turn, so the
// turn is got back whole (rounded to the nearest turn).
//
// THE OTHERS IN THE WAY: a player run alone passes through the others. The match's replay
// (`Q3MatchReplay`) runs every player's commands in the track's order, the order the server ran
// them, each against the level and the others' boxes where the replay has them then.
//
// WHAT THE COMMANDS CANNOT SAY: a hit's push, a teleporter, a death and a fresh start move a player
// by the rules, not by his own commands. A frame of the recording that shows one of them
// (`q3_moved_by_rules`: a hit's push or a new damage, the teleport mark flipped, a change of move
// type) is where a
// replay takes his state off the recording again (`q3_match_replay_take`) and runs on from there.
//
//   Q3CommandReplay r;  r.state = <a player's state off a keyframe>;
//   q3_command_replay_run(r, recorded, now_ms, world)   each of his later commands, in order
//   Q3MatchReplay m;  m.solids.map = <the level's collide>;  q3_match_replay_start(m, players)
//   q3_match_replay_run(m, recorded, now_ms)            each command of the track, in order
//
// ge:summary A Quake III Arena player's recorded commands run again through the move from a
// ge:summary keyframe
// ge:keywords q3 commands-track replay-inputs keyframe player-state move trainer usercmd rebuild
// ge:keywords q3_command_of q3_command_replay_run demo-inputs
// ge:skill replay shooter
// ge:test tests/shooters_edge_q3_command_replay_test.cpp
#pragma once

#include <array>
#include <cstdint>

#include "replay/commands.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/net/q3_predict_solids.hpp"

namespace shooters_edge::net {

// The game's command a recorded one was, made for `server_time`.
ge::classic::Q3Command q3_command_of(const ge::replay::PlayerCommand& c, int32_t server_time);

struct Q3CommandReplay {
  ge::classic::Q3PlayerState state = {};  // the player as the keyframe had him, then moved on
  ge::classic::Q3Feel feel{};             // the server's (its defaults unless a ruleset changed it)
  bool no_footsteps = false;
  int32_t sent_time = 0;  // the time his last command was made for (0: the state's own time)
  int64_t run = 0;        // commands run
  int64_t idle = 0;       // commands that covered no time and were not run
  ge::shooter::Vec3f mins{-15, -15, -24}, maxs{15, 15, 32};  // his box, as his last move left it
};

// One recorded command run, the server's clock `now_ms` when it was.
void q3_command_replay_run(Q3CommandReplay& r, const ge::replay::PlayerCommand& c, int32_t now_ms,
                           const ge::classic::Q3World& world);

struct Q3MatchReplay {
  Q3SolidWorld solids;  // `map` set by the caller; the players' boxes filled as they move
  std::array<Q3CommandReplay, ge::classic::kQ3MaxClients> players = {};
  std::array<bool, ge::classic::kQ3MaxClients> in = {};  // the keyframe had him
};

// Every player the keyframe had (`present[n]` and his state `states[n]`) set to run on.
void q3_match_replay_start(Q3MatchReplay& m, const bool* present,
                           const ge::classic::Q3PlayerState* states, int count);
// One command of the track run, the others in the way; one for a player not in is passed by.
void q3_match_replay_run(Q3MatchReplay& m, const ge::replay::PlayerCommand& c, int32_t now_ms);

// Whether the rules moved the player between two recorded states of his (a hit, a teleporter, a
// death or a fresh start), so his commands alone cannot take him from `before` to `after`.
bool q3_moved_by_rules(const ge::classic::Q3PlayerState& before,
                       const ge::classic::Q3PlayerState& after);
// Player `n` taken off the recording again: his state now `state`, his clock its time.
void q3_match_replay_take(Q3MatchReplay& m, int n, const ge::classic::Q3PlayerState& state);

}  // namespace shooters_edge::net
