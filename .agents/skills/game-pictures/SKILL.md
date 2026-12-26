---
name: game-pictures
description: "Use to TAKE A PICTURE of a game in gameengine2: a spot on a map staged and drawn headless (`se-client --game --map --views`, Fall Line's labs), the same spot in the original classic game, a moment of a recorded demo (`-demovideo --from`), a frame of the live window (a recipe), before-and-after of one setting, side-by-sides and crops for a report. Says which tool answers which question, the units each takes, and what each one must not touch (the player's own settings). Load it before you look at a bug a player shows in a screenshot, and before any picture you would otherwise script by hand."
---

# Game pictures

A player's screenshot is a question about a place, a moment and a look. Answer it with a picture
of the same place, moment and look, made by a tool that repeats, never by hand in the window.
Pick the tool by what is fixed in the question:

| The question is about | Tool | Units and notes |
| --- | --- | --- |
| A SPOT on a map (a wall, a crate, a light) | `build/<preset>/labs se-client --game=<folder of packs> --map=<name> --views="x,y,z,yaw,pitch;..."` | The map's own units and the game's degrees (Quake: pitch positive looks down). Headless, ~20 s a map, the classic and the modern look side by side, the player's settings untouched. A Quake II spot behind a door from the last one: add `--settle=8`, so a server frame runs and the areas shown follow the player (else the eye sees the map from outside) |
| PEOPLE DOING SOMETHING there (a body on fire, a weapon firing, a sign over a head), or a thing used or broken | `build/<preset>/labs se-stage --game=<q1\|q2\|q3\|rtcw> --basedir=<the folder of the game's folder> --map=<name> --at="x,y,z,yaw,pitch" --body="x,y,z,yaw" --burn=1` (or `--weapon=7 --fire=1`, `--use=1`, `--break=1`, `--sign=<line>`) `--moments=0.5,1`; WHAT IT FEELS LIKE to be hit: `--stand=1` (the camera's player on his feet and mortal), `--turn=1.2` (the bodies fire one shot each in turn), `--fall=<units>`, `--keep=<file>` (his recording, filmed by `se -demovideo`) | The game's own server and our client, over a simulated network, so a `cr_` setting works too (`--server="cr_items q3"`). `--at` is the camera's eye, `--body` a player's origin. The JSON names what was used and broken. A game to come adds one file of hooks (`labs/stage_hooks.hpp`) |
| One SETTING's effect at that spot | the same with `--cvars="r_relief 0"` (the modern side) or `--before="<cvars>"` (left side drawn modern with those) | One switch per run; crop and stack the two |
| What the ORIGINAL game shows there | `classic-compare` skill: `scripts/original.sh` with `POS` and `ANGLES` | Its eye is 22 units over the origin; the GL renderer's picture is darker than the game seen on a screen |
| A MOMENT of a recorded demo | `build/<preset>/se +set fs_basegame <id> [+set <cvar> <v>] -demovideo <demo> <out.mp4> --fps=30 --from=<s> --seconds=<n>`, then `ffmpeg -ss <t> -i out.mp4 -frames:v 1 f.png` | The demo's clock from its start; `+set` works for one run |
| MOTION (a flicker, a shimmer) | the demo export at 30 fps, then consecutive frames tiled (`ffmpeg ... -vf "crop=...,tile=4x2"`) and a region's mean per frame (`scale=1:1:flags=area`) | A flicker shows as a jump in the region's mean or a pattern that moves against the wall |
| MENUS, the console, a joined server | `window-recipes` skill | Opens a real window; read its rule below |
| Fall Line | its labs (`make lab LAB=world`, `ge shot`) | |

Where a player's demo moment must become a staged spot, read the player's place out of the demo
(the recording's own player state) and give it to `se-client --views`: then every switch can be
tried at that exact spot in seconds.

## Rules that cost a round each

- **A window run saves its settings into the player's config.** Every `set` a recipe makes, and
  every `+set` on the window's command line, is written to the player's `config.cfg` when the
  window quits (cfg_save). Never stage pictures through the player's window with settings the
  player did not choose; use `se-client` or the demo export, which keep their own. If a recipe
  must change a setting, its last lines set the player's values back before `quit`.
- **A player's look is their config plus the cache.** The modern look reads the classic-enhance
  cache (`GE_CLASSIC_CACHE`, else the platform's cache folder). A picture that differs from the
  player's may be the cache: give a run an empty folder (`GE_CLASSIC_CACHE=<empty dir>`) or a
  clone of theirs (`cp -c` on macOS, instant) to tell the two apart. Never edit their cache.
- **Find the sample point once, then measure.** For a yes/no question (is the sky pink, does the
  wall glow), crop one region and read its mean colour with ffmpeg: a number a script can bisect on.
- **Compare like with like.** The same pose, the same field of view (16:9 against 4:3: crop the
  wider picture to 4:3 before stacking), the same time in the map's clock.
- **The pictures of a player's packs are private.** Keep them in the scratch folder or behind the
  owner's report pages; nothing from a pack enters the tree.
