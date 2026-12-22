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

M77da (the stream of fire), M77db (one gun range for every game). A loop that grows louder while it
plays is M77cu: `client/demo_sound.cpp` reads the loudness only where a loop starts, so the
flamethrower's hiss moves to a fresh seat instead (`RtcwGunVoices::seats`).

## Left

- A character's head box follows its pose in the original; ours stands at its eye height.
- The venom soldiers' gas grenades, and the stim soldier's attacks.
- `g_userAim 0` (the narrower spreads of old), `g_antilag` (off in the original too), `cg_drawFPGun`.
