# Porting a classic game: where each piece goes

For whoever is about to bring the next classic game into Shooter's Edge. The order of the
work is `docs/shooters-edge.md` § Adding a classic game: the checklist; this page says
**where** each piece and each console setting lives. The refactor that put today's code in
these places is rows M60, M73, M93 and M106 (`docs/goals/`); the `port-game` skill walks a port
through this page.

**System by system**: [`docs/porting/`](porting/README.md) takes each system of a game (content,
maps, picture, models, held weapons, sound, movement, network, server, rules and mods, client,
settings, demos, bots, online services, the small features) and says what is shared and where,
what each game owns, the hook points a new game fills, and keeps the ledger of every game's
benefits taken by all and drawbacks left behind ([`docs/porting/ledger.md`](porting/ledger.md)).

A game of another family, whose maps are a flat plan of sectors and whose figures and held
weapons are pictures, has its own research page: `docs/porting-sprite-games.md` (the map
converted to 3D, the family's move beside the first classic game's, sprites in remix, the risks).

**The core rule: lift what is truly shared, and only that.** When the next game needs something
that already exists for one earlier game only, lift it a layer up (game → shooter plugin → engine)
when it is truly shared: code that has to change at the same time in every game, and whose every
improvement every game should get. Anti-cheat, voice chat, lobbies and crosshairs are shared.
Sameness by coincidence is not: two games having a weapon of the same name and idea does not
make one weapon. Shared code must not turn into code full of per-game branches; if a lifted piece
needs an `if` on the game, it was not shared, and stays in each game's module.

The test: would an agent changing it in one game ask "should I change this in the other game
too? It still uses the old implementation"? Then it is shared. Shared, so every game gets each
improvement: pak and file handling, the netcode, the server, TV, proxy, forward, the hub,
anti-cheat, voice, lobbies, crosshairs. Demos are split: each game's demo format is its own, the
multiview demo's machinery is shared where it can be, and what a player does with a demo
(playback, seeking, speed, following a player, highlights) is the same in every game.

Then put each piece in the narrowest layer whose users all share it with the same meaning: not
lower (a copy per game), not higher (a knob for every game's variant).

## The layers

Dependencies run down only: shell → game module → classic layer → plugins → engine.

| Layer | Home | What it holds | Its settings |
| --- | --- | --- | --- |
| **Engine** | `engine/` | Any genre: the picture, sound, input, the window, files and packs (`vfs`), the network, the dedicated server and lobby, the console, saves, replays, mods, labs, `ge`. The sky, clouds, weather and wind. The live map's drawing (`engine/overview`; a game brings only an adapter, `docs/shooters-edge.md` § the checklist, step 16) | `r_`, `s_`, `vid_`, `in_`, `m_`, `net_`, `con_`, `scr_`, the sky's and weather's cvars |
| **Shooter plugin** | `genres/shooter/` (with the readers `kits/bsp`, `kits/morph`, the VMs `kits/quakec`) | What every shooter shares: the move, the loop, the protocol family, the content layer (search path, open calls), weapons and projectiles as mechanisms, the HUD's parts, demos and recording, the scoreboard, match state, movers (doors, lifts, trains), item roles; the bots any shooter links are `kits/shooterbots` beside it | The move and loop (`sv_`, `pm_`, `genres/shooter/settings.hpp`), the shared HUD, demo and view settings |
| **Engine generation kit** | `kits/gen<N>/` (`kits/gen3`: the `gen3` skill, M114) | One engine generation's technology that every game on it needs unchanged: for the third, the script and info texts, the wire, the channel and the delta codec over a game's field tables, the server's and client's ends, the entity space and sight, the bot library and its map. A game's numbers, records and tables are handed in, never included (`docs/porting/README.md` § The next games, in order) | None of its own: a game registers the library's named settings it uses (`gen3/bot_settings.hpp`) in its own layer |
| **Standalone bots** | `bot/` (`sebot`, `docs/sebot.md`, M100) | The shared shooter bots as a program that joins any server as a client: a game's bot module in `bot/<id>/`, the brain, the squad; no game links it | `bot.cfg` |
| **Classic enhance** | `games/shooters_edge/enhance/` | Better looks and sound for the player's own packs | One classic-enhance switch per effect (`switches.hpp`); every effect can be turned off |
| **Classic layer** | `games/shooters_edge/classic/` | What the classic games share below their modules and no shooter of our own would link: the content layer, the protocol family, place names, item roles, the classic look | The classic look's (`r_look`, `vid_ref`) |
| **Game module** | `games/shooters_edge/games/<id>/` (`q1`, `q2`, `q3`; § The module structure) | That game's rules, items, weapons' numbers, monsters, file formats as the game reads them, protocol version, demo format, menus' art | Settings only that game has, registered by its module |
| **Shell** | `games/shooters_edge/` | The menus, the game picker and pack loading, the server browser, remix | The shell's own (`hud_style`, the menus) |

## The module structure

**Every classic game is one folder under `games/shooters_edge/games/`, named by its id, with the same
folders inside as every other game's.** A new game starts by making that folder; nothing of it goes
anywhere else under `games/shooters_edge/`, and no file of it is told apart by a prefix in a shared
folder.

```
games/shooters_edge/
  classic/        the classic layer: shared by every game, below every module
  games/<id>/     one game (q1: Quake and QuakeWorld; q2: Quake II; q3: Quake III Arena)
    LICENSE.md    makes the folder a module: its licence tier, and SE_GAMES can leave it out
    defs/         the game's numbers and pure functions: its move, weapons, bodies, items,
                  monsters' tables. Always built. The ONLY part anyone outside may include
    net/          its protocol: the wire, the handshake, its server's and client's ends
    server/       its server: the game's rules and monsters as the server runs them
    client/       its client: the adapter, its demo formats, its effects
    hud/          its status bar and its art's layout
    menu/         its menu pages
    bots/         its bots' module row: arsenal, the move its nav is walked with
    rules/        its own match rules, where it has them apart from the server's
    labs/         its own labs (built into the one `labs` executable; left out with the game)
  client/ menu/ server/ rules/ net/ ...   the shell: the window, the menus, the game picker,
                  remix, the listen server. No game's own file lives here.
                  client/ is folders by subject: window, join, world, view, hud, chat ...
```

A game leaves out a folder it has nothing for; it never adds one of another name without every
game's layout gaining it.

**The rules a module is held to** (`tools/check-plugins.mjs`, the build, and a build with the game
left out of `SE_GAMES`):

1. **A module includes no other module.** Quake II's files never include Quake's. What two games
   need of each other is in a `defs/`, in the classic layer, or lower.
2. **Nothing outside a module includes it, except its `defs/`.** The shell and the classic layer
   reach a game through the module tables (the game's, the net's, the client's and the bots' rows
   it registers), never by its headers. Remix reads another game's `defs/` and nothing else of it.
3. **`defs/` and the classic layer include nothing above them**: no module, no shell.
4. **The build links without it.** `SE_GAMES` names the modules a build holds; a module left out
   takes nothing of the others with it, and its licence leaves the build (`cmake/Licence.cmake`).
   It takes its `defs/` too (`SE_GAMES_STRICT`, on by default), so a game alone carries no other
   game's numbers or assets: shared code and remix that read another game's `defs/` sit under
   `#if SE_BUILT_<ID>` with a call that does nothing in its place, and a test or lab that stages
   another game's files goes with that game (it includes the game's header, or says
   `// needs-module: shooters_edge/games/<id>`; a single case inside a test sits under `#if SE_BUILT_<ID>`,
   and its file names none of that game's headers but `defs/`, or a build without the game drops the
   whole file: `tools/check-plugins.mjs` refuses one that does).
   Each game is built and tested alone with `cmake --preset release -B build/strict-<id>
   -DSE_GAMES=<id>`.
5. **A game's code of a higher licence tier stays in its module** (a version 3 game's whole module,
   its `defs/` too: the tiers' rule in `AGENTS.md`).

**Where a piece goes**, asked in this order:

| The piece | Its home |
| --- | --- |
| Any game of any genre would use it | `engine/` |
| A shooter of our own would link it unchanged | `genres/shooter/` (the kit), `kits/shooterbots/` |
| Every game on one engine's technology needs it unchanged (its wire, entity space, bot library) | `kits/gen<N>/`, the game's numbers handed in |
| Every classic game shares it, with one meaning | `games/shooters_edge/classic/` |
| A number, a table or a pure function of this game that shared code or remix reads | `games/<id>/defs/` |
| Anything else of this game | `games/<id>/` under the folder for what it is |
| The window, the menus, the picker, remix | the shell |

**Three places, and only three.** Every file of Shooter's Edge's classic games is in one of them:

- **`classic/`**: what every classic game shares with one meaning (the content layer, the protocol
  family, the look). Code every game's module would otherwise write alike is lifted here, never
  copied into each module and never left in the first game's.
- **`games/<id>/`**: everything of one game, in the folders above. Two games that both need a thing get
  it from `classic/` or a `defs/`, never from each other.
- **The shell** (`client/`, `menu/`, `server/`, `net/`, `cli/`, `hub/`, `web/` at the top): the
  glue that loads a game and remixes it. It names no game: it walks the module tables, and where a
  program serves one game without being told which, it takes **the home game's** row, the first
  `SE_GAMES` names (`home_net_module()`, `home_listen()`, `home_adapter()`, `HomePreset`).
  A shell file that would need an `if` on a game asks for a hook in the row instead, in a small
  struct of its own header (`net/join_quirks.hpp`, `net/server_asks.hpp`, `net/module_listen.hpp`,
  `net/module_forward.hpp`, `client/window/home_preset.hpp`), and each game fills it in its module.

A program that only one game has (Quake's bot team today) is built when that game is, and a shell
command that leads to it says so in a build without the game.

**Own, do not borrow.** A game's move, physics and collision are its own even where they came out
equal to an earlier game's: the later game takes a COPY into its `defs/` (or a named set of its
own in the kit's seam) and names it in its settings, so one game's feel can change without
another's. Sharing is for mechanisms (the trace, the slide's seam, prediction's replay), not for a
game's numbers or its order of steps. Quake's and QuakeWorld's player move is the pattern:
`games/q1/defs/q1_move` is theirs, named by `MoveSettings::step`, and the kit's move is free to change.

**Every game equally isolated.** No game is the default the others are written against. Quake,
Quake II and Quake III Arena are each a module with a `LICENSE.md`, and a build of any subset of
them links (`SE_GAMES`; the merge queue builds Quake III Arena alone). Where an earlier game's
files still sit in a shared folder as the shell's defaults because later games were built on
them, that is a debt on the roadmap (`docs/goals/M73.md`, `docs/goals/M93.md`), not a pattern to
follow: a new game is written to the structure above from its first file, and a shared file that
needs an `if` on the game is split into each game's module.

**Porting a new game, first steps:** make `games/<id>/` with its `LICENSE.md` and `defs/`; add its id to
the modules the build knows (`games/shooters_edge/CMakeLists.txt`); register its rows in the module
tables; then build each system into the folder above that names it. A game on a technology already
ported links that generation's kit (`kits/gen3` for a game on Quake III Arena's) and never the game
it came with: its module holds only what the kit hands in (its field tables, its body and link
records, its move, its protocol's numbers), and a part the kit lacks that its first game still holds
is moved into the kit first, in its own PR (the `gen3` skill § Moving a part in). A game that brings
a new engine splits it while it is ported: its engine half in a new `kits/gen<N>` from the first
file (`docs/porting/README.md` § The next games, in order). Its tests are
`tests/shooters_edge_<id>_*` and `tests/classic_<id>_*` for its `defs/`.

## One shape for every game: the best pattern in each area

**No game is the template.** Each game got some areas right first, so for every area the pattern
is taken from whichever game does it best, and every game moves to it, the earliest games
included. A new game is written to this table from its first file. The table is the target; the
last four columns say where each game stands (row M93, `docs/goals/M93.md`, owns the moves; M77,
Return to Castle Wolfenstein's own, is done). Doom has no column while it is being built: its gaps are
`KNOWN_GAPS` in `tools/check-plugins.mjs`, each with the row of M61 that fills it.

The table is the shape. The features the games share, one by one, with where a new game connects each
and how to see it working, are [`docs/porting/features.md`](porting/features.md), the one checklist.

| Area | The pattern | Best example | Quake (`q1/`) | Quake II (`q2/`) | Quake III Arena (`q3/`) | Return to Castle Wolfenstein (`rtcw/`) |
| --- | --- | --- | --- | --- | --- | --- |
| The module | One folder per game with the folders of § The module structure; each folder registers its rows through its own `<id>_module.cpp`; a `LICENSE.md`, and a place in `SE_GAMES` so a build can leave it out | `q3/` | Has it (M73d): its `LICENSE.md`, its net, client and server rows, its rules in `games/q1/server`, its bots in `games/q1/bots` (M93d13) | Has it | Has it | Has it but for a `bots/` folder: its bots are in `games/rtcw/server`, with no row that seats them in another game |
| Move and physics | The game's own move, frame steps and entity physics in `defs/`, named by its settings (§ Own, do not borrow) | `games/q1/defs/q1_move`, `q1_physics` | Has it (M73c) | Has it | Has it | Has it: a move for each of its two programs (`games/rtcw/defs/rtcw_move`) |
| Rules and monsters | The game's rules in its `server/`; monsters as rows and tables in `defs/`; a mission pack's rules beside the base game's in the module | `games/q2/server`, `games/q2/defs` | Monsters as a table in `defs/` (M73e); its server row (`games/q1/server/q1_module.cpp`) makes a program's rules (M93d6); its rules in `games/q1/server` (M93d7) | Has it | Has it (no monsters) | Has it: the campaign with its characters, and the team match, in `games/rtcw/server` (M77h, M77i) |
| Settings | The game's cvars in a file of its module (`<id>_cvars`, the network's apart in `<id>_net_cvars`), each name that meets a lower layer declared `same` or `own` (§ One name, one meaning) | `games/q3/client/q3_cvars`, `q3_net_cvars` | Has it (`q1_cvars`, `q1_net_cvars`) | Has it (`q2_cvars`, `q2_net_cvars`) | Has it | Has it (`rtcw_cvars` over its map's and its play's files); its network's few are not in a file apart |
| Fair play | `competition`, the ruleset every game has under that one name, from the shared list of what we add (`classic/rulesets.hpp`): a RULESET row on the settings page, `sv_ruleset` on its server; a league's rulesets built on the same list | `q1/`, `q2/` | Has it, with five leagues' rulesets | Has it, with `duel` | Has it | Its player has it (`ruleset competition`, told to the server); needs its server's `sv_ruleset` and the menu row |
| Menu look | The game's pages and look in its `menu/`, drawn through the `OwnLook` seam (`menu/own_look.hpp`) and its `ClassicPages` hooks (title, label edge, letters, scoreboard); the shared menu keeps only the kit (§ The shell is the default) | `games/q3/menu/q3_look` | Has it (`q1_look`: the strips' pages, the help pictures, the plaque and title pictures, its carved letters and its scoreboard, through `ClassicPages`) | Has it (`q2_look`: the classic set's pictures in the game's own places) | Has it | Has it (`games/rtcw/menu/rtcw_look`; its packs' own menu files run on the generation kit) |
| Mouse pointer | Up to three of the game's bar pictures as the system's pointer (`OwnLook::pointers`, `menu/pointers.hpp`; `m_pointer` 1 to 3); 0, held by classic mode, is the one the game was made with: the look's own (`OwnLook::pointer`, and the game starts on it) or the system's arrow | `games/q2/menu/q2_pointers.cpp` | done | done | done | draws its own; its pictures open |
| HUD | The status bar's pictures and readings in its `hud/`; drawing that reads the menu's pictures beside its menu look (the hud library sits below the menu's), drawing that reads the client's state in its `client/`; the classic look its `hud_style` default while it is loaded | `games/q3/hud`, `games/q2/hud` | Has it: its pictures and items bar in `games/q1/hud` (`q1_hud_art`, `q1_hud_items`), its scoreboard in `games/q1/menu/q1_scoreboard`, `classic` its default (`add_game_look`; M106d, M106e) | Has it | Has it | Has it (`games/rtcw/hud`, laid out by its packs' HUD file) |
| Recordings and TV | Readers and playback in `client/`; all of TV (served, relayed, the face its clients see) in `net/`, beside the protocol; a conversion beside the reader its row names (`net/` or `client/`) | `games/q3/client/q3_demo_*`, `games/q3/net/q3_tv*`, `q3_demo_convert` | Has it: its readers and conversions in `games/q1/client` (`q1_demo.hpp`, through its row's `demo_begin_last` and `convert_stream`; M93d4) | Has it | Has it | Has it: its own traits over the kit's broadcast, relay and conversions (`games/rtcw/net/rtcw_tv*`, `games/rtcw/client/rtcw_demo*`, `rtcw_match_eyes` over the shared eye; held together by `se-rtcw-tv`) |
| Bots | The game's own bots: its rows in `bots/` (arsenal, maps' book, runs, its `<id>_module.cpp`); where the original shipped bots, those bots in `server/` over the generation kit's bot library, behind a game seam that lets `cr_bots` seat them in another game under every other `cr_` setting. The shared shooter bots are the standalone `sebot` (§ Bots), never a game's | `games/q3/bots`, `games/q3/server/q3_bot_*` on `kits/gen3` | Has it (`games/q1/bots`, M93d13) | Has it (`games/q2/bots`; Quake III Arena's bots seated in its matches, M93i) | Has it (offered as `cr_bots q3`, M83b) | Its bots play its matches from `games/rtcw/server`; no seam seats them in another game |
| Mods hosted | Every kind of module the original game loaded is hosted: the rules' program, and the client's HUD and menus where the game had them (`docs/porting/rules.md`) | `games/q3/client/q3_cgame_host`, `q3_hosted_menus` | Has it (progs, compiled modules) | Has it (game library) | Has it | Not decided: its original's modules are native libraries, which nothing here runs |
| Classic enhance | Every bake stage run on the game's packs (textures, light, sounds, models, pictures), each stage's count checked against the packs; what only the game draws in the shared effect loop in its module's row of that loop's table (`client/<id>_world_fx.cpp`, an `FxModule`), its own enhanced looks as data beside it | `games/q2/client/q2_world_fx` and `q2_enhance_fx`, M41v, M93c2 | Has it (`games/q1/client/q1_world_fx`: only its mission packs' coloured blast is Quake's alone; its enhanced looks are the shared set) | Has it | Has it (every stage on its packs, M93b, M107; `games/q3/client/q3_world_fx`) | Has it: every switch that means something in its maps (`classic/enhance_games.cpp` says which and why not); its row of the effect loop in `games/rtcw/client/rtcw_world_fx` |
| The running level drawn | The game's own scene each frame (figures, items, movers, shots) derives from `GameScene` (`client/module/client_module.hpp`) and is carried by `FrameThings::scene` and `FxFrame::scene`; the module's files that need the GPU are `client/<id>_world_fx.cpp` and `client/gpu_*.cpp`, built by those names | `games/q3/client` (its scene carried as `q3`) | Has it (the shared entities) | Has it (the shared entities) | Has it | Has it (`games/rtcw/client/rtcw_scene`) |
| A page over the level (a briefing, a notebook, a class picked) | The game's own `GameScreen` (`client/module/game_screen.hpp`) says it is up (`page`), reads the frame's keys and pointer (`page_input`) and draws it (`draw_page`); the window keeps every bind, the look and the menu's ESCAPE away from it and stands the level still when asked; `view_box` says in which part of the window the game goes on behind it, the 3D view drawn whole there in that shape | `games/rtcw/client/rtcw_window_pages` | None in the original | None in the original | None in the original | Has it: the briefing, the notebook, papers, the page of sides (`games/rtcw/client/rtcw_window_pages`, `rtcw_match_window`) |
| Music the game directs itself (calm, tense, a fight) | The game's own `GameScreen` answers `direct_music` each frame (`client/sound/directed_music.hpp`): the file, whether it goes round, the restart count, two loudnesses; it is told the file's end. A game that says nothing plays its level's track (`demo_music`, `level_music`) | `games/rtcw/client/rtcw_music` | None in the original | None in the original | None in the original | Has it (`games/rtcw/client/rtcw_music`) |
| Single player and multiplayer programs that share a folder but not their packs | Its load order gives each program's (`load_order_of(content, multiplayer)`); its network module answers `remote_multiplayer`, its recording reader sets `DemoState::multiplayer`; the window mounts the right packs | `games/rtcw/net/rtcw_remote` | None in the original | None in the original | None in the original | Has it; the multiplayer program's ranking of its packs is being put right (M77bh) |
| Quality ladder | `r_quality 0` to `10`, 0 pixel-matched to the original, `vid_ref`, a pixel-match lab (§ The quality setting) | all three | Has it | Has it | Has it | Has it (M77g) |
| Remix | One path: the game itself is played through the code its borrowers use (§ Remix, with where each part is). Every `cr_` part works both ways: the game's maps, weapons, items, figures, physics, announcer and bots offered to the others and theirs to it, reached by role through `defs/` (§ Remix) | `q1/`, `q2/`, `q3/` | Has it | Has it | Has it: items with their hit rules (M65t), weapons and figures both ways, its bots in the others (M93b, M93i) | Has it but for its bots: its weapons and items in Quake (M77gg), the others' weapons, items and movement in its rules and its window (M77gj, M77gl, M77gm, M77go) and their figures, maps and sounds (M77gn); its maps, soldier, movement, boxes and sounds in theirs (M77gi). Left: its bots in the others |
| The ledger | Four halves (client, client game and menus, rules, server), the reference's commit pinned in each, measured against the client players use today as well as the original | `q3` (halves), `q2` (modern reference) | Needs: the modern inventories folded in (the four halves are there: `q1-ledger-client`, `-cgame-menus`, `-server`, `-game`) | Needs: the client game's half named apart | Needs: the modern client's inventory | Has it, in five parts (the rules of each program apart), measured against the original |

When a game's column says Missing or Needs, the cell is a debt on M93, never a second pattern: the
next game copies the Best example column, not the game it happens to resemble.
`make agents-check` holds the gaps a check can see (`tools/check-plugins.mjs`: the licence, the
folders, each folder's `<id>_module.cpp`, the cvars files, `OwnLook`, the enhance file, TV in
`net/`): each gap a game has today is listed in the check's `KNOWN_GAPS` with the row that closes
it and prints as a warning; a new gap fails, and so does a listed gap once it is closed, until its
line is taken out, so the list only shrinks. For a game still being ported (`STILL_FILLING` in the
check) a closed gap's line only warns, so the change that adds a system's folder needs no edit of the
check; the game leaves that set with its last line. `docs/index.md` (`make index`) carries the
seams-by-game table, which `node tools/check-plugins.mjs --shape-table` prints alone (M93e).

## The shell is the default

Shooter's Edge is the default for everything; no game is (M106, `docs/goals/M106.md`). A shared
folder (`menu/`, `hud/`, `client/`, `net/`, `classic/`, `profiles/`, `cli/`, `server/` and the rest
outside the game modules) answers a missing row, a null module or an empty setting with the shell's
own answer, never with a game's: the shell's HUD is the modern corners, its menu the modern pages,
its scoreboard `score_modern`, its home game the first in `SE_GAMES`. A game's answer lives in its
module and reaches shared code only through its row or its look's hooks:

- the menu: the game's `OwnLook` and `ClassicPages` (pages, title pictures, the labels' edge, its
  letters, its scoreboard); the shared menu keeps the kit every game draws with (the pen, the glyph
  rows, the scroll, the quit box fed by the table's jokes, the console sheet);
- the HUD: the game's `HudArt` (pictures, `items_bar`) and its `hud_style` default, declared `same`
  in its cvars layer, so the classic look is the game's own default while it is loaded;
- the network, the client and the server: the game's `NetModule`, `ClientModule` and server rows.

`make agents-check` holds it (`tools/check-plugins.mjs`): a member or argument defaulting to a
game's enum value, id or folder, a fallback arm naming one, or a function whose last `return`
names one, fails in a shared folder. The ones there are today are listed in the check's
`KNOWN_DEFAULTS`, each with why it is not a default (a type only one game has, such as Quake's
weapon prediction); the list only shrinks. Labs keep Quake's maps as their content: pictures use real QuakeWorld maps by the project's
rule, which is a lab's choice of scene, not a default of the game.

## The quality setting

Every ported game gets `r_quality 0` to `10`, quality 0 its original look pixel-matched against
the original's renderers (`vid_ref soft|gl`, one setting in every game), classic mode (`vid_classic`) set by it,
classic enhance's QUALITY and RENDERER rows on the VIDEO page, the left-out build proved equal to quality 0 by
pixels, and its own pixel-match lab against the original: [`docs/porting/picture.md`](porting/picture.md)
§ The quality setting.

## Placing a setting or command

Ask in order, and stop at the first yes:

1. Would a game of another genre want it, meaning the same thing? **Engine.**
2. Does every shooter want it, meaning the same thing in each? **Shooter plugin.**
3. Is it an upgrade over how the original looked or sounded? **Classic enhance**, as a classic-enhance switch.
4. Otherwise it is **the game's module**.

The prefix follows the subject, not the layer (`docs/console.md` § Names). A demo command
that reads every game's demos is the plugin's; one that reads one game's format is that game's.

### Where today's settings live

| Layer | Settings and commands | Home |
| --- | --- | --- |
| Engine | The window (`vid_fullscreen`, `vid_display`, `volume`), the demo video (`demovideo_`, video.cfg), a hosting window's lobby words and settings (`ready`, `team`, `sv_lobby`, `sv_port`, `sv_maxclients`, `sv_login`), the dedicated server's `sv_` and `net_` | `engine/platform/window_cvars.hpp`, `engine/capture/video_cfg.hpp`, `engine/server/listen_console.hpp`, `engine/server/server.hpp` |
| Shooter plugin | The move buttons and mouse look (`+forward` ... `+attack2`, `sensitivity`, `m_invert`, `lookspring`, `cl_run`, `cl_yawspeed`), the crouch, walk and zoom keys held or toggled (`cl_crouch_toggle`), the hit mark (`cl_hit_markers`), what a player does with a demo (`demo_speed`, `demo_seek`, `demo_skip`, `demo_next`, `demo_bar`; smoothing is the picture's one `r_lerpmove`, `demo_lerp` and `cl_lerp` its other names), the move and loop | `genres/shooter/controls.hpp`, `genres/shooter/hit_marks.hpp`, `genres/shooter/demo_transport.hpp`, `genres/shooter/settings.hpp` |
| Game module | Its default keys, a mod's `impulse`, the quick weapon's and weapon groups' settings (they read its status bar), its demo format and recording's packing, its look settings a video resets, `scr_levelstats` | The game's `client/` files beside each |

A game's struct of settings derives from the shared one and adds its own fields
(`ControlSettings : ge::shooter::Controls`, `DemoPlayback : ge::shooter::DemoTransport`), and its
register call runs the shared one first: one body, no copy.

## One name, one meaning

Two games can give one cvar name two meanings: a classic game's `crosshair` picks a shape where
the next one's picks a picture, and a shadow setting can mean a blob under each model in one game
and a stencil volume in another. Players' configs carry each game's meaning, and **each game keeps
its classic look by default**: a newer game's better picture never reaches an older game because
both use the name. So a name means one thing per loaded game, and nothing merges two meanings
silently.

**One setting, every mode.** A setting acts wherever its subject is shown: a map played here
(the listen server, single player, bots), a server joined, a demo and TV alike. No setting works
"only on a QuakeWorld server" or "only in single player": the window's two frame paths (the local
game's and the watched stream's, `client/window/main.cpp`) read the same values (`ViewState` and
`DemoEyes::view` carry the view's; `draw_status_2d` draws the HUD for both; `hand_fx` lights the
hand in both), and where two modes had two switches for one subject they became one setting with
the others as its names (`r_lerpmove`, with `cl_lerp` and `demo_lerp`). Only what is about the
mode itself (prediction, rates, rcon, the demo transport) belongs to one mode.

**The layers.** The window registers every cvar in a layer (`console/cvar.hpp` § LAYERS,
`games/shooters_edge/client/window/cvar_layers.hpp`): `engine`, `shooter` (the genre plugin), `classic`
(the classic layer's picture), `shell` (Shooter's Edge's own) and `game:<id>`, the LOADED game's
own settings, registered when it loads and taken away when another game loads.

**Before a game registers a name, settle what it means in every game that has it.** The meaning
in each classic game comes from reading its source (directly for a GPL game, whose settings
register in GPL directories; `docs/porting/README.md` § Who reads the source), never from a guess
by the name; the facts are kept in `porting/shooters-edge/cvar-meanings.md`. Then:

1. **Every game that has it means the same, and the lower layer's setting is that thing** (same
   effect, units and direction; only the default differs): register it once, in the lowest layer
   they share, and give each game's default as a `same` row of the game's layer. Example:
   `scr_conspeed`, `loc_dist`, `fov`.
2. **The game means something else by it** (another effect, unit, direction, or values that mean
   other things): it is the game's own. Register it in the game's layer as `own`, bound to the
   game's own field and drawn by the game's own code: the lower layer's setting waits, unreachable,
   while the game is loaded, and comes back with its value when another game loads.
3. **Only one game has it**: it lives in that game's layer (or in a lower layer only if it is a
   lower layer's concept that other games will share; the camera's bob is the engine's).
4. **Ambiguous** (the name suggests one thing, the games differ, or the reader could not settle it):
   do not merge. Keep it in the game that is sure and leave the other game without it until a
   reader settles it. A shared setting with an `if` on the game is two settings.
5. **Another name for the same thing** (Quake II's `vid_gamma` is our `gamma`): ONE SETTING IN
   OUR NAME, and the game's own spelling a synonym of it in the game's layer
   (`Cvars::add_synonym`; a command's: `Console::add_command_synonym`). The game's own configs
   run as written, and our menus and saves use our name, so one config serves the whole series.
   Pick our name once (the engine's or the plugin's word for the thing), never a game's spelling
   because it came first. A command called `x` in one game and `y` in the next is ours `z`, with
   `x` a synonym while Quake is loaded and `y` while the second is.

**What lives in the game's layer lasts only while the game is loaded**: its spellings (setting and
command synonyms), its defaults (`same` rows), its own meanings (`own` rows) and its own settings.
Loading another game takes them all away (`Console::drop_layer`) and puts that game's in their
place, so typing a game's spelling works only while that game is the one loaded.

An undeclared meeting of two layers is a CLASH: the registry keeps the first, never writes the
second field, and records it. It is never printed to a player (another game loading is not a
fault), and `tests/shooters_edge_cvar_layers_test.cpp` fails on it for every game. A port is not
done while that test reports a clash.

**One config for the series.** The player's settings are one file for every classic game,
`<data folder>/settings/config.cfg`, in our names (`client/window/settings.hpp`); beside each game,
`<game folder>/settings/config.cfg` holds only that game's own meanings of shared names (`own`
rows and the game's names of its own). The series file is read with the loaded game's layer away,
so a game's own meaning never takes the series' value, and each setting is saved with the value
it has outside the game (`console/cfg.hpp` § SAVING ONE PART): Quake's crosshair stays
Quake's while Quake II is loaded. A game folder's config from before the series file
holds everything; it is read once as the game's file and written back split.
Over both, the player may give one game its own config, `config.<game>.cfg` beside the game's file
(`cfg_save_game`, `classic/game_configs.hpp`), read last so it wins in that game alone; a new game
gets it with no code of its own (`docs/console.md` § Startup).

**A game's own value over the common one.** In a config, the game's spelling of one of our
settings is that game's own value (`vid_gamma 0.9` beside `gamma 1`: Quake II shows 0.9, every
other game 1), in any order; `<game>:<name> <value>` says it in our name (`game:` for the loaded
one), `unset <game>:<name>` takes it away, and a value typed later is the common one again. The
loaded game's own values are saved in its file and other games' wait in the series' file; a named
`cfg_save empezar` writes `empezar.cfg` and `empezar.<game>.cfg` (`docs/console.md` § Scopes).

### The census: today's names in the two classic games

From the reader's facts (`porting/shooters-edge/cvar-meanings.md`, 2026-11-18) against every cvar
the window registers. "First" is the first classic game, "Quake II" the second.

| Kind | Names | What the window does |
| --- | --- | --- |
| **One setting in every game** | `sensitivity`, `cl_yawspeed`, `cl_run`, `lookspring` (shooter); `v_rollspeed`, `con_notify_time`, `volume`, `bgmvolume`, `vid_fullscreen` (engine); `v_blend`, `r_picmip` (classic) | Registered once in its layer; the classic defaults match |
| **The same, another default** | `scr_centertime` (first 2, Quake II 2.5); `scr_conspeed` (first 300 lines a second, Quake II 3 screens a second: another unit, `client/window/game_start.hpp`); `loc_dist` | The game's layer gives its default (`same`), or the game's row in `profiles/` |
| **The same, Quake II's own spelling** | `vid_gamma` = `gamma` (higher darker in both), `s_volume` = `volume`, `gl_dynamic` = `r_dynamic`, `gl_lightmap` = `r_lightmap`, `cl_gun` = `r_viewmodel` | Synonyms in Quake II's layer, gone with it |
| **One setting, QuakeWorld's own spelling** | `scr_consize` = `con_height`, `scr_conalpha` = `con_bgalpha`, `gl_consolefont` = `con_font`, `r_drawparticles` = `r_particles` (its rulesets' lock reaches it), `cl_net_clientport` = `net_clientport`, `in_grab_windowed_mouse` = `m_grab`, the command `vid_reload` = `r_reload`; Quake II's `gl_swapinterval` = `vid_vsync` | Synonyms in each game's layer, gone with it |
| **Once one game's, now every game's** | `r_modulate` (the lightmaps' scale, 1 in both), `r_anisotropy` (Quake II 1, none; Quake 0, the renderer's own), `m_grab`, `net_clientport` | The classic layer (the classic look's, `games/q2/client/q2_session.cpp`'s shared settings); a game's default a `same` row. The audit of every name the games share, and what is left to lift, is the working area's `common-settings.md` |
| **One thing, three spellings** | The gun's offset: ours `r_viewmodel_x`/`r_viewmodel_y`/`r_viewmodel_z` (game units, right, up, forward), Quake's `r_viewmodeloffset` (one text of units, right, down, forward), Quake II's `cl_gun_x`/`cl_gun_y`/`cl_gun_z` (units, right, forward, up). The gun's lens: ours `r_viewmodel_fov` (degrees across at 4:3, as `fov`; 0 the view's), Quake II's `cl_gunfov` (the same, 90) | One setting each. Quake II's names are whole synonyms of ours in its layer (its 90 a `same` row); Quake's text is a SPLIT synonym over our three (`add_split_synonym`), its second word ours turned over, so no player flips a sign |
| **One thing, two names, one shadowed** | The frame cap: ours `cl_maxfps`; Quake II's `r_maxfps`, while its own `cl_maxfps` (the moves a second) sets ours aside | Quake II's layer binds `r_maxfps` to the same cap, started at the cap in force when it loads and saved with its own settings; ours comes back with its value when it leaves (`client/window/cvar_layers.cpp`). Follow-up: a synonym that reaches a setting set aside while its name is shadowed would make it one setting |
| **Another meaning in Quake II** | `crosshair`: Quake 0 none, 1 its +; Quake II 0 none, 1 to 3 its own pictures `ch1`..`ch3` | Quake II's layer registers it `own` (0..3, its pictures); the engine's comes back when Quake loads |
| **Quake's only, inert in Quake II** | `v_bob`, `v_bob_cycle`, `v_bob_up`, `v_rollangle`, `v_kickpitch`, `v_kickroll`, `v_kicktime`, `v_idlescale` (Quake II's view is its rules': `bob_up`, `bob_pitch`, `run_pitch` and kin, server settings) | The engine's camera; Quake II's view does not read them |
| **Quake's only, still applied to Quake II** | `v_contentblend`, `v_quadcshift`, `v_pentcshift`, `v_ringcshift`, `v_suitcshift`, `v_damagecshift`, `v_cshiftpercent` | Next: move them to Quake's layer so Quake II's screen tints are its own (no such settings) |
| **Ambiguous: other meanings in the games, ours is the engine's** | `cl_maxfps` (first: frames and packets 30..72; Quake II: frames, 90; ours: a draw cap), `r_viewmodel` (an opacity in the modern client), `r_drawflat`, `v_contentblend` (a switch or a strength), `crosshair_color` (a palette index or RGB), `skin`, `deathmatch` (a rule variant or a switch), `password`, `sv_airaccelerate`, `samelevel`, `in_mouse` | Not merged with any game's: a game that needs its own meaning registers it `own` |
| **Three meanings, the silhouettes not ours yet** | `r_shadows` (first: a 50 % black flattened silhouette under each model, 0 by default), `gl_shadows` (Quake II's: the same silhouette), `cg_shadows` (the third game: 1 a round blob, 2 stencil volumes, 3 the silhouette) | When the classic shadows are built, the silhouette is one setting the first two games share by their own names; the third game's is its own: its blob and its volumes (`kits/bsp/app/cast_shadows.hpp`) are drawn, its silhouette is not. Any of them is drawn only where the lights throw no shadow of the figure's own (`look::figures_cast`: the modern look with `r_shadows_live` on), never both |

**Lifting.** When the next game's meaning of a game-only setting turns out the same, move the
setting a layer down in its own PR and turn the earlier game's row into a `same` default; when it
turns out different, both stay each game's `own`.

## Bots: what is shared and what is each game's

A game has two kinds of bots, and they never share code (`docs/sebot.md`):

- **The shared shooter bots are a program, `sebot`** (`bot/`, M100): they join a server as clients
  over the network, so a game links none of their code. A new game gives them one module,
  `bot/<id>/`: its row of the squad's seam (`SquadGame`, `bot/squad/squad_client.hpp`), its network
  client turned into a bot's world (the mirror), its arsenal and maps' book, the move its nav is
  walked with. The network client it builds on is the game's headless client library
  (`shooters_edge_<id>_netclient`: protocol, join, prediction; no window, HUD, recordings or
  server). The brain (the fighter, the mind, the nav, the pilot,
  senses, aim, dodge, talk, the trained nets) is `bot/brain` and `kits/shooterbots`; what a game
  hands it is its `BotArsenal` (`shooterbots/bot_arsenal.hpp`: weapons and item rows, the words and
  sounds, its maps' book, its `TeamWords`). Until M100 has moved them, a game's runs over its own
  server sit in its module's `bots/` (`games/q1/bots`: arsenals, maps' book, co-op and fight runs) and the
  shell keeps only the seats and the table (`games/shooters_edge/bots/`).
- **A game whose original shipped bots keeps those bots**, as players know them (Quake III Arena's:
  their characters, chat, skill and goals). They live in the game's `server/` (`games/q3/server/q3_bot_*`)
  over the generation kit's bot library (`kits/gen3`'s `aas*`, `botmap*`, `bot_*`), behind a game
  seam that lets `cr_bots <id>` seat them in another game's match under every other `cr_` setting
  (M83b, M93i). A later game on the same technology links the kit's library and writes only its
  own brains and data.

## Do not over-generalize

- **The same weapon in two games is two weapons.** A rail gun in Quake II and in the next
  game keeps each game's numbers, sounds and settings in each game's module. Share the
  mechanism (a hit-scan trace, a trail's drawing), never one weapon with a knob per game.
- **Classic enhance may offer one effect per game**, for example two rail trails, each profile
  naming its own. It does not grow one effect with parameters that cover both.
- **The same bot move in two games is two moves.** A hop or a blast jump is tuned to each game's
  numbers; share the hands that press the keys, never one trick with a knob per game.
- **Lift when the next game needs it, not before.** When its piece and an earlier game's must
  change together, move it up a layer in its own PR (goldens unchanged prove the move); until
  then, a file of the game's own beside the previous game's.
- **Nothing shared asks which game is running.** A difference between games is a field of the
  profile row or an entry in the module's table, never an `if` on the game's id.

## Improvements one game had, offered to every game

(Asked by the maintainer on 2026-11-19.) What makes one classic game better to play (a convenience,
an aid, an effect that tells the player something) is offered to every game: its mechanism in the
lowest layer they all share, its setting under one name of ours. **It is on by default in the game
it came from and off in a game that never had it**, so each classic game still looks and plays as
it did until the player turns it on: the setting's default is the older game's (off) and the game
it came from sets its own with a `same` row in its layer (§ One name, one meaning). The census,
both ways:

| What | From | Where it lives | Default |
| --- | --- | --- | --- |
| A power's coloured shell on its carrier (`r_powershells`) | Quake II | the window's model draw (`games/shooters_edge/games/q2/defs/q2_look.hpp`'s `power_look`), either game's bits | on in Quake II, off in Quake |
| An item's pulsing light (`r_itempulse`) | Quake II | the same | on in Quake II, off in Quake |
| Signs over players' heads (`r_player_signs`) | Quake III Arena and the team games after it | `genres/shooter/signs.hpp` (who wears which, seen by whom), `games/shooters_edge/client/hud/signs.hpp` (the pictures) | always on in Quake III Arena, as it had them; off in Quake and Quake II |
| A mark over a flag's carrier (`r_carrier_mark`) | the objective games | `games/shooters_edge/client/hud/signs.hpp`, a game's `ClientModule::carriers` | off in every game that never had it |
| The landing dip (`v_landdip`) | Quake II (its server's fall kick) | `engine/camera`'s first-person rig | 0 in Quake; Quake II's own kick from its rules |
| The easy jump, the blast-jump helper, aim help, the quick weapon, weapon groups, place names, the demo transport, chat ignore lists | Quake's clients | `genres/shooter`, `engine/console` | as each game's clients had them |
| The radar, autotrack, highlights, the live map | Quake's tools | `engine/overview`, the window's demo code, on both games' recordings | on |

Left in their game, and why:

- **Footsteps** (Quake II): Quake ships no step sounds, and a game uses only its own
  assets outside remix; remix carries them (`profiles/remix_sounds.hpp`).
- **Weapons seen in other players' hands** (Quake II): Quake's player model has no
  weapon to change.
- **The help computer and the pickup icon** (Quake II): its single-player objectives have no
  counterpart in Quake, which says its pickups in the feed.

## Extend, lift, alias: taking a game's community programs

(Asked by the maintainer on 2026-11-29.) Each classic game has community clients and servers that
grew it after its release: QuakeWorld's competitive client and server, Quake II's modern client
and server, and Quake III's competitive engines (named in the working notes). A port takes their
FEATURES, not their visuals: multi-view demos, protocol extensions, teamplay, competitive play.
Three rules decide what happens to each:

- **Extend, never duplicate.** A feature close to one we already have is not ported a second
  time beside it. Ours is extended until it also covers what the new game's program adds (a
  demo format becomes another track of our recordings; a protocol extension, another bit of the
  family's negotiation; a teamplay macro, another word of the shared macros).
- **Lift what we lack.** A good, useful feature no game here has is built in the lowest layer all
  the games share and offered to every game (§ Improvements one game had: on in the game it came
  from, off in one that never had it).
- **Their configs work.** A player's config for the new game's program runs here: each setting
  and command it names is one of ours with that spelling a synonym, mapped by value where the
  values differ (§ One name, one meaning), or counted as not taken with the reason
  (`docs/porting/settings.md`). A setting of ours that the new game's names fit better is
  renamed, never given a second meaning.

Each feature is settled from the source first (`docs/porting/README.md` § Who reads the source;
a feature lifted to the engine comes through the clean room), and the game's ledger records where
it went: extended, lifted, mapped or not taken.

## Remix

**ONE PATH: A GAME AT HOME IS ITS DEFAULT REMIX.** The remix code is how the classic games are
played, not a feature beside them. A match is always a remix: for each part (weapons, items, shot
effects, HUD, monsters, figures, sounds, movement, rules) a setting names the game the part comes
from. A game played as itself is the remix whose every setting names itself; `cr_enabled 0`, or one
game installed, means just that. There is no second, "at home" version of anything.

- **One function per part and game.** What a game's weapon, item, shot, monster or readout does is
  written once: its numbers and pure steps in the game's `defs/`, its drawing in the game's module
  behind the module tables. The game calls it for itself exactly as another game does when it
  borrows it. A mechanism two games share sits below both (§ The layers).
- **The host asks for a part, never for a pairing.** Code named for two games ("Quake II's weapons in
  Quake III Arena") holds only what stands between them: which of the host's slots a thing takes, the
  ammunition that stands for its own, the wire's words. It holds no frames, timing, motion or look.
- **What stays apart: each game's rules and movement.** They are that game's feel. They are parts a
  setting picks whole, never blended and never merged into one with switches; a merge of code changes
  no game's feel, and quality 0 stays pixel for pixel.
- **Borrowed is held to home.** Every part has a test that runs it at home and borrowed and compares
  the two: a weapon's frames and shots a second, an item's height, turn, bob, scale and glow. Any
  difference is a bug or a line in the test that says why.
- **A new game is built this way from its first file.** Its weapons and items are first played through
  the calls a borrower uses; "remix" is then no step at the end, only the other names in the settings.
- **How to tell.** If something works in a game and is missing or wrong where it is borrowed, there are
  two versions of it. Do not mend the poorer one: make the borrower call the game's own and delete it.

**Where each part's one version is** (row M145, `docs/goals/M145.md`, which names the tests). Every
game already in follows this; a new game adds its own files to these lines.

| Part | The one version, and what stays apart on purpose |
| --- | --- |
| Shot effects | A borrowed weapon's shot tells what it met and which weapon it was, by name (`classic/told_shot.hpp`). Apart: a server or recording that tells nothing is worked out afterwards from the played game's events (`client/effects/world_fx_lent.cpp`), since there is nothing else to go by |
| Shots on the server | `games/q1/defs/q1_shots.hpp`, `games/q2/defs/q2_shots.hpp`, `games/q3/defs/q3_shots.hpp` and, for a weapon told as a row (`LentArm`), `classic/lent_shots.hpp`, fired over a host each rules is (`Shots`, `Rounds`, `Lines`, `RowShots` or `LentShots` in the file that fires them there; Return to Castle Wolfenstein's `games/rtcw/server/rtcw_worn_q*_shots.cpp`). Apart: Return to Castle Wolfenstein's own weapons at home keep their own shots, with rules a lent row does not have (through bodies, off shields, sway, lag compensation); the rows it lends are filled from the same tables |
| The grapple and the techs | `games/q2/defs/q2_hook.hpp`, `games/q2/defs/q2_tech_rules.hpp` and the cable, `client/effects/hook_cable.hpp`. Apart: how the hook flies and what it hits is each server's own missile |
| Monsters | Their minds, Quake's and Quake II's attacks (`games/q1/defs/q1_monster_attacks.hpp`, `games/q2/defs/q2_monster_attacks.hpp`), deaths and gibs (`games/q1/defs/q1_monster_deaths.hpp`, `games/q2/defs/q2_monster_deaths.hpp`, `q2_gib_rules.hpp`); a lent monster's mind, hiding, strikes and numbers are `classic/lent_monsters_play.hpp`'s. Apart: each host's files (`games/q1/server/rules_campaign_lent*`, `games/q2/server/q2_lent_monster*`) are the body it moves in that game's world |

Remix plays one game with another's maps, items, figures, movement or mod. So every piece of a
game module is either **lifted a layer** (when it is truly shared) or **reachable through the
module's tables** (the adapter, the rules runner's calls, item roles), so remix asks for it by
role and never by game. A game uses only its own assets everywhere except remix.

**A map of a game whose rules are not to be played** (sides, classes, objectives, a scripted campaign) is
rewritten once, as it is read, into the plainest words of its family (starts, doors, buttons, triggers, walls),
and goes the way every map of that family already goes; the played rules learn nothing new. What waits for a
rule nobody plays is left open or left out, never shut. A map with no items gets a set laid offline and kept as
rows (`classic/lay_items.hpp`), since finding every floor a player reaches takes seconds.

## Taking a game in: installs, discs, images and the soundtrack

A classic game is never played from where the player keeps it. Whatever they point at (an
installed game's folder, a store's install, a mounted disc or USB stick, or a disc image: `.iso`,
`.cue` with its `.bin`, a `.bin` or `.img` alone) is COPIED into the game's own data folder, and the
copy is what plays (`games/shooters_edge/classic/content/import.hpp`; the window's side,
`games/shooters_edge/client/content/take_in.hpp`):

    data/<profile id>/<base folder>/pak0.pak ...     the packs and the loose game files
    data/<profile id>/<multiplayer folder>/...        when the source has one
    data/<profile id>/music/track02.flac ...          the soundtrack, one layout for every source
    data/<profile id>/music/tracks.txt                its manifest: one line a track
    data/<profile id>/taken.txt                       the source's fingerprint and the files put in place

The data folder is the player's own, outside the game's program, so it outlives a rebuild, a new
version and a moved app: `~/Library/Application Support/gameengine2/shooters_edge/data/` on a Mac,
`~/.local/share/gameengine2/shooters_edge/data/` on Linux, `%APPDATA%\gameengine2\shooters_edge\data\`
on Windows (beside the game only when that cannot be written). A game is taken in once: a second
launch pointed at the same source finds its fingerprint (every file's path, size and time; a disc
image's own) unchanged in `taken.txt` and opens the copy without reading the source.

What a new game brings, and where:

- **Its content profile** (`games/shooters_edge/classic/content/profile.hpp`): the base folder and the first
  pack's name are how a source is recognised (at any depth: a disc keeps the game under an
  install folder, a store under the game's own name) and what is copied. Only what the game and
  its official mission packs need comes in: the numbered packs (`pak0` up, in the profile's pack
  and zip extensions) of the base, multiplayer and mission-pack folders, and the few folders a
  release ships loose (`content_folder` in import.cpp: movies, players' models, skins); never a
  client's or a mod's folder, another archive, programs, configs, saves or demos. A game whose
  release keeps needed content loose in a folder the list does not name adds that folder there.
- **Its installer, when the disc does not hold the game as files**: Quake's disc ships
  an LHA archive (`resource.1`) that the import opens in memory. Another installer format is a
  reader in `engine/vfs` and one more case in `open_installers`.
- **Its soundtrack row** (`kSoundtracks` in `games/shooters_edge/classic/content/soundtrack.cpp`): the disc's
  first and last music tracks and, when known, each track's length on the release's disc. Disc
  track 1 is the data; music tracks keep the disc's numbers (`track02` ...) whatever the source
  calls them: a store's `track02.ogg`, a rip's `Track02.flac`, an album's `01 - title.flac`
  (moved up one) all become `track02.flac`.
- **Its known tracks** (`kKnownTracks`, the same file): a track is known by the SHA-256 of its
  samples as little-endian 16-bit, which is the SHA-256 of the track's bytes in a disc image, so a
  `.bin`, a WAV rip and a FLAC rip of the same disc agree. Record a release's hashes from the
  manifest the first time a real disc is taken in (`tracks.txt`'s `pcm=`); never commit the audio.

The music is always FLAC (`engine/audio/flac.hpp`), the samples exactly as the source decodes:
a disc's track bit for bit, a store's Ogg Vorbis decoded once (lossy before it came, nothing
more lost). A better source replaces a worse one (a disc, then FLAC or WAV, then Ogg Vorbis); the
same samples again are left alone. Where the stores keep music, as players report it (not yet
checked against a real install here; correct this when one is taken in): the reissues keep
`trackNN.ogg` files in a `music/` folder in or beside their base folder under `rerelease/`; the
older store installs carried no music (their programs played the disc); other stores' installs
keep `music/` at the game's top or in the base folder. The import looks in any folder named `music`,
`cdtracks` or `soundtrack` at the game's top or beside its base folder, and in the base folder's
packs' `music/` entries; a mission pack's or mod's `music/` is not the base game's and is left.
The stores' library folders and the mounted volumes (`/Volumes` on a Mac) are `store_folders()`.

**Playing it.** The engine plays a kept track (`engine/audio/music.hpp`): decoded on a worker
thread, its left and right channels as two sampled voices panned hard to each side on the music's
own fader, `bgmvolume`, with the CD player's console command (`cd play|loop|stop|pause|resume`,
`engine/audio/music_console.hpp`). A port adds only the way a track number becomes the kept file
(`track_path`) and the track a level asks for (the classic family's world `sounds` key,
`level_track`); a game with another way to name its music maps it onto the same track numbers.

A game the window was started inside, or placed above, still plays where it is: that install
is the game's home, its configs and place names with it (`client/content/install_search.hpp`).

## Downloads into archives

A file a client lacks and fetches from a server goes back into the archive it came out of on the
server: `pak1.pak` is filled as `pak1.partial.pak` beside the game's packs and renamed to
`pak1.pak` once every file of it is held; a file the server keeps loose lands at its place under
`data/<game>/<folder>/`. Nothing in that depends on the game or the archive's format:

- **The archive** (`engine/vfs/partial.hpp`): `archive_origin` reads a file's origin off the
  server's search path, `keep_in_partial` fills the partial and puts the archive together. A pack
  comes back byte for byte; a zip-family archive (`.pk3`, `.pkz`) holds the same files in the same
  order. A new archive format is one more source kind in `engine/vfs` and one more layout there.
- **The origin on the wire** (`write_origin`, `read_origin`, the same file): one body every
  protocol carries alike. A game's protocol sets aside one message id for it, sends it only to a
  client that agreed to it (the classic family's agreement is the `download-origin` bit of the
  engine's extension set in userinfo) and sends it before the file's first piece.
- **The two ends** (`games/shooters_edge/classic/content/downloads.hpp`): the server answers the origin with
  `served_origin` over its content, one line in the game's config; the client hands every fetched
  file and the origin (or none) to `keep_download`, which writes it and mounts it at once.

What a new game writes is only its protocol's part: its download messages, the message id for the
origin and the agreement, and where its client calls `keep_download`. A server that is not ours
tells no origin, so the file is kept loose and still used. Keep the original game's rules on what a
server will send to a client that did not agree (Quake II's server never sends a map held in an
archive to such a client). Quake (`games/q1/net/qw_signon.cpp`, `games/q1/net/qw_client.cpp`)
and Quake II (`games/q2/net/q2_net_server.cpp`, `games/q2/net/q2_client.cpp`) are the two examples.

## Port from a ledger, never audit after

Quake and Quake II were each ported system by system and then audited for gaps, again and again,
and every audit found dozens more: a reader answers what it is asked, so a comparison system by
system finds only what its questions name. Both games ended by writing a **ledger**: one line for
every thing the reference has (each command, setting with its default, entity, item, monster,
message word for word, menu row, protocol message, flag, layout word), each marked `done`,
`partial`, `missing` or `not-taken` against our tree, committed in `porting/` and worked down one
big PR at a time by its missing count. The next game starts there: **the ledger is written before
the first line of the port, and the port is built from its rows** (`port-from-ledger` skill).

What the two ledgers taught:

- **Pin the reference first, by repository and commit, with the owner.** One ledger pass was
  read from a mod's fork of the chosen reference: a twentieth of its rows were the fork's own, and
  its muzzle flashes were the mod's. The ledger's header names the repository and the commit.
- **Write the whole ledger before any fill.** Rolling audits move the target; a complete list only
  goes down, and its count is the progress report.
- **Enumerate from the source's own tables**, not from the game as remembered: the command table,
  the setting registrations with their defaults, the spawn table, the item list, every print.
- **One reader per half** (the rules, the server, the client), each **saving its file table by
  table**, so a reader stopped by a usage limit or a timeout loses nothing.
- **A status found by a name is a guess.** A setting of the same name may mean another thing here
  (§ One name, one meaning); a row is `done` when a test or a lab holds it as a player sees it.
- **Know what a check checks.** A lab that puts players on each key and exit tests co-op's
  plumbing, not that anyone can get through a map; a bot's playthrough is another lab. Say which
  one a result comes from.
- **A program the reference's release lacks** (Quake's single-player rules ship only as the pack's
  compiled program) is run unchanged and its rows are held by playing it, not by reading it.

## Lessons from Quake II

Each is a lesson in `.agents/skills/<skill>/.lessons/` (`make lessons ARGS="shooter"`); read
the skill's lessons before the first edit.

**Bringing a game in**
- A new game is a content row, a game row and a thin adapter of one-line forwards. Ask its files
  through `games/shooters_edge/classic/content` and the adapter, never by file names in the client.
- A mode's program is found by the profile's file names and its form checked, never by a fixed name.
- Take a classic program's numbers from the program itself; write any stand-in text new.
- Move a hard-coded path into the profile and prove the move by the labs' digests, not by reading.
- A second rules runner reads the map's own entities, mirrors its world into the loop's entities,
  and counts the host's time by the call. Every field the loop reads must be in the mirror, or it
  is silently zero.
- Know a release by its files (SHA-256); a pack that looks like a repack may be another release.

**Moving code between layers**
- The window asks the rules' world or a runner's trait, never which runner it is. Types the rules
  share live in `genres/shooter`; the filler for one program form stays in the game.
- Shared open calls take the game's content row as an argument, never its adapter.
- Lift by the third copy at the latest: the movers became one kit
  (`genres/shooter/mover_motion.hpp`), items swap by role (`item_roles.hpp`, one list per game).
- A move that keeps the goldens is proof the lift changed nothing; a setting that replaces a
  constant keeps the constant's arithmetic, or the goldens move.
- `main.cpp` files sit near the line cap: new wiring goes in a file of its own.

**Remix**
- Another game's figure plays this game's poses by its frames' names, not their numbers, and
  wears its own palette.
- A move told another game's numbers feels like that game only with all of them (the landing
  pause too); the stair double jump lives in the air's slide, not the jump.
- The classic rules run on Quake II's maps by tracing its models as brush solids.
- A map's own triggers come with it, whichever rules run on it: Quake's teleporters under Quake
  II's rules take a player as Quake does (the rise, the leaving speed, no hold), from the numbers
  both games' servers and clients share (`games/shooters_edge/classic/teleporters.hpp`). Rules drop a class
  they do not know, so a map from another game is checked for the classes only it has.
- A map's own movement features come with it, whichever move runs on it: Quake's move climbs
  Quake II's ladders by the rule Quake II's move runs (`genres/shooter/ladder.hpp`), read off
  the brush the trace hits, so a map without them moves exactly as before. A trace of brushes stops
  1/32 short of a plane, so a move's slide over them must push off a plane met twice (Quake II's
  slide does; Quake's does on brushes only), or a player sticks on a sloped face. A remix part is the
  other game's real logic (what it does, its numbers, effects and sounds), never a reskin.
- A weapon swapped in is the other game's whole: its hand (frames, refire, the held-fire runs),
  shots, damage, knockback, effects and samples. Lift the weapon's logic to `games/shooters_edge/classic`
  first (`q2_arms.hpp`), make its own rules step it from there, then have the played rules step
  the same code; the swapped rows name only the slot, the ammunition that stands for its own and
  the files. A weapon's own sounds are never swapped by `cr_sounds`. What the played rules have no
  word for travels in what they do send: Quake II's idle rests are the shared hand step's own, its
  view kick is read back off the hand's frames by the window (`client/held/arms_kick.hpp`, from the
  kick table both games read), and a pickup's lift is one more word in its row, its turn the
  window's by the model (Quake II's own item of that model turns or not).
- The other way round is the same rule: Quake II's rules wearing Quake's weapons fire Quake's eight
  as rows of their own (`games/q2/server/q2_quake_arms.hpp`), each number from the one place Quake's own
  rules read it (`profiles::kQ1Weapons`, `games/shooters_edge/games/q1/defs/q1_arms.hpp`), never Quake II's weapons
  renamed. The played game keeps its rules (armour, knockback, the items' timing); the items on
  the floor give the worn game's weapon of their role and its own amounts. Hits and blasts are
  sent by the worn game's look names (`q1_*`), which the window draws as that game's own effects.
  A remote client of ours gets them over the Quake II wire as our own temporary entities (the
  `named-effects` bit), read back as a Quake match's effects; a stock client gets none of them.
- The items are the same: armour, health and ammunition are taken by their own game's rules, from
  numbers each game's rules read in one place (`games/shooters_edge/games/q1/defs/q1_body.hpp`, `q2_body.hpp`). A
  rule that differs (Quake II's armour adding onto the worn one, Quake's replacing it) travels as
  one more word in the row the played rules already read (the armour's most, a box's amount, a
  weapon's carry limit for its ammunition).
- Each part of a match is one `cr_` switch naming whose part it is, chosen apart from the others.
  Items bring all of theirs: how they lie, turn and bob, the sounds of taking them and of their
  coming back (unless `cr_sounds` names a game), and the HUD whole.
- `cr_menu` takes `se` too: Shooter's Edge's own menus, in any game and with the remix off. A game
  gets it by giving its menu as rows: every page in its `MenuTable`, its look only through `OwnLook`,
  never a row or a word only the look draws, and the shared CLASSIC REMIX page in its table
  (`shooters_edge_menu_pages_test` asks every game of the build for that row).
- The `cr_` switches are the SERVER's (`kServer | kServerInfo`), only `cr_menu` and `cr_crosshair`
  the player's (the menu is drawn before any server; the crosshair is how one player sees), with
  `cr_hurt` and `cr_hitsound`: these four stay as he set them on any server and in any recording
  (`ServerRemix::of`), a stock one whose level is read as the game's own too. The
  host tells its remix in the server info (`cr_enabled 1` and each part naming another game:
  `client/remix/remix.hpp`'s `remix_info_lines`); our client joining, or playing a demo, reads it back
  (`remix_told`) and opens the same remix, its map, figures and sounds read from it, whatever the
  player's own switches say. Another client sees the server's game as it is sent.
- A sound part is every sound the players make, both ways: a name both games ship
  (`player/gasp1.wav`, `items/damage.wav`, `misc/talk.wav`) is the chosen game's own copy, read
  under the played game's that hides it (`vfs::find_below`), and what one game makes on the server
  and the other does not (Quake II's footsteps) is made by the played rules from the shared logic
  (`games/shooters_edge/games/q2/defs/q2_view.hpp`'s `step_q2_stride`) when the server's `cr_sounds` names that game.
- Things the players carry and the map holds that only one game has (Quake II's grapple and techs:
  `cr_grapple`, `cr_techs`) are that game's rules as small functions over a host's calls in its
  `defs/` (`games/q2/defs/q2_hook.hpp`, `q2_tech_rules.hpp`), run by its own server and by each server the
  remix lends them to (Quake's: `games/q1/server/rules_common_flag.cpp`; Quake III Arena's:
  `games/q3/server/q3_flag_things.hpp`). The server lines `sv_grapple` and
  `sv_techs` switch them from the next map, `flag_things_of` says which played games' rules have
  them, their files are read from Quake II's `ctf` folder, the cable is one effect every window
  draws (`client/effects/hook_cable.hpp`), and the tech carried shows in a place the played game's own bar
  has for such a thing (Quake's four runes; the right-hand side, under the item held for use, in
  Quake III Arena).
- A part only one game has (Quake III Arena's announcer and its awards: `cr_announcer`,
  `cr_awards`) is that game's rules as data and small functions in its `defs/`
  (`games/shooters_edge/games/q3/defs/q3_voice.hpp`), which its own client and the remix both run: the
  remix fills them from any game's scores (`client/remix/remix_voice.hpp`) and plays the words from that
  game's install.
- Monsters are paired by the part each plays (`classic/monster_parts.hpp`): a game's own table in its
  `defs/` says which of its monsters plays which (`games/q1/defs/q1_monster_parts.hpp`), so a new game adds
  one table and is paired with every other. Never name another game's monster in it.
- Any other pairing between games is a table of roles in `profiles/` (`remix_sounds.hpp`): a row per
  part both play, by role first and then by strength. A many-to-one pairing lists the extra rows
  after the first, and going back takes the first. A part with no row is kept as it is; silence can
  be a row too.
- Over a mod (`cr_over_mods`), only what the engine owns can be set over the mod's: the movement,
  by the server's lines after the mod's and by the engine's move that a game library asks for.
  What a mod's weapon does is compiled into the mod and stays its own.
- A monster swapped whole is the other game's numbers as data in the played rules' own shape: the
  Quake II's roster rows for the classic monsters, a spawn over the classic minds for Quake II's.
  Where the played rules cannot run a monster, it becomes the played game's partner
  (`runs_monster`), so a map never loses its monsters.
- Data one game's rules need from the other's is header-only (a roster, a pose table), so either
  rules library reads it without linking the other's code. Strings a native program adds for the
  other game's things go after its own list, built from that data rather than typed again.

**Menus and text**
- Every game's big menu lettering is cut into an alphabet of its own, one picture per character,
  from the player's pack at load (Quake's carved letters, `games/q1/menu/q1_carved_letters.hpp`;
  Quake II's plate letters, `games/q2/menu/q2_plate_letters.hpp`), with the letters a pack lacks pieced
  from the ones it has. Then any word, a page's title or a remixed menu's, is written in that
  game's own letters, never in another game's or in a stand-in font.
- An enhanced menu's letters are never cut, doubled or pieced from the enhanced pictures: a row
  doubled there is a stripe, a piece's edge a stair. Draw each large from the pack's own pixels or
  from strokes of our own, in the pack's colours (`classic/letters_relief.hpp`), and look at every
  letter in both sizes (`se-attract`'s letter sheet).
- A painting a few dozen texels wide (a plaque, a logo) stays soft however it is enlarged. Draw it from
  outlines measured on it (`q1_plaque`, `q2_plaque`; `classic/carved_sheet.hpp`), only for the exact
  picture measured (its print), never over a player's own; `ClassicPen::fine_picture` places it.
- A menu's size is a default the game gives (`menu_scale`, `Overlap::same`): look at the main menu in a
  tall window, and start it smaller when its rows touch. The game's own menu (`menu_modern 0`) stays as it was made.

**Classic enhance**
- A stage that reports zero on a new game's packs is a gap, not a pass: count each stage's files
  against the packs, matching names in any letter case.
- The replacement table says what the engine draws instead; the game still spawns the thing.

**Console**
- A shared cvar takes its default from the game's settings, and its help words follow.
- A game wraps an engine command by keeping its function, not by copying its body.
- A command registered after the console starts is unknown to `+` lines on the command line.
- A meta-cvar sets values under the explicit ones.
- A player's text reads like a game's (`docs/architecture.md` § Player text).

## Working rules

- **The ledger first**: a port builds the rows of the game's ledger, and a game without one gets
  one before its first line of code (`port-from-ledger` skill); an occasional audit corrects the
  ledger itself (`gap-analysis` skill), never a fresh comparison system by system.
- **No game is the template**: each area follows its best example (§ One shape for every game),
  and the next game's file sits beside that example's with the same shape.
- **Look first at how the earlier games solved it.** Before building any piece (downloads, demos,
  a server setting, a HUD element, a bot's move), find how the games already ported do it: `make
  find Q="<words>"`, this page's sections, the earlier game's file of the same name. When their
  solution is a shared one (in `engine/` or a plugin), use it as it is and add only the game's
  wiring. When the new game needs it a little differently, build that as a layer on top of the
  shared piece (a wrapper, a table entry, a field of the profile row) rather than a second copy
  beside it; when it really differs, it is the game's own (§ Do not over-generalize). Which of
  the three is a judgement call: make it, and say why in the PR.
- **Our rules are C++**, on the rules runner. The VMs only run community mods' bytecode.
- **Read the source for code of its own tier; the clean room for the rest.** A GPL game's source
  is read directly for its port's code in the GPL directories of the same tier, by a session that
  writes nowhere else. GPL source for MPL code (the engine), GPL-3.0 source for GPL-2.0-or-later
  code, and source no tier can take go through a reader in a separate session (`clean-room` and
  `lift` skills; `docs/porting/README.md` § Who reads the source).
- **The games by their names** (Quake, QuakeWorld, Quake II, Quake III Arena; `q1`, `qw`, `q2`,
  `q3` in code); the reference sources and kits are never named outside `porting/`.
- **Labs use real maps and models** from the player's packs, never test maps or test models.
