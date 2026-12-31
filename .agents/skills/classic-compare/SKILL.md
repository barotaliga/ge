---
name: classic-compare
description: "Use to check how one of our classic games behaves against the ORIGINAL game it plays (Quake, Quake II, Quake III Arena), black-box: the same scenario staged in the original (its own agent tools: a map at a skill, the player stood somewhere, entities dumped as JSON at set game times, a picture) and in ours (the `se-original` lab), then compared by script: pictures side by side, every monster's place, move, health and footing at each time. Owns the original games' checkouts beside this one (scripts/setup.sh), running them (scripts/original.sh), the scenarios, the comparison (scripts/compare.sh, the `se-original` lab) and the rule that a claim of matching the original rests on a run of both (their GPL source is read to explain a difference). Load it before claiming that something we do is 'as in the original', and whenever a bug report says ours differs."
---

# Comparing our classics with the originals

The question is always: **does ours do what the original does, in the same situation?** We answer
it by RUNNING both and comparing what they show and what they report, never by reading the
original's source. The originals are vanilla Quake and Quake II kept buildable on Linux and macOS,
with agent tools added (`niclaslindstedt/quake`, `niclaslindstedt/quake2`); each one's `AGENTS.md`
documents its tools.

**Read [`references/traps.md`](references/traps.md) first**, its section on your subject: differences that are not ours, scores, time, measuring guns and figures, the originals' clients.
Each line there cost someone a round.

## The rule: the run is the proof

- **Judge ours by the originals' outputs**: the pictures they draw, the JSON and log lines their
  tools print, the numbers measured from runs. A comparison says "as in the original" only from
  what both games did in the same scenario.
- **Read their source to explain a difference.** The originals are GPL v2 or any later version,
  and the classic games' code lives in the tree's GPL-2.0-or-later directories, so open and grep
  their source directly to learn
  why they behave as they do (AGENTS.md § THREE LICENCE TIERS). Write our fix in our own structure
  and terms; code copied closely keeps its notice (`docs/shooters-edge.md` § Licensing and the
  clean room). Source under a licence that is not GPL-compatible still goes through the
  `clean-room` skill.
- **Their tools may grow.** When the comparison needs an observation the originals' tools cannot
  give yet (a field in the dump, a new command, a fixed step), a TOOL-SMITH subagent changes the
  original's checkout: tool code only, the game left vanilla, the change listed in that repo's
  `AGENTS.md` deviations, committed on a branch and opened as a pull request there (the owner
  allows writes to those two repositories for their tools). Brief it with the interface you
  want and ask it to report only that interface and what it measured, never the engine's
  internals. You then use the tool like any other.

## Set up (once per machine)

```sh
.agents/skills/classic-compare/scripts/setup.sh \
  --q1-paks=/mnt/project-files/paks/quake1 --q2-paks=/mnt/project-files/paks/quake2/full/baseq2
```

It clones both originals beside this checkout (`$GE_ORIGINALS` moves them), installs their build
packages on Linux (SDL2, SDL2_mixer, zlib, GL), builds them, and copies the player's own packs into
their game folders, where they are git-ignored. Never commit a pack, anywhere. Both originals run
headless in the GPU-less container: Quake with `SDL_VIDEODRIVER=dummy`, Quake II on its software
renderer (its tool picks it when there is no display). Our side needs `make build` (the labs).

The original QuakeWorld client (`make qwcl` in the Quake checkout: `Quake/QW/build-linux/qwcl`) plays a
client recording (`.qwd`): put it in a `qw/` folder beside `id1/` and run
`SDL_VIDEODRIVER=offscreen qwcl -basedir <dir> -nosound -nocdaudio +timedemo <name>` (through
`stdbuf -oL`: it buffers its output, and stays at the console when the demo ends, so stop it once
the `frames ... seconds` line is out). It binds a fixed port: one at a time.

### Quake III Arena's original, and the games after it

`scripts/setup.sh` does not set it up yet; by hand (`niclaslindstedt/quake3`, its `AGENTS.md`):

1. `sudo apt-get install -y libsdl2-dev zlib1g-dev libgl-dev xauth`, clone it beside this checkout,
   then `make -j4`. The build
   rewrites a tracked file of its compiler (`lcc/lburg/gram.c`): `git checkout` it afterwards, the
   checkout is read-only for us.
2. Link the player's packs into its `baseq3/` (git-ignored there): `pak*.pk3` from
   `/mnt/project-files/paks/q3/baseq3/` (pak0 to pak6; no Team Arena).
3. Shoot with its tool under a virtual display:
   `xvfb-run -a -s "-screen 0 1024x768x24" tools/agentshot.py --map <map> --pos x y z --angles p y r
   --nohud --cmd "cg_drawGun 0" --pause --out <absolute path>` (a PNG and the state JSON; the
   capture is the fullscreen look: overbright on, through the gamma table).

Our side's matching labs are the game's own (`games/q3/labs`: `q3-look`, `se-q3-world` with
`--orig=<folder>` of the original's `<view>.png` and `<view>.json`), not `se-original`. A figure
is compared only after it has acted (`classic` skill's `references/traps.md`: a figure that has only stood).

Return to Castle Wolfenstein (M77) has its own: `niclaslindstedt/rtcw`, with the same agent tools
(single player, multiplayer and the dedicated server; read its `AGENTS.md`), data in
`/mnt/project-files/paks/rtcw/main/`. A game after it needs a reference checkout of its own with
the same tools before its picture step. Look for it first among the owner's repositories
(`niclaslindstedt/<game>`: Doom 3's, Doom's and Doom II's exist), not only beside this checkout. Until
it exists, say so in the row and compare by the game's own recordings and pictures.

## The loop

1. **Write the scenario** (`scenarios/<name>.env`, sourced by bash): `GAME` (`q1` or `q2`), `MAP`,
   `SKILL`, `TIMES` (game seconds after the level's first frame, `,` between), `FILTER` (a class
   name's start; `monster_`), `MOD` (a mission pack's folder: `hipnotic`, `rogue`), and optionally `POS` and `ANGLES` (the eye's place: the player's
   origin and pitch yaw roll), `CMDS=( "<console line>" ...)` for the original and `CVARS` for ours.
2. **Run it**: `.agents/skills/classic-compare/scripts/compare.sh
   .agents/skills/classic-compare/scenarios/<name>.env --packs=/mnt/project-files/paks/quake1`
   (`--packs` holds `id1/` or `baseq2/`: give ours the same packs the original ran). It runs
   the original (`scripts/original.sh`, outputs in `build/classic-compare/<name>/original/`),
   then the `se-original` lab on ours.
   A **remixed Quake campaign** plays by our own C++ rules, not the pack's program: hold those with
   `-- --rules=own`.
3. **Read** `previews/se-original/index.md`: the side-by-side picture (`side`), the move chart
   (`moves`), the table of every entity paired by class and nearest place (each place at each
   time, the units moved, health, footing, a verdict of `same`, `DIFFERS` or `ONLY OURS`), and
   ours dumped in the original's JSON shape (`ours.ents.<n>.json`) for any script of your own.
4. **Say what differs and why.** A row that differs is a lead, not yet a bug: check it in the
   picture, then fix ours (with its own test), or write down why the difference is right.
5. **Show it**: the side-by-side and the chart on the report's page (`ge lab publish se-original`).

## A whole map from many spots

One command holds a map's look to the original's (M77de), for Quake, Quake II, Quake III Arena and
Return to Castle Wolfenstein:

```sh
games/shooters_edge/labs/original_tour.sh --game=q2 --install=<folder with baseq2/> \
  --maps=demo1,demo2 --renderer=soft        # --keep draws ours again beside the same originals
```

It picks eight spots a map that show most of its materials, starts the original once a map and flies
it from one to the next, draws ours from the same eyes at the same moments, and writes one table with
the worst view first (`build/map-tour/<game>/previews/se-map-tour/index.md`), about 20 s a map. Doors,
things and the HUD are left out of both. Give it the packs the original's checkout holds.

- **Read the worst sheets before you call one a fault.** What stays in the original's picture: a
  trap's shot and its light, a lava ball's glow, sparks. In Return to Castle Wolfenstein a room
  behind a door is left out by the original while the door is shut, so its doorway differs.
- **A black gap in both is the map's own hole**, a side no player sees. The original never clears its
  frame, so a walk from spot to spot leaves the last spot's picture there; for Quake III Arena and
  Return to Castle Wolfenstein the script wipes it and lists the views (`holes/`). Quake and Quake II
  are not wiped: there, start the original at that one spot before you call a missing wall ours.
- **A view "left out" stopped the original itself** there; the other spots still stand. In Quake III
  Arena it is more often two walks at once: both listen on one UDP port. Walk one map at a time.
- **Compare the same settings.** A setting of ours that is livelier than the original by default
  (`r_fire_speed`) scores as a fault unless classic mode holds it: every lab's classic look holds
  classic mode (`hold_classic_mode`), and so must a new one.
- **An opening scene holds the eye.** A campaign map of Return to Castle Wolfenstein is run through
  at speed for 140 s first; the lab fails a view whose eye is not the player's.
- **A new game** adds a row to the script's `case` (its checkout, its folder, its words for hiding
  the weapon) and one to the lab's `kRows` when the lab draws its maps itself.

## The status bar

`games/shooters_edge/labs/original_hud.sh --game=q1|q2|q3 --install=<folder>` holds a game's HUD to the
original's: each moment (a fresh start, hurt, a power running) staged in the original, its frame kept
with and without the HUD, ours drawn over the bare one from the same state and scored on the HUD's own
pixels, worst first. Run it before and after a change to a classic bar. Quake and Quake II score 100 %
in every moment, so anything less there is a fault; `docs/goals/M77cs.md` says what is left in Quake III
Arena. A new moment is a line in the script's table. `--keep` scores again without the original.

## Clocks and steps

- Both originals run on a fixed step here (`--fixed`), so a scenario repeats exactly. Ours repeats
  by construction. Without the fixed step an original's later dumps differ from run to run.
- `TIMES` count from the level's first frame. The originals' clocks do not start at 0 (Quake II's
  first frame is at 0.2 s; Quake's at 1.2 s), so the script adds that
  start; the lab counts ours from its own first frame.
- The games step differently (ours: 13 ms host frames; Quake II's world: tenths of a second), so
  a monster mid-stride may stand a few units apart at the same time. `--tolerance` (2 units) is
  for still things; for walkers compare where they went, not the unit.
- Quake sends angles in 256ths of a turn: an angle asked as 20 comes back as about 19.7.

- **Quake II's player acts late in the original.** Its level runs while its client connects: the
  player is in the world 0.2 s after the first frame on most maps and 2 s or more on some (base2,
  mine1), and touches his first trigger later still. A door or a relay his arrival sets off
  therefore starts later than ours, where he acts from the first frame. Find when with dumps of
  `--filter=player` and of the door (`--filter=func_door`) at close times, and give the lab
  `--enter=<seconds>` (after `--` on `compare.sh`): ours is held outside the map till then. A door
  caught mid-slide never matches to the unit: take the picture once it rests.

## What counts as a difference

The table's verdict per entity: `same`; `walks in both` (it moved more than `--tolerance` in both
games, so its wander is not held to the unit); `DIFFERS` (missing on one side, a standing one at
another place, a different health or footing, or still in one game and moving in the other);
`ONLY OURS`. A Quake II monster the skill leaves out is not counted on our side.

## Rules that cost a round each

- **A pose lands only on a valid spot.** The original puts a player placed inside solid back where
  he stood (on a fresh map, the spawn), so check the original's `state.json` origin against `POS`.
  Find a spot by trying a few and looking at the pictures; the lab draws ours from the original's
  state (where its player really stood), not from `POS`.
- **The player falls in the original.** A pose in the air ends on the floor below it by the shot,
  and the lab uses that place. Our side holds the player still.
- **Quake II has two looks.** Its software renderer draws the light grey; its GL renderer draws the
  coloured light ours does, but darker on Linux (no hardware gamma). `scripts/original.sh` uses GL
  under `xvfb-run` by default for Quake II (`RENDERER=soft` in a scenario for the other).
- **Match on the dump, not the map file.** A monster's place in the map's entity text is not where
  the game stands it (it is dropped to the floor, onto a door made to start open): compare with the
  original's first dump.

## Where the comparison's pieces live

| Piece | Where |
| --- | --- |
| The originals' tools (`agentshot.py`, `agent_ents`, `agent_at`, `setpos`) | the originals' checkouts, documented in each one's `AGENTS.md` |
| Running an original, outputs normalised | `scripts/original.sh` |
| A game's status bar, moment by moment | `games/shooters_edge/labs/original_hud.sh`, `hud_original.hpp`, `hud_fit.hpp` |
| Our side and the comparison | `games/shooters_edge/labs/gpu_se_original_lab.cpp` (`se-original`) |
| A map from many spots | `games/shooters_edge/labs/original_tour.sh`, `map_tour.hpp`, `gpu_se_map_tour_lab.cpp` (`se-map-tour`) |
| Scenarios | `scenarios/` |

Pictures of the paks' maps are private to the owner's report pages; nothing from a pack enters
the tree.
