---
name: move-scripts
description: "Use to make the player in a running game MOVE from a text file in gameengine2: a movement script written from nothing (`ge-moves 1`: hold, tap, turn, look, face, track, until, check) that walks, aims with the mouse, jumps across lava, rides a lift or strafe jumps, or a player's own recording (`controls_record`, `.controls`) played back; running either headless with `controls_play <file> log fast quit report=`, following what happens to him in the console (left the ground, landed, hurt, died, stuck) and correcting the script from that. Load it to reproduce a bug that needs hands on the keys and the mouse, to reach a place a map's `setpos` cannot show honestly, or to film a move."
---

# Movement scripts

`controls_play` drives the game's own player through his keys and his mouse, as a person does: the
binds, the prediction and the physics are the game's. It plays two kinds of text file. A RECORDING
(`ge-controls 1`) is what a person did, picture by picture. A SCRIPT (`ge-moves 1`) is what you
write: it does something UNTIL something is so, looking where the player is before every picture.
The formats are the head comments of `engine/input/controls_file.hpp` and
`engine/input/move_script.hpp`; `docs/input.md` § Movement scripts has the rules.

## First: has a player done it?

A way across a real map (the quad to the red armour, up to a ledge, a strafe jump) is better taken
from someone who runs it than written by hand: he moves naturally and nobody has to steer. With a
demo of that map:

1. `secli controls find match.ged --start=quad --end="red armor"` (or `x,y,z`; a wider `--near`)
   lists who went that way and when, the quickest first. Take one that starts slowly (the `u/s`
   column) when you will start from a standstill, or cut it from a second earlier.
2. `secli controls cut match.ged way.controls --player=<number> --from=<s> --to=<s>`: `find` prints
   this line for its first one. Its answer says whether the keys are his own or worked out.
3. `controls_play way.controls log quit report=out.json` puts the player at its start and goes it;
   in a running game `controls_play_here way.controls` goes it from where he stands, within 48 units
   of the start. He is steered back to the way as he goes and stops, with a line, where something
   blocks it: `last` in the report is how far from the way's end he came to, `lost` that he gave up.
4. The file is text: trim it, or cut a shorter stretch. Several ways in a row are several files.

Write a script (below) when no demo has it, when it must wait for something (`until`), or when it
tests one thing.

## The loop

1. **Know the place.** Stand where the move starts and read the position and the view; read the far
   side too. In a script, `run <command>` runs any console command there.
2. **Write the script** from the template below. One move a script: a long way is several scripts
   that each start in place.
3. **Read it through without a game**: `ge controls show lava.moves` counts the steps or names the
   line that is wrong.
4. **Run it**: `+controls_play lava.moves log fast quit report=out.json` after the game's usual
   arguments (a path, or a name in the folder `controls_folder` shows). In the container leave the
   recording's look out with `nolook`.
5. **Read the log**: `grep '^controls' out.log`. The last steps before it failed and the lines
   between them say what to change; the report's `why` is the failed line with the place, the view and
   the speed there.
6. **Change one thing, run again.** Done when `check` lines at the end hold; then run it twice more:
   a script that passes once by luck is not done.

## A jump across lava

```
ge-moves 1
map: start
rules: deathmatch 0          # what this game keeps of its rules: copy a recording's head
set m_accel 0
bind w +forward
bind space +jump
start 800 720 -36 look 0 90

wait 300
hold w
until y > 912 for 4         # as late as the edge allows: a run-up is speed
tap space
until air for 1
until ground for 2
release w
check y > 1064 and health > 99 and dry
say across
```

This one crosses the lava of Quake's start map (y 890 to 1096): 0.69 s and 222 units in the air.

What the log answers, and what to change:

| The log says | Then |
| --- | --- |
| `left the ground` with a speed below the full run | a longer run-up, or he was turning into a wall |
| `left the ground` too early, `landed` short, `entered lava` | jump later: move the `until` nearer the edge |
| no `left the ground`, `entered lava` | he ran off the edge: jump sooner, or the jump's key is not bound |
| `stuck ... holding w` | a wall or a step: `face` a point beside it, or start elsewhere |
| `bound to nothing: w` | a `bind` line is missing in the head |
| `the view ended ... of where it should` | the game's own limit on looking up or down |
| `until air` failed though `tap space` ran | SPACE was still held from the last jump, or he was on a slope the game slides him off |

## Rules that save runs

- **Wait for a place, not for a time.** `until x > 300` holds at every speed and in every game;
  `wait 940` holds until something changes.
- **Every `until` has a limit** (5 s, or `for <s>`), so a wrong script ends by itself.
- **Turn while moving** with `meanwhile`: `turn 90 over 600 meanwhile`, then the keys of the jump.
  `track x y` keeps his view on a point: the simplest way to walk to one.
- **Say the settings** the move depends on in the head (`set`, `bind`): the player's own are set
  aside while it plays and come back after. `set m_accel 0` always: with mouse acceleration a count
  is no fixed angle.
- **Shorter pictures repeat better**: `pictures 10` is the default; a move tied to a frame rate
  says its own.
- A script cannot be played on someone else's server or under a competition ruleset.

## A bug a player shows, or a move someone else makes

Ask for the recording (`controls_record`, do it, `controls_stop`; the game prints it in the
terminal to paste). `ge controls show` lists its presses and its longest pictures, `controls_play
<file> log` tells it line by line with the file's own line numbers, and `ge controls tidy` keeps one
stretch. When it does not come back, write the same move as a script and change one thing at a time.

A move seen in a demo, as a spectator or on TV is recorded the same way: watch the player and hold a
key bound to `+controls_record` (`docs/input.md` § Another player's controls). The file's `controls`
line says whether the keys are his own or worked out.
