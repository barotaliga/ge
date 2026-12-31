Status: done
Milestone: **Every weapon of Return to Castle Wolfenstein held beside the original**: rounds, rate, spread, damage, reload, heat and kick measured in both programs, in the campaign and in matches, with the fire a server judges itself and what the guns sound like in the hand
Exit: `rtcw-weapons` fires each gun and its numbers agree with the original's; the flamethrower and the tesla harm on the server; the weapons' ledger rows say done or what is left
Labs: `rtcw-weapons`

**Measured (2026-12-22).** The original fired each gun for 4.5 s at a far wall, its impacts and
clips read every 50 ms, and the lab did the same with ours. One fault showed on every gun: a round
was spread by the kick of its own shot, so all of them sprayed twice as wide as they should. A round
now goes by how steady the aim was before the move that fired it (`RtcwGameRules::aim_was`).

| gun | rounds in 4.5 s, original / ours | furthest aside at 8192, original / ours |
| --- | --- | --- |
| Luger | 9 / 9 | 236 / 239 |
| Luger silenced | 9 / 9 | 268 / 355 |
| Colt | 9 / 9 | 276 / 273 |
| Dual Colts | 16 / 16 | 269 / 273 |
| MP40 | 32 / 32 | 977 / 984 |
| Thompson | 30 / 30 | 229 / 329 |
| Sten | 20 / 20 | 951 / 991 |
| Mauser | 4 / 4 | 56 / 55 |
| .30 rifle | 4 / 4 | 69 / 68 |
| FG42 | 20 / 20 | 657 / 765 |
| MP40, in a match | every 100 ms / the same | 393 / 396 |
| Venom, in a match | first after 800 ms, then every 50 / the same | 583 / 588 |

Each is the furthest of a few random rounds, so two runs of one program differ by as much. The lab
sends a command each 11 ms, as the original's frames run: a gun's heat is kept in whole numbers, so
the Sten overheats after fewer rounds when the steps are of 10 ms.

**Fire judged by the server.** The campaign's flamethrower, the fire traps, a burning zombie's breath
and the tesla find whom they reach on the server (`server/rtcw_game_fires.hpp`), and a match's
flamethrower does too (`server/rtcw_match_flames.hpp`): the original asks each player's own program.
The stream itself is one thing for the server and the picture (`defs/rtcw_fire.hpp`).

**Heard and seen.** The flamethrower's hiss, jet and roar, the Venom of others winding up and down and
the tesla's zaps (`client/rtcw_gun_voices.hpp`); bubbles behind a match's rounds and missiles under
water; a match's panzerfaust no longer shakes the camera.

## Lifts

M77ej (the stream of fire), M77ek (one gun range for every game). A loop that grows louder while it
plays is M77cu: `client/demos/demo_sound.cpp` reads the loudness only where a loop starts, so the
flamethrower's hiss moves to a fresh seat instead (`RtcwGunVoices::seats`).

## The head where the pose has it

A character's figure is stepped on the server too (`server/rtcw_body_joints.hpp`), by what every
client is told of it, so the server knows where the head, the chest and the limbs a player sees are.
Five rules go by it, as in the original:

- **The box** reaches 11 over the head, wherever the pose holds it, if there is room.
- **The head** a round is held to is a box about the head, not about the eyes of someone who stands.
- **The part struck**, which picks the flinch, is the joint nearest to the round.
- **A character sees** from its head, and the way its head looks.
- **A dead body** whose head lies in a wall is pushed out of it, and one on a slippery floor (the
  makers' word for stairs) slides down until its head meets something.

Only a skeletal figure has joints, and only near the player: elsewhere a character goes by its box.
The original goes by standing eyes for 4 s after a load, because a load loses the poses; ours are in
the save, so there is no such wait.

How high the box reached in the first 13 seconds of four levels, the original stepped with its agent
tools and ours with `make lab LAB=rtcw-levels ARGS="--content=<packs> --maps=crypt1 --watch=12"`
(48 is a standing man's box; a breath moves a head by one or two):

| Level | Character | Original | Ours |
| --- | --- | --- | --- |
| crypt1 | cine1_nazi1, cine1_nazi2 | 46.9 to 48.5 | 46.9 to 48.5 |
| crypt1 | cine1_nazi3 | 46.7 to 48.5 | 47.2 to 48.5 |
| escape1 | cine1_nazi1 | 48.2 to 48.6 | 48.2 to 48.8 |
| escape1 | cine1_bj | 78.0 | 78.0 |
| swf | cine_death | 51.4 to 51.7 | 51.3 to 51.7 |
| swf | cine_nazi1 | 46.1 to 47.8 | 44.6 to 47.8 |
| swf | cine_nazi2 | 45.7 to 47.3 | 44.3 to 47.8 |
| village1 | nazi0, nazi1 | 46.9 to 48.5 | 46.9 to 48.5 |
| village1 | nazi2 | 45.6 to 48.3 | 45.9 to 48.5 |
| village1 | gunner1 | 45.7 to 48.2 | 44.8 to 48.4 |

## What is seen from where

The comparison found three characters the original leaves out of sight, behind shut doors, and ours
did not: the rules asked the map nothing about what can be seen from where, so every place saw every
other. `server/rtcw_sight.hpp` answers now, by the map's visibility and the doors that are shut. The
characters' looks and shots, the camera, the columns of snow, the sounds of doors, the match's place
names and the joints go by it, and the same characters are in view as in the original on all four
levels. A save keeps which areas each open door joins, so a level loaded with a door open shows what
is behind it.

## Not taken

- **The venom soldiers' gas grenades.** Every level that has a venom soldier gives it a venom gun or a
  flamethrower alone, so nobody throws one.
- **The stim soldier**, on no level.
- **`g_userAim 0`**, the narrower spreads of old: a makers' switch ([`M77h.md`](M77h.md), what the
  campaign leaves out).

`g_antilag` is in (M77eu). `cg_drawFPGun` is not taken: `r_viewmodel` is the one switch for it in every game.
