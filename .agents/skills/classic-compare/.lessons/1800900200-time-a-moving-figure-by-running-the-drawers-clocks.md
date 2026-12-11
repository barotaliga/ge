---
title: To match a moving figure, run the drawer's own clocks over the frames and search; do not work the timing out by formula
date: 2026-12-04
scope: games/shooters_edge/q3/labs/gpu_se_q3_world_lab.cpp, games/shooters_edge/q3/labs/gpu_q3_look_lab.cpp, porting/parity/q3-look
concepts: [q3-figure, clip, part-clock, timing, third-person, pixel-match, q3-look, se-q3-world, shadow, marks]
---

A Quake III figure's part starts a new clip only when the frame it was coming to has shown, so
how far into a clip the legs are in a frame hangs on every frame drawn before it: when the
drawer first saw the figure sets the standing clip's frame grid, the grid sets when a run
begins, a run's grid sets when a jump begins. The game's frame tells none of that.

What worked, in two steps:

1. **The look lab finds each part's time into its clip** (`q3-look --legs --torso`): the clips
   are given, each part's time is searched 8 ms then 1 ms a step for the nearest frame. The
   stage has to let one part's time move without moving the other's: with one shared end time
   the legs' phase fell on the standing clip's 66 ms grid and jumps scored 95% in plateaus.
   Give the legs their clip at a fixed moment, find when the clip really began, then take the
   frame that long after.
2. **The window lab times the rules' run to those numbers** (`se-q3-world --figure --act
   --legs-ms --torso-ms`): it plays the commands through the game's rules, runs
   `q3_pose_figure`'s clocks over the frames exactly as the drawer will (`clocks_over`), tries
   the standing frames in front a millisecond apart through one round of the standing clip, and
   corrects how long the figure has been at it by what is left. A formula per kind of clip was
   tried first and broke on the first chain (a land after a jump, a death after a rocket's
   flight); the dry run needs no cases.

Traps on the original's side (`porting/parity/q3-look/shots.sh`, `clip` mode):

- **The blob shadow is a mark.** With marks off the shadow is silently gone. Marks stay off
  while the action plays (no burn from a rocket) and go on for the one frame kept with the
  shadow, after the world has stopped: a shadow is laid anew each frame, a burn is not.
- **The suicide command bursts the body.** A body that stays needs a death above the gib
  limit: the figure's own rocket at its feet with Quad Damage and no knockback.
- **A dead player's view angles are its last spawn's**, and its camera looks at what killed
  it: neither tells where it looked. Give the lab the angles it was set down with (`--from`'s
  pitch and yaw) and find the camera's yaw from where the eye stands.
- **The camera behind a figure looks from its real eye height** (crouched 12, dead -16), not
  the standing 26.
- **The state file's speed is the last snapshot's**, up to 50 ms old, while the place is the
  server's now. A figure leans by its speed, so a running jump stood 0.4% apart until the lab
  tried the lean a few units a second either way and kept the nearest (`.speed-ahead`).
- **A player's speed is rounded to whole units after every command**, so acceleration in the
  air hangs on how long each command is (2.49 a frame rounds down, 2.94 rounds up). Rules
  stepped at another command length reach the same frame a few units a second apart: that is
  the game, not a fault to fit away.
- **With the jump key still down the original's run jumped again some 30 ms after landing**
  (the state showed it in the air with speed upward; our rules, sent a held key, stay down).
  Whether the frame caught it hung on the frames' lengths, so it came and went between runs.
  Read the state file before the pixels, and take a landing with the key let go in the air
  (`+moveup; -moveup` in `clips.txt`).
- **A part can wait on the rules' own frames.** A rocket bursts on a rules frame, 50 ms apart,
  and how long after the shot that comes the game's frame does not say: with legs and torso
  still apart after the timing, the lab moves the rules' frames against the commands
  (`frames-ahead`) until both are on time (a dying body 97.9% to 99.6%).
- **Fit the torso again for a dead figure.** Both parts play a death, and they are seldom on
  the same frame of it.
- **What a dying player throws is thrown at random** (its weapon, a power-up): leave tossed
  items out of both pictures' score or the body's match is hidden under them. The score plum
  is born when the client gets its snapshot, so it stands a few pixels from one born with the
  death.
