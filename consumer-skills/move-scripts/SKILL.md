---
name: move-scripts
topic: "have your player do a jump, a trick or a way through a map by itself"
description: "Use when a player wants their own player in a game on this engine to do a move by itself from a text file: a jump across lava, a strafe jump, a way through a map, a trick shown again and again on a key. Writing a movement script from nothing (hold, tap, turn, look, face, track, until, check), cutting a way out of a recorded match, recording the player's own keys and mouse and playing them back, running it with no window and reading what happened, and keeping a recording that shows a fault. Never for a server someone else runs."
---

# Moves from a text file

`controls_play` drives the game's own player through his keys and his mouse, as a person does: the
binds and the physics are the game's. It plays two kinds of text file. A RECORDING (`ge-controls 1`) is
what a person did, picture by picture. A SCRIPT (`ge-moves 1`) is what you write: it does something
UNTIL something is so, looking where the player is before every picture.

It plays on the player's own games only: never on a server someone else runs, never under a competition's
rules. Say so if that is what they ask for.

## First: has a player done it?

A way across a real map is better taken from someone who runs it than written by hand.

```sh
<game's CLI> controls find match.ged --start=quad --end="red armor"     # who went that way, the quickest first
<game's CLI> controls cut match.ged way.controls --player=fifi --from=61.5 --to=68
```

A place is the name of a thing on the map, or `x,y,z`; `--near` widens it. Take one that starts slowly when
you will start from a standstill, or cut it from a second earlier. The answer of `cut` says whether the
keys are his own or worked out from where he went. `<game's CLI> help controls` says whether this game has
the two.

Or the player does it, and the game records it: `controls_record jump` in the console, do it, and
`controls_stop`. With `bind f7 +controls_record` it records while the key is held. While they watch a demo or a
match, the same records the player they watch. `controls_folder` shows where the files are.

Write a script when nobody has done it, when it must wait for something, or when it tests one thing.

## The console's commands

| Command | What it does |
| --- | --- |
| `controls_play <file>` | loads the map, puts the player at the start and plays; ESCAPE gives the keys back |
| `controls_play_here <file>` | the same from where the player stands, on the map they are on |
| `controls_at <seconds> <command>` | a console command that far into it: a screenshot |

A script is named with its ending, `controls_play lava.moves`; a recording's may be left out. On a key, typed in the
console once: `bind j "controls_play_here lava.moves"` from where he stands, or `bind j "controls_play lava.moves"` from
the map's start, which loads the map again. Take a key the player has not bound.

Words after the file: `log` (what happens, line by line), `fast` (no waiting), `nolook` (the player's own
settings for the picture, not the recording's), `quit` (the game closes after it),
`follow` or `exact` (a recording steered back to its way, or repeated as it is), `report=<file>`
(how it went, as JSON; only with `controls_play`),
`record=<name>` (the run recorded as it is played, in the folder `controls_folder` shows).

## The loop

1. **Know the place.** In the game `controls_record`, a step and `controls_stop` give a file whose head has
   the game, the map, the place (`start x y z look pitch yaw`), the rules and the binds: copy that head. A
   script without its `game:` line is refused as another game's.
2. **Write the script**, one move in each. A long way is several scripts.
3. **Read it through without the game**: `<game's CLI> controls show lava.moves` counts the steps or names
   the line that is wrong.
4. **Run it**: `<game's program> -hidden -config check.cfg -logfile out.log +controls_play lava.moves log fast
   nolook quit report=out.json`, with the game named before `+controls_play` when the program plays several.
   `-config` names a scratch file for the settings, so the player's own stay as they are. A file is named by its path, or by its name in the folder `controls_folder` shows. On a
   machine with no screen run it under `xvfb-run -a` with `SDL_AUDIO_DRIVER=dummy` set, and where there is no
   graphics card put `+set r_quality 0` before `+controls_play`: the plain picture is many times quicker.
5. **Read the log**: the lines that begin with `controls`. The last steps before it failed, and the lines between
   them, say what to change; `why` in the report is the line that failed, with the place, the view and the speed.
6. **Change one thing, run again.** Done when the `check` lines at the end hold; then run it twice more, since
   once may be luck.
7. Let the player see it: the same without `-hidden`, `fast` and `quit`.

## A jump across lava

Quake's start map, the lava from y 890 to 1096:

```moves
ge-moves 1
game: q1
map: start
rules: deathmatch 0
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

## Every line

The head comes first: `game: <game>` as a recording of that game writes it, `map: <map>`, `rules: <settings>`, `set <setting> <value>`, `bind <key> <command>`,
`alias <name> <commands>` and `start <x> <y> <z> look <pitch> <yaw>` (without it, where the map puts him).

| Step | What it does |
| --- | --- |
| `hold w space` | keys and buttons down until their `release`; `mouse_left` is the mouse's |
| `release w`, `release all` | up again |
| `tap space`, `tap space 200` | down and up, after 50 ms or that many |
| `wait 500` | that many ms |
| `until <test>`, `until <test> for 4` | waits until it is so; if not in 5 s, or that many, the script ends there |
| `check <test>` | ends the script at once when it is not so |
| `turn 90`, `turn 90 -10` | the view that many degrees to the right, and down |
| `look 10 45` | the view to a pitch (down is more) and a yaw |
| `face 512 -200 64`, `face 512 -200` | the view to a point; without the height the pitch stays |
| `track 512 -200` | the same, and kept there until the next look, turn or face: the way to walk to a point |
| `say over the lava` | a line in the log |
| `run screenshot over` | a console command |
| `repeat 4`, then `next` | the lines between them, four times |
| `pictures 10` | each picture's length in ms from here; 10 when not said |
| `end` | may be left out |

`turn`, `look`, `face` and `track` take `over 400` (ms) and `meanwhile` (the next lines begin at once).

A test is one or more of these, joined with `and`: `x`, `y`, `z`, `speed` (along the ground), `up` (upward
speed), `health`, `pitch` or `yaw` with `>` or `<` and a number; `near <x> <y> [<z>] within <r>`; `ground`, `air`,
`still`, `dead`, `dry`, `in water`, `in slime`, `in lava`. `yaw` counts from 0 to 360. `air` is also so when he steps
off an edge: `until up > 150` says that he jumped. On a slope he may never be `still`: `speed < 20`.

```moves
ge-moves 1
game: q1
bind w +forward
bind space +jump
hold w
repeat 3
  tap space
  turn 30 over 300 meanwhile
  until air for 1
  until ground and speed > 100
next
track 512 -200
until near 512 -200 within 40 for 6
release all
look 10 45 over 300
say there
```

## What the log says, and what to change

| The log says | Then |
| --- | --- |
| `left the ground` with a speed below the full run | a longer run-up, or he was turning into a wall |
| `left the ground` too early, `landed` short, `entered lava` | jump later: the `until` nearer the edge |
| no `left the ground`, `entered lava` | he ran off the edge: jump sooner, or the jump's key is not bound |
| `stuck ... holding w` | a wall or a step: `face` a point beside it, or start elsewhere |
| `bound to nothing: w` | a `bind` line is missing in the head |
| `the view ended ... of where it should` | the game's own limit on looking up or down |
| `until air` failed though `tap space` ran | the key was still down from the last jump, or a slope slides him off |

## Rules that save runs

- **Wait for a place, not for a time.** `until x > 300` holds at every speed; `wait 940` holds until
  something changes.
- **Say the settings** the move depends on in the head. The player's own are set aside while it plays and come
  back after. `set m_accel 0` always: with mouse acceleration a count is no fixed angle.
- **Turn while moving** with `meanwhile`, then the keys of the jump.
- Other players, bots and monsters do not do the same twice: a move that needs one waits for it with `until`.

## A fault the player wants to show

They record it (`controls_record`, do it again, `controls_stop`). `<game's CLI> controls show <file>` lists every press
with its time and the pictures that took longest; `<game's CLI> controls tidy <file> <out> --from=2 --to=5`
keeps one stretch. The file is text: it can go in a report as it is, once the player has read it through.

## In a film

A recording becomes what an actor in a film does: `<game's CLI> controls film jump.controls jump.ges` (the
`movie` skill, § A player's own run). A script says keys and not where they led, so play it once with
`record=jump` and use `controls/jump.controls`.
