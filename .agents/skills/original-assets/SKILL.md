---
name: original-assets
description: "Use to make an asset of OUR OWN that takes the place, or plays the part, of one that exists in a game: a player figure, a creature, a held or carried weapon, a pickup, a prop, a texture, a sound, a map, an effect, a HUD picture, and all content of Shooter's Edge's base game. It must work wherever the existing one works and derive from nothing in it. Owns the wall (what may be looked at and what may not), the brief, the specification that holds only what the game needs (SPEC.template.md), our own design, building it from code, wiring it in as a choice, the checks (scripts/own_work.sh, the resemblance judge), and the record. The warden (row M125) is the worked example. Load the skill that builds the kind beside it: assets, held-weapons, textures, audio, map-design, render or ui. Not for someone else's free asset (free-assets) and not for enhancing the player's own packs (classicenhance)."
---

# Original assets: the same job, our own work

An asset in a game does a job: a player figure shows who stands there, which way they aim, what
they hold and whether they live. The job is a set of facts, and anyone may do it. How somebody's
figure LOOKS while doing it is their work, and it is not ours to take. So we write down the job,
close the door on the existing asset, and design our own.

```
the ask ─► BRIEF (the part it plays, its spirit in a sentence)
              ─► SPEC (names, counts, times, sizes, places: only what the game needs)
                    ─► DESIGN (ours) ─► BUILD (from code) ─► WIRE ─► CHECK ─► SHOW ─► RECORD
```

The worked example is the warden, a player figure for Quake and QuakeWorld:
`games/shooters_edge/content/players/SPEC.md` and `players/warden/`, row `docs/goals/M125.md`.
Read both before your first asset; they are short.

Read the lessons first: `make lessons ARGS=original-assets`, then those of the skill that builds
the kind.

## Which skill does what

| The kind | Built with | Home (Shooter's Edge) | Looked at with |
| --- | --- | --- | --- |
| A player figure, a creature | `assets` (a Blender builder, a skeleton, clips) | `content/players/<name>/` to `players/SPEC.md`; creatures open their own folder and spec | `se-vweps`, `se-deaths`, `models`, `model-views`; the judge: `se-figure-judge` |
| A held weapon | `held-weapons` (the kit and the shared hands) | `content/models/view/<name>/` | `se-weapon-stage`, `se-viewmodel`; the judge: `se-item-judge --items=weapons` |
| A pickup, a prop, a projectile | `assets` | `content/models/<kind>/<name>/` to that kind's `SPEC.md` (`vitals/`: armour and health, `powers/`, `gear/`; their kit is `content/kit/item_bake.py`) | `models`, `model-views`, then on a map of each game; the judge: `se-item-judge` (`--items=vitals`, `powers`, `gear` or `weapons`) |
| A wall or floor texture | `textures` (a `.tex` recipe) | where the `textures` skill keeps recipes | `texgen-specimens` |
| A sound | `audio` (voices on the synth) | `content/sounds/<group>/<name>.wav` | the `synth` lab's meters and pictures |
| A map | `map-design` (a plan or a Python script) | `content/maps/` | `map-intent`, `map-moves` |
| An effect | `render` (particles as text, a pass) | the effect text beside the content | the effect's own lab |
| A HUD or menu picture | `ui` (shapes and charsets) | `games/shooters_edge/hud/` | the `menu` and HUD labs |

Two neighbours, so you do not start here by mistake:

- **Someone gave one away** under a licence we can carry: `free-assets`. Quicker, but it looks like
  everyone else's. Take it for what nobody looks at twice; make our own for what carries the game.
- **The player's own pack made sharper** on their own machine: `classicenhance`. Its output derives
  from the pack and is never committed. Nothing it makes may enter this skill's work.

**Shooter's Edge's base game** is planned in rows M126 to M126i and not started. When it starts, everything in
it is made this way. Its assets have no predecessor, so the wall below is easy to keep, but the spec
is still written first: several assets of one kind must fit the same code. The first asset of a
milestone opens its row in `docs/goals/`; one spec a kind serves all of them.

## The wall

The model you are may have seen the existing asset in training, and the person asking certainly
has. The wall is what keeps it out of the work.

| May come in | Stays out |
| --- | --- |
| The part it plays, and the spirit in the words of the person who asked ("a battle-worn warrior") | The existing asset's files: not opened, measured, traced, converted, rendered or listened to |
| What our own running code reads: names, counts, times, the box, where a hand or a muzzle is, which texel dyes | A picture, film, fan remake or description of how it looks or sounds |
| A public format's or protocol's rules | Its proportions, silhouette, colours, motifs, poses, rhythm or layout, even as "a starting point" |
| Photographs and recordings of REAL things (armour, a gait, a machine), studied in scratch, never committed | Any other game's or artist's work of the same kind |
| Craft: how wear, weave or a gait is made | Its names and marks: titles, logos, letters, a creature's name |

- **One session, one side.** Whoever opened the existing asset in this session does not design its
  replacement: hand the design to another session with the spec alone. Pictures of the game taken
  to test the work show our asset in place; crop or switch off the old one while you design.
- **A fact only the asset knows** (a count no code states) is asked for, not looked up. A reader in
  a separate session (`clean-room` skill, § Starting a reader) opens it and answers with numbers and names
  only. If a fact describes the look ("he has a round helmet"), it does not cross.
- **No numbers of the shape.** "Fits a 32 x 32 x 56 box" is the game's rule. "The head is 9 units
  wide" is the artist's choice. When you cannot tell, ask: *would the game break if ours were
  different?* No: leave it out of the spec.
- **Nothing from a generator.** No mesh, picture or sound from a service or a model that cannot say
  where its output came from. Everything comes from code in the asset's folder, so that where each
  shape came from can be read.
- **When something comes to mind because the old one had it, change it.** Being unlike the old
  asset is not the aim, but a choice whose only reason is the old asset has no place here.

## The steps

### 1. Brief

Five lines, in the PR and at the top of the asset's `asset.txt`: what part it plays; its spirit in
one sentence; who sees or hears it, from how far and for how long; what it must work with (every
weapon, colours, mods, limp bodies, servers that know nothing of it); what it may cost (triangles,
texels, seconds, KiB). Start from the most likely reading and say which one; ask only when the
answer changes the goal.

### 2. Specification

Copy `SPEC.template.md` from this folder to the kind's folder as `SPEC.md`, or use the one there
is. Fill it from our code: grep the reader, the frame tables in the game's `defs/`, the hull, the labs.
Every row passes the question above. Each requirement is a number or a name a test can hold.

- **State what is absent**: there is no jump animation, so the run must read well in the air. A
  builder who does not know that finds out on a map.
- **State the moments that matter**: the last frame of a death is held for as long as the body
  lies; a shot leaves on the first frame.
- **It must stand alone.** Someone who never saw the game can build from it, and nobody reading it
  learns how the existing asset looks.

Commit the spec before the design, so the PR's commits show the order.

### 3. Design

Decide, and write in the builder's header comment, what makes it OURS: the silhouette, two or
three features nobody else's has, the materials, the palette. Then a block-out, the big shapes
alone in flat grey:

- **Judge it at the size it is seen**: 40 pixels tall for a figure across a room, half a second for
  a sound, one glance for a pickup. If the block-out does not read there, no detail will save it.
- **Say what it is by shape, not by colour.** Teams, enhancement and night take the colour away.
- Look at two or three block-outs side by side and keep one. This is the cheapest place to change
  your mind. Show the person the block-out only if the ask left the look open.

### 4. Build

Everything comes out of code, by the kind's skill. What the warden taught that holds for any kind:

- **Iterate outside the tree's build.** Run the builder on its own (the `assets` lessons have the
  commands) and keep the solved arrays, so a look costs seconds. `ge asset build` comes last.
- **One function gives the shape and its paint.** The warden's parts are distance fields with a
  material a point (`games/shooters_edge/content/kit/sdf.py`, `warden/body.py`), so wear sits on real edges and rust in real
  hollows, with no picture drawn or read (`paint.py`).
- **Paint for the game's light, not for a render.** Set a mean brightness in the spec and look at
  it once in the brightest place there is.
- **Two of a kind share a kit.** `sdf.py`, `charts.py`, and the solver half of `rig.py` are not
  about the warden. The second figure moves them to `content/players/kit/` first (as
  `models/view/weapon_kit.py` is for weapons), in a PR that rebuilds the warden to the same bytes.
- **Shared numbers come from the game** through `GE_ASSET_DATA`, never typed twice.

### 5. Wire it in

- **It is a choice, and the existing look stays the default** in a classic game: a setting named
  for the job (`r_player_model`), a menu row, held by classic mode (`variables` skill). In the base
  game ours is the only one, and no setting is needed.
- **Nobody else notices.** A server, a mod or a recording sees the same numbers as before.
- **Follow every place the old one was drawn**: the gibbed head, the pack that drops, your own body
  looking down, the spectator's view, the shadow, the limp body. Grep for the old asset's name in
  the code that DRAWS it, and list the places in the PR.
- **A bad file is refused** with what failed and the next action, and the existing look is drawn.

### 6. Check

| Check | How | Catches |
| --- | --- | --- |
| It is our own work | `.agents/skills/original-assets/scripts/own_work.sh <asset folder>` | A builder that reads a picture, a mesh, a pack or the network; a file in the folder no builder made; a missing credit; no spec |
| It meets the spec | A test that reads the built file and holds every row (`tests/classic_own_figure_test.cpp`) | Counts, box, hands, dyes, brightness |
| It works everywhere the old one did | The game's labs over EVERY combination, not a sample (each weapon, each frame family, each map kind) | The one weapon that points at the floor |
| It moves right | A film, with a kill in it, not only posed frames | Pops, a weapon through the floor, a picture on the wrong model |
| It resembles nothing | The judge, below, on `se-figure-judge`'s sheets | What you cannot see yourself |
| Nothing slowed down | The size budget; the frame's cost with sixteen on screen (`perf` skill) | A figure nobody can afford |

**The judge** is a session or a subagent that did not build it. It needs both assets drawn the SAME
way: one camera, scale and light, every clip, large. A game's own lighting and our labs' single
pictures hide too much. The builder prepares the stage and does not look at it:

```sh
mkdir -p <scratch>/base/id1    # links to the packs in it, never copies
build/debug/labs se-figure-judge --game=<scratch>/base/id1 --figure=<name> --out=<scratch>/sheets
```

`se-figure-judge` draws both player figures at one scale, with the game's frame numbers: stands and
outlines, every clip, all deaths (and swings, and hits) side by side, the bare body, close-ups, what
the hands hold, the size they are seen at in two dyes and in grey, the pictures flat. Without `--game` it draws ours in both
rows, which is how the builder works on the lab itself. Another kind gets a lab of the same form
beside it (two rows, EXISTING over OURS) before its judge is asked. For a sound: both at one
loudness, as waveforms and spectra.

Give the judge this brief:

```text
You are the JUDGE of an original asset. You did not build it. Read § The wall and § 6 of
.agents/skills/original-assets/SKILL.md. The sheets are in [folder]: the EXISTING asset above, OURS
below, at one scale. You may crop and enlarge into [scratch]. Judge [every state it is seen in: in
hand and put away, and which game settings]. The game forces [the rows of the spec that bind the
look: which parts are dyed and where, the frame counts, how a body must end].

One row each, with an answer about OURS:
- silhouette; proportions; distinctive features; colours; names, letters and marks;
- each clip family, against EVERY existing clip of its kind and not only the one with its name;
- each death on its own;
- each thing it holds, its SHAPE and its PAINT apart.
Also look for the game's emblems in ours ([where the game shows them]).

Answers: `apart`; `apart, watch` (fine now, do not move it further this way); `too close`, naming
the feature of OURS and nothing more: not what is alike, not which way to move it.
What the job forces is never too close (a figure has two arms, a gun points forward, the dead lie
down): a likeness needs the same way of doing it AND the same particulars.
A reason for `apart` says what ours HAS. Never what it lacks, or has more or less of, because that
describes the other. In doubt, leave the reason out.
You may read our builder's source to name a feature, and say if you did.
Never describe, measure or show the existing asset. Change nothing in the repository.
Last, under PRACTICE: what in this brief or the sheets kept you from judging well.
```

- **`too close` leaks by nature**: it says one thing about the existing asset. So the answer stops at
  the feature's name, and the builder redesigns that feature from the brief and the spirit. Ask
  "what would this be if I had never been told?", never "what is its opposite?".
- **Judge again only what changed**, on new sheets, by an agent that did not see the first answer.
  Name the parts to judge and the sheets that show them. A round costs 200 to 280 thousand tokens.
- **Better sheets find more.** A round that clears everything on poor pictures has proved nothing:
  the warden's first judge missed three things the second one saw.
- **The builder deletes the scratch folder** when the verdict is in: links to packs and pictures of
  the existing asset never reach the tree, a page or a report. The report gives the verdict and
  what was too close.
- **Before the PR is marked ready**, so a change costs one build and not another PR.

### 7. Show it

On a real map of the game, among the real things (`game-pictures`): alone, in both teams' colours,
with everything it works with, dying, and one film of it in play. One page, linked from the PR and
the report, with how to switch it on. Then wait: the look is the person's to approve, and the
thread stays open until they do.

### 8. Record

A row in `CREDITS.md` under this repository's own builders; the spec, the builder and the built file
in one PR; the milestone row's file; a lesson for what surprised you. In the PR, under **Origin**:
what the spec was filled from, that the existing asset was not opened, and the judge's verdict. If the wall
was crossed, say that instead, and hand the design on.

## Where it goes wrong

- **The spec fills up with looks.** "Broad shoulders", "red eyes" read like requirements and are
  somebody's design. Keep the person's sentence and drop the rest.
- **Improving the old asset.** Opening it "only to check the scale" makes the result derived,
  however much changes afterwards. The scale is in the hull.
- **Perfect in a viewer, wrong in the game.** Every serious fault of the warden showed only on a
  map: too bright under open sky, sparkling when far off, his picture on every dropped pack.
- **The likeness comes back in the name.** Name ours for what it is (the warden), not for what it
  stands in for.
- **The cliché is the likeness.** The warden's one `too close` was paint nobody had thought about: the
  first wear that comes to mind for a thing was also the first that came to somebody else's. Give
  each held item a reason for its finish, as you give the figure one for its shape.
- **A claim nobody can check.** "Original" in a PR is worth what its commits show: the spec
  first, a builder that reads nothing, a judge who was someone else.
