# Porting classic games, system by system

For whoever brings the next classic game into Shooter's Edge (a game of the brush families after
Quake III Arena, or a game of the sector family, whose maps are a flat plan of sectors and whose
figures are pictures). Start with the `port-game` skill: it walks the whole port and routes each
step to the skill and the page that own it. Each page here takes one SYSTEM of a game (its maps, its
picture, its network, its server, a small feature such as the weapons seen in other players'
hands) and says, for that system alone:

- **What is shared, and where it lives**: the engine, the shooter kit (`genres/shooter`), the
  classic layer (`games/shooters_edge/classic`, each game's `defs/`), classic enhance (`games/shooters_edge/enhance`), the readers
  (`kits/bsp`, `kits/morph`, `kits/quakec`), with each file's path, so `make find` and the
  file's own `ge:` tags lead on.
- **What is each game's**: the file of the first classic game's and Quake II's beside it, which
  the next game's copies the shape of.
- **How to add a game**: the hook points a new game fills, in order, each with its test and lab.
- **What each game brought** that every game now has, and **what we left behind**: a drawback of
  the original that no game here carries.
- **The gaps** still open, and the system's labs and lessons.

The pages do not repeat the rules they stand on; they link them:

| Page | What it settles |
| --- | --- |
| `port-game` skill | THE ENTRY POINT: a port from its first file to its last, each step routed to its skill and page |
| [`docs/porting-games.md`](../porting-games.md) § One shape for every game | THE TARGET SHAPE: each area's pattern taken from the game that does it best, and where Quake, Quake II and Quake III Arena stand against it (M93) |
| [`docs/porting-games.md`](../porting-games.md) | THE LAYER RULES: the five layers, where a piece and a setting go, one name one meaning, the bot split, do not over-generalize, improvements offered to every game, extend lift alias (a game's community programs), remix, installs, downloads, Quake II's lessons |
| [`docs/shooters-edge.md`](../shooters-edge.md) § Adding a classic game: the checklist | THE ORDER of a port's steps, each naming its best example; § The game adapter: the adapter's calls game by game |
| [`hooks.md`](hooks.md) | EVERY HOOK A NEW GAME FILLS, row by row and step by step, what the player misses when one is left out, and the shared tables that gain a row; a test holds it complete |
| [`docs/porting-sprite-games.md`](../porting-sprite-games.md) | The sector family's research: the map converted to 3D, sprites, its risks |
| `port-from-ledger` and `gap-analysis` skills | Building from the game's checklist ledger, writing one for a new game first, and the occasional audit of it |
| `clean-room` and `lift` skills | Who may read which source for which code (§ Who reads the source): read directly for code of the same licence tier, through a reader in another session for everything else |
| `plugins` skill | The classification test for a new file's home |

## The next games, in order

The maintainer's order of the games after Quake III Arena (2026-12-14, with Doom put next,
before Doom 3, on 2026-12-30; the phases in [`docs/goals.md`](../goals.md) § Phases are names and
keep their numbers, each game's row is its own file):

| Phase | Game | Row | Tier and source |
| --- | --- | --- | --- |
| 1.4 | Return to Castle Wolfenstein | M77 | Done. GPL-3.0-or-later module; links the Quake III Arena engine kit (M114), never Quake III Arena's module |
| 1.5 | Doom and Doom II | M61 | NEXT. Two GPL-2.0-or-later modules; the sector family's first games, what they share in `kits/gen1` |
| 1.7 | Doom 3 | M66 | GPL-3.0-or-later module for its game; its engine half built as a GPL-2.0-or-later kit from its first file (split while porting, never after) |
| 1.8 | Quake 4 | M67 | The clean room for its SDK; links Doom 3's engine kit |
| 1.6 | Wolfenstein 3D | M112 | Its release's licence checked first; tile maps, sprites as Doom's |
| 1.9 | Duke Nukem 3D | M113 | The licence first: its engine is not under the GPL, so its behaviour comes through the clean room |
| 1.10 | Wolfenstein: Enemy Territory | M78 | Not in the maintainer's list; waits until placed |

What came before the next of them: every game already in on one remix path (M145), the Quake III
Arena engine kit (M114), and a round over the skills and these pages (M115), so a new port follows
today's patterns from its first file and needs no refactor after.

A game that brings an engine of its own (Doom 3's, after it Quake 4 on the same one) is split while
it is ported, never after (the maintainer, 2026-12-16): its engine half lands in a kit from its
first file, its game half in its module, and the ledger says which each item is before it is built.

AN ENGINE KIT IS NAMED `kits/gen<N>` BY ITS ENGINE'S GENERATION, never after the engine it plays:
an engine's name is its maker's trademark, and the tree names no source (§ Behaviour, not code).
Doom's is `kits/gen1` (M61), Quake III Arena's `kits/gen3` (M114), Doom 3's `kits/gen4` (M66, Quake 4 links it too); a game
on an older generation links that generation's kit.

## From the first day

**The one checklist is [`features.md`](features.md)**: every feature the games share, where a new game
connects it, and how to see that it works. The table below is only what cannot wait.

These are in every game already in. None is a last step: each decides something about the first
recording read, the first model placed or the first weapon fired, and each was costly to add under
a finished port. Plan them in the ledger before the first line of code, with
[`hooks.md`](hooks.md)'s lists beside it.

| What | Decided by | The page |
| --- | --- | --- |
| One path: the game at home is its default remix, and every `cr_` part works both ways | The first weapon and the first item: written once, called by the game and by a borrower | [`docs/porting-games.md`](../porting-games.md) § Remix |
| `r_quality` 0 to 10, 0 the original's own frame; `vid_ref soft\|gl` | The first map drawn: quality 0 first, held to the original's frames | [`picture.md`](picture.md) § The quality setting |
| Rooms lit by their lamps (`r_living`), and lamps hung where the map shows none (`r_lamps`) | The first map drawn above quality 0: what in its maps shines | [`picture.md`](picture.md) § The rooms' light and their lamps |
| A view that blasts, blows and landings move (`v_jolt`), a body under the eyes (`v_body`) | The first blow its rules deal; its player figure's build | [`features.md`](features.md) § Seeing |
| Bodies that fall limp and come apart (`v_ragdoll`), with a death that still acts left to act | The first figure drawn | [`models.md`](models.md) § Adding a game |
| Faces that act and limbs that bend in films (games of models only) | The first figure drawn: its marks are read off the same picture as the limp body's | [`models.md`](models.md) § Figures that can act |
| Action replays and autotrack | The first recording read | [`demos.md`](demos.md) § Action replays and autotrack |
| The scores, players, teams and mode of each recording on DEMOS | The same reader (`ClientModule::demo_board`) | [`demos.md`](demos.md) § Adding a game |
| Its own look and its own scoreboard on the hub | The first HUD and the first scoreboard: the board is laid out from plain data, never from the window's state | [`online.md`](online.md) § Adding a game |
| Pictures of anything on request: burning, firing, breaking (`labs se-stage`) | The first served level | [`hooks.md`](hooks.md) § Its staged pictures |

## The systems

| System | Page | In one line |
| --- | --- | --- |
| The ledger | [`ledger.md`](ledger.md) | Every game's benefits taken by all, the drawbacks left behind, and how ready each system is for the next two games |
| Content | [`content.md`](content.md) | Installs, discs, packs and archives, the search path, load orders, known releases, the soundtrack, downloads |
| Maps | [`maps.md`](maps.md) | The map families into one view, collision and the trace, movers, entities, place names, the map tools |
| Picture | [`picture.md`](picture.md) | The two looks, the world's draw, light, sky, liquids, fog, weather, the effects, the quality ladder |
| Models | [`models.md`](models.md) | Figures, skins, frames and poses, items, gibs, the weapons in other players' hands |
| Held weapons | [`held-weapons.md`](held-weapons.md) | The first-person weapon: the game's own models, placed, lit, fired; the free set |
| Sound | [`sound.md`](sound.md) | Recorded sounds in space, ambience, the room's acoustics, music, menu clicks, voice |
| Movement | [`movement.md`](movement.md) | Each game's player move, prediction, the move's feel told, the aids (easy jump, blast-jump helper) |
| Network | [`network.md`](network.md) | The protocol family, each game's protocol, our extensions on the wire, interop with stock clients and servers |
| Server | [`server.md`](server.md) | The server core, the endpoints, settings in layers, admission, rates, admin, match rules, anti-cheat |
| Rules and mods | [`rules.md`](rules.md) | The rules runner, our rules in C++, the VMs and game libraries for community mods, C++ mods, campaign, co-op, saves |
| Client | [`client.md`](client.md) | The window, the adapter, controls, the console's layers, the HUD, the menus, text |
| Settings and commands | [`settings.md`](settings.md) | How a game's cvars and commands are ported: the census, the gaps, the rounds, the name check |
| Demos, TV and video | [`demos.md`](demos.md) | Recording formats, playback and seeking, conversion, highlights, TV, proxy and forward faces, video |
| Bots | [`bots.md`](bots.md) | What a bot shares across games and what each game's bot owns |
| Online services | [`online.md`](online.md) | Accounts, logins, the master and browser, the hub, voice, lobbies, matchmaking |
| Every shared feature | [`features.md`](features.md) | THE CHECKLIST: each shared feature, big or small, where a new game connects it, how to see that it works; whoever builds a feature adds its row |

## The layers

```
 Shooter's Edge shell  games/shooters_edge/  menus · the game picker · browser · remix · hud_style
        │
 game modules          games/shooters_edge/games/<id>/   one folder a game, the same folders in each:
        │              defs/ (its numbers and pure functions, the only part read from outside),
        │              net/ server/ client/ hud/ menu/ bots/ rules/. A module includes no other
        │              module and is left out of a build by SE_GAMES
        │
 classic enhance       games/shooters_edge/enhance/   one classic-enhance switch per effect over the player's packs
 classic layer         games/shooters_edge/classic/ and games/<id>/defs/   what the classic games share: content
        │                                        layer, protocol family, locs, item roles, looks
 readers and VMs       kits/bsp · kits/morph · kits/quakec
 shooter kit           genres/shooter/          what every shooter shares: move, loop, trace,
        │                                        prediction, controls, demo transport, bot parts
 engine                engine/                   any genre: render, audio, input, console, vfs,
                                                 net, server core, TV, hub, accounts, replays,
                                                 capture, overview, viewmodel, detail, mods
```

Dependencies run down only. A piece rises a layer when the next game needs it unchanged (its
improvements would be wanted by every game that has it), never before, and never with an `if` on
the game (`docs/porting-games.md` § The core rule). A port page says, for its system, which piece
sits in which layer today.

**The module structure is `docs/porting-games.md` § The module structure**: where every file of a
new game goes, the rules a module is held to, and why each game owns its move and physics. Read
it before the first file of a game is written.

## Behaviour, not code

Every port, whatever the source's language, age or technology (Quake III's, Doom's, Doom 3's, a
community client's), brings the game's BEHAVIOUR here, never its code: what the game does, the
numbers a player feels and the formats it reads, rebuilt in our structure, our names and our
standards, and improved where the original was limited (the steps below). Nothing about the
source's architecture carries over (AGENTS.md § C++ ONLY, AND NO INHERITED ARCHITECTURE), so the
engine, the genre modules, Shooter's Edge and every classic game stay ONE cohesive codebase, each
game written the way the last one was.

- **A clever idea worth more than one game** (a technique, a data structure, a solution to a
  problem every game has) found while porting is lifted UP: to the shooter's genre modules when
  every shooter would want it, to the engine when any game would. Such a lift is its own roadmap
  row in [`docs/goals.md`](../goals.md), built through the clean room when the layer it lands in
  may not take the source's licence (the `clean-room` and `lift` skills): the engine and every
  MPL-2.0 directory always.
- **From a GPL-3.0 game into a GPL-2.0-or-later module** (an idea of Doom 3's that Quake's,
  QuakeWorld's or Quake II's modules would use) is the same: its own roadmap row, and the clean
  room, since GPL-2.0-or-later code may not derive from GPL-3.0 source.
- **Inside the game's own module, at its own tier**, the source is read and our own code written
  from it; the rest of this page says where each piece goes.

## Who reads the source

The tree has three licence tiers (AGENTS.md § THREE LICENCE TIERS): the engine and the genre
kits no shooter owns are MPL-2.0; the shooter's code (`kits/bsp`, `morph`, `move`, `rooms`,
`shooter`, `shooterbots`, `classic`, `progs`, `games/shooters_edge` with classic enhance and the
modules of Quake, QuakeWorld, Quake II and Quake III Arena) is GPL-2.0-or-later; Doom 3's module
is GPL-3.0-or-later. A port's facts are learnt by where its code LANDS:

| The code lands in | Its source is | How its facts are learnt |
| --- | --- | --- |
| A GPL-2.0-or-later directory | GPL "version 2 or any later version", or permissive | **Read directly**: open it, grep it, run it; then write our own code (§ Behaviour, not code) |
| Doom 3's GPL-3.0-or-later module | Doom 3's GPL-3.0 source | **Read directly**, by a session that writes nowhere else |
| Another GPL-3.0-or-later game's module (Return to Castle Wolfenstein's, Wolfenstein: Enemy Territory's) | That game's GPL-3.0 source | **Read directly**, by a session that writes nowhere else |
| A GPL-2.0-or-later directory | GPL-3.0 source (an idea of Doom 3's or of either Wolfenstein game's for a shared module) | The clean room, on its own roadmap row |
| An MPL-2.0 directory (the engine, a non-shooter genre module) | Any GPL source, this tree's GPL directories included | The clean room, on its own roadmap row |
| Anywhere | Source no tier can take (Quake 4's game SDK, GPL version 2 only, no licence) | The clean room |

- **Most of a classic game's port needs no clean room.** Quake's, QuakeWorld's, Quake II's and
  Quake III Arena's code lands in GPL-2.0-or-later directories, and their sources are "version 2
  or any later version", so the session that builds a piece reads the source for it.
- **Read to learn, then write something vastly different.** The GPL tier is a precaution, not
  leave to carry code over: a rewrite's split into functions, its order, its names and its data
  layout are ours, and nothing in it may be traceable to the routine it was learnt from. `make
  gpl-trace` holds every file of the GPL directories against the games' sources, function by
  function, by the same verdicts that keep the engine free of GPL code; `make precheck` runs it on
  the files a change touches and CI on the whole tree. A rewrite lands passing. Only data that a
  file format or a protocol fixes (a checksum's table, a wire's layout) is listed as reviewed, and
  a trace found in older code is listed as open under the roadmap row that rewrites it (`lift`
  skill § 7).
- **One licence per session.** A session that has read GPL source writes code only in directories
  of that same tier, never MPL code and never the other GPL tier; only this tree's own GPL-2.0-or-later code
  (`--source=ge`) may also be read for a GPL-3.0-or-later module. Record the read before it
  (`node tools/lift.mjs read <spdx> --source=<project>`; the read hook records it too), and
  `make precheck` refuses code changed elsewhere (`lift.mjs check`). Stray lines of this tree's own GPL code in
  search results or test and build messages are not a read (`lift.mjs seen --source=ge`). A lift to the engine found
  on the way is written down as a roadmap row and built by another session.
- **The clean room** is a READER in a separate session who writes the facts in its own words, and
  an implementer who never opens the source (`clean-room` skill). `node tools/clean-room.mjs
  licence <path>` says which side of the line a destination is on; `node tools/lift.mjs plan
  <from> --to=<dir>` says the same for code moved inside the tree.
- **The checks behind it**: the licence gate and the read record (`tools/lift.mjs`), the
  similarity gate on a rewrite (`tools/similarity.mjs`), the audit of every MPL file against the
  listed GPL sources (`make gpl-audit`; a source is listed in
  `.agents/skills/lift/gpl-sources.json` before it is read), and the dependency direction
  (`tools/check-plugins.mjs`).
- **Reading directly is never copying.** What lands is behaviour in our structure; a table or a
  routine kept close because its bits must match carries its origin's copyright line
  (`docs/shooters-edge.md` § Licensing and the clean room).

A "reader" in the system pages below is whoever writes a system's facts into `porting/`: the
building session itself where the table says read directly (a second session only for size, a
long table split between fresh pairs of eyes), a clean-room reader where it says the clean room.

## How a game's best parts reach every game

**One path.** A game played as itself is a remix whose settings all name itself, run by the same code
that lends its parts to the others ([`porting-games.md`](../porting-games.md) § Remix, which also
lists what does not work that way yet). So a part is lifted by moving the one function, never by
writing a borrower's version beside it.

The point of porting many games into one shell is that each game's strengths become every game's,
and none of its weaknesses do. Every port runs the same loop for every system:

1. **Census.** The game's facts for the system are written in our words, read from its source
   directly or through the clean room by where the code lands (§ Who reads the source)
   (`porting/shooters-edge/<topic>.md`, tagged ORIGINAL release or LATER fork where both exist:
   the server-gaps thread's first inventory was a modern fork's and had to be split).
2. **Map against the shared layer.** For each fact: already shared (use it, add only the game's
   wiring), shared with a difference (a field of the profile row, a table entry, a wrapper; never
   an `if`), or the game's own (a file of the game's beside the previous game's).
3. **Ledger.** What the game does better than the games before it goes in [`ledger.md`](ledger.md)
   as a BENEFIT, with the layer it is lifted to. What it does worse goes in as a DRAWBACK, with the
   shared piece that already does it better.
4. **Lift the benefits.** A benefit's mechanism goes to the lowest layer every game shares, under
   one name of ours; it is ON in the game it came from and OFF in a game that never had it, so
   every game still looks and plays as it did until the player turns it on
   (`docs/porting-games.md` § Improvements one game had). A benefit two games already have under
   two spellings is one setting of ours with each spelling a synonym in its game's layer.
5. **Leave the drawbacks.** The new game is built on the shared piece that does better: its
   limits are not reproduced unless the original's behaviour IS the game (its move's numbers, its
   weapons' timing, its protocol for stock clients). Where interop needs the limit (a stock client
   speaks only the original protocol), the limit stays on that wire and our extension lifts it for
   our own client, offered by a bit a stock end never sees (`network.md` § Our extensions).
6. **Prove it.** The earlier games' goldens and lab digests do not move when a lift only moves
   code; a lift that changes behaviour rewrites them in the same PR and says why. Each lifted
   feature gets one test per game that has it.

## Writing a page

Each page keeps this order, so an agent finds the same thing in the same place on every page:

1. **Scope** (one paragraph): what the system is and where the player meets it.
2. **Shared**: a table of layer, file, what it gives.
3. **Each game's**: a table of Quake's, Quake II's, and what the third and the sector
   family will need.
4. **Adding a game**: the hook points, in order.
5. **Brought and left behind**: the system's rows of the ledger.
6. **Gaps**, **labs and tests**, **lessons**.

Product names stay out of these pages as they stay out of every page outside `porting/`: the first
classic game, Quake II, the third classic game (the arena game), the sector family. A page names
a file by its path and a setting by its name; a path that moves is fixed in the page in the PR that
moves it (`make find` finds stale paths).

When a port teaches a lesson, it goes in the owning skill's `.lessons/` and, when it is about where
a system's pieces go, in that system's page under **Lessons**.
