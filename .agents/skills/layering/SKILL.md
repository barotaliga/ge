---
name: layering
description: "Use before implementing ANYTHING in gameengine2, and to audit code that may sit too high: the checklist that puts each piece on its rung (engine for any game, genre, kit, the classic games' shared layer, the Shooter's Edge shell, one game's module), the baseline every game on the engine gets, splitting a feature into mechanism, meaning and look, and turning a misplaced piece into a lift row. `plugins` holds the build contract, `lift` the licence gate."
---

# Layering: which rung does this piece belong on?

Every piece of code has one right home: the lowest rung whose every user would take it
unchanged. A piece that sits too high is written again by the next game (Quake II's server
browser, Quake III Arena's); one that sits too low drags a game's words into code other games
read. This skill decides the rung. The build contract (targets, includes, the checks) is the
`plugins` skill's; moving code across a licence line is the `lift` skill's.

## The ladder

| Rung | Home | It belongs here when |
| --- | --- | --- |
| 1. Engine | `engine/<module>/` | any game would use it unchanged: a racer, a puzzle game and a shooter alike |
| 2. Genre | `genres/<name>/` (`shooter`, `racing`) | every game of the genre would, as part of what the genre is (frags, the player move, the record book) |
| 3. Kit | `kits/<name>/` | some games share it across genres and it is no genre: a map or model format, a body, the bots, a VM; an engine generation's technology every game on it needs (`kits/gen3`: the wire, the entity space, the bot library), its game's numbers handed in |
| 4. Classic layer | `games/shooters_edge/classic/`, `games/<id>/defs/` | what the classic games share and nothing newer would: their packs and palette pictures, the glyph-sheet console over its backdrop, their protocol family, item roles; `defs/` holds one game's numbers that remix reads |
| 5. Shell | `games/shooters_edge/` shared folders | only Shooter's Edge's own: the moon backdrop menu, the modern-corners HUD, the modern scoreboard, SELECT GAME, remix's pages, the first run, and the glue that hosts each game's rows |
| 6. Game module | `games/shooters_edge/games/<id>/` | one game's own: its look, letters, words, rules, HUD and scoreboard drawing, protocol, recordings' format |

Fall Line sits beside Shooter's Edge at rungs 5 and 6 (`games/fall_line/`); the kits only it links are
in `games/fall_line/kits/`.

## The checklist: before the first edit of any piece

Ask from the top; the first yes is the rung.

1. Is it on the baseline below, or would a game of another genre use it unchanged? → engine.
2. Would every game of the genre use it? → the genre.
3. Would games of different genres share it, without it being a genre? Or is it the technology
   every game on one engine generation needs unchanged? → a kit (`kits/gen<N>` for the latter).
4. Is it what the classic games share (their files, their pictures, their wire), not one game's? → the classic layer; one game's numbers another game reads → its `defs/`.
5. Is it Shooter's Edge itself, true whichever game is loaded? → the shell.
6. Otherwise → the game's module.

Then:

- **Split by mechanism, meaning and look.** A feature usually spans rungs: the scoreboard's model
  (rows, sort, teams) is the engine's, its frags and deaths columns the genre's, each game's board
  drawing its module's. Cut the file at each seam and say in both headers which half is where.
- **The shell is never a default.** A missing row, a null module or an empty setting means the
  shell's own answer; a game's answer comes through its row (`docs/porting-games.md` § The shell
  is the default, held by `tools/check-plugins.mjs`).
- **No game's words below rung 6.** A lower rung names mechanisms (recording, page, column),
  never a game, mode or file of one.
- **Second user, or baseline.** Off the baseline, a piece moves down when a second game takes it,
  not before (G4). On the baseline, it starts in the engine.
- **The licence follows the rung.** The engine is MPL: code reaches it from a GPL directory only
  through the clean room (`lift` skill), so a GPL session writes the behaviour, and an MPL session
  writes the engine code.

## The baseline: what every game on the engine gets

A game on the engine has, without writing it: the console (commands, settings and their tiers,
aliases, binds, cfg files, the saved config), the menu's page system and its common pages
(settings rows, video, controls and binds, load and save config, the screenshots gallery, the
recordings browser, the server browser, connecting and the server's info), saves and slots,
screenshots and video capture, recordings (record, play, seek, the playback bar and keys overlay,
timedemo, highlights, names from a template, export), TV, proxy, forward, the hub, the server
list, LAN discovery, the dedicated server and its server.cfg, the player's CLI and rcon, accounts,
stats and high scores, the HUD kit (fps, net graph, clock, speed, crosshair, feed), the scoreboard
model, the letter kit and charsets, and mods. A game wires these (a key, a folder, its words); it
does not build them.

Where the baseline's newer pieces live, to copy from (M106h):

| Piece | Home |
| --- | --- |
| Menu rows bound to the console | `engine/ui/menu_settings.hpp` (`docs/console.md` § Menu rows bound to the console) |
| Config and controls pages | `engine/ui/menu_config_pages.hpp`, `engine/ui/menu_controls.hpp` |
| Screenshots page | `engine/capture/gallery_page.hpp` |
| A page of many rows: columns, the panel, the look at one row, in a game's letters | `engine/ui/list_page.hpp` (`docs/console.md` § The list page) |
| Maps' pictures for such a page | `engine/serverlist/map_pictures.hpp` |
| Recordings page | `engine/replay/recordings_page.hpp` |
| Server browser page | `engine/serverlist/server_browser.hpp` |
| Scoreboard model, keys overlay | `engine/hud/scoreboard.hpp`, `engine/hud/keys_overlay.hpp` |
| A long job shown to the player (the console's top right) | hold a `core::Busy`, `engine/core/busy.hpp` |
| Letter kit | `engine/ui/letter_kit.hpp`, `engine/charset/letter_walk.hpp` |

A game's half of each is its look and words. Shooter's Edge's own pages still predate most of
these: a new game builds its pages on the engine's piece, never on a shell page beside it
(`games/shooters_edge/menu/scoreboard.hpp` over the engine's scoreboard model is the first done).

## The audit: finding code that sits too high

Run it per area (one feature: recordings, TV, the menu, the HUD), or when a second game is about to
write what another has.

1. List the area's files by rung: `make find Q="<area words>"`, then
   `git ls-files games | grep -i <area>` split into shell folders and `games/<id>/` modules.
2. For each file above rung 1, ask the checklist again. Signs it sits too high: its body names no
   game; two modules hold files of one shape (`games/q2/net/q2_tv*`, `games/q3/net/q3_tv*`); the area is on
   the baseline; the shell holds it but every game uses it.
3. Each finding becomes a lift row in the area's goals file (`docs/goals/<row>.md`): what moves,
   from where, to which rung, and the licence path that
   `node tools/lift.mjs plan <files> --to=<dir>` answers: `direct` (GPL to GPL: move it, the
   `plugins` skill's § Move code between homes), or the clean room (into MPL: the row carries the
   behaviour to rebuild, never the code).
4. `node tools/check-plugins.mjs` lists the shell's defaults that name a game (`KNOWN_DEFAULTS`):
   each is a finding of the same kind.
