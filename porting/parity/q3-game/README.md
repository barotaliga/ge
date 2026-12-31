# The rules' oracle: Quake III Arena's own game module, run beside our rules

`games/shooters_edge/games/q3/server/` is Quake III Arena's rules written again in C++, in this
engine's structure. This folder is how "the same behaviour" is checked, and where
`tests/golden/shooters_edge_q3_game.txt` comes from.

## How it works

1. **The module** (`build.sh`). The reference checkout builds its own `qagame.qvm` from its own
   unchanged source with its own compiler and assembler (`make -f Makefile.sdl
   build-linux/pk3/vm/qagame.qvm` there). Nothing of ours is compiled into it.
2. **The host** (`recorder.cpp`). Our module VM (`kits/quakec/qvm.hpp`) loads that module and the
   recorder plays the server to it: the settings as cvars, the entity text token by token, user
   info, config strings, commands sent, drops. Every question the module asks about the WORLD
   (traces, boxes, contents, links, PVS) is answered from OUR entity space (`q3_space.hpp`) over
   mirrors of the module's own entities, so both sides collide with the same world and the
   comparison holds the RULES.
3. **The matches** (`q3_scenarios.cpp`). Seven scripted matches (free for all, a frag limit with
   the next map, a duel with its queue, team deathmatch, capture the flag, typed words and votes,
   tricks) are played by scripted players on OUR game. Each step (`Q3ScenarioRun::next`) is one
   host action: a start, a connect, a command, a typed line, a console line, a frame.
4. **The comparison**. The recorder applies the same action to the module and compares after
   EVERY step:
   - the refusal a connect was answered, the entity slots in use;
   - every in-use entity's wire state (52 words) and server part (25 words);
   - the rules' OWN fields of every entity, by their offsets in the module's record (spawn flags,
     flags, event times, mover state, positions, think time, health, damage, splash, means, count,
     water, sounds, wait, random) and the entities it names (parent, the train's corners, target,
     chain, enemy, activator, team chain and master), addresses turned to slots;
   - every client's whole player state (117 words) and the rules' own fields of the client
     (timers, last hurt, accuracy, damage totals, buttons, ready flags), the user info;
   - all 1024 config strings, every command sent to clients, drops, console lines, portal
     states, the match log, the ban list, the gravity; the sessions kept after a match's end.
   The first difference stops that match and is printed with the step, the frame and the level's
   clock. With none, the golden table is written from OUR rules' lines
   (`q3_game_recording`): they are then the module's behaviour too.

So the golden table only ever comes from a run in which nothing differed, and
`tests/shooters_edge_q3_scenarios_test.cpp` holds our rules to it on every compiler and OS.

## Running it

```sh
make build                                        # the build tree the recorder links against
porting/parity/q3-game/record.sh                  # the reference checkout at ../quake3
porting/parity/q3-game/record.sh --check          # compare only, write nothing
porting/parity/q3-game/record.sh --check --only=duel
make golden-q3-game                               # the same as the first, from the root Makefile
```

The reference checkout needs no game data. Last run: 104,511 steps in seven matches, 0 differ,
1.24 billion module instructions, 823 million of the rules' own values compared (40 million of
them non-zero), about a minute.

## Finding a difference

The recorder reads a few environment variables:

| Variable | What it prints |
| --- | --- |
| `Q3_LOG=1` | both logs' tails and the last commands sent, at a difference |
| `Q3_CALLS=<step>` | every system call the module makes in that step (traces with their ends) |
| `Q3_PEEK=<from-step>:<entity>:<word>` | one word of one module entity from that step on |
| `Q3_PEEK_PLAYER=<from-step>:<client>:<word>` | one word of one client's player state |
| `Q3_WATCH=<client>` | that client's velocity each step |
| `Q3_SHOWN_ONLY=1` | skip the rules' own fields: compare only what clients are shown |

A difference names the step; `Q3_CALLS` on that step shows what the module asked the world, which
is usually enough to find the rule that went another way.

## Widening the matches

Agreement only covers what the matches do. To see what they never reach, build the rules with
`--coverage`, play `q3_game_recording` once and read the `.gcov` files: the lines never run are
the cases to stage next (a row in a scenario, an entity in the hall). Last count: 97% of the
rules' lines run. The stage has verbs for this: `+hold` (a weapon and buttons forced), `+walk`
(an errand; the walker stands once there), `+peace` (nobody fires), and `Q3Stage::once` for a
thing a plan does one time when its moment comes.

What the matches still never reach, and why:

- bots (no bot library on the host), the single-player podium;
- a map without a start, an intermission spot or a flag, and the damaged-map faults;
- a hook swallowed by sky, an item or a flag thrown where nothing may lie, a one-flag match;
- the ban list full or read back from a kept setting;
- a carrier guarded, a kill beside the capture, teams tied at a lead change: they happen by
  chance in a longer match.

## What differs on purpose

- A duel's end asks the server to restart once; the module asks twice in the same frame (the
  recorder skips the repeat).
- `listip` is printed by our rules; the module has the server's console echo its setting.
- The map's gravity is compared as a number, not as the text the module keeps.
- A spectator stepping through the players is bounded by the player count.

## What it does not cover

- The world. The hall is a brush fixture answered by our entity space and brush trace for both
  sides; Quake III Arena's own trace is held where it is built.
- The server's own half of a few things: the broadcast on a drop, the announcements of settings
  the host itself changes, `g_needpass`, area portals' effect on what is sent.
