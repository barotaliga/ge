// QUAKE II'S POSES, STEPPED: the frame each body shows, stepped once a rules frame (every 100 ms)
// after the frame's moves, shots and blows. Nothing here changes the game: a pose only names a
// frame of the body's model for the world's row (and so the wire and the window).
//
// - **Players** (the player's model, 198 frames): a sequence plays one frame a rules frame from
//   its first to its last, then the body goes back to its basic loop: standing, running (any
//   sideways speed), crouched standing or crouched walking. A sequence has a priority, lowest
//   first: basic, gesture (the landing), jump, pain, attack, death, reverse (played backwards);
//   a new one starts only over a lower one, except a shot, which cuts everything below death. In
//   the air the body shows its first jump frame, then holds the second; landing plays the last
//   four. A shot plays the attack (the crouched attack when ducked); a hand grenade's throw
//   plays the wave backwards standing. A blow taken plays a pain, the three standing pains in
//   turn; a death one of three deaths in turn (or the crouched death), held on its last frame,
//   which a corpse keeps. Putting a weapon away plays the third pain backwards over its last four
//   frames; bringing one up (and every spawn) plays it forwards from its second frame. Crouching
//   or standing up cuts everything below death.
// - **Monsters**: a kind's model has its runs of frames for standing, walking, running, each of
//   its attacks, its pains and its deaths (`SqMonsterPoses`, measured from the models' frame
//   names). Standing, walking (no enemy) and running (an enemy) loop by how it moved this frame; an
//   attack starts when the monster begins one and loops while the attack lasts, holding its firing
//   frame through a burst where it has one; a pain plays once over the basic loop, never over an
//   attack; a death plays once and holds its last frame, which the corpse keeps.
// The frames and pose records are games/shooters_edge/games/q2/defs/q2_poses.hpp's; this is the
// step.
//
// ge:summary Quake II's poses stepped at 10 Hz: players' and monsters' frames by what they do
// ge:keywords q2 poses animation frames player-animation monster-animation priority pain death
// ge:keywords jump landing attack crouch corpse frame-table sq_monster_poses pose_player
// ge:skill shooter
// ge:test tests/shooters_edge_q2_poses_test.cpp
#pragma once

#include "shooters_edge/games/q2/defs/q2_poses.hpp"

namespace shooters_edge::server {

struct Q2Server;
struct Q2Monster;

// A player's pose stepped once a rules frame, at its end.
void pose_player(Q2Server& s, int slot);
// A spawned player's pose: standing, his first weapon coming up.
void pose_spawn(Q2Server& s, int slot);
// A monster's pose stepped once a rules frame, after its think.
void pose_monster(Q2Server& s, Q2Monster& m);

}  // namespace shooters_edge::server
