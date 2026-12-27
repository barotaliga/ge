# Comparing with the originals: what cost a round, by subject

Folded from the skill's lessons on 2026-12-27. Read the section you are about to work in.

## Before calling a difference ours

- **Monster in the wrong place**: the first question is the original's first dump at the same skill,
  never the map file (monsters are dropped to the floor or onto doors that start open).
- **Chance**: the game's program draws first thinks and some healths at random; look for `random` in
  the spawn function (`ge qc disasm`) first. An effect made by chance is compared over many moments,
  at a player's frame length.
- **A few odd ones among many right**: ask what they share (all behind shut doors: visibility was
  never asked). A headless level must run its scene (`rtcw_lab_watch`).
- **A uniform difference is the tour's**: a power picked up, or an opening scene's camera. Compare the
  state's `eye` with its `origin`.
- **Stone where ours is black** may be the last spot's picture: the original never clears its frame.
- **A livelier default of ours** scores as a fault: a struct two games read keeps the original's value,
  and the game that wants more says so in its cvar, wrapped in `classic_mode`.
- **The checkout can part from the shipped game**: its compiler works 480 * 0.30 out as 143, the
  shipped one as 144. Look in the pack's own program before chasing a steady small offset. A 64-bit build
  of old code can differ from the shipped 32-bit game too: follow the shipped game.
- **A fixture can lie**: take a fixture's contents bits from a shipped map, and say a line in both
  windows on one.
- The pack's program says nothing of a remixed campaign: `se-original --rules=own`.

## Scores and what they mean

- `picture.within4`, `within16`, `mean_diff` and `diff.png`. Score each look against its OWN renderer:
  the software look scores under 20% against the GL one. GLQuake's shots: the checkout's
  `agentshot.py --renderer gl`. A lab's classic side is `r_quality 0`, never `vid_classic 1` alone.
- **Lone pixels sprinkled evenly, or moire on a floor**: the eyes stand a fraction apart. Quake's eye is
  the wire's eighths plus the view height plus a 32nd on each axis, Quake II's plus a 16th.
- **A map far below its kind**: some animated thing runs on another clock. Styles run on `sv.time`; the GL
  sky and ripple on `state.realtime`; Quake II's client draws about 0.1 s behind the level time.
- **3D-card looks**: mips are made anew (gamma, then 2 x 2 byte means), liquids are cut on a world grid.
- **Black in the original**: a face with no lightmap or never reached by a light step is drawn dark.
- Fit `original = k * ours + c` on a plain wall: `c` alone is a screen blend, `k` is light.
- A score of 0: read the lab's log first.

## Time

- Quake II's player enters 1 to 3 s after the level starts; what he sets off is late by that
  (`--enter`). Take pictures of doors at rest.
- Command lengths decide a gun's pace and a run's speed (speeds are rounded each command): log the
  original's own (9 and 12 ms by turns at 90 pictures a second) and play those.
- A figure's clip times hang on every frame drawn before: `q3-look --legs --torso` finds each part's
  time, `se-q3-world --figure --act --legs-ms --torso-ms` runs the rules to it. Read the state file (still
  in the air? key held?) before the pixels. The blob shadow is a mark: marks off, no shadow.
- A staged shot: sweep `--shot-at` 20 ms apart for the first frame with the blast, then compare at blast +
  N ms (`se-weapon-fx --blast-times`, `--god=1`), within the first 0.8 s.
- A staged Wolfenstein match waits out its warm-up (about 8 s) before the shot: `--settle 1250` and
  `agent_sleep` lines past 690.

## Measuring

- **Guns**: dump the impacts every 50 ms for 4.5 s at a far wall, turn each into an angle from that
  moment's eye; pace, gaps and rms spread in one table. Stand on the ground; arm the gun as a switch
  does; send the settings the client sends. `r_norefresh 1` runs the original twenty times faster.
- **A muzzle**: dump entities at 30 close times (`--ents`), the bolt is caught in the frame it is
  made. In Quake at 1/72 s, step back one frame of its velocity. A bolt only drawn is in a demo's messages.
- **A stride**: entities every 0.1 s, the most common move per model frame.
- **Fog and glows**: the original drawn twice, with and without; the difference is the thing alone.
  Eight spots a map, not one.
- **A rare state** (charged, burning): force it by a switch in a COPY of the original in `/tmp`, deleted
  after. Same body, same place, same distance.
- **A text reader**: the original's reader compiled in scratch beside ours over every shipped file, in
  a session of that licence.
- **Two servers**: the same script on both; compare by model, place and kind, never by number, commands
  sorted within a second. A watcher's state is a copy of the one watched.
- **Sweeps**: about 5 minutes a map in debug, most of it the original's: keep its dumps and rerun ours alone
  (`--original=`).

## The originals' own clients on our servers

A lab that plays both ends of our own wire agrees with itself: put the original at one end (`qwcl`,
`quake2`, `quake3 +set dedicated 1`).

- With no window: `gdb -p <pid> -batch -ex 'call (void)Cbuf_AddText("say hi\n")'`; it stops the client
  half a second, so time nothing between two attaches; put a burst in a cfg.
- Two `qwcl` on one machine each take `-ip 127.0.0.<n>`. `cl.validsequence` 0 means no valid frame.
- A server that checks packs always puts out a client built from source: test with a throwaway copy that
  opens the shipped programs. Give the server a plainly named added pack, and the client a spare one too.
- The original's Capture the Flag builds in scratch from its checkout's source with the agent file
  (`offsetof` macros, the statics it needs made global, `-shared -fPIC -fcommon -DC_ONLY -DAGENT_IN_GAME`).
