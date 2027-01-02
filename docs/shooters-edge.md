# Shooter's Edge

The design of **Shooter's Edge**, a SHELL for the classic first-person
shooters the player owns, in modern C++ on this engine. It has no game of its own: no maps, no
weapons, no single player and no free stand-in for any classic game. What a player sees is its menu
over the moon backdrop; from there it loads Quake, QuakeWorld, Quake II, Quake III Arena or Return to Castle Wolfenstein from the player's own
folders, enhances them (classic-enhance) and remixes them (classic remix), and it is compatible with
the mods, maps, servers and clients of those games, whose formats and protocol it speaks. A multiplayer
base game of its own, whose weapons also mix into the classic games, is planned (M126,
`docs/goals/M126.md`; its first weapons, ammunition, armour and health play in Quake and QuakeWorld with
`cr_items se`); this page describes what is built. What it
can do, and how to install, host and film with it, is in its [readme](../games/shooters_edge/README.md).

**The built-in arena is a fixture, not a game.** The classic packs are never committed, so the
headless tests and labs run a free match of their own: the arena rules in C++ (`rules/arena*.cpp`),
the plans in `content/maps/`, the free sounds and the built held weapons in `content/`. No
player starts it, and nothing of it is ever shown in place of a classic game's own content.

The game lives in `games/shooters_edge/`. The games it plays are called by their names (§ The
games' names); the community clients, servers and tools whose source is read are named only in the
`porting/` working area, so the code speaks in its own terms (§ Licensing and the clean room).

## The games' names

Shooter's Edge plays the player's own copies of id Software's games, and every doc, comment, file,
identifier, lab and line of player text calls each one by its name. "Classic" is not a game: it
is the family of those games and the layers they share.

| Game | In prose and player text | In code, files, ids, labs |
| --- | --- | --- |
| Quake: its content, its campaign, its single-player protocol | Quake | `q1` |
| Its multiplayer client, server, protocol (version 28) and demos | QuakeWorld | `qw` |
| Quake II: its content, campaign, client, server, protocol and demos | Quake II | `q2` |
| Quake III Arena | Quake III Arena | `q3` |
| Doom, the sector-based sprite shooter (M61) | Doom | `doom` |
| Return to Castle Wolfenstein (M77) | Return to Castle Wolfenstein | `rtcw` |
| Wolfenstein 3D (M112) | Wolfenstein 3D | `wolf3d` |
| Duke Nukem 3D (M113) | Duke Nukem 3D | `duke3d` |
| The family and the layers shared by these games: `games/shooters_edge/classic`, classic enhance and its switches, the classic look, `hud_style classic`, the `classic_arena` move preset | the classic games | `classic` |

- **Names say what, never who we are.** The names are id Software's trademarks. We use them to say
  what a player's own copy is and what the game is compatible with ("load your Quake II folder").
  Our product is Shooter's Edge: no executable, target, package, app bundle, icon, logo or store
  text carries a game's name or look. `make agents-check` scans the build files for the marks
  (`tools/agents-index.mjs`, `BRANDING`). Where the window shows a game's name to a player, it says
  once that Shooter's Edge is not made or endorsed by id Software: SELECT GAME's foot
  (`menu/games_page.cpp`).
- **The command line names games by id.** `+set fs_basegame q1|q2|q3|rtcw` picks a game (a game added later is
  one more id); `-game <folder>` is a mod's folder, as each classic game names one.
- **"Classic" before a client, server or protocol is the family.** "A classic client" is any
  client of one of these games as it shipped, or one built to it; where the text means one game's,
  it names it ("a QuakeWorld client").

## What it is

- **Functionality, never code.** The game does what Quake does (the movement a player's
  hands know, the QC a mod runs, the packets a server sends), written fresh in this engine's
  C++ from the file formats, the protocol and the language's reference, and from measured
  behaviour. Existing GPL implementations are read to learn how; what lands is our own code in
  our own structure, and code carried over keeps its notice (§ Licensing and the clean room).
- **Compatible where it counts.** Existing content runs unchanged: pak and pk3 archives, a game
  directory per mod, BSP maps, the model, sprite, texture and sound formats, QC bytecode (the multiplayer and single-player `progs`), config files, and recorded demos. Our client joins the servers
  people run today and their clients join ours (§ The network).
- **Better where it can be.** Everything the engine already does well applies: a modern GPU
  frame over Dawn, the synth's mixer, deterministic simulation with labs and goldens, the bots'
  decision records, the `ge` CLI. The modern features players expect from today's clients are
  in the plan (§ Modern features), not bolted on later.
- **Reusable first.** Anything a first-person shooter, or any game on the same map format, would
  use goes in `engine/` or a plugin; only what makes Shooter's Edge itself stays in
  `games/shooters_edge/` (§ Where the code goes).
- **A test of the `ge` CLI.** The port is also the proof that `ge` is complete enough for an
  agent to build a second, very different game with it. Every command the port finds missing is
  added to `ge` when it is found (§ The `ge` tooling it needs).

## Compatibility contract

What existing content needs from the game, and therefore what "compatible" means. A row is held
by a lab or a test over free content (§ Content and test data).

| Content | Formats | What compatible means |
| --- | --- | --- |
| Archives and search paths | `pak` (a directory of files in one blob), `pk3` (a zip, stored or deflated, with its own directory tree), a `.pk3dir` directory standing in for an unpacked pk3 while a mod is developed; loose files over them | The base directory, then a game directory per mod (`-mod`, the server's `*gamedir`), archives in numeric then name order, later ones overriding earlier; the same file names a mod expects |
| Maps | BSP version 29, BSP2 (the larger-limits variant), the `.lit` coloured lightmaps beside them, BSPX lumps (extra data in the same file) | Every lump read: planes, nodes, leaves, the visibility (PVS, run-length coded), faces, lightmaps with up to four styles a face, textures (with animated and random sequences, liquids, sky), clip hulls (point, player, large), brush models, the entity lump |
| Models | MDL (vertex-animated, frame groups, skin groups, 8-bit packed vertices and normals from a fixed table), SPR (sprites with orientation types) | Every frame and skin a mod names; the player model's colours (top and bottom) remapped at draw time; frame interpolation as a modern client does it |
| Images | The 256-colour palette, the colour map (light levels to palette), LMP pictures, WAD2 (the 2D graphics: the status bar, the font) | Drawn as Quake draws them, and also as true colour (§ The picture) |
| Sound | WAV (8 and 16 bit PCM, mono, any rate, the loop cue) | Played at their own rates, looped where the cue says, spatialized, with ambient sounds by leaf |
| Game logic | QC bytecode: the multiplayer `progs` and the single-player one | Every opcode, the entity field layout the progs declares, the globals, the string table, the builtins by number, the server's entry points (`StartFrame`, `PlayerPreThink`, `ClientConnect`…), the engine-side fields the server reads (`origin`, `velocity`, `movetype`, `solid`, `effects`, `modelindex`…) |
| Extended logic | The extension builtins and fields modern servers and clients share, asked for by name (`checkextension`) | The common set first (§ Modern features), each one a row of a table the VM answers from |
| Config and console | `.cfg` scripts, `exec`, `alias`, `bind`, cvars with server- and user-info, `wait`; the advanced scripting today's clients added (§ Configs) | A player's existing config runs, however advanced; a server's `server.cfg` runs; a cvar the game does not know is kept and written back, never an error |
| Demos | Client demos (one client's view), MVD (every player, written by the server) | Played back, seeked, and written; an MVD from another server plays here |
| The network | The classic protocol (version 28) and its common extensions | § The network |

## Configs

Players carry configs that grew for years in today's clients, and a competitive player will not
rewrite theirs. `engine/console` therefore runs the console language at its full modern extent,
specified in our own words in `porting/shooters-edge/configs.md` and held by a corpus of config
fixtures we write (`tests/golden/console_*.txt`):

- **The classic core**: `exec`, `alias`, `bind` and `unbind` (with the `+`/`-` pairs a held key
  sends), `set`, `seta` (archived), `setinfo` and `serverinfo`, `wait`, `echo`, `toggle`, the
  command buffer's order, quoting and `;` splitting, `//` comments.
- **Variables in commands**: `$cvar` expansion in any command line, with escaping; alias
  arguments (`$1`, `$2`, `$*`).
- **Conditionals and arithmetic**: `if` / `else` blocks over numbers and strings, `inc` and
  `dec`, `cycle` through values, calculation into a cvar (`set_calc`-style operators: arithmetic,
  comparisons, string length, substrings, search), temporary aliases.
- **Bind modes and modifiers**: separate bind tables for the game, the console, menus and demo
  playback; modifier keys in a bind; key names for every key and mouse button and the wheel.
- **Team messaging**: message macros expanded at send time (`$health`, `$armor`, `$ammo`, the
  weapon, `$location` from a map's location file), message triggers that run an alias when a
  matching line is printed, and the teamplay filters.
- **Built for team chat** (`games/shooters_edge/client/chat/team_chat.hpp`): the percent codes from
  the player's own state, the fun characters as the classic font's glyphs, the `tp_name_*` words
  as plain words by default (a receiving client here draws no colour markup), and the `f_newmap`,
  `f_spawn`, `f_weaponchange`, `f_death` (`f_flagdeath` with a flag carried), `f_respawn`,
  `f_bonusflash`, `f_demostart`, `f_demomatchstart`, `f_demoend`, `f_trackspectate`,
  `f_freeflyspectate`, `f_focusgained`, `f_sbrefreshdone`, `f_exit` and `f_cfgload` aliases run
  on their events. The canned `tp_msg*` messages (report, lost, need,
  safe, help and the rest) say the player's state behind their short name; a received one shows
  that name in place of the sender's. `echo` fills in the codes too. A pickup, read from the
  state's change, feeds `%i`, `%Y`, `tp_msgtook` and `f_took`.
- **Config files as data**: `cfg_save` writing every archived cvar, bind and alias in a stable
  order, `cfg_load`, per-mod configs in the game directory, `autoexec.cfg`; HUD layouts as
  cvars, so a HUD config is a config.
- **Safety**: a server can stuff only what a client allows (the cheat and server-locked flags),
  a runaway alias loop stops at a depth with a message naming the alias, and a script's errors
  name the file and line.

## Playing it

The window is the program `se` (the target `shooters_edge`, `games/shooters_edge/client/`). A game played
on one machine runs as a LISTEN SERVER in the same process, and the player is its client, his commands handed to
the server's frame with no network between. It reads the maps out of your own copy of the
classic game's packs: `fs_basedir_q1` names the folder that holds `id1/pak0.pak` (and `pak1.pak`
for the full game's maps), and `fs_basegame q1` plays it (§ The game and its install). The packs are never copied or committed (§ Content and test data).

**The short way, on any machine** (`make setup` once installs what the build needs; [its readme](../games/shooters_edge/README.md)
§ Install and play):

```sh
make run:shooters_edge                                         # the menu over the moon, no game yet
make run:shooters_edge ARGS="+set fs_basegame q1 +set fs_basedir_q1 ~/Games/classic +map dm6"
```

**Or load the game from the menu**: `make run:shooters_edge`, then SELECT GAME ▸ ADD GAME and
pick the folder your game is installed in (the one holding `id1/pak0.pak`; picking `id1` itself
works too). Only an install of a game we play is taken: a folder without its first pack is
refused, and the page's line says what it lacks. The game is opened at once (its start map), its
packs are enhanced in the background when classic enhance is built in (`fs_enhance_auto 1`, the
default; `enhance` in the console starts it by hand, and the console says when it is done), with the
games it borrows from, and as each part is written the pictures are read again and the world is made
again from the cache, behind the one drawn. Loading it sets `fs_basegame` and the game's
`fs_basedir_<id>`, which are kept, so the next start opens it again
(`client/content/installs.hpp`, `client/content/game_folder.hpp`). Then `map dm3` plays that map.

**Or have them found**: `secli games find <folder>` looks through a folder for every game we play and
checks its files, and `secli games add <folder> --yes` copies them in ([gamecli.md](gamecli.md)
§ Finding games on a disk).

**The game and its install** (`client/content/installs.hpp`). Two kinds of setting pick what the window
plays and where its files go. The game played is kept in the series config
(`<data folder>/settings/config.cfg`), and each game's folder in a small file of its own,
`<data folder>/games/<id>.cfg` (`client/content/kept_games.hpp`), beside the shared masters, where every
program finds it: the window, `secli`, the hub, and `sesv` when it is given no folder and starts in
none that holds the game. Those files are read just before the series config, so a line written there
by hand still wins, and the next save moves it into the game's file; an older config's folders move
the same way. `cfg_trace fs_basedir_q1` names the file that set it. `cfg_reset` deletes them with the
rest and `cfg_reset_game` keeps them.

| Setting | Values | What it does |
| --- | --- | --- |
| `fs_basegame` | `""` (the default), `q1`, `q2`, `q3`, `rtcw` | The game played: `""` is Shooter's Edge's own, else that classic game from its install. Set in the console, it opens that game |
| `fs_basedir_q1`, `_q2`, `_q3`, `_rtcw` | a folder, `""` (the default) | Where each classic game is installed: the folder holding `id1`, `baseq2`, `baseq3` or Wolfenstein's `main`. A relative folder starts from the program's own folder (the one holding the app on a Mac), never the folder it was started in. SELECT GAME and `games <n>` set it |
| `fs_artifacts_basedir` | `0` (the default), `1` | Where the player's own files go (saves, screenshots, recordings): `0` under the game in the data folder, `1` under the same game folder in its install (`fs_basedir_<id>`), so a copy beside the program carries them. Takes hold when a game opens |

They are read before any config runs (the games' files, the series config, then the command line's `+set` words), so
`se +set fs_basegame q2` plays Quake II from its `fs_basedir_q2`. With that empty, or its folder no
longer holding the game, the folder chooser asks for it. A dedicated server takes the same words
(docs/servers.md), the CLI takes them as `--fs_basegame=<id>` and `--fs_basedir_<id>=<dir>`, and classic
remix reads the other game's install from its own `fs_basedir_<id>`. There is nothing else: no
folder detection picks a game, and nothing but these files remembers one.

**The configs, in order** (`client/window/settings.hpp`): the player's own,
`<data folder>/settings/config.cfg`; then the program's own when there is one,
`data/settings/config.cfg` beside the program (beside the app on a Mac), whose lines win and to
which the settings are then written, so a copy of the game on a stick or in a shared folder keeps
its own (`cfg_save_global` writes them to the player's own instead); then the command line's `+set`
words.

**Taking a game in** (`client/content/take_in.hpp`). An install named anywhere outside the data folder is
copied into it first (`<data folder>/q1`, `<data folder>/q2`) and the copy is what opens; a folder
holding no game is refused with what it lacks. The copy runs on its own thread with the console
held down and a bar on its foot, as a map downloading is shown: "Copying Quake" by the share of
the files' bytes, then "Taking Quake's music" by its tracks. A folder taken in before and unchanged
since opens at once. A server joined meanwhile (`connect`, `+connect`, `observe`, `watch`) is joined once
the game is open: a join that ran before its packs were there would fail the server's file check.

**Data folders of the player's choosing** (`client/content/data_folders.hpp`, `client/content/data_move.hpp`,
`client/content/data_switch.hpp`). `fs_data` is Shooter's Edge's data folder, with a folder for each game in
it (`q1`, `q2`, ...); `fs_data_game` is the data folder of the game played alone, used as it is, so
it may be an install (`fs_data_game "~/Games/Quake"`): the game opens in place and is copied nowhere.
A game's own folder wins over `fs_data`, and the other games never see it.

- **Taking hold.** Either is a wish until the player types `cfg_save` (or `cfg_save_global`); the
  menu's and the quit's saves do not count. Then a page in the loaded game's look asks whether to
  move what the folder in use holds. Yes moves it and goes on from the new folder; No goes on from
  the new folder and leaves the old one unused; Cancel keeps the folder in use. With nothing to
  move nothing is asked. `""` goes back to the usual folder, the same way.
- **Remembered** in `folders.cfg` in the player's own folder (`secli path home`), beside the usual
  data folder and never inside a chosen one: `fs_data "<dir>"`, `fs_data_<id> "<dir>"` a line each.
  Any program that reads or writes the data folder opens it with `open_folders`, which reads that
  file (the window, `secli`, the hub's local demos; `sesv` serves a chosen folder's install when it
  is given neither `--root` nor `fs_basedir_<id>`).
- **A move loses nothing.** Files are linked into the new folder (same disk) or copied, read back
  and compared; the choice is written only then, and the old files go only once the game plays from
  the new folder. Nothing there is written over: the same file is used as it is, in any case of its
  name; a differing one stays, and so does the old one, and the console names it. Stopped halfway,
  the old folder is whole and still the one used.
- **A folder that is not there** (its drive is out) is said on the console and on SELECT GAME. The
  usual folder is not filled in its place, and the choice is kept for when it is back.
- **On the command line** (`+set fs_data <dir>`, the older `fs_homedir`, `+set fs_data_game`,
  `+set fs_data_<id>`) they hold for that run and ask nothing; `fs_data` there sets aside every
  folder remembered, so a trial run touches none of the player's.

**A game folder that carries everything with it** (`classic/content/game_homes.hpp`,
`client/content/game_home_setup.hpp`). A game whose own folder lies outside the data folder (a Quake
install named with `fs_data_game`) is never written among its own files: what we write for it goes in
`se/` inside that folder, laid out as a data folder is.

| In the folder | What |
| --- | --- |
| `id1/pak0.pak`, ... | the player's own files, only read |
| `se/settings/config.cfg` | the settings while this game is played (the other games keep the data folder's) |
| `se/id1/` | saves, screenshots, recordings, downloads, place names, hot spots, this game's own config, a server's `server.cfg` and accounts |
| `se/servers/` | the masters and the servers met |
| `se/enhanced/` | classic enhance's cache, its `upscaled/` files named and laid out as ezQuake reads them |

- **Code that writes** passes the install's path through `kept_path`; code that reads uses the search
  path, where `se/<folder>` lies over `<folder>`. The cache's root for a pack is `cache_root_for`.
- **The first time**, the settings, the masters and what older versions left among the game's files
  are copied in, and a pack already enhanced is copied from the shared cache, not made again. A move
  into the folder (`cfg_save`'s question) puts what we wrote in `se/`, and a move back takes it out.
- **Started in such a folder** (the folder a program is run from, or the one it is placed in, is an
  install with an `se/`), the window, `secli`, `sesv`, `setv` and the hub take that `se/` as their data
  folder and play that game alone: `folders.cfg` and the usual data folder are not read, and the
  account signed in, the recordings' index and the logs stay there too. So the folder copied to
  another machine plays on with the same settings. `+set fs_data`, `fs_data_game`, `fs_basedir_<id>`,
  `--root` or another game's `fs_basegame` on the command line turn this off for that run.
- **A folder nothing can be written in** is played all the same. What is written goes where it would
  without a folder of its own (`<data folder>/<id>/`), with the data folder's settings, and the
  console, SELECT GAME and the other programs say so.
- Kept on the machine, not in the folder: the GPU's compiled pipelines, a crash's note, and which
  game is played and where each one is. `fs_artifacts_basedir 1` still writes among the game's files.
- **A dedicated server** (`sesv`, one the window or `secli host` starts) gets `se/` as its `--keep`
  (`kept_root`; `docs/servers.md` § The settings): its recordings, accounts and logs go in
  `se/<folder>/`, and `server.cfg` is read beside the game first and then there, which wins and is
  where `secli server set` writes. The accounts and keys it kept beside the game
  before are copied in. A `--keep` on `sesv`'s command line is used instead.

**The player's own files** (`BaseGame::own_files`). Each game keeps its saves (`saves/`), screenshots
(`screenshots/`) and recordings under the game folder it plays: `<data folder>/q1/id1/`,
`<data folder>/q2/baseq2/`, and Shooter's Edge's own game `<data folder>/se/id1/`
(`own_game_folder`), never the folder the game was started in. `fs_artifacts_basedir 1` puts them
under the same game folder in the install instead; `playdemo`, the demos page and `secli demos`
look there too.

**Dropped into an install, or beside several** (`client/content/install_search.hpp`). Started inside a
classic install (the folder the game runs in, or the folder its executable or app was placed in,
is an install or lies inside one: its base folder, its multiplayer folder, the bundled client's
folder), the game finds that install. Placed in a folder ABOVE
installs, it finds each folder right under it that is one: the folders named like a classic
install first, in any case (the two games' own names, with or without a space or a 2, their
multiplayer client's names, the bundles' names, Quake II's short name), then any other folder
that holds a game. Each one's release is told by its packs' sizes (Quake's shareware or
registered packs, Quake II's demo or full game; any other size is your own copy). They are only
listed, never played on their own: `games` in the console lists the games added, then them, and
`games <n>` loads one,
which sets `fs_basegame` and its `fs_basedir_<id>`.

**An install's configs, in its own order** (`client/content/install_configs.hpp`). The bundled client's
configs come with the install: `default.cfg` on disk, then, when the bundled client's folder holds
`configs/config.cfg`, `autoexec.cfg` and that config, then `autoexec.cfg`, then the window's own
saved settings (so a change made here sticks), then the command line's `+set` pairs and its other
`+` commands. `exec` finds a file in the window's settings folder, the game folder, the bundled
client's folder and the base folder, then in the archives, which include the bundled client's
folder's own (its place names and fonts). Settings the window does not have are passed over and
counted on one line. Quake II's install runs its bundled client's order: `config.cfg`
(`q2config.cfg` on Windows, each tried after the other; a mod folder's before the base folder's),
then the base folder's `autoexec.cfg` and the mod's, `postexec.cfg`, the window's own settings, the
command line, and `postinit.cfg` last; its `default.cfg` is the one in its packs (the window's
console keys kept through its `unbindall`). Each game's order lives in one table,
`client/content/load_order.hpp`: its files' ranks too, so Quake II's folders rank their packs and zips
over their loose files, and the rerelease's archive at the install's root goes under them all, as
its own client loads them. In every game a folder's `pak0`, `pak1` ... come first by number, then
every other pack or zip (`.pak`, `.pkz`, `.pk3`) by name, so a pack dropped in under any name is
read; one whose name starts with `_` is set aside and never read. Loose files and place-name files
are found in any letter case. Maps' coloured light is also read from `maps/lits/<map>.lit`.

**Place names, made in the game** (`client/chat/place_names.hpp`). Each map's place names are read as
it starts (`tp_loadlocs`): the file saved under the game folder first, else the game's own.
Stand in a place and `addloc <name>`; `removeloc` forgets the nearest, `clearlocs` all of them,
`saveloc <name>` (or `saveloc $mapname`) writes `<game folder>/locs/<name>.loc` in the shared
format, `loadloc <name>` reads one, and `loc` says where you are. The long names
(`locations_add` and so on) work too, and so does Quake II's spelling: `loc add <name>`,
`loc del`, `loc set <name>` (renames the nearest), `loc list` and `loc save`. A place reaches
`loc_dist` units from its point (500 in every classic game; 0 is no limit): farther off, `loc` says
someplace and `removeloc` or `loc set` finds nothing. With `loc_trace 1` a point behind a wall
from where the player stands is passed over too. `loc_draw 1` stands a marker at every point
within reach (Quake's the player's head, Quake II's the ancient head), the nearest bobbing under a
white light, to check a place file by eye. `pruneloc` (`locations_prune`, `loc prune`) tidies a
file: it takes out every point whose going leaves every spot of the map (its open space every 32
units) named the same, so a room marked by fifty points of one name keeps the few its edges need;
`saveloc` then writes the smaller file. The places follow the player's view on a
server joined and in a demo played as well as in the window's own game: each map's file is read as
it starts, from the recording's game folder for a demo, and edited and saved the same way. A
recording keeps the place names it was played with (stuffed `//loc` lines in its signon, a comment
to any other client: `games/shooters_edge/classic/locs.hpp`), and a demo that kept them is watched with those,
no file needed. `say` and `say_team` talk on the server joined or the window's own; `%l` in the
line becomes the place the player is in before it is sent, so the others read the place's name.
Quake II's macros name places in any console line: `$loc_here` the place the player is in,
`$loc_there` the place nearest where the view's line stops (8,192 units ahead or the first wall,
`client/world/map_line.hpp`), each `unknown` with none within `loc_dist`.

**The title and the loads.** With no `+map` the window opens at once on the title
(`client/window/title.hpp`: a night with the full moon low in a total eclipse, blood red, cloud carried
across it) with the main menu up, the start map loading behind it; ESCAPE out of the menu plays it
once it is in. Every map loads behind the window (`client/content/map_load.hpp`): its file and its world's
textures and models read on threads, its pipelines compiled while frames go on. While there is no
world to show, the window shows Shooter's Edge's LOADING SCREEN (`client/window/loading_screen.hpp`,
`menu/loading_page.hpp`): the logo, the game's name, a bar and a few words saying what is being
done, over a metal plate made by a texture recipe (`menu/shell_plate.hpp`), which is also the
background of the console while no game lends its own. A start, or a switch of game, is one run of
the bar: its own steps, then the first map's (`load_work`: the read's parts, the world's build
steps, the warm-up). A later map shows the game's own picture of it where the game has one. In the
classic look (`vid_classic`) a game keeps the loading it had: its console held down, or the
spinner in the bottom right corner naming the map and the seconds so far. A measured run (`--frames`, a
timedemo) waits for its map before its first frame.

**On a Mac (Apple silicon; Metal through Dawn):**

```sh
brew install cmake ninja                 # once
make build PRESET=release                # or only the window: cmake --preset release &&
                                         #   cmake --build --preset release --target shooters_edge
build/release/se +set fs_basegame q1 +set fs_basedir_q1 ~/Games/classic +map dm6
```

**On Linux (Vulkan through Dawn; `sudo tools/setup-ubuntu.sh` installs what the build needs):**

```sh
make build PRESET=release
build/release/se +set fs_basegame q1 +set fs_basedir_q1 ~/games/classic +map dm6
```

- **`+set fs_basegame q1`** plays Quake and **`+set fs_basegame q2`** Quake II, each from its
  `fs_basedir_<id>`. With that empty or gone, the folder chooser asks for the folder the game is
  installed in, checks that it is that game's install (asking again, with the reason, when it is
  not) and sets it, so the next start opens at once (`client/content/game_folder.hpp`'s `choose_folder`).
- **`+set fs_basedir_q1 <dir>`**: the folder holding the game folder; `~` is your home folder, and
  a path with spaces goes in quotes (`+set fs_basedir_q1 "/Volumes/Old Games/classic"`). When the install has the
  multiplayer client's folder (its player skins, its multiplayer program), that folder is
  played over `id1` unless `-game` names another. **`-game <folder>`**
  plays a mod: its folder is mounted over `id1`, so the mod's files win and everything it does
  not ship comes from the base game (saves go to the mod's folder). **`-progs <file>`** runs a mod's progs in place of the
  baseline mod (§ Running your own mod), and **`-models <dir>`** names the held weapons' folder
  (by default the tree's `games/shooters_edge/content/models/view`). Each folder's packs are read in number order (`pak0.pak`, `pak1.pak`,
  ...; any case), then its other packs (a mod's `misc.pak`), zips (`*.pk3`) and unpacked zips (`*.pk3dir`), and a loose file in the
  folder (`maps/mymap.bsp`) overrides them all (`client/content/files.hpp`, over `engine/vfs/search.hpp`).
- **`+<command>`**: console lines run at start. `+map dm6` loads that map. With no `+map`, the
  map `start` when the packs have it. With no game's packs open, nothing loads: the window shows
  the title and the menu over the moon, SINGLE PLAYER and MULTIPLAYER dimmed until SELECT GAME
  opens a game, and no menu lists the built-in arena; a map that does not load with nothing
  playing goes back to that title. Only `+map arena` starts the arena, the tests' and labs'
  fixture (no packs needed, only the sky drawn). `--size=WxH` sets the window's size, `--frames=N`
  quits after N frames.
- **The keys**: W A S D move, SPACE jumps, the left button fires, 1 to 8 pick a weapon (7 the
  rocket launcher), the wheel the next one. The mouse looks (raw counts, captured) from the
  moment the window gets the focus, by a click on it or on the app's icon in the Dock or the
  taskbar, with no second click; the console and the main menu let it go by default, as does a
  demo's play bar, and closing them takes it back. `m_release` names what frees it (bits: 1
  the console, 2 a menu, whose pointer then hovers and clicks; 4 a demo's play bar; default 7), so
  `m_release 5` keeps it through a menu, which the keys then drive. `m_pointer`
  dresses the system's pointer as a picture of the game's own (docs/input.md § The pointer's
  picture), 0 the pointer the game was made with (the plain arrow, or Quake III Arena's cross). Closing the window quits.
- **The main menu** (ESCAPE; ESCAPE again goes back, and out of it at its root):
  Quake's pages (§ The main menu), every row the game can do working and the rest dimmed.
- **The console** (the key under ESCAPE): `map <name>` changes the map, `sv <line>` runs a line on
  the server's console (`sv timelimit 10`, `sv sv_gravity 600`; a setting of the match
  you host also works by its name alone, `timelimit 10`),
  `sensitivity <degrees a mouse count>` (0.066 by default), `m_invert 1` (both cvars, saved
  with the player's settings), `cr_menu se` (Shooter's Edge's own menus in any
  game), `togglemenu`, `vid_classic 1`
  (the pack's own picture; `modern`, the default, is our sky, filtered textures, real-time
  lights, water, lava, slime, torch flames and weather) with the picture's other cvars
  (`r_fx_lights`, `r_fx_glow`, `r_bloom_strength`, `r_lava_glow`, `r_slime_glow`; the bloom's from the next
  map), every classic-enhance switch (`r_water 0`, `r_flames 0`, `r_shadows_live 0`, ...;
  `r_textures_upscale` and `r_bloom` from the next map), the three dearest switches' levels
  (`r_shadows_live_quality`, `r_water_quality`, `r_skies_quality`: `low`, `medium` or `high`),
  `r_quality 0`..`10` over the whole picture (a command that writes the settings each level owns,
  0 the classic look, 9 the defaults, 10 every enhancement; alone, the level they make or custom:
  `menu/quality.hpp`, the VIDEO page's QUALITY row), the
  air's (`sv_wind`, `sv_hour`) and `quit`. No weather falls on a classic level.
- **The campaign** (M18s4): ESCAPE ▸ SINGLE PLAYER ▸ NEW GAME (or `newgame` in the console)
  plays the packs' own single-player program from the map `start`, on the campaign host
  (`games/q1/server/campaign.hpp`): the maps in a chain, the next one read when the program changes level,
  the parms and runes carried, the game paused while the menu or the console is up. Lit when
  the packs carry a `progs.dat` of the single-player form (or `-progs` names one). `map <name>`
  plays it from that map until a match's rules are set, as the classic games' `deathmatch 0` at
  start does (`deathmatch` and `coop` say and set the next map's rules; Quake II's `maxclients`
  is `sv_maxclients`); `deathmatch 1` or MULTIPLAYER ▸ NEW GAME sets a match's rules and goes back
  to the deathmatch program. The level's
  end is the program's (`client/listen/campaign_view.hpp`, drawn by `menu/level_screens.hpp`): the
  intermission (the pack's `complete` and `inter` pictures, the time, the secrets and the kills
  in the big figures), an episode's text typed out at eight characters a second, and the
  shareware episode's end opening the help pages; TAB held shows the solo scorebar in the
  status bar's place (monsters, secrets, the time, the map's title) and, with `scr_levelstats 1`
  (the default), the level's figures live as the intermission draws them. In a match TAB held
  shows the scoreboard (`menu/scoreboard.hpp`, read off the server by `client/hud/scores.hpp`): the
  pack's `ranking` picture, the players by frags with their ping, loss, minutes, colour box and
  name, spectators last, a team column and the teams' board first with teamplay; the teams'
  board shows by itself while the player is dead. The HUD shows the keys, the runes, the cloak and the suit, each
  read by the program's own item constants. Each frame the server hands the player his own data
  (`games/q1/server/client_data.hpp`): a blow he took kicks the view away from where it came from and
  flashes the screen (the blood red, what the armour took a duller amber); the weapon's punch
  kicks the view (never the aim) and springs back as the server decays it; and with
  LOOKSPRING on (`lookspring 1`) the pitch drifts, while he walks with the mouse still, to the
  slope ahead (`sv_idealpitchscale`: down a stair the view looks down). The program's
  temporary entities (gunshots and spikes sparking off the walls, explosions, teleports, lava,
  the beams' ends) and its blood bursts are drawn by the game's effects. `save <name>` in the
  console keeps the game as it is in `<game folder>/saves/<name>.save` and `load <name>` brings
  it back (`games/q1/server/campaign_save.hpp`): the whole running game on `engine/save`, the map started
  again and the save read over it, so a loaded game plays on exactly as the one never saved did.
  Only a single-player game saves, and not at the level's end or with the player dead.
  `save <name>.sav` writes the classic text save instead, `<game folder>/<name>.sav`, where the
  classic game keeps its own (`games/q1/server/q1_save.hpp`), and `load <name>` tries ours first,
  then `<name>.sav`, so a game saved by another engine loads too (it plays on from the program's
  state, not bit for bit). The menu's LOAD and SAVE pages are twelve slots, `s0` to `s11`, each
  showing its save's line. On a Mac:

  ```sh
  build/release/se +set fs_basegame q1 +set fs_basedir_q1 ~/Games/classic
  # then ESCAPE, SINGLE PLAYER, NEW GAME; later the console: save s1 ... load s1
  ```
- **A rocket jump**: 7 for the launcher, look straight down, then SPACE and the left button
  together. The blast costs about half your health and throws you about four times as high as
  a jump (held by `tests/shooters_edge_listen_test.cpp` and the `se-client` lab).

What the first slice draws: the map in its classic look (its textures, lightmaps, warped liquids
and sky) over the engine's sky, from the first-person rig (the view height off the mod's view
offset, stairs smoothed, a landing's dip); the game's effects (`client/effects/world_fx.hpp`: a rocket's
trail and glow, an explosion's sparks, smoke and light on the walls, the red flash of a hit and
the tint under water, slime or lava); the things standing in the map (`client/world/world_models.hpp`,
M18i3: every model, sprite and brush item on the server's model list loaded from the packs once a
map, then drawn each frame where the server's entities and its static ones stand: the weapons
lying about, armour, health and ammo boxes, the torches and their flames, the powers, the other
players in their own top and bottom colours; a group of frames plays at its intervals, an item
flagged to spin turns, each lit by the lightmap on the floor under it, shaded from above, its
fullbright texels glowing; with `r_models_upscale` on and the pack enhanced, each skin is the
cache's upscaled copy, raised to twice the pack's size and then toward the cache's own scale
while the models' one atlas holds them all, read when the map loads); the weapon in hand (`client/held/held.hpp`: the game's free
models, switched with the number keys, kicked and lit by its muzzle flash as the mod fires it,
lit by the map's baked light under the player, every shot firing the engine's muzzle flame and
sparks, no smoke (`app/muzzle.hpp`; `r_muzzleflash_smoke 0` leaves the light alone); `r_viewmodel`,
`r_viewmodel_fov`, `r_viewmodel_x`, `r_viewmodel_y`, `r_viewmodel_z`, `r_viewmodel_sway`, `r_viewmodel_center` (1 by
default: centred under the crosshair; 0 to the right; -1 to the left, mirrored) and `r_viewmodel_hands` (0: the weapon
without its hands), `r_viewmodel_reload` (1: a set with reload animations plays one once the weapon has
been still after firing; seen only, a shot ends it) and `r_viewmodel_cloak` (1: clear glass while
the player is unseen, `client/held/held_cloak.hpp`) in the console); the HUD (`hud_style
classic|modern|compact|arena|tactical|minimal`, the classic status bar by default; `hud_sbar 0`
its pieces without the panels, `hud_vitals left|right` the side health and armour stand on in every other look, `hud_guns
ammo|pairs|row`, `hud_guns_all`, `hud_ammo_all`; the weapon in hand raised over the classic bars
while they show; drawn in the packs' own pictures when
a classic game is loaded, the free art only for Shooter's Edge's own content; `viewsize
110` drops the inventory bar and `viewsize 120` every bar); the console; the main menu (below). The map's own moving brush
models (doors, plats, buttons; M18i6) are drawn where the server holds each one's entity, turned
by its angles about the map's origin (a swinging door, a fan, a rotating train: M63b), and one
the game removed (a secret wall the mod does not keep) is not drawn: `bsp/app/bsp_draw.hpp`'s
`set_movers`, fed each frame by `client/world/world_models.hpp`'s `place_brushes`; their shadows in the
modern look stay where the map built them. Not yet: sounds and the network (the rest of M18h,
M18i).

The baseline mod's POWERS (`rules/common_items.cpp`): the quad (`item_artifact_super_damage`, four times
the damage dealt) and the shield (`item_artifact_invulnerability`, no damage taken), 30 s each,
back 60 s after they are taken. A power held glows round its holder (`effects`: blue the quad's,
red the shield's; the window lights the walls round him and tints his own screen). The torches
and flames (`light_torch_small_walltorch`, `light_flame_*`) are static things the clients draw. In
the modern look with `r_flames` on, the torch's model is drawn without its painted flame and the
engine's burning gas is the flame.

**What a pickup says.** The baseline mod names an item in the loaded game's own words: the game's
profile has a table of names by class name (`profiles/items.hpp`'s `names`; Quake's
`kQ1Names`: "shells", "nailgun", "Double-barrelled Shotgun", "Red Armor", "Pentagram of
Protection"), which the window gives the server as local info (`localinfo weapon_nailgun
"nailgun"`) when the mod plays a game's packs, and the mod's `name_of` (each variant's `rules/<variant>_glue.cpp`)
reads it under the item's class name. So "You got the rockets", "You got the Red Armor", and a
backpack lists what was in it ("You get the Rocket Launcher, 20 shells, 5 rockets", the weapon only
when it is new to its taker). On the built-in arena, with no packs, the mod speaks its own words
("You got ammunition", "You got the Spiker", "You got armor").

**What the server says.** Everything else a player reads from the server comes in the loaded
game's words too: a second table in the profile (`profiles/words.hpp`'s `kQ1ServerWords`),
each a template in plain ASCII (`server/words.hpp`: `%1` a name, `%g1` its digits in the gold
figures, `^red text^`, `%[ %]` the gold brackets, `%>4g1` right-aligned, `%n` a newline), put in
the server's local info beside the item names by the window and by the dedicated server when the
game folder holds packs. The mod fills one with the `words` builtin (#640, `GE_QC_WORDS`):
- **Deaths**: one line to everyone at the medium level, chosen by the weapon, whether the victim
  was gibbed (health below -40) and whether the killer had the quad ("bob rides ann's rocket",
  "bob was gibbed by ann's rocket", "ann rips bob a new one"), a teammate's kill (-1 to the killer:
  "ann checks his glasses"), one's own ("bob discovers blast radius") and the world's ("bob sleeps
  with the fishes", "bob burst into flames"); where a death has variants one is drawn from the
  game's stream. Before the match (the lobby's warmup and countdown, `ge_phase` in the local info)
  nothing is told or scored, and a player who leaves is told only in the match ("bob left the game
  with 3 frags").
- **The clock**: each whole minute left ("[19] minutes remaining" in gold, and in a two-team game
  "Team [red] leads by 3 frags" or "The game is currently a tie"), then 30, 15 and 10 to 1 seconds;
  the end is "The match is over" and, in a team game, the teams' scores and shares.
- **The powers**: "Quad Damage is wearing off" and "Protection is almost burned out" 3 s before.
- **The lobby** (`server/announce.hpp`): "ann is ready - no matchtag set" (red text after the
  name), "All players ready", "Timer started", "bob stops the countdown", "The match has begun!",
  and each second of the countdown the centre print with the seconds in gold and the match's
  settings a line each (the window's lobby panel then leaves out its own big count). Its start
  plays `items/protect2.wav`, its last five seconds `buttons/switch04.wav`.
The built-in arena, and Shooter's Edge's own content, keep the mod's and the lobby's own words.
`make lab LAB=se-words` draws both side by side in a console font.

### Benchmarking a demo

`timedemo <demo>` in the console, or `-timedemo <demo>` on the command line (which quits with
the report and exits non-zero if the demo stopped early), plays a recorded game **as fast as the
machine draws it**: every frame drawn, one in 33 ms shown and the rest drawn offscreen (a
window's present waits for the display on some platforms whatever its mode: on macOS a window's
image comes back once a refresh), no frame cap, one demo frame a drawn frame whatever
the demo's own clock says, at the window's settings (its size, `vid_classic` and the picture cvars, `hud_style`). The
listen server waits meanwhile; ESCAPE stops the run early. At the end the console and the
terminal print the frames timed and their seconds, the **average** frame rate, the **max** and
**min** (one over the shortest and longest frame), the **1% low** and **0.1% low** (the slowest
1% and 0.1% of frames as a rate over their own time), the median and 99th-percentile frame, and
the median **GPU span** of a frame (where the GPU has timestamp queries). What each thing the look
draws costs is the lab's `--price` (below), never a pass's own timestamps: a tiled GPU overlaps
the passes and each one's reading stretches over its neighbours' work. `+vid_fullscreen 1` (or
the menu's VIDEO ▸ FULLSCREEN) runs it over the whole screen at the desktop's own mode, on the
display the window is on or on `vid_display n`'s (`vid_displays` lists them). The `-` flags are
read wherever they stand, so a `+` console line ends at the next flag, and a flag the client does
not know is refused wherever it stands (with the console line it followed named) rather than read
as one of the line's words; `-benchmark` says it is now `-timedemo`. A negative number (`-1`) is
a word:

```sh
build/release/se +set fs_basegame q1 +set fs_basedir_q1 ~/Games/classic -timedemo demo1
build/release/se +set fs_basegame q1 +set fs_basedir_q1 ~/Games/classic +vid_display 2 \
    +vid_fullscreen 1 +vid_classic 0 -timedemo demo1
build/release/se +set fs_basegame q1 +set fs_basedir_q1 ~/Games/classic --size=2560x1600 \
    -timedemo ~/Downloads/match.dem
```

- **Which demo**: a path (absolute, or starting `./` or `../`) is read from disk alone; else the name through the search path (`demo1.dem` in `pak0.pak`, or a loose file
  in the game folder), with `.dem` added when the name has no extension, then any file in the
  packs whose name before its extension matches; else the name as a path on disk.
- **The formats**, told apart by their first bytes (`client/demos/demo.hpp`), never by the name: the
  single-player demo (protocol 15, `.dem`: the shareware pack's `demo1` to `demo3`), the
  multiplayer client's recording (protocol 28, with the extensions that change how a message
  reads) and the server's **multiview recording** of every player (`.mvd`, below). A gzip file
  (`.mvd.gz`, as recordings are usually downloaded) is unpacked on the way in.
- **What is timed**: every frame but the first few after a level starts (the map's load and its
  pipelines' first use; `kSkipAfterLevel`). A level change inside the demo loads that map from
  the packs. What is drawn is what the window draws today: the map from the recorded eye and
  the HUD off the recorded stats (the demo's effects are not read yet); the entities' models join when the window draws them (M18i).
- **Headless**: `make lab LAB=se-timedemo` runs the same loop into an offscreen target, on a
  demo written in code round the fixture halls (`--format=client` or `--format=multiview` for the
  other formats), or on a real one with `ARGS="--basedir=<dir> --demo=demo1"`, and charts every
  frame's time and GPU span (`--look=classic|modern` picks the look). It paces the frames as the
  window does, one in flight, and leaves its three pictures' frames untimed; until round 8 of the
  timedemo it waited for every frame before starting the next, which added the GPU's round trip
  (about 0.6 ms on the M3 Max) to every frame. `cpu by zone` lists each timing zone's median a
  frame: the CPU's part of the world's frame is about 0.6 ms at 720p, most of it Dawn's submit
  (the frame's commands made into Metal's) and the BSP's prepare.
- **The price** (`ARGS="... --look=modern --price=1"`): the demo played again with each drawn
  classic-enhance switch off in turn and once without the HUD, each run between two runs with everything on;
  a switch's saving is read against the mean of the all-on runs either side (so a machine warming
  or getting busier over the minutes reads as no saving), and the largest gap between neighbouring
  all-on runs is the noise. The lab charts each run's frames as a box and lists what each switch
  saved off the median frame, the most first.
- **The lights a frame draws** (the modern look, `kits/bsp/app/light_pick.hpp`): every light
  whose reach can touch what the eye sees, and no other: its reach inside the cone round the look
  that holds a 32:9 picture, and one of the clusters its reach touches (listed once a map) in the
  eye's potentially visible set. Nothing culls a light by distance or by count (up to 512), so a
  light leaves the set only where it cannot show: behind the eye, behind what the map's visibility
  already hides. The frame used to draw the 160 nearest of the lights within 40 m and shadow 48 of
  them; the rest of a room's lights shone through its walls unshadowed, and which ones changed with
  every step (dm2's big room: 175 lights, the lighting changing as the player walked; the
  `bsp-light-set` lab counts those pops along a walk).
- **The shadow maps** (the modern look): every light the frame draws casts (the pools' glows and
  the moment's lights excepted), a cube each, up to 96 kept (`kMaxCubeSlots`; fewer where a device's
  texture arrays are shorter). A light keeps its cube while its slot is not needed; a light new to
  a slot has its cube drawn, at most two a frame (`Options::fresh_cubes`) so walking into a room of
  torches costs no frame more than two cubes, and it waits DARK until then and fades in over a
  quarter of a second (`Options::light_fade_s`): a light never shines through a wall, the pop the
  eye catches. A light past the slots (more than 96 that could show at once) waits dark until one
  is free. `r_shadows_live off` casts none: every light then shines unshadowed. A
  dynamic light casts when it asks (`DynamicLight::casts`: every weapon's does), the nearest
  `r_shadows_moving` of them a frame. (The renderer's own path, `Lighting::lights`; the
  classic games' modern look is lit by the lightmaps, § Two looks.)
- **The light grid** (the modern look): the frame's lights are binned on the CPU into
  4 m world cells round the eye (32 x 16 x 32), each cell listing the lights whose reach touches
  it, in order; a pixel loops over its cell's lights only, not all of them. A light left out of a
  cell is one the pixel would have skipped by its reach, and the rest are summed in the same
  order, so the picture is byte for byte the same (`se-client` on e1m1 and the fixture, on the
  M3 Max). 2 m cells saved another 0.1 ms of GPU and cost more than that in binning.
- **A pipeline a look** (`bsp/app/bsp_draw.hpp`'s `world_entries`): the map's draw is seven
  pipelines from one shader, each compiled from an entry point that reaches only its own look's
  code: the modern look lit in real time with no weather (no lightmap, rebake or weather code:
  92 functions), the modern look whole (113), the OpenGL look (46) and the software look (55),
  with each look's see-through pass. A frame takes its look's from the uniforms it staged
  (`world_look`); the software look's are made only for a map with its palette data. A look is
  never cut by a constant: a constant leaves the folded code in the source a GPU's compiler is
  handed (`docs/goals/M75.md`; held by `tests/bsp_bsp_shader_test.cpp`).
  A map's load makes the pipelines of the look in force alone (`looks_for`: the modern look's
  three, the OpenGL look's two or the software look's four), each set from the shader pruned to
  its own entries; `r_quality` moved across 0 or `vid_ref` changed inside a map adds the other
  look's as a load step before its first frame (`world_draw.cpp`'s `world_look_step`), so no
  pipeline is made in a frame.
  A light wholly in its cube's shadow is skipped before its highlight. The same pixels again.

### Watching a demo

`playdemo <demo>` in the console (`-playdemo <demo>` on the command line, which quits when the
demo ends) plays a recorded game **at its own pace**: vsync on, nothing timed, each drawn frame
moving the demo's clock on by the frame's wall time (at most a tenth of a second, so a stall
slows the demo instead of skipping it). `demo_speed <x>` sets the speed (1 by default, up to
20; 0 pauses). ESCAPE pauses it and opens the main menu with the paused demo drawn behind it;
ESCAPE out of the menu plays on (a demo paused by hand stays paused), and whatever the menu or the
console starts there (a map, a save, a server, another demo, another game folder) stops it. The
demo is found and drawn as the benchmark finds and draws it:
the map from the recorded eye, the HUD, and every entity the demo holds (the other players in
their colours, the items, the missiles, the level's statics), as `-demovideo` draws them.

**The demo's game folder.** A multiplayer recording names the game folder its server ran
(`fortress` for a team mod). When the window was opened on the base folder (no `-mod`) and that
folder is beside it in the install, the demo plays from it, the base under it, so the mod's own
models, skins and maps are found; a `-mod` you pass always wins. A folder that is not there is
named in the console with what to do.

**Heard and read.** The window's own game, a match on its listen server or the campaign, is heard
through the same players (`client/listen/listen_sound.hpp`): each sound the server starts for the player
(a shot, a door, a lift, a pickup) at its entity, moving with it, the map's loops from its load,
and the ambience by leaf, for a listener at his eye. The built-in arena, with no classic game's
folder open, is heard through the game's own recordings: `content/classic.assetmap`'s `sound` rows
mount each under the classic name the baseline mod plays (`client/sound/own_sounds.hpp`), never over a
classic game's own folder. A played demo is heard on the window's audio
device: its sounds (the pack's
recordings, moving with what makes them, the level's loops and ambience) and the players' voices,
the same players `-demovideo` renders (`client/demos/demo_heard.hpp`), at `volume` (0..1, 0.7; the
menu's SOUND VOLUME). The lines the server printed to the player the view rides (the deaths, the
chat and team chat, the pickups) go to the HUD's feed and the console as plain words (the charset's
coloured letters and the colour marks clients write into chat taken out), and a centre message to
the HUD's centre for two seconds. A seek plays nothing of what it skipped.

```sh
build/release/se +set fs_basegame q1 +set fs_basedir_q1 ~/Games/classic \
    -playdemo ~/Downloads/match.mvd.gz +demo_track 2 +demo_speed 2
```

(The `+` words go last: everything from the first `+` on is the console's.)

**Like a video.** While a demo plays the mouse is free and a play bar shows along the bottom
(above the HUD) for a few seconds after the pointer moves or a key is pressed, and always while
paused (`demo_bar 0|1|2`: never, so, always). The demo is scanned once when it starts for its
HIGHLIGHTS, and the tracked player's are marked on the bar in their kind's colour; the pointer over
a marker names it.

| Key | Console | What |
| --- | --- | --- |
| a click or drag on the bar | `demo_seek <time>` (`83`, `1:23`) | go there |
| Space, K, the bar's button | `demo_pause` | pause or play |
| Right, L | `demo_skip 15` | forward `demo_skip_forward` seconds (15) |
| Left, J | `demo_skip -5` | back `demo_skip_back` seconds (5) |
| Up, Down | `demo_speed <x>` | faster or slower: 0.25, 0.5, 1, 2, 4, 8 (any 0..20 by hand) |
| Page Down, N / Page Up, P | `demo_next`, `demo_prev` | the next or last highlight (a few seconds before it) |
| Home, End | | the start, the end |
| V | `demo_video` | the moment saved as a video (§ A demo as a video) |
| U | `demo_video upright` | the same upright, for Instagram, TikTok and YouTube Shorts |
| | `demo_match [<number>\|next\|prev]` | the demo's matches listed; with a word, to the start of one |
| | `demo_highlights [all]` | the tracked player's highlights (or everyone's) in the console |
| S | `demo_replay_skip` | skip the action replay on |
| R | `demo_replay` | the last big moment again, in slow motion |
| B | `demo_live` | in a live match: back to live |
| SHIFT held | | free look: the mouse turns the view away from the recorded one until SHIFT is let go |

A HIGHLIGHT is a moment of the tracked player's (`client/demos/demo_highlights.hpp`): a MULTI KILL (two
or more kills within 0.2 s: one rocket, one blast), a LONG ROCKET (a rocket kill whose rocket flew
1000 units or more), an AIR KILL or AIR GIB (a rocket or grenade kill of a player in the air), an
ANNIHILATION (the victim had 150 or more health and armour and lost it all within 2 s), a TELEFRAG
and a STREAK (three kills or more, each within 6 s of the last, with no death of his own between).
An air kill opens before the shot that threw the victim up, a streak before its first kill. The kills are read off what every recording
carries (`client/demos/demo_scan.hpp`): a player's dead bit or his health going to 0 is a death, the
other player whose frags went up then is the killer, the rockets are followed from where they
appear to where they go. No obituary text is read. `make lab LAB=se-highlights
ARGS="--file=<demo>"` lists a demo's highlights and kills and pictures every player's bar.

**Action replays.** A big moment of any player (in a player's own recording: his own) is shown again
in slow motion in the next quiet moment, the view on whose it was, and the match goes on where it
stopped with the player you watched. `demo_replays 0` turns them off, `demo_replay_length` caps them
(12 s; they come at least 30 s apart) and `demo_replay_speed` sets the pace (0.35). A live match on the TV does the same without
waiting for the match, and can be paused, rewound and brought back to live
([replays](replays.md) § Action replays).

A seek back starts from the last SNAPSHOT before it (the demo as read, kept every
`demo_snapshots` seconds of the timeline, 10 by default; Quake II spells it `cl_demosnaps`) and
reads on from there without drawing; with none kept (`demo_snapshots 0`) it reads the demo again
from its start (a 10 minute match in a fraction of a second). A seek by a share of the demo
(`seek 50%`) needs its length, so a demo that could not be scanned says it cannot. The times on the bar are the demo's TIMELINE, its frames' steps added up with a long
pause in the recording counted as a quarter second, the clock `-demovideo` runs on.

**A multiview recording** holds every player, so the view rides one of them: the lowest slot
playing by default, or the one `demo_track <slot>` names (`demo_track -1` goes back to the
default). The view takes that player's origin and his own view angles, his stats for the HUD and
the messages the server sent to him alone. Records written for no client (the recorder's own
data) are skipped. The demo's clock is the sum of the records' milliseconds. `make lab
LAB=se-demo ARGS="--file=<demo>"` reads any demo without a GPU and draws every player's path
from above and his health over the clock, with a table of who played (`--track=<slot>` picks
the view).

A server whose levels may hold more than 2048 entities records in a **wide form** (the players are
entities like any other, and what did not change is not written). It is made the classic form as it is
read, from a file, a relay or a server's stream (`games/q1/net/qw_wide.hpp`), so nothing after that
knows of it. What the classic form has no room for is left out: entities from 2048 up, and an
entity's size, glow and tags.

**Smooth at any rate.** A played demo is drawn between its last two frames: the playback reads a
frame once its clock passes the one before, and each picture places the players, the entities and
the eye between the two by the time that passed, angles turned the shortest way round
(`client/demos/demo_lerp.hpp`). A recording made at 77 frames a second then moves evenly at 60, 120 or
144 pictures a second and in a 30 fps video, instead of repeating one frame and jumping two. A
teleport, a respawn, a gib and a model change are not drawn across, and a view the server turned
jumps. Under `demo_lerp 2` (the default) what a frame holds two or none of a player's commands of, as
a client's recording (`.qwd`) does, is evened out too (`client/demos/demo_pace.hpp`): how far along
his way a player, a rocket or the followed player's eye stands is averaged over up to 60 ms each side,
as far as the frames that come (a second reader, `demo_peek`, brings them), never the way itself, so a
corner stays a corner; a recording that already runs evenly is left as it is, and so is every one in
classic mode (`vid_classic 1`, `r_quality 0`). `demo_lerp 0` draws each frame as read (`timedemo` always does: one frame a picture).
`make lab LAB=se-demo-smooth ARGS="--file=<demo> --track=<slot>"` measures it: how far the eye
moves each picture with and without, charted.

**Models drawn between their frames** (`client/figures/model_lerp.hpp`, every path: your own game, a
played demo, a joined server). A classic program steps a model's frame ten times a second; when an
entity's frame changes, the window draws it from the frame it left to the new one over the time its
frames last (the gap between its last two changes, 20 to 150 ms; at first 0.1 s), the GPU blending
the two frames' vertices, and a looping group (a torch's flame) flows between its own frames. In
your own game the places are drawn too: every model one server frame behind, between the last two
states the window saw (the server's 72 or 77 frames a second fall unevenly on 50, 60 or 144
pictures), and a walking monster, which the program moves a stride at a time, drawn over each
stride's time rather than jumping. A first sight, a new model, a warp, a move over 128 units and a
gap over a quarter second are not drawn across. The held weapon's frames flow too: each of a nailgun's shot
frames is turned to from the last over the frame's 0.1 s (the barrels turn every picture instead of
ten times a second), and a played fire clip goes back to rest over a frame's time; in a demo or on a
joined server a classic set's weapon (and Quake II's) plays the weapon frame the server sends,
each change blended over a fixed 0.1 s however unevenly the updates bring it. The weapon's own
flash comes out of the gun whole on a shot, never stretched across the picture
(`viewmodel/held.hpp`'s `pose_frames`). `r_lerpframes` is `r_lerpmodels`'s other name. On a
QuakeWorld server that sends the weapon's state (our server always does; the demo family's bit
0x80), the window predicts its own weapon (`net/remote_weapon.hpp`, Quake's rules in
`shooters_edge/classic/weapon_predict.hpp`): the shot is heard, the hand fires and the bar's ammunition counts
down when the button goes down instead of a round trip later, the weapon switched by a key shows
at once, and each server frame corrects the prediction. `cl_predict_weapon 0` turns it off,
`cl_predict_weapon_sound` chooses which weapons' sounds are played ahead (0 none, 1 all, above 1 a
mask of those left to the server), `cl_predict_weapon_buffer` how many commands behind the newest the
weapon is shown, `cl_pext_weaponprediction 0` stops asking for the state. Our own
weapons (`cr_items se`) are predicted by their own rows in a client that agreed the `ge` set's bit
524288; any other is told to predict nothing. `make lab
LAB=se-weapon-predict` measures the press to the first shot heard, off and on. On a Quake II server, any server, the window predicts the same way from the gun the frames show (`games/q2/net/q2_weapon.hpp`: the shot's flash heard, the gun's frame and the ammunition drawn at the press) under the same three settings; `make lab LAB=se-q2-weapon-predict` measures it. Through a teleporter (or at
a spawn) the server turns the player with a `setangle` in his next datagram; under the high-lag
teleport (the demo family's bit 0x02, `cl_pext_lagteleport`, on by default;
`shooters_edge/classic/protocol/lag_turn.hpp`) it carries its kind, and the moves the player made before the
turn reached him are turned to where he now faces on the server and in the window's prediction
alike, so he never walks the old way for a round trip and the two agree; the mouse's turning
during that round trip is kept. `make lab LAB=se-teleport ARGS="--basedir=<base> --map=dm6"` walks
through a teleporter and counts the frames off where he faces, on and off. The client goes further
and FORESEES the teleport (`cl_predict_teleport`, on by default; `shooter/teleport_ahead.hpp` and
`shooters_edge/classic/teleporters.hpp`): the level's own teleporters (Quake's `trigger_teleport` to an
`info_teleport_destination`, Quake II's `misc_teleporter` pad) are taken in the window's prediction
the command the player's box reaches one, so the far end is drawn and the view turned the frame he
walks in, on any server that runs the game's own rules. Its moves after that are made the new way,
so the high-lag teleport is not asked for while it is on; a server that does not teleport him
(a teleporter waiting to be switched on, a mod's own rule) is believed two commands later, the
turn taken back and that teleporter left out while he stands in it, and a server's turn to the
same facing is the guess's own. `make lab LAB=se-teleport` measures it. A push trigger (a jump pad, a wind tunnel) is
foreseen the same way (`cl_predict_push`). DOORS, PLATS AND TRAINS RUN ON in the prediction
(`cl_predict_movers`, on by default; `shooter/predict.hpp`'s `MoverTrack`, `advance_movers`): each
goes on at the speed its last two frames show, stops where it was seen standing (or where it was
built), carries the player who stands on it and shoves him where it moves into him, so the lift
under him and the door he runs through are where the server will have them when it runs his move;
the window draws them there too. Quake II's server moves them once a 100 ms frame, so they step
there a frame at a time. `make lab LAB=se-control ARGS="--basedir=<base> --game=<folder>
--map=dm2 --event=plat"` (or `door`, `push`, `water`, `train`; a Quake II install's folder for its
maps) counts the yanks both ways. Your own eye rides the same clock as the models: drawn one server frame behind, between
the server's last two states, and so does your own unseen figure, which casts your shadow.
A played demo's walking monster glides over its strides too
(`demo_lerp.hpp`'s stride rule). `r_lerpmodels 0` and `r_lerpmove 0` draw each state as held (`tests/shooters_edge_model_lerp_test.cpp`).

### A demo as a video

**From the game** (`client/demos/video_save.hpp`): V on DEMOS saves the selected demo as a video with its
sound, and the foot of the page says how far it is; V again stops it, E shows the finished file. V
while a demo is watched saves that moment: the replay on, else the highlight the playhead is in,
else the ten seconds before it and the five after. The console's `demo_video` does the same,
`demo_video all` the whole demo, `demo_video 1:20 1:45` a piece of it, `demo_video stop` stops
them, and `demo_video upright` before any of those (U while watching) makes it tall for a phone
(§ Upright, below). The files go in the game folder's `videos/`, named for the demo and the moment
(`duel-1m20s.webm`), WebM where the encoder is AV1 and MP4 where the platform has its own.

- **It is made beside the game**, by the same program started again with `-demovideo` (below) and
  `--beside=<pid>`: no window, a device of its own, the lowest priority. The menus and a match keep
  their frames, one video is made at a time and the others wait, and one whose window is gone ends.
- **Its settings are video.cfg's** (below), and the `demo_video_` settings typed in this window.
- **Whose eyes**: a moment has the player watched. A whole multiview recording with nobody picked
  follows the action (`autotrack`).
- What is no file as it is watched (a broadcast, one recording of a series) is written to the
  system's temporary folder first and removed after.

**From the command line.** `secli demos video` is the short way (docs/gamecli.md § Demos). Under it,
`-demovideo <demo> <file>` turns a recorded game of any format into a video and quits; no window
opens (`client/demos/demo_video.hpp`). The demo is played at its own pace on a fixed frame clock of
`--fps=N` pictures a second (video.cfg's 60 by default; 30, 24, 25 or any rate over 0, fractions too), each
picture drawn offscreen on the GPU by the window's own world frame: the map
from the recorded eye, the entities, doors and other players where the demo has them, the level's
statics and the HUD off the recorded stats. Its sound is the demo's own: every sound message
plays the pack's recording (`sound/<name>`) placed where the demo says, the level's static sounds
loop, the map's ambience follows the eye, and the players' voices in a voice format play over it
all. A sound starts on the sample its frame's time falls on, so what is heard and seen are within
a frame of each other however slowly the machine draws. The file is written by `engine/capture`:
`.mp4` (H.264 or HEVC from the platform's encoder), `.webm` (AV1 and Opus) or `.mkv` (any;
`--codec=none` uncompressed); `--codec` auto, h264, hevc or av1; `--resolution` the picture,
as `WxH` (each side 16 to 8192, an odd side rounded down to even) or a name: `480p`, `720p`,
`1080p` (video.cfg's default, below), `1440p`, `4k` (`--size` is the same flag);
`--seconds` the most video. The `+` lines run first, so `+vid_classic 1` and `+demo_track 2`
shape it.

**The words and the HUD.** The picture's upper left says what the video shows
(`client/demos/demo_caption.hpp`): the map and its title in gold, the clock on the play bar's timeline,
whose eyes it is and their frags (a single-player level: the kills and secrets out of its totals),
and the match: the teams' frags summed, best first, or a free-for-all's leader. The words are in the
packs' own console font when they carry one (`conchars` in `gfx.wad`, or classic-enhance's copy in
the pack's cache, `upscaled/textures/charsets/conchars.png` first, which wins, so an enhanced font is what a
video shows), else the engine's charset, a whole number of screen pixels to a font pixel (8 px a
line at 360 lines, 24 at 1080). The status bar is drawn in the packs' pictures when they have them
(enhanced when `scr_upscale` is on and the cache has them), as in the window.

**The messages.** Under the words go the notify lines the recorded player read, as the classic
client showed them: the pickups, the deaths, the server's words and the chat (`say` and
`say_team`; a team's lines are in its own players' recordings only), the newest last, four at
most, a line for 4 s and a chat line (in gold) for 6 s. A print the game sends in pieces is shown
once its line ends. A centre print, and an episode's closing text, is drawn in the middle for 2 s
or longer for a long text. `playdemo` in the window shows the same in the HUD's own notify feed
and centre message.

**Upright.** A picture taller than it is wide (`--size=upright`, `demo_video upright`) is for
Instagram, TikTok and YouTube Shorts, which lay their own words and buttons over its top, foot and right
(`engine/capture/phone.hpp`). The camera is turned on its side (`turned_fov_y`), so one `demo_video_fov` keeps
people the same size in both shapes; the sides of the wide picture go, so an upright video nobody set shows
110 degrees where a wide one shows 90 (`video_fov_y`). Every game's HUD is drawn on a screen 320 wide enlarged to the whole picture
(`client/demos/demo_upright.hpp`), so a game hands in nothing: its bar stands on the foot from side to side
and its crosshair in the middle, by the screen's size. The corner's words have a screen of their own in the
part nothing covers. The bar stays on the foot though the sites' captions may lie over it: one that floats
in the picture reads as misplaced. In every demo video, wide or upright, the view stands over the classic
bars and the crosshair is the player's own, where his shots go, as in the window (`view_over_bars`).
The weapon in his hand is drawn as a film draws it (`movie_hand.hpp`), by the player's `r_viewmodel_*`.
Whose eyes these are and the score are told in the corner, in letters a phone shows. A line of chat is broken to
at most three rows. What fills a game's whole screen (a tint) fills the picture. When it is saved the
player is told which sites do not take one so long, and on Linux the `ffmpeg` line that makes H.264 and
AAC.

**video.cfg.** A video is drawn in the newer look whatever the player plays with
(`client/demos/video_cfg.hpp`). After the usual startup (`default.cfg`, `config.cfg`, `autoexec.cfg`,
the `+` lines), `-demovideo` resets `vid_classic` (the modern look), the look's other `r_` cvars and every
classic-enhance switch to the engine's defaults, then reads the player's own `video.cfg` from the game
folder (`<basedir>/<game>/video.cfg`), or else the current folder, then runs the `+` lines again,
and the flags `--resolution`, `--fps` and `--codec` win over the cvars a video.cfg sets:

| cvar | default | what |
| --- | --- | --- |
| `demo_video_size` | `1080p` | the picture: `WxH` or 480p, 720p, 1080p, 1440p, 4k, `upright` (1080x1920) |
| `demo_video_fov` | `0` | how wide it shows the game, as `fov` counts it: 0 is 90, and 110 in an upright video |
| `demo_video_fps` | `60` | pictures a second |
| `demo_video_codec` | `auto` | auto, h264, hevc, av1, none |
| `demo_video_text` | `1` | the words in the upper left |
| `demo_video_messages` | `1` | the chat, the notify lines and the centre prints |
| `demo_video_hud` | `1` | the status bar |

```
// ~/Games/classic/id1/video.cfg: 1440p at 60, more bloom, the map's own sky
demo_video_size 1440p
r_bloom_strength 0.45
r_skies 0
```

**A clip.** `--from=m:ss --to=m:ss` cuts the part between two times on the play bar's clock (the
times `playdemo`'s bar and `demo_seek` use), and `--highlight=N` cuts the tracked player's Nth
highlight, its window from a few seconds before the moment to a few after (`demo_highlights` in
the console lists them numbered while the demo plays; `+demo_track <slot>` picks another
player's). The frames before the clip are read and not drawn. A file named `.gif` is an animated
GIF (no sound, `--gif-width=N` wide, 480 by default; `--fps=15` keeps it small) and needs no video
encoder; `.webm`, `.mp4` and `.mkv` are videos with sound as above.

```sh
build/release/se +set fs_basegame q1 +set fs_basedir_q1 ~/Games/classic \
    -demovideo demo1 ~/Movies/demo1.mp4
build/release/se +set fs_basegame q1 +set fs_basedir_q1 ~/Games/classic \
    -demovideo ~/Downloads/match.mvdv ~/Movies/match.mp4 +demo_track 3
build/release/se +set fs_basegame q1 +set fs_basedir_q1 ~/Games/classic \
    -demovideo ~/Downloads/match.mvd.gz ~/Movies/airgib.webm --highlight=3 +demo_track 2
build/release/se +set fs_basegame q1 +set fs_basedir_q1 ~/Games/classic \
    -demovideo ~/Downloads/match.mvd.gz ~/Movies/airgib.gif --from=4:31 --to=4:39 --fps=15
```

`make lab LAB=se-demo-video` records a match and turns it into videos headless
(below).

### What you play, on Discord

With the Discord app running on the same computer, your friends see what you play on your profile:
the game and the map ("Quake III Arena: q3dm17"), the mode with your score and place or the teams'
scores ("Free for all, 12 frags, 2nd of 8"), how many play, and for how long. A campaign shows its
level's name, a demo or a broadcast that you are watching one. It works the same in every game
(`client/window/discord_presence.hpp`; the talking is `engine/services/discord.hpp`, over the app's local
pipe, no SDK).

| Setting or command | What it does |
| --- | --- |
| `cl_discord_app <number>` | The game's application number from Discord's developer portal. It is public, and ours is the default. "" keeps everything below off |
| `cl_discord 0\|1\|2` | 0 nothing is shown; 1 what you play; 2 (the default) friends may ask to join as well |
| `discord` | What Discord shows now, and who is asking |
| `discord accept [name]`, `discord refuse [name]` | Lets the friend who asked in, or turns them away; bind them to keys if you like |

**Asks to join** are offered only where a friend can get in: a server with an address the internet
reaches and no password. Your own match has one while your home router forwards its port
(`sv_open_port 1`); one played in Quake III Arena or Wolfenstein runs on a server of its own whose
port is not forwarded from the window, so there the status is shown and nobody can ask. An ask
waits a minute; no answer is a no. The friend let in is handed the game and the server's address by
Discord, so whoever you let in learns your address, as anyone who joins your server does.

**Joining a friend** from Discord opens the game they play first when it is another one, then
connects. What Discord hands over is taken in one form alone, a game's id and a numeric public
address, and is never run as a console line.

Not done: starting the game from Discord while it is closed, and a check against the real app
(the tests use the simulated one, `tests/shooters_edge_discord_presence_test.cpp`).

### A match live to a video service

OPTIONS, STREAMING (or `menu_stream`) sends what you play to Twitch, YouTube or a server of your
own while you play it: the picture and the game's sound, not your microphone. The page is the same
in every game: Quake, QuakeWorld, Quake II, Quake III Arena and Return to Castle Wolfenstein.

1. Pick the service. "Other" is a server of your own: type its `rtmps://` address.
2. Paste the stream key from the service's own page. It shows as stars and is kept in the system's
   key store. It is not a setting: no cfg, no console line and no log ever holds it, and FORGET THE
   KEY takes it out of the store.
3. START STREAMING. A light at the top of your screen says GOING LIVE, LIVE, RECONNECTING or STREAM
   STOPPED. It is drawn after the picture is taken, so your viewers never see it.
4. STOP STREAMING on the same page, or `stream_stop` on a key (`bind F8 stream_stop`), ends it.

Only the row starts a stream. No command does, so no cfg, bind or server can start one for you.

| Setting or command | What it does |
| --- | --- |
| `menu_stream` | Opens the page |
| `stream_stop` | Ends the stream; the service is told |
| `stream_service`, `stream_server`, `stream_size`, `stream_fps`, `stream_bitrate` | The page's rows (`docs/replays.md` § Broadcasting has all of them) |

Twitch and YouTube take only pictures and sound that the system's own encoders make, and Linux has
none for the sound, so from Linux the page says so and streams to a server of your own alone.

**For agents**: `menu/stream_page.hpp` is the page over a `StreamDesk`, `client/window/window_stream.hpp`
the stream's life (the settings, the store, the live capture, the light's words),
`client/window/stream_picture.hpp` the GPU half (the finished frame copied, fitted to the stream's size and
read back; then the light), `client/window/main_stream.cpp` the window's wiring. A game's module adds the
OPTIONS row and nothing else. `tests/shooters_edge_window_stream_test.cpp` goes live to the lab's
service on loopback; no test or lab reaches a real one, which waits for a person with a key.

### Demos with voice: `.qwdv` and `.mvdv`

A recording with the players' voices in it is a **format of its own**, so a player that knows
only the plain formats never meets a message it cannot read: the voice header (8 bytes, `GEVR`,
the version, the base format, the codec), then the client recording's or the multiview
recording's records unchanged, with the protocol's voice message (svc 84, the x2 family's voice
bit) among their messages. Without the header and the voice messages it is a plain recording.

- **The server relays voice** when `ServerConfig::voice` is set: it offers the voice bit, and each
  voice message a client sends (clc 83: 20 ms Opus frames) goes, with the talker's slot, to the
  clients that agreed the bit and may hear it. By `voice_route` that is everyone, or (the
  default) only the players whose user info names the talker's `team`. A talker never gets his
  own back.
- **A client's recording (`.qwdv`)** holds what its player was sent: his team's voices, routed to
  him, and his own, spliced in as he spoke. A plain client recording leaves every voice message
  out (`games/q1/net/qw_record.hpp`).
- **The server's multiview recording (`.mvdv`)** holds every voice it relayed, whoever heard it:
  all the teams.
- **Who a voice goes to** is the talker's own choice (`games/q1/net/qw_talk.hpp`): the client names
  it with `voicetarg all|team|near|<slot>` (kept for the connection; a word the server does not
  know means the team), and the window does so by the key held: `+voice` (V) everyone,
  `+voice_team` (B) the team, `+voice_near` (N) the players within `sv_earshot` with no wall
  between (engine/console/talk.hpp). A listener hears voice once his client sends `unmuteall`
  (ours does at `begin`), and `vignore <slot>` stops one talker reaching him. `+voip` talks to the
  server's default (the team).
- **Chat** goes the same way: `say`, `say_team` and `say_near` (the players near, as
  `<name> (nearby): <text>`), typed on the chat line T, Y and U open (`messagemode`,
  `messagemode2`, `messagemode3`) or in the console. A `say` the rules take nothing of (the
  Quake II's have no chat) is routed by the server's own chat. `make lab LAB=se-talk ARGS="--basedir=<folder> --map=dm6"`
  pictures who hears a talker from above.
- **The window joined to a server** (`connect`, `net/remote.hpp`) asks for voice with
  `cl_voip 1` and hears what the server routes to the player through the same players, its own
  voice left out; while a voice key is held the microphone is sent. The live recording it reads
  (`ClientRecorder::live`) keeps the voices with no header; a file it records is unchanged.
- **The window's own match** relays voice too (`sv_voip 1` while `cl_voip` is on): its player
  hears the joined players and is heard while a voice key is held (`listen_mic`). In a free-for-all
  (nobody on a team) the team route reaches everyone.
- **Playing one back** (`playdemo`, `-demovideo`, the labs): the reader finds the header by its
  bytes; each talker's frames play on a stream of their own, a gap of up to three frames
  concealed by the codec (`client/demos/demo_voice.hpp`).

`make lab LAB=se-demo-video` plays a match on the fixture halls with two teams of two talking
in turn, records red 1's `.qwdv` and the server's `.mvdv`, charts who is heard in each and turns
both into videos; `ARGS="--basedir=<dir> --map=dm3 --voices=<dir>"` plays it on a map of the
game folder's, each client speaking `<dir>/<name>.wav` (red1, red2, blue1, blue2), and
`ARGS="--basedir=<dir> --demo=demo1"` turns that demo into a video instead.

### The main menu

`games/shooters_edge/menu/` (M18k2) is the menu ESCAPE opens over the running game (the listen
server's frames go on under it). Its pages are Quake's:

| Page | Rows |
| --- | --- |
| main | SELECT GAME, SINGLE PLAYER, MULTIPLAYER, DEMOS, OPTIONS, QUIT |
| SINGLE PLAYER | NEW GAME (`newgame`: the packs' campaign from `start`), LOAD and SAVE (twelve slots `s0`..`s11`, each its save's line: `load s<i>`, `save s<i>`) |
| MULTIPLAYER | JOIN A GAME, NEW GAME (the rules, then START), SETUP (name, shirt and pants colours) |
| NEW GAME | MAX PLAYERS, GAME TYPE (`deathmatch`), TEAMPLAY, SKILL, FRAG LIMIT, TIME LIMIT, MAP, BOTS (`cl_bots`: that many `sebot` bots join), LOBBY (`sv_lobby`), HOST NAME (`sv_hostname`), PASSWORD (`sv_password`), SERVER (this window or dedicated), START |
| SETUP | NAME, SHIRT COLOUR (`topcolor`), PANTS COLOUR (`bottomcolor`): the player's user info, sent to the server as it changes |
| OPTIONS | CUSTOMIZE CONTROLS, GO TO CONSOLE, RESET TO DEFAULTS, SCREEN SIZE, BRIGHTNESS (`gamma`), MOUSE SPEED (`sensitivity`), MUSIC VOLUME, SOUND VOLUME, INVERT MOUSE (`m_invert`), LOOKSPRING, LOOKSTRAFE, VIDEO OPTIONS, SCREENSHOTS, CLASSIC REMIX, RULESET, SERVER SETTINGS |
| CUSTOMIZE CONTROLS | ATTACK, MOVE FORWARD, MOVE BACK, STEP LEFT, STEP RIGHT, JUMP, WALK / RUN (`+speed`), SIDESTEP (`+strafe`), TURN LEFT, TURN RIGHT, NEXT WEAPON: each the keys bound to it; ENTER, then the key (BACKSPACE clears, ESCAPE leaves it, a third key replaces both) |
| VIDEO | QUALITY (`r_quality`, 0 to 10; only when classic enhance is built in), HUD (`hud_style`), FULLSCREEN, HELD WEAPON |
| HELD WEAPON | SHOW WEAPON (`r_viewmodel`), HANDS AND ARMS, HELD (`r_viewmodel_center`), SWAY (`r_viewmodel_sway`), MUZZLE FIRE (`r_muzzleflash_smoke`), SPENT SHELLS (`r_shells`) |
| HELP | no row: the free episode's end shows it (in the classic look, the pack's help pages) |
| QUIT | YES (`quit`), NO |

- **Every row is the console's.** A setting reads its cvar when the menu opens and writes it with
  a console line when it changes, so the console, a config and the menu are one setting; NEW
  GAME's rules are the listen server's cvars, run as `sv <cvar> <value>` by START before its
  `map`. An action is a console line.
- **What the game cannot do yet is dimmed**, shown and skipped by the focus. A row names the cvar
  or command it needs (`kEntries` in `menu/main_menu.cpp`) and lights up by itself the day the
  console has it (`connect`, `volume`, `maxclients` ...). Dimmed today: JOIN A GAME and MAX
  PLAYERS (network play), MUSIC VOLUME and SOUND VOLUME (the window plays no sound yet).
- **Classic enhance has one row: QUALITY on VIDEO.** It is a build module
  (`SE_MODULES`; `-DSE_MODULES=` leaves it out), and the menu shows nothing else of it: its
  switches (`r_water`, `r_rebake`, `r_bloom` ...) are the console's and the config's, each with its
  help (`cvarlist r_`, `help r_water`), and the reference manual lists them all. A build without
  it has no QUALITY row and no switch, and its picture is exactly QUALITY 0's (the classic look,
  every enhancement off; the picture's size keeps the window's): the `se-world` lab draws the two
  from every view and fails on one pixel's difference. `r_textures_upscale`, `r_models_upscale`,
  `r_rebake`, `r_bloom` and `r_bloom_strength` are read when the world is made, so the window makes
  it again when the menu closes.
- **The settings are kept** (where, and whether unasked: `cfg_save_auto`, [console.md](console.md)): every archived cvar and bind is saved
  when the menu closes and when the game quits, and is read back at the next start.
- **Two looks**: the game's own (the default) and Shooter's Edge's (`cr_menu se`, below). In the
  first the menu is drawn in the pack's own
  pictures whenever the packs on the search path carry them (`gfx/mainmenu.lmp` and the rest,
  coloured by `gfx/palette.lmp`, the glyphs from `gfx.wad`): the plaque, the titles, the strips
  with the spinning cursor, the glyph rows, the help pages and the quit box on the classic
  320 x 200 screen at a whole-number scale. Without them it is the
  engine's menu view over the darkened game. Nothing of the pack is copied or committed.
- **Shooter's Edge's menus in any game** (`cr_menu se`; OPTIONS ▸ CLASSIC REMIX ▸ MENU): every page of
  the played game, the one ESCAPE opens in a level, DEMOS, JOIN A GAME, SELECT GAME and the lobby
  too, drawn in the engine's menu view, with every row the game has. It acts at once and with the
  remix off (`cr_enabled 0`), is the player's own (no server sets it), and stands a mod's own menus
  aside. The console keeps the game's letters and background. What is no page of rows stays the
  game's own: its scoreboard, its loading screen, its credits and its report after a level (`menu_own`).
- **Enhancing has no page**: a game loaded is enhanced in the background at once, with the games it
  borrows from (`fs_enhance_auto 1`), or when the player types `enhance`; the console says when a run starts,
  when it ends and what failed.
- `togglemenu`, `menu_main`, `menu_options` and `menu_quit` open it from the console or a bind.
  The `se-menu` lab pictures every page in both looks, and the campaign's screens.

## Running your own mod

The mod server (`games/shooters_edge/server`, M18p) runs a multiplayer `progs` as a compiler
wrote it, and a NATIVE program (`kits/quakec/native.hpp`) in the same place: a progs whose
functions are C++. The game's own deathmatch, the **baseline mod** (M18d: weapons, ammunition,
armour, health, deaths and respawns, frags, doors, plats, buttons and triggers), is one: the
arena's rules in C++ (`games/shooters_edge/games/q1/server/rules_arena*.cpp`, M52h), which the `se-baseline` lab
plays against bots. The campaign is another (M18s7, carried to C++ in M52h):
`games/shooters_edge/games/q1/server/rules_campaign*.cpp`, the classic maps' single-player game on the
single-player program form, on the rules both share (`rules/common_*.cpp`, compiled once for each
variant), run by the campaign host and played on a pack's maps by `se-campaign --progs=campaign`.
No QC of our own is left; the tree's QC compiler (`kits/quakec/qc_compile.hpp`, `ge qc build`)
stays for community mods' sources.

- **Point the game at it** with a path: `--progs=<file>` on the command line, or the `sv_progs`
  cvar in the server's console lines (`sv_progs mods/arena/progs.dat`, or `set sv_progs ...`).
  The path given on the command line wins, then the cvar, then the built-in test mod. Today the
  `se-mod` lab is the front end: `make lab LAB=se-mod ARGS="--progs=<file> --bots=4
  --timelimit=1"` plays a match against bots on the test arena and draws it. The game window
  takes it as `-progs <file>` (§ Playing it); the dedicated server (M18f) takes the same flag.
- **Or ship it in the mod's folder**: with no `-progs`, the window looks through the game's
  files (the mod's folder over the base game's, § Playing it) for the game profile's
  multiplayer program files in order, `qwprogs.dat` and then `progs.dat`
  (`games/shooters_edge/profiles/game_profile.hpp`, looked for by the game's adapter, § The game
  adapter), and runs the first of the multiplayer form; the console's `mods` lists the mod
  folders there are; so `-game mymod` runs `mymod/qwprogs.dat`. A file of the single-player form is passed
  over (the base game's own `progs.dat` is its campaign, found the same way for SINGLE
  PLAYER), and with none the baseline mod runs; the status line says which.
- **Or ship it compiled** (M18p): a mod folder whose packs hold a `qwprogs.qvm` runs that
  module on the dedicated server (`sesv --root=<game> --mod=<folder>
  --map=<map>`) ahead of any `qwprogs.dat`, on the module server
  (`games/q1/server/qvm_server.hpp`, the system calls in `games/q1/server/qvm_calls.cpp`, the adapter to the loop
  `sim/qvm_program.hpp`). The module starts the map itself (it reads the map's entity text token
  by token and spawns everything), answers a client's commands before the server's overridable
  ones, reads and writes the console, and reads its own config files through the mod's search
  path; its file writes go only to the mod's folder. Classic clients join it unmodified. The
  `se-qvm` lab is the front end: `make lab LAB=se-qvm ARGS="--root=<game> --mod=<folder>
  --map=dm4 --seconds=10"` lists the exports and system calls it made, its entities by class,
  its console lines and any fault, and draws the entities from above. A module's monsters chase
  through `movetogoal` (system call 92) on the same chase a progs' do.
- **A match mod's own bots** on the dedicated server: the mod adds them itself (system calls
  78..81) and they take a slot every client sees, run in bot frames at the server's `maxfps`
  and steer off walls through the mod's blocked handler. For the common match mod: put its route
  files in `<folder>/bots/maps/`, start with `set k_fb_enabled 1` (a `set` line in the server's
  config, or `+set k_fb_enabled 1`: the server hands the mod its config's own `set` lines), and
  a player types `botcmd addbot`. The lab plays the same without a client:
  `--set="set k_fb_enabled 1" --commands="botcmd addbot" --players=1`. A map change (the mod's
  own, or `map <name>` on the server's console, which hands lines it does not know to the game)
  keeps the mod's settings, its local and server info and every player's spawn parms; the mod's
  bots go with the map and the mod adds them again. The server prints the mod's console lines as
  they come.
- **Line numbers in faults**: put the line table beside the file as `<file>.lines` (a line
  number per statement, the sidecar `ge qc` reads: `parse_lines` in `kits/quakec/file.hpp`). Without it a fault names the function and the
  statement.
- **What the server offers**: every standard builtin (1–82), and the extensions in
  `games/q1/server/catalogue.hpp`, each answered by `checkextension` (the maths, `tokenize`, `tracebox`,
  `randomvec`, `registercvar`, `min`/`max`/`bound`, `cvar_string`, the string extensions and
  `strzone`, `calltimeofday`, pausing, visible weapons, the console's `set`, client commands,
  `items2`, the extra move types, `etos`, `findfloat`, `findchain`, `findchainfloat`, `copyentity`, `vectorvectors`, the inverse
  trigonometry and `tan`, `strtolower`/`strtoupper`, `strreplace`/`strireplace`). A builtin the server does not offer faults with its number;
  an unknown map key is skipped with a message (`x is not a field`).
- **When it does not load**: the message says why (a refused record, a missing engine-side
  global or field, a layout of another version) and what to do next. A mod built for the
  single-player game, or for a server with a different field layout, is refused at load (the single-player layout gets its own host in M18s).
- **The free maps** a mod is played on load with `server/bsp_map.hpp` (M18b): a map file read
  into the `MapSpec` (its hulls, its entity lump) and its PVS and PHS answering the server's
  `vis` hook. Until the content's search paths land (M18a) a host hands it the file's bytes; the
  scripted match still runs on the test arena, whose entity text (`kArenaEntities`) has the
  classic deathmatch spawn points.

## C++ mods

Beside Quake's mods, Shooter's Edge is Quake to offer the engine's own mod
format (M52a, [`docs/mods.md`](mods.md)): a mod written in C++, built by `ge mod build` into a
package, and loaded through `engine/mod`. Its half of the ABI is
`games/shooters_edge/sim/mod_api.hpp` (`SE_MOD_API` 1):

- **The hooks are the game-program seam's**: match start, start frame, a player's pre- and
  post-think, connect, put in server, disconnect. The game's own rules run each first and the
  mod's hook after (`sim/mod_host.hpp`'s composite program), so a mod sees and may change what the
  game just did. A mod's own functions are numbered by `function(k)` and stored in an entity's
  think, touch or blocked; `call_function` runs the game's too.
- **The services** read and change entities by number and fields by `SE_FIELD_*` id, spawn,
  remove, size an entity and start a sound. Every argument is checked; a bad one is refused and
  counted, and the match goes on.
- **Determinism**: the mod's state block, its random stream (seeded from the match,
  `MatchOptions::mod_seed`) and its counts are `ModRun`, copied by a snapshot and folded into
  every frame's hash. A match without a mod keeps every hash it had.
- **The sample** is `games/shooters_edge/mods/rocket_bounce/` (rockets half as fast again, a
  grenade's third bounce lights its fuse), built by the tree; `make lab LAB=mod` plays the match
  with it beside the match without it. `ge mod new my-mod --game=shooters_edge` starts a new one.

## Profiles: the shell and the classic games

Shooter's Edge itself is a **shell**: the window, the menu, the console, the HUDs, the network,
the bots and the moon backdrop behind the menu; it has no game of its own. All of the playing is in loading the classic games the player
owns into it. Each classic game is a **profile**, and a match is three independent choices,
so the games can be mixed (one game's maps with another's movement and a third's models; the
weapons and armour are a fourth choice, § Weapons and armour):

| Choice | What it picks | Today | Later |
| --- | --- | --- | --- |
| **Content** (the profile) | the packs and game directories on the search path, the map, model and sound formats, the palette and the menus' pictures, the content rules (which episodes the packs open) | Quake (BSP 29, MDL) | Quake II (BSP 38, its models), the third (BSP 46) |
| **Program** | the rules of the game: a QC program of a known layout, or a C++ mod (`engine/mod`) | the multiplayer layout; the single-player layout (M18s) | Quake II's rules as a C++ mod |
| **Movement** | the player move: `sv_playermove arena`, `original`, or a profile's own | both (M18s) | Quake II's move |

```
 shell (games/shooters_edge)  window · menu · console · HUDs · net · bots · moon backdrop
   │
   ├─ profile  (games/shooters_edge/profiles/<id>)  data: packs · dirs · formats · rules
   │     classic game (29) ─────────── Quake II (38) ───────── third (46)
   │
   ├─ host     (genres/shooter)  the loop; the host's KIND follows the program:
   │     arena host (matches: per-command move, spectators, multicast)
   │     campaign host (spawn parms, serverflags, level changes, skill, saves, autoaim)
   │
   ├─ program  (kits/quakec, engine/mod)  a LAYOUT TABLE per program form
   │     multiplayer QC (54730) · single-player QC (5927) · C++ mod (Quake II's rules)
   │
   └─ move     (genres/shooter)  sv_playermove: arena · original · (a profile's own)
```

- **A profile is data, not code**: a row naming its game directories (Quake's base
  directory, Quake II's), the formats it reads (each already a reader in `kits/bsp`,
  `kits/morph`), its default program and movement, and its **content rule** (
  Quake: the full game's second pack opens episodes 2–4, `campaign.md`'s `registered`). Adding the
  Quake II is adding its row and the readers and program it needs; nothing in the shell or the
  loop branches on a game's name.
- **A program form is a layout table**, not a struct: the loop mirrors its `Entity` into the
  program's memory through the table, so the single-player layout (M18s) and any later one are
  rows of tables, and a C++ program (`engine/mod`) needs none.
- **The host's kind follows the program, not the game**: a campaign program gets the campaign
  host's services (parms carried across maps, the level change with its intermission, skill,
  saves, autoaim), a match program the arena host's. Both run on one loop.
- **The movement is a setting** for any game: a multiplayer match plays with the original move
  when `sv_playermove original` is set, and the campaign with the arena move. The setting is
  sent with the server's settings, so a predicting client predicts with the same rules
  (`porting/shooters-edge/frame-move.md` has both halves and who jumps in each mix). Built:
  `genres/shooter/framemove.hpp` and `ServerSettings::playermove`; the mod server's
  `sv_playermove` (`auto` follows the program's form), `edgefriction` and `sv_nostep`.

### The game adapter: one set of calls, one implementation per game

The profile rows hold what is only names (folders, packs, file names, extensions). What a game
does with them differs from game to game, so each classic game has an **adapter**
(`games/shooters_edge/client/module/game_adapter.hpp`): one table of calls the window, the console,
the menus and the labs ask a game's files through, implemented once per game in a file of its
own. Quake's is `games/q1/client/qw_adapter.cpp`; a later game's is a second file with the
same calls and nothing of Quake's in it. Below the adapters stay the readers a family of
files shares: `engine/vfs` (folders, packs, zips, loose files, a mod over the base) and
`kits/bsp` (every map family into one view).

| Call | Quake | Quake II | The third |
| --- | --- | --- | --- |
| **mods** (`list_mods`) | folders over the base with numbered packs, zips or loose files | the same folders and the same pack format | folders of zips, read in name order, with a description file each |
| **programs** (`find_program`) | one QC program for the server (`qwprogs.dat`, then `progs.dat`) | a native library of the server's rules | up to three bytecode programs inside its zips, one a side: the server's rules, the client's half (its HUD and prediction), the menus; or native libraries |
| **maps** (`list_maps`, `map_info`) | BSP 29 or BSP2, the title the world's message | BSP 38 | BSP 46 |
| **textures** (`map_textures`) | the map carries its pictures (`kits/bsp/pictures.hpp`); a player's PNG, TGA or JPG by the texture's name stands in, alpha and all, with its bumps and shine (`docs/own-textures.md`; `classic/content/own_pictures.hpp`), loose or in a pack in `textures/`, the same in every game | its own picture files beside the map, by the texture's name | shaders over picture files |
| **models** (`open_model`) | `.mdl` into the shared vertex-animated form (`kits/morph`), `.spr` sprites, `.bsp` items; a picture beside a model stands in for a skin, alpha, bumps and all (`progs/player.mdl_0.png`; `docs/own-textures.md`) | its own model files (with `.pcx` skins in a folder a player model) read into the same form | its own model files (a body of head, upper and lower parts, `.skin` files) read into the same form |
| **pictures** (`pictures`) | the graphics archive's lumps and `gfx/*.lmp` in the palette's colours; a PNG or TGA of a picture's name under `gfx/` stands in, alpha and all, at its size or a whole multiple of it | its own picture files (`.pcx`) | its own picture files and shaders |
| **sounds** (`open_sound`) | WAV files under `sound/` | WAV files under `sound/` | WAV files and other formats under `sound/` |
| **config files** (`find_config`) | console text at the top of its packs and its mod folder (`exec mymod.cfg`) | the same | the same, inside its zips |
| **place names** (`open_locations`) | `locs/<map>.loc` (`games/shooters_edge/classic/locs.hpp`'s format) | none of its own: named off the map's items | none of its own: named off the map's items |
| **menu** and **modes** (`menu`, `modes`) | the classic pages (`menu::classic_menu()`): single player and multiplayer | its own pages: single player and multiplayer | its own pages: multiplayer only, no campaign |
| **held weapons** (`held_weapons`) | `progs/v_*.mdl`, authored at the eye, the firing frames a `fire` clip | its own weapon models in a folder a weapon | its own weapon models |
| **demos** (`list_demos`, `find_demo`, `open_demo`) | the single-player, client and multiview recordings (`client/demos/demo.hpp`) | its own recording format | its own |

**Every program file names its form and its side** (`ProgramFile` in `profiles/game_profile.hpp`:
QC bytecode, a native game library, a sandboxed bytecode, the engine's C++ mod; server, client
or menus). A form this build has no runner for is named when found and passed over
(`runs_form`), never read as another; today only QC runs. The engine's C++ mods (§ C++ mods) are
hooks over whichever program runs, so they stay a choice of their own.

A stand-in picture's alpha cuts the face where it is under a half, as a fence texture's holes do
(`docs/rendering.md` § See-through texels on a BSP map); the TGA reader is
`engine/assets/tga.hpp`, the PNG reader `engine/assets/image.hpp`. A model's skin picture does
the same on the model: a texel under half opaque is a hole (`kMarkHole`, `docs/rendering.md` §
Morph meshes), and a skin picture carries no tint rows, so it is drawn in its own colours. Every model comes through `open_model`: the items (armour, health, ammunition), the
weapons lying about, the players and their skins. A later game's model families are new readers
into the same shared forms, so the window that draws them does not change.

The HUD's and the menus' pictures come through `pictures`: a picture file of a picture's name
wins over classic-enhance's upscaled copy, and the set keeps one density (the first picture's
scale; a copy at a whole step under it is scaled up nearest, any other picture is the pack's
scaled up), so a player can swap the status bar or the glyph sheet alone.

A config file the console's `exec` names is looked for in the player's settings folder, then the
folder the game runs in, then the game's files through `find_config` (`read_configs_from`, the
console's fallback reader), so a mod's own cfg in its pack runs and the player's copy of a name
wins. The startup files (`default.cfg`, `config.cfg`, `autoexec.cfg`) run before the game's
files open, so the pack's own startup files never replace the game's defaults or the player's
binds. A map's place names (the teamplay callouts, the bots' talk) come through
`open_locations` into `ge::shooter::Locs`; with none, the bots name places off the map's items.

**A classic game is played with its own things alone.** With a classic game's folder open, the
window draws that game's own held weapons through `held_weapons` (`client/held/held.hpp`'s
`load_held_set`), placed at the eye where its files author them (`view::Hand::at_eye`, the
classic row with no offset; lab `se-held`); when its files lack one, no weapon is drawn and the
status line names the missing file. The HUD's pictures are the game's own the same way
(`hud_art_of`: no choice of the free art while a classic game is loaded), and the main menu is
the game's own table of pages (`menu::MenuTable`, the adapter's `menu`). Shooter's Edge's own weapons, HUD art and other assets are
for the built-in arena the headless tests run (its plans and mod), never shown to a player and never a stand-in for a classic game's, so changing
them never changes a classic game. Playing one classic game with another's parts is classic
remix, a feature of classic-enhance (M18u), shown only when two full games are loaded.

### The rules runner: the seam a second program form plugs into (steps 1 to 4 landed)

The adapter answers what a game's FILES hold. What its RULES do is the other half: the listen
server, the dedicated server, the campaign, the bots and the recorder all hold the QC server
(`games/q1/server/qc_server.hpp`) itself today. A second program form (Quake II's native rules, a
sandboxed bytecode, the engine's C++ mod as the whole game) needs them to hold a **runner**
instead, of which the QC server is the first implementation. Steps 1 to 4 below have landed
(`server/rules_world.hpp`, `server/rules_runner.hpp`). Step 5, Quake II's runner (M18t4), is
under way. Its maps' brushes and the trace its move collides through landed first
(`kits/bsp/trace.hpp`, `docs/levels.md` § The classic BSP families). Then came its player
move (`games/shooters_edge/games/q2/defs/q2_move.hpp`): packed integer state, a third of the pitch when walking,
the step slide that keeps the farther of two slides, ducking, ladders, currents and the landing
pause, over any world's trace (`Q2BrushWorld` for a map's brushes). A player at rest stands an
eighth above a floor: resting on the plane counts as touching it, which the trace calls solid, so
the packing nudges the origin up. Then the runner itself (`games/q2/server/q2_server.hpp`, form
`"q2"`): a map started from its brushes (`MapSpec::brushes`, the version 38 map read whole),
its entities spawned as data, players placed at deathmatch spots or the start and moved by every
command as it arrives, the rules' frame every 100 ms of host time, `kill` and the respawn by
attack, and the world filled in the shape every runner fills. Items, weapons, damage, movers and
monsters come next; the move becomes `sv_playermove q2` when the host can pick the runner.

**What holds the QC server today** (counted 2026-11-02, outside `server/`): 31 files, in three
groups. The host and the wire (`client/listen*`, `client/lobby_room*`, `games/q1/net/qw_*`) start
maps, run frames, connect and drop players and read the model and sound lists, the static
entities, the clients' info, the server info and the message sink. The bots (`bots/`) read each
entity's origin, bounds, view angle and health off the loop's entities (`sv.edicts`, about 60 places)
and a few fields straight out of the VM (`q.vm`, `q.layout`: frags, the weapon frame). The
scoreboard and the recorder (`client/hud/scores.cpp`, `games/q1/net/qw_record.cpp`) read the frags and
each entity's model, frame, skin, colours and effects through the program's layout.

**The runner is a table of calls, like the adapter**, chosen by the program form `find_program`
found (`runs_form` grows a runner per form):

| Call | What it does | The QC server's answer |
| --- | --- | --- |
| `start` | a map loaded under the settings, its spawn functions run | `load_map` |
| `connect`, `drop` | a player or spectator joins or leaves a slot | `connect`, `disconnect` |
| `frame` | one server frame over the frame's packets, in slot order | `qc_frame` |
| `command` | a client's command or a console line | `commands.hpp` |
| `carry` | the players' state kept across a level change | `save_change_parms` |
| `world` | the shared view below, filled at the end of each frame | built from `sv`, `q.vm` |

**The shared view (`RulesWorld`) is what every reader moves onto.** One struct the runner fills
and the host, the bots, the wire and the recorder only read: the map's name; the model, sound and
visible-weapon lists; the static entities and sounds; the light styles; the server info; each
client's info, frags, stats and slot; and one row an entity (origin, angles, bounds, velocity,
model index, frame, skin, colours, effects, alpha, health, free or not), in the entity's index
order, so a later game's entities map onto the same rows. The rows live in arrays sized once at
`start` and rewritten in place each frame: no allocation and no virtual call on the frame's path,
and the copy is measured with `se-loop` before and after. The message sink stays the wire's: the
runner writes the same messages, so the client and the demos do not change.

**It lands in steps, each with the digests unchanged** (the QC server stays the only runner until
the last):

1. **Landed.** `RulesWorld` and the QC server filling it (`fill_world`): the lists at the map's
   start and after a save's load, the clients and every entity's row at the end of each frame, of
   `connect` and `disconnect`, and of each command or console line (`commands.hpp`), so a reader
   between frames sees what the last call left. Every lab's digest is the same.
2. **Landed.** The wire's entity and player states, the player's stats, the frags, the map's
   title and the recorders read the view; nothing in `net/` reads a program field for them.
3. **Landed.** The bots read the view: each body's place, bounds, view, flags and water from its
   row, a bot's stats and every frag from its client's numbers. They still trace the loop's world
   (`trace_move`), which is the map's collision and no rules'. Every lab's digest is the same.
4. **Landed.** The listen host, the lobby room, the campaign, the wire's endpoint and the
   dedicated server hold a `RulesRunner` (`server/rules_runner.hpp`: the table of calls, the
   runner's state, and `RulesCommon`, the part every runner keeps alike: the loop, the lists, the
   clients' info, the settings, the message sink, the map change asked for and the world). Only
   the code that makes a runner names the QC server (`qc_runner`). The bots take the common part.
   What still reads the program behind a runner goes through `qc_of` in one place each: the
   listen's field and global by name, an entity's class, the campaign's statistics, the saves'
   VM state and the lobby's team field; each is a candidate for the world when a second runner
   needs it. Every lab's digest is the same.
5. Quake II's rules as a second runner (M18t4), with its own program form; nothing in steps 1
   to 4 names it. **Started**: `games/q2/server/q2_server.hpp` runs the map, the spawns, the move and
   the frame (golden `tests/golden/shooters_edge_q2_server.txt`).

**What stays QC-only**: the QC VM's own tools (`ge qc`, the profile, the fault traces), the
extension catalogue and the C++ mods' hooks over a QC program (§ C++ mods), which are hooks on the
QC runner, not on every runner. A runner a later game brings reports its own faults through the
same `out::` lines.

### Weapons and armour: an arsenal of their own

Weapons and armour are a **fourth choice**, beside content, program and movement, and they
can be swapped one at a time. The classic campaign can be played with Quake II's weapons, its
armour, or both, once Quake II's profile lands. The design makes that possible:

- **An arsenal is data.** Each weapon is a row: its pickup and view models, sounds and HUD icon
  by the content's names; its ammunition kind; its fire (hitscan, a projectile and its speed,
  spread, splash); its damage, refire and switch order. Each armour is a row: what it absorbs,
  its amount and its pickup. A profile ships one weapon set and one armour set, so
  Quake's set and Quake II's set are rows in two profiles. Nothing in our programs names a
  weapon by a constant.
- **Our programs read the arsenal, never their own copies.** (Landed: the rows are
  `games/shooters_edge/profiles/arsenal.hpp`, handed to the program as the server settings
  `arsenal_weapon1..8` and `arsenal_armour1..3`; a slot with no row keeps the program's own.) The weapons and armour in
  `rules/common_*.cpp` (the arena and campaign variants share them) fire, pick up and absorb through the
  arsenal's rows. The settings `sv_weapons <profile>` and `sv_armour <profile>` pick which set a
  map's items give. They default to the content's own sets, and each can be set without the
  other.
- **A map's items are mapped, not rewritten.** A map names its items by the content's own class
  names. The arsenal maps each name to a slot (the shotgun slot, the green armour slot), and the
  chosen set fills the slot. So Quake's maps place Quake II's weapons where the
  classic ones stood. An item with no slot in the chosen set falls back to the content's own.
- **What a set needs is loaded with it.** The models and sounds of a borrowed set come from its
  own profile's packs, which must be on the search path. The check at load (M18t5) refuses a mix
  whose arsenal cannot resolve, and names the missing pack.
- **The classic programs keep their own.** A pack's own program builds its weapons in its own
  code, so swapping weapons is a feature of OUR programs (and of a C++ mod that implements the
  arsenal). The exact classic campaign stays exact. Our campaign variant plays the classic maps
  with any arsenal.

### Classic remix: one game played with another's maps and items

Classic remix (M18u, `docs/goals/M18u.md`) is a feature of classic-enhance: one classic game
played with another's parts. It is off unless the player sets `cr_enabled 1`, and even then does
nothing unless two classic games are loaded as FULL games (`client/remix/remix.hpp`'s `remix_check`; a
shareware or demo install never counts), so a game loaded on its own keeps its own assets alone.

That is what the player sees. In the code there is one path: a game played as itself is a remix whose
every part is its own, run by the same functions another game borrows (`docs/porting-games.md`
§ Remix, with what does not follow it yet).

- **The item table** (`profiles/remix.hpp`): each game's map items as the other's, by role: a
  weapon by its place in the set (the nail weapons are the bullet ones, the beam is the rail), an
  ammunition by the weapon that spends it, health and armour by size, a powerup by what it does.
  The low spawnflags bits (an item's variant: the small and mega health, the large boxes) are
  replaced, the bits above (the skills and modes it is left out of) kept; an item with no match
  is left out and counted, so a map never spawns a class the rules do not know.
- **Another game's map** (`client/remix/remix.hpp`'s `load_remixed_map`): a map the played game's
  packs lack is found in the other game's, read from the other game's packs with the played
  game's mounted over them (`RemixFiles`: its walls and sky its own, in its own palette, every
  model, sound and picture the rules name the played game's), and its items become the played
  game's (M18u2, M18u3). The classic rules run on a Quake II map by tracing its models through
  their brushes (`sh::Server::model_solids`); Quake II's rules run on a classic map by giving its
  point tree's cells brushes (`bsp/cells.hpp`). An item keeps the middle of its floor where it
  was (`profiles::item_foot`), and the map's textures are read by its own game's adapter.
- **Quake III Arena's maps and its own server**: its map in Quake or Quake II has its pads turned
  into pushes that reach the same height, its teleporters' landings and its movers written with
  the played game's words and its own defaults (`client/remix/remix_arena_map.hpp`), and is drawn by its
  materials in either look under the played game's own figures. Quake's or Quake II's map in Quake
  III Arena is read by that game's server (`games/q3/server/q3_foreign_map.hpp`: pads aimed, doors that
  touch teamed, landings raised, single-player things left out), which finds it in the install
  `fs_basedir_<id>` names while `cr_enabled` is on, and its players, items and shots are lit from
  the map's floors (`bsp/light_probe.hpp`'s `floor_light_grid`). Quake III Arena's own bots join
  there too: their bot map is built from the other game's map file and kept, as for any map
  without one (`kits/gen3/botmap.hpp`). What a brush or a face means (glass, ladders, currents, no
  marks) is carried between the families' bits by `bsp/rule_bits.hpp`.
- **Return to Castle Wolfenstein's maps in the older games** (M77gi): of Quake III Arena's family, told apart by
  the version in the file, and with entities no other game knows. `classic/rtcw_map.hpp` writes them in Quake
  III Arena's plain words, and from there they go that family's way. Both sides' starts are everyone's; a
  campaign map has one start and gets more where its soldiers stood. A door opens to whoever comes near,
  unless a button that is left calls it; one on hinges stands open, but in Quake II, which swings it. Panes and
  boards are broken already (Quake II breaks them by its own rules) and what only a charge opens is open. What
  the map's script moves or takes away is left out: a gate that waits for an objective would shut the map in
  two. There are no soldiers and no objectives. A match map holds no items, so each of the eight has a set of
  28 laid once by the lab `se-lay-items` (`classic/lay_items.hpp`, kept in `rtcw_laid_items.hpp`), spread over
  the floors a player reaches. The packs of both its programs are mounted, so campaign and match maps load.
- **Three games installed**: a map is looked for in the played game, then in each other full game
  (`RemixState::other`, then `more`).
- **The balance** (`profiles::RemixBalance`): the weapons a map gets are weighed by tier against
  the rest of its weapons: fewer than `cr_items_strong_min` strong ones and the best weak one is raised
  to the strong kind the map has fewest of; more than `cr_items_strong_share` of them strong and the
  last are lowered to the best weak one the map has fewest of; and no more than `cr_items_strong_same`
  copies of one strong weapon (two by default: three lightning guns leave a super nailgun), the
  copy nearest a strong armour or the mega health lowered first so the power is spread out. Health and armour the two games size
  differently (Quake II's stimpacks, boxes of ten and twenty-five and its shards; Quake's fifteens
  and twenty-fives) are gathered within `cr_items_pool_radius` units and laid down as the played
  game's sizes whose sum comes nearest the total, both ways round: a pool needing more pickups
  than it had spots stacks the rest on them (one of Quake's fifteens on Quake II's rules is a box of
  ten and two stimpacks, fourteen), and a pool nearer nothing than the smallest size is left out.
- **Changed during a map** (`client/remix/remix_live.hpp`): the movement, the figures, the sounds, the
  announcer, the awards, the blood, the hit beep, the menu and the crosshair switch at once, the
  running server given the lines that differ (`listen_remix`) and telling them to everyone in it: a
  client of ours lays the told settings over those the level started with, so its prediction runs
  the same move. The items and their balance, the monsters, the mission packs, the bots and the
  players' boxes wait for the next map, and the console names the ones that wait. A dedicated
  server reads its cr_ rules as it starts.
- **Our own items** (`cr_items se`): Shooter's Edge's weapons, ammunition, armour and health in the
  places of the game's, in every classic game, with one game installed. The numbers are one table for
  every game (`classic/own_arsenal.hpp`); `profiles/own_remix.hpp` makes the server's lines. The server
  lists the game's own model names, so any client can join; ours draws our models once the server info
  says `cr_items se`. Where each thing lies and when it comes back stay the game's.
  - Quake and QuakeWorld: all eight weapons are ours, fired by their rows under Quake's own rules too
    (`arsenal_by_row 1`). A client's weapon prediction is off, since it knows Quake's clocks alone.
  - Quake II (`sv_wear se`, `games/q2/server/q2_own_arms.hpp`): the shotgun, the double shotgun for the super
    shotgun, the grenade launcher and the rocket launcher, with shells and rockets; armour, health and
    stims. The launcher throws the game's own grenades, which are its hand grenades too.
  - Quake III Arena (`sv_wear se`, `games/q3/server/q3_worn_arms.hpp`): the double shotgun for the shotgun, the
    grenade launcher, the rocket launcher and the lightning gun, with their ammunition; armour and
    health.
  - A weapon with none of ours stays the game's own, with its ammunition: one of ours never stands
    for two.
- **A game whose numbers stay in its module** (`cr_items rtcw` in Quake and QuakeWorld, M77k): Return to
  Castle Wolfenstein's rules are under version 3 of the licence, so no shared table holds its numbers.
  Its module hands them over at run time as plain records (`GameModule::lends_things`,
  `classic/lent_things.hpp`: arms, ammunition, armour, health), and `profiles/lent_remix.hpp` says which
  of the played game's places each one takes, by name, and makes the arsenal. A name the module doesn't
  lend leaves the played game's own thing there, and a module that lends nothing leaves the whole game as
  it is. The rows are fired as they stand (`arsenal_by_row 1`), so the pace, the damage, the spread and the
  amounts are the lender's; there are no magazines and no reloading, as in Quake.
  - By slot: the knife, the Luger, the MP40, the FG42, the Venom, the grenade, the Panzerfaust and the Tesla
    gun. The shells become 9 mm rounds, the nails 7.92 mm, the rockets grenades, the cells stay cells.
    `kArcSlotTakes` names what the lightning gun's place takes, in one word: `flamethrower` fits it too.
  - A row that fires `flame` throws the shooter module's fire (`genres/shooter/flame_stream.hpp`) in
    Quake's rules (`games/q1/server/rules_common_flame.cpp`), and the window throws and draws the same fire
    (`client/effects/thrown_fire.hpp`). Quake itself has no flamethrower and no setting for one.
  - Its view models (`.mdc`) are hands with the gun and its moving pieces on their tags, one frame at rest
    and the shot's frames told by the `weapon.cfg` beside them (`classic/held_parts.hpp`).
  - In Quake II and Quake III Arena (M77gh) the rules wear them by the server's `sv_wear rtcw`, a table made
    from the records at the map's start. Quake II (`games/q2/server/q2_lent_arms.hpp`): the blaster's place takes the
    knife, the shotgun's the Luger, the super shotgun's the MP40, the machinegun's the FG42, the chaingun's the
    Venom, the hyperblaster's the arc; its hand steps ten times a second, so a weapon's fire run is as long as
    its shots, spread evenly, need. Quake III Arena (`games/q3/server/q3_lent_wear.hpp`): the gauntlet's the knife,
    the machinegun's the Luger, the shotgun's the MP40, the plasma gun's the FG42, the railgun's the Venom,
    the lightning gun's the arc. In both the grenade and the Panzerfaust take the launchers', and the BFG, the
    powers, the mega health and Quake II's railgun stay the game's.
- **What the worn things are called** (`profiles/thing_labels.hpp`, M77gh): a table from each game's models to
  the name and the bar picture that game has for them; lent things carry their own (`title`, `icon`), ours have
  names alone. Each bar and pickup line reads it: Quake's (`client/remix/remix_names.hpp`: the server's `localinfo`
  names, the pictures put over the status bar's), Quake II's (`games/q2/server/q2_bar.cpp`: the item names and
  pictures the server lists, so a joined player sees them too) and Quake III Arena's
  (`games/q3/client/q3_worn_names.hpp`: the weapon bar and the pickup line). A picture whose file is not there
  leaves the played game's.
- **Another game's items** (`cr_items`: empty the played game's, `q1` Quake's, `q2`
  Quake II's): a game's own maps played with the other game's items, and the HUD that shows them is
  that game's (M18u4). The played game's rules keep their numbers and the map its class names;
  from the next map they wear the other game's things (`profiles/remix_arsenal.hpp`, by role as
  the item table): the server is given the other game's weapon and armour rows (view models,
  pickups, missiles, fire, bounce and blast sounds, armour models and pickup sounds), the window
  reads models and sounds through the remix's files and holds the other game's view models (its
  idle frame the rest, its firing frames the shot, `profiles::held_frames`), and another game's
  model keeps its skin's own colours (each picture through its own palette). The ammunition and
  health boxes take the other game's models and pickup sounds too (the rules' settings
  `arsenal_ammo<n>`, `arsenal_health<n>`, `arsenal_power<n>`, `arsenal_pickup` and `arsenal_back`: a model drawn about its middle is
  stood in the middle of the item's box and raised as far as that game's items stand over the
  floor), and the HUD is the other game's own bar, its program run over the played game's status
  (`client/remix_bar.hpp`). Rules that name their things in code (Quake II's) wear the other
  game's by name instead: the server setting `sv_wear` (`cr_items q1` in Quake II sets it to
  `classic`) renames every model and sound as the players are told it, stands each item where
  that game stands it, and the window colours the classic models through the classic palette
  and spreads Quake II hand's firing frames over the classic view models' own.
  Return to Castle Wolfenstein's rules fire them with nothing renamed (`sv_wear q1`, `q2` or `q3`,
  set by `cr_items`; `games/rtcw/defs/rtcw_worn_arms.hpp`), and its window draws and sounds each by the arm's name off the
  remix's packs (`games/rtcw/client/rtcw_worn_looks.hpp`): in every hand, in the air and on the bar.
  The players' figure is a part of its own: `cr_player` (empty each game's own, `q1`
  Quake's, `q2` Quake II's, `q3` Quake III Arena's, `rtcw` a soldier of Return to Castle Wolfenstein's, his
  body on bones baked with his head, helmet, pack and gun into one model's runs by
  `classic/figure_bones.hpp`) draws every player as that game's figure, its frames
  played from the played game's by kind (Quake II's marine with its weapon in hand on the
  classic game's players; the classic figure, its weapon in its own mesh, on Quake II's).
  So are the players' boxes: `cr_player_collision` (`q1`, `q2`, `q3` or `rtcw`; no content needed) gives
  the rules that game's standing, crouched and dead boxes from the next map (the server setting
  `sv_body`, told to Quake II's clients in the move's feel and to Quake III Arena's in the system
  info so their prediction runs the same box); Quake's body never crouches, and on Quake's own maps,
  traced by their clip hulls, a narrower box runs in the hull cut for Quake's.
  So is the body's physics: `cr_physics` (`q1`, `q2`, `q3` or `rtcw`; a body needs none of the named
  game's content) gives the played game's move another game's running
  speed, friction, air, landing pause, swimming, harm from a fall and collision
  (the classic rules by the settings `sv_maxspeed`, `sv_friction`, `pm_airaccel`, `pm_airwish`,
  `pm_landpause`, `sv_waterfriction`, `pm_swimscale`, `pm_waterjump`, `pm_collision` and the
  arena's `sv_falldamage`; Quake II's and Quake III Arena's by `sv_physics`), each move keeping
  its own code, and nothing a weapon does. Return to Castle Wolfenstein's rules take both settings too
  (`games/rtcw/defs/rtcw_worn_move.hpp`: its lean, ladder and crouch stay, its sprint and stamina go; lab
  `rtcw-worn-moves`). The collision is a game's whole set
  (`shooter/collision.hpp`): how a blocked slide turns, where a step is climbed (Quake II's stair
  jump: a ledge reached still rising climbed and the rise kept), how far under the feet the
  ground is looked for, and the rules its trace keeps on a map of brushes. Lab
  `se-remix-physics` runs the twelve pairings of body and physics. Return to Castle Wolfenstein's
  numbers were measured on the running game: 256 a second, a jump of 270 with a wait after the landing, a box
  36 across, 72 high standing and 48 crouched; its sprint is not among them. A remixed map keeps at most
  `cr_items_weak_same` copies of a weak weapon, the rest laid down as its ammunition.
  A monster in another's place is as hard as the one it replaces: that one's health, and hits worth the
  share of their own points that brings its damage a second to that one's (`cr_monsters_match`, on by
  default; § Remixed monsters as hard as those they replace).
  `cr_expansions` (on by default) takes the mission packs in: the other game's installed packs
  are mounted under its base game, so their maps load too and their own weapons and items are
  read by role (profiles/remix.hpp's `kPackItems`); and a map remixed for a played pack gets the
  pack's own weapon where the base game has none for a role (`kPackSpawns`: Scourge of Armagon's
  laser cannon and Mjolnir in the two places Quake gives its lightning gun), after the balance.
  Off, the base games stand alone and a pack's own items are left out.
  A classic mod with a compiled module (`qwprogs.qvm`) plays the window's match on it, on the
  Quake II's maps too; the mod sets the boundaries, so `cr_items` and `cr_physics` step aside.

**Remixed monsters as hard as those they replace.** A monster's might (`classic/monster_might.hpp`) is
its health on each skill and its damage a second: what an attack does from its
first moment to its last with every shot landing, over the seconds it lasts, and the mean of its blows
and its attacks from afar where it has both. Nobody writes the
damage down: each game's `defs/` counts it off its own attack tables (`games/q1/defs/q1_monster_might.hpp`,
`games/q2/defs/q2_monster_might.hpp`), and a lent monster's comes off its row (`lent_might`), so a changed
attack changes it. When the map is rewritten (`remix_monsters`), a monster that stands in another's
place is told the health of that one (`match_health`) and the factor between the two damages that reach
a player (`match_harm`); the rules that run it set the one as it spawns and scale every hit it deals by the
other, the part of a point carried to its next hit. How much reaches him is measured, not counted: a soldier's
gun lands far more of its fire than slow bolts or grenades, and some monsters wait longer between two
attacks (`profiles/monster_lands.hpp`, off `campaign-play`'s table "what each sort of monster took off
him"). No guest's hit is worth more than twice its own points. A monster that is whole again after each
hit (Quake's zombie) keeps its own health, and stays down for good once it has been given back the
health of the one it stands for. Its speed, its range
and what it does stay its own. With `cr_monsters_match 0` it has its own numbers. Wolfenstein's
campaign rewrites no map: its server matches the guest as it takes the character's place
(`games/rtcw/server/rtcw_cast_might.hpp`), by the same count. A new game in the
remix brings a table of might and reads the two keys.

Lab `se-remix` draws a real map of each game from above with its own items and with the other
game's (`--game=<the folder holding id1> --q2=<the folder holding baseq2>`; `--q1-pack`,
`--q1-to-pack` and `--expansions` take a mission pack's side); `se-client
--remix=<install> --remix-items=1` draws a game's own map with the other game's weapons in hand
and on the floor.

### The re-release: words by key

The full game's later release ships a program and maps that print text KEYS (a `$`, then
lower-case letters, digits and underscores: `$map_skill_normal`, `$qc_got_item`) instead of
words, with values passed as further arguments to the print builtins. Its words are a UTF-8 text
file of `key = "text"` rows (`localization/loc_english.txt`) in the release's own archive beside
the game folder (a zip with its own extension), where `{}` or `{N}` mark where argument N goes.
The client reads the file once (`client/content/files.hpp`'s `localized_text`; a loose copy on the search
path wins) and hands it to the server (`QcServerOptions::localized`), which puts in the words
(`kits/quakec/localized.hpp`) in bprint, sprint, centerprint, dprint and WriteString and in the
level's name, so no client sees a key. The program's own builtins (the prints that take a key and
arguments, the finale's end, a local sound, debug drawing, the player's weapon-switch flags, path
walking, bots' moves) are installed by number in its first form and bound by name in its later one
(`games/q1/server/catalogue.hpp` § The re-release's program); all but the prints do nothing and return 0,
the classic behaviour each falls back to. Its achievement message (52, one string) is stepped over.

### Single player and multiplayer as variants of our mod

The baseline mod (M18d) becomes two variants built from one source tree, and Quake's
own programs are the same pair:

| | Arena (multiplayer) | Campaign (single player) |
| --- | --- | --- |
| Quake's own | the player's multiplayer `progs` | the player's single-player `progs` in its first pack: the exact campaign, episode 1 on the shareware pack, all four with the full game |
| Ours (free) | `rules/arena*.cpp`: today's deathmatch in C++ | `rules/campaign*.cpp`: monsters, the level flow, runes, skill, coop, on `rules/common_*.cpp`, in C++ |

Choosing single or multiplayer is choosing a program: the menu's SINGLE PLAYER ▸ NEW GAME loads
the profile's campaign program (the pack's own when present, else ours), MULTIPLAYER its arena
program. Both of ours are C++ (`campaign_mod`, `baseline_mod` in `server/baseline_mod.hpp`).

### Co-op and its companions

A campaign in coop is the campaign host (`games/q1/server/campaign.hpp`) with more than one player and
`coop 1`: every player starts at the map's coop starts, is carried from map to map in his own
spawn parms, takes keys the others still find, and comes back on a coop start with what he
entered the map with when he dies, the map going on, on a coop start no one stands on. Teammates are spared:
one player's blows never harm another unless `sv_friendlyfire 1`, and a spared teammate's blow
does not push him either unless `sv_friendlyfire_push 1` (then a rocket at a friend boosts him without
harm); his own blast still harms himself. Monsters choose among the players. On the start map the
episodes open one at a time, alone or in coop: the first always, each next once the one before
is done, and a done one shuts (`sv_episodes_done`, a rune's bit each, recorded by the campaign
host when an episode is left with its rune and archived by the window from game to game; the
host keeps the bars of an episode not yet open shut, `games/q1/server/campaign_episodes.hpp`).

A COMPANION (`shooterbots/companion.hpp`) is a fighter that plays beside the player rather than for
him, an enabler: it keeps at his shoulder, steps out of his way, kills only what has come for him
or itself (a monster asleep on its spot is left for him to find), holds its fire while he stands
in the line, presses the button he stops by, catches up when left behind (past 440 units), and
never lets a blast off near a player: grenades and rockets only for a foe more than 260 units from
everyone, itself among them, another weapon taken up otherwise. The exit is HIS: the nodes in an
exit's box are closed to the companion's routes and goals and any step into it is turned back, and
when he has stood a moment within 640 units of an exit it goes to stand beside it, faces him and
jumps now and then to show him the way out. While he stands still it fidgets as a person does
(`bot/brain/idle.hpp`: spins, looks at an item in sight, glances at him, hops round him,
jumps, sways), stopping a human moment after he moves on. It reads
only what its client is sent, like every bot here, and its personality's traits set its moves and
its patience.

THE WAY THROUGH (`shooterbots/way_through.hpp`) is what a leader bot plays a campaign map by, as a
person does the first time through, off nothing but the map's own entities and his nav graph
(`shooterbots/map_nav.hpp`): the exit when a route leads there past every shut door that only something
else opens; else the nearest button, key or trigger that opens such a door whose opening reaches
places he has not seen; else the nearest place he has not been; and when nothing at all is left
where he stands (a pool let him out on a ledge whose doors open from the other side) he swims
back. A bridge a button slides out (a door that starts open and is a plate) is shut to him until
it is out. He fights what he meets on the way, passing the monsters no weapon he holds keeps down.
`se-coop-episode` plays our campaign in coop on the player's own pack from `e1m1` with a companion
beside him, map after map, and draws each map with the tracks, the exits and where monsters fell.

In the window, `sv_coop 1` makes the campaign a coop game (`client/listen/coop_mode.hpp`): set in a cfg
or on the command line the game starts as one on the start map, set in the console one starts at
once, with `sv_coop_bots` companions (1 by default, at most seven: eight players); `skill` is the
monsters' for everyone. `coopgame [bots] [novice|average|expert] [map]` starts one by hand, and
`addbot` and `removebot` change the party during it; the companions are standalone bots that join
through the coop door (`sebot --coop=escort`, `docs/sebot.md` § Co-op). `addbot` in a
single-player game starts a companion too, at any time: the game turns cooperative there and then
(`games/q1/server/campaign.hpp`'s `campaign_set_coop`: a death respawns at a coop start instead of
restarting the map, and a weapon stays for the others: `coop_pickup_weapons`) and turns back to single player when the last
companion leaves; the game saves again once it has gone. With `sv_port`
set, others join the coop game over the classic protocol as they would a server
(`games/q1/net/qw_coop.hpp`): the window's player is the endpoint's local seat, a
client who joins enters the campaign and is carried from map to map with his parms as the player
is (every client signs on again on each next map), and the ninth player is refused as the server
being full.

### Adding a classic game: the checklist

Every classic game is carried in by these steps, in this order. No earlier game is the template:
each step names the best example of its area (`docs/porting-games.md` § One shape for every game),
and the new game's file is a file of its own in its module beside that example's. Every step lands
with its test and its lab. The game's source is read directly for code in the GPL directories of
its own tier, and through the clean room for anything bound for the engine (§ Licensing and the
clean room). The `port-game` skill walks these steps and routes each to the skill that owns it.
[`docs/porting/hooks.md`](porting/hooks.md) names every hook the steps fill, one by one, and
[`docs/porting/features.md`](porting/features.md) every feature the games share: read both before
step 0, and end on step 18.

0. **The ledger and the module.** The game's ledger, in four halves (client, client game and
   menus, rules, server), before its first line of code (`port-from-ledger` skill;
   `porting/shooters-edge/q3-ledger-*.md`). Then its folder `games/shooters_edge/games/<id>/` with its
   `LICENSE.md` and `defs/`, its id among the modules the build knows
   (`games/shooters_edge/CMakeLists.txt`, `SE_GAMES`), and a one-game build target beside
   `make quake3` (`Makefile`'s `ONE_GAMES`). A game on a technology already ported links its
   generation's kit (`kits/gen3` for one on Quake III Arena's; the `gen3` skill) and never that
   technology's first game; a game that brings a new engine starts its kit beside its module
   (`docs/porting-games.md` § The module structure, first steps).
1. **The content row** (`games/shooters_edge/classic/content/profile.hpp`'s `Profile`): the base folder, the
   multiplayer folder, the pack names, the asset kinds (folders and extensions), the palette in
   the form the game keeps it, its picture wad or none, the start map, the file only the full game
   has, and the material words its texture names use. The packs are named by SHA-256 in the
   known releases. Nothing in the shell may branch on the row's id; a difference is a field.
2. **The install found and its load order** (`client/content/game_folder.hpp`, `client/content/install_search.hpp`,
   `client/content/load_order.hpp`): the folder checked against the row, the game told apart from the
   other rows, its files ranked as its own client ranks them (packs over loose files or under,
   a root archive), its startup configs in its order, and its `default.cfg` from its packs.
3. **The readers** under the adapter: the map family into `kits/bsp`'s one view, the model
   and sprite families into `kits/morph`'s one form, the picture formats into `ge::ui::Image`.
   A damaged file is refused with what is wrong.
4. **The adapter** (`client/module/game_adapter.hpp`; the game's own file as `games/q3/client/q3_adapter.cpp`,
   the shared helpers in `client/module/adapter_parts.hpp`): every call in the table above. The window,
   the console, the menus and the labs ask through it alone.
5. **Its move and physics** in `defs/`, its own copy named by its settings
   (`games/q1/defs/q1_move`, `q1_physics`; `docs/porting-games.md` § Own, do not borrow), held by a
   golden over recorded steps.
6. **The window plays a map**: the map drawn with its light at quality 0 pixel-matched to the
   original, the modern look at 1 to 10, `vid_ref` (`docs/porting/picture.md` § The quality
   setting); its sky, liquids and fog; above quality 0 the light of its own lamps, and lamps hung
   where it shows none (§ The rooms' light and their lamps there). Labs as `se-q3-world` and the game's `se-original`
   comparison.
7. **Models and their animation** (`client/world/world_models.cpp`, `client/figures/model_lerp.hpp`): items
   turn, players and monsters pose, the held weapons fire; its dead fall limp once they are done
   acting; blows and landings told to the view ([models](porting/models.md),
   [features](porting/features.md) § Seeing). Its row of stage hooks, so `se-stage` pictures any of
   it. Labs as `se-q2-models` and `se-q2-weapon-fx`.
8. **Its settings** in its module (`games/q3/client/q3_cvars`, `q3_net_cvars`): every name that meets a
   lower layer declared `same` or `own` (`docs/porting-games.md` § One name, one meaning). The
   `competition` ruleset comes with no code; its menu row and its server's `sv_ruleset` are
   wired (`docs/porting/settings.md` § Rulesets).
9. **Its HUD, menus, pictures and sounds**: the status bar and scoreboard in `hud/`
   (`games/q3/hud/q3_hud`), its pages and look in `menu/` through the `OwnLook` seam
   (`games/q3/menu/q3_look`), the console font and background, its sounds by name. The engine's
   baseline is wired, never built again: settings rows bound to the console
   (`engine/ui/menu_settings.hpp`), the config and controls pages (`menu_config_pages.hpp`,
   `menu_controls.hpp`), the screenshots and recordings pages (`engine/capture/gallery_page.hpp`,
   `engine/replay/recordings_page.hpp`), the server browser (`engine/serverlist/server_browser.hpp`), the
   scoreboard model and keys overlay (`engine/hud/scoreboard.hpp`, `keys_overlay.hpp`), the letter
   kit (`engine/ui/letter_kit.hpp`); the `layering` skill's § The baseline. And its place on the hub:
   its look (`hub/looks.hpp`) and its own scoreboard's code run on a server's record
   (`GameAdapter::hub_board`; [online](porting/online.md) step 5), so write the board over plain data
   from the start. Labs as `se-q3-hud` and `se-q3-menu`.
10. **Classic enhance on it**: every stage of `games/shooters_edge/enhance` run on the row,
   each stage's count checked against the packs (a stage that reports zero is a gap, not a pass:
   Quake II's textures were outside its maps, its models all shared one file name, its palette
   was a picture), what only it draws in the shared effect loop in its row of that loop's table
   (`games/q2/client/q2_world_fx`, its looks as data in `q2_enhance_fx`).
   Then the window draws every stage's output under the same classic-enhance switches.
11. **Its rules** in its `server/` (`games/q3/server/q3_rules.hpp`; monsters as tables in `defs/`, as
   `games/q2/defs`), as C++ on the rules runner, never QC of our own; played by bots with a golden
   digest. Labs as `se-q3-fight` and `se-q2-coop`.
12. **Mods hosted**: every kind of module the original loaded (the rules' program; the client's
   HUD and menus where the game had them: `games/q3/client/q3_cgame_host`, `q3_hosted_menus`).
13. **Its bots**: its rows in `bots/`; the bots its original shipped, in `server/` over its
   generation kit's bot library behind the game seam `cr_bots` runs them through (`games/q3/bots`,
   `games/q3/server/q3_bot_*`); and its module for the standalone bots, `bot/<id>/` over its headless
   network client (`docs/sebot.md` § A game's module). Labs as `se-q3-brain` and `sebot-q3-versus`.
14. **Its recordings and its network**: readers and playback in `client/` (`games/q3/client/q3_demo_*`),
   the protocol, conversion and TV in `net/` (`games/q3/net/q3_net_client`, `q3_net_server`,
   `q3_demo_convert`, `q3_tv*`): its demos played, converted (M18w) and sent to TV; our client
   joins its servers and its clients join ours, measured black-box against an unmodified client
   (`se-q3-interop`). Its recordings on DEMOS with their mode, teams and final scores
   (`demo_board`; [demos](porting/demos.md) step 8).
15. **Remix** (§ Classic remix) is no step of its own: from step 5 on, the game plays its own weapons,
   items, effects, HUD and monsters through the calls a borrower uses (`docs/porting-games.md`
   § Remix, one path), each held by a test at home and borrowed. What is left here is the other
   names in the settings: every `cr_` part both ways, by role through `defs/`: its maps,
   weapons, items, figures, physics, announcer and bots offered to the other games and theirs
   to it, shown only when both full games are loaded.
16. **The live map** (M62, `docs/tv.md` § The live map): the overview's drawing is the engine's
   (`engine/overview`: the floors shaded, the liquids a layer, the roofs, a mesh drawn as a
   figure), a map family's floors the bsp plugin's (`kits/bsp/app/overview_floors.hpp`)
   and a model's frame the morph plugin's (`kits/morph/overview_mesh.hpp`). The game brings
   only an adapter: its items and their respawn times, its players' colours, its demo's
   entities. A new map or model family adds its reader's overview call beside the others.
   Its players show without one (`client/demos/demo_players.hpp`, `livemap/pawn.hpp`), and its client
   module's `sample_recording` proves it: `shooters_edge_live_map_games_test` fails for a game
   without one, or whose players do not show ([demos](porting/demos.md) step 7).
17. **Its action replays and autotrack**: its events read off the match's state, when each big
   moment began, what it is worth to see twice and to have the camera on, and a live recording it
   can seek ([demos](porting/demos.md) § Action replays and autotrack). Planned from the first
   recording it reads: each point there is hard to add under a finished scan.
18. **Every shared feature connected**: [`docs/porting/features.md`](porting/features.md) gone down from
   top to bottom, each row connected and looked at in this game, or named a gap in its row file
   with the reason. Features are added there after this list was written, so read the page, not
   your memory of it. A port is not done before this.

## Licensing and the clean room

**Three tiers.** The engine, Fall Line and the genre plugins are under the Mozilla Public License
2.0 (`LICENSE`), so a game on the engine keeps its own licence. The classic-game port is under the
GNU General Public License, version 2 or (at your option) any later version
(`LICENSES/GPL-2.0.txt`): the classic formats and the first-person move (`kits/bsp`, `morph`,
`move`, `rooms`), the shooter kit (`genres/shooter`, `shooterbots`, `classic`, `quakec`,
`enhance`) and this game, `games/shooters_edge`, each with a `LICENSE.md` (README §
License). MPL-2.0 is
GPL-compatible, so Shooter's Edge links the engine and the whole program is GPL; MPL code never
depends on GPL code (`tools/check-plugins.mjs`). The third tier is GPL-3.0-or-later: a game module
whose source is under version 3 (Doom 3's, M66; Return to Castle Wolfenstein's, M77; Wolfenstein:
Enemy Territory's, M78), each in a folder of its own. Each classic game is a
module picked at build time (`SE_GAMES`), and a build goes out under the highest tier it includes
(`BUILD-LICENCE.txt`). Version 2 or later is what the classic games themselves say, checked
against each source's own notice:

| Source | Its licence, as its files state it | Read directly for GPL-2.0-or-later code? |
| --- | --- | --- |
| Quake and QuakeWorld (id Software's release) | GPL v2 "or (at your option) any later version", every file | Yes |
| Quake II (id Software's release) | GPL v2 or any later version, every file | Yes |
| Q2PRO | GPL v2 or any later version | Yes |
| Quake III Arena (id Software's release), ioquake3 | GPL v2 or any later version | Yes |
| CNQ3 | GPL v2 or any later version (on Quake III's code) | Yes |
| fpsclasico | Not checked: no public source found yet. A Quake III fork inherits v2-or-later; check its own additions before reading them | Check first (M65) |
| ezQuake, MVDSV, KTX | GPL v2 or any later version, every file | Yes |
| Frogbot | Released as "GPL" with no version (a forum post); GPL v2 §9 then lets a user pick any version | Yes |
| Doom and Doom II (id's linuxdoom release) | The GPL v2 text in `LICENSE.TXT` with no version in the files (GPL v2 § 9: any version); id's later copy in Doom 3 BFG's `doomclassic/` says v3 or later | Yes: read the linuxdoom release, not the BFG copy |
| Doom 3 (id Software's release) | GPL v3 or any later version, plus id's additional terms (warranty, liability, notices and trademarks, origin, indemnification: all of the kinds GPL v3 § 7 allows) | No: read directly only for Doom 3's own GPL-3.0-or-later module; the clean room for every other destination (below) |
| Return to Castle Wolfenstein, Wolfenstein: Enemy Territory (id Software's releases; M77, M78) | GPL v3 or any later version, plus id's additional terms, as released; checked against the files' own notice when each is listed in the sources' manifest | No: each read directly only for its own GPL-3.0-or-later module; the clean room for every other destination (below) |
| Quake 4 | Only the game code's SDK, under id/Raven's proprietary licence; its engine is Doom 3's | No: the clean room (below) |

Every source but Doom 3 and the two Wolfenstein games says "version 2, or any later version", so the GPL side is
GPL-2.0-or-later, the same terms as the games it plays, and it stays there. Doom 3's code comes in
under v3 with its additional terms in its own module alone when it comes (M66, with its
own `LICENSE.md`), so only a build that includes Doom 3 is GPL-3.0-or-later as a whole (the two Wolfenstein games
the same, each in its own module: `rtcw/`, `et/`); "or later" is
what lets the GPL-2.0-or-later code be part of that build. No GPL-2.0-or-later directory depends
on the GPL-3.0 module (`tools/check-plugins.mjs`), and what Doom 3 shares with other games (its
formats' readers) is written in the GPL-2.0-or-later plugins from public descriptions and
clean-room facts. GPL v2-only code stays out of every tier.

**GPL source is read, for GPL code.** For code that lands in a GPL directory, source under a
GPL-2.0-or-later-compatible licence (the table's "Yes" rows, and permissive code) is read directly: an agent clones it beside this checkout (read-only, the
WRITE ONLY rule), opens it, greps it and runs it to learn how a format, a message or a behaviour
works. What goes in the tree is still our own code: our structure, names, layers and standards,
decided for this engine (AGENTS.md § C++ ONLY, AND NO INHERITED ARCHITECTURE), described in our
own terms, never by where it came from. The notes under `porting/` remain the place for what was
learned and from which file. Code that lands in an MPL directory (the engine, Fall Line, the
genre plugins) never takes GPL code: what it needs from GPL source comes
through the clean room. A piece that needs GPL code is built in a GPL directory instead.

**One licence per session.** A session that reads GPL source writes code only in directories of
that same licence: Quake's GPL-2.0-or-later source for GPL-2.0-or-later code, never MPL code and
never a GPL-3.0 module; Doom 3's GPL-3.0 source for Doom 3's own module and nowhere else. Only this
tree's own GPL-2.0-or-later code, never an original's, may also be read for a GPL-3.0 module. The read
is recorded (`node tools/lift.mjs read`, and the read hook on its own), `make precheck` refuses
code changed elsewhere, and `make gpl-audit` holds every MPL file against the listed GPL sources
(`lift` skill). So a classic game's port reads its source freely inside the shooter's code, and
only a lift up to the engine, or from Doom 3's module down to the shared shooter code, is a
clean-room job on a roadmap row of its own.

**Code carried over keeps its notice.** Where a file copies or closely translates GPL code (a
table of values, a routine kept line for line because its bits must match), the file's header
keeps the origin's copyright line beside ours, and the file says what it changed, as the GPL
requires:

```
// Copyright (C) 1996-1997 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: <one line on what changed>.
```

A file derived from Doom 3's code also names id's additional terms, which ship as
`LICENSES/doom3-additional-terms.txt` beside `LICENSE` with the first such file. The copyright
line names an author, not a design, so it is the one place a file mentions its origin
(AGENTS.md § A CLEAN SLATE).

**Behaviour is still matched by measurement.** Reading source tells how; a lab proves we match.
Where the feel must match (the player's movement, a weapon's timing, what a server sends after an
input), a lab runs an existing server or client as a separate program, never linked and never
committed (fetched and built in the lab's own cache), feeds it scripted inputs and records what
comes out; our code is held to those recordings by a lab with a tolerance (`se-parity`).

**Anything else goes through the clean room.** GPL source for MPL code, GPL-3.0 source for
GPL-2.0-or-later code, and source whose licence no tier can take (Quake 4's SDK, unRAR's source, a
platform's SDK, GPL v2-only code, code with no licence), may not be copied, so it is read only by a READER in a separate session, and the
implementer builds from the reader's facts and black-box measurements alone (the `clean-room`
skill). Copyright protects code, not functionality, file formats or protocols, so a clean
reimplementation of them is ours to license.

**Stores and SDKs.** MPL-2.0 has no conflict with any store or SDK, so Fall Line and any game on
the engine alone may ship anywhere. The limits are Shooter's Edge's, as a GPL program:

- **Apple's App Store (iOS, iPadOS, Mac App Store)**: Apple's terms add usage rules the GPL
  forbids, and the FSF holds that GPL code cannot ship there. Shooter's Edge cannot, once it holds
  code carried over from id's or another's GPL code.
- **Steamworks**: the SDK is proprietary and cannot be linked into a GPL program. Shooter's Edge's
  Steam backend runs as its own process the game talks to; an MPL game links it directly.
- **Discord**: the engine speaks Discord's local IPC itself (`engine/services/discord.cpp`); no
  SDK is linked, so nothing conflicts for any game.
- **Consoles**: closed SDKs and stores: the App Store's case for Shooter's Edge, none for MPL games.

**The dependencies.** Every library the build fetches is compatible with both licences except one:

| Library | Licence | With both licences |
| --- | --- | --- |
| Dawn and Tint | BSD-3-Clause | Yes |
| SDL3 | zlib | Yes |
| cgltf, stb, ngtcp2, picotls | MIT (stb: MIT or public domain) | Yes |
| zstd | BSD-3-Clause (dual with GPL-2.0) | Yes |
| LZMA SDK, bzip2 | public domain; bzip2's BSD-style licence | Yes |
| Opus, libaom | BSD-3-Clause; BSD-2-Clause with the AOM patent licence | Yes |
| Mbed TLS | Apache-2.0 or GPL-2.0-or-later | Yes (taken under GPL-2.0-or-later on the GPL side) |
| Monocypher | CC0 or BSD-2-Clause | Yes |
| fdlibm (by V8), Arm optimized-routines' pow | Sun's notice and BSD-3-Clause; MIT | Yes |
| Barlow Condensed (the UI font) | SIL Open Font License 1.1 | Yes, as bundled data |
| libarchive's RAR readers (`engine/vfs/rar.cpp`, `cmake/Archives.cmake`) | BSD-2-Clause (its PPMd model public domain, its BLAKE2 CC0) | Yes. They replaced unRAR, whose licence (no rebuilding a RAR compressor from it) the GPL cannot take (M69) |

**Mods.** A mod a player loads keeps its own licence, GPL included: the VM executes its bytecode as
data, which makes neither work a derivative of the other. The game never bundles a GPL mod.

**Content.** Quake's own data is not redistributable. The game never ships or
fetches it; a player points the game at their own copy. Tests and labs run on
free content (§ Content and test data).

## Content and test data

- **Free game data**: a BSD-3-Clause replacement for Quake's data (maps, models,
  textures, sounds; named in `porting/shooters-edge/survey.md`), fetched at a pinned release into the labs' cache and
  checked by hash, never committed. Its maps and models are the labs' reference scenes.
- **No QC of our own**: the games' rules are C++. The VM's unit tests run bytecode written by a tiny
  assembler, so each opcode is pinned without a compiler between; `ge qc build` compiles a mod's own sources.
- **Fixtures of our own**: the tests write their own tiny archives, maps (a box, two rooms and a
  door, a ramp, water) and models with writers in the test support code, so a unit test needs
  no download.
- **The built-in arena's sounds and weapons**: `games/shooters_edge/content/` holds the free sounds the arena's mod is heard by (`sounds.tsv`, mapped from the classic sound names by `classic.assetmap`) and the eight held weapons built in Blender (`models.tsv`, `models/view/`), credited in `CREDITS.md` (the `free-assets` skill). They exist for the headless tests and labs only: Shooter's Edge ships no stand-in for a classic game's models, and a classic game always plays its own content.
- **A player's own data**: the client reads the base game directory and any mod from a directory the player
  chooses; nothing in a test depends on it.

## Where the code goes

Decided with the `plugins` skill's questions; dependencies run game → plugin → engine.

| Home | What | Why there |
| --- | --- | --- |
| `engine/vfs` (new) | The virtual file system: archives (a directory, a pack, a zip), search paths in order, file lookup without allocation on the hot path, reading a file whole or as a stream | Any game with mods or downloadable content wants it; Fall Line's assets could live in one |
| `engine/core/inflate` (moved from `engine/lab`) | Deflate decoding for zip archives | The labs' inflater becomes shipped code; it gets a golden and a fuzz pass |
| `engine/audio` | Sampled voices beside the synth's: PCM buffers at their own rates, resampled to 48 kHz, looped, attenuated by distance and panned by the listener; a channel limit with stealing | Any game with recorded sounds; the synth stays the only voice Fall Line uses |
| `engine/platform` | Relative (captured) mouse with raw deltas, every key and mouse button named, the wheel, text input for a console, gamepad | Any first-person game; text input any game with a console |
| `engine/console` (new) | Cvars (typed, flags: archived, server info, user info, cheat, latched), commands, aliases with arguments, binds in modes, `exec` of scripts, the command buffer and `wait`, `$cvar` expansion, conditionals and arithmetic, triggers, `cfg_save`, completion (§ Configs) | A console is generic: Fall Line's developer page can use it, and a mod's config needs it |
| `engine/ui` | Bitmap fonts from a sheet, 2D pictures from palette images, the scaled HUD, a drop-down console's text view | The 2D layer M10 builds, given the pieces a classic HUD draws |
| `engine/render` | A static-geometry pass with lightmap atlases and animated light styles, vertex-animated (morph) meshes with frame interpolation, sprites, a palette-and-colour-map look as a post option, dynamic point lights, scrolling and warped materials, sky layers and boxes, portal-free PVS culling as a visibility input to the existing instance culling | Each is a mechanism; the BSP specifics that feed it are the `bsp` plugin's |
| `engine/net` | The replication layer (M17f) used by the native protocol; a channel on the classic protocol needs only the sockets, the simulated network and the capture | The native protocol is the engine's own; the compatible one is the game's |
| `engine/play` | The play contract grown for a first-person game: an angle axis kind on the protocol's grid, a step whose length the input sets (a usercmd's milliseconds), several players a run | Any first-person game an agent plays through `ge` |
| `kits/bsp` (new) | The brush world: BSP29 and BSP2 loading, the PVS and PHS, clip hulls and the trace through them, brush models, the entity lump's parser, the lightmap and texture data with animation sequences; `app/`: feeding the world pass | Any game on this map format (single-player, multiplayer, a mod's own game) |
| `genres/shooter` (new) | The classic protocol family's wire, net channel and info strings, which both classic games' protocols share (`protocol/`, M60a); the first-person shooter's movement model (ground and air acceleration, friction, stepping, ducking, water, jumping, the strafe and bunny-hop behaviour players rely on), the classic game loop (the server's frame on the run clock, entities by movetype, thinking, pushers, touches, the area tree, a player's packet and commands) behind a game-program seam any program plugs into, the client's commands and prediction, hitscan and projectile helpers over a trace callback, the view's bob and roll, the bot's aim and movement hands on M16 | Any FPS on the engine, whatever its map format |
| `kits/quakec` (built, M18c, M18d) | The QC VM: the progs loader and checker, the interpreter, entity and global memory, strings, the builtin table a game fills, errors with a QC stack trace, the profiler, the extension registry, the tests' assembler and the `qc` tool `ge qc` hands off to; the QC compiler (M18d) | Any game that runs QC bytecode (a single-player game, a multiplayer one, a mod's standalone game) |
| `games/shooters_edge/` | The rules of a match as a game program on the loop's seam (`sim/`: the native program, the test arena and the scripted match, M18o2; the adapter that lets a loaded progs drive the seam, `qc_program.hpp`, M18c), the server (`server/`: the mod server, M18p: the builtins by number, the extensions, the hooks, the clients, the test mod and a match with bots; the dedicated server, M18f), the client (prediction, interpolation, the HUD, menus, the console's commands), the protocol (native and compatible), demos, its labs, its play contract, the dedicated server executable | What makes Shooter's Edge Shooter's Edge |

**The one exception to C++ only.** QC is executed, never written into the engine: the VM
runs existing mods' bytecode for compatibility, and the engine, the plugins and the game stay
C++. The tree holds no QC game code of its own.

## What the engine has, and what it lacks

| Need | The engine today | Gap, and the row that closes it |
| --- | --- | --- |
| Fixed-step simulation, deterministic | `loop/run_clock` at 120 Hz; `core/libm`; goldens; labs as determinism tests | The server's frame runs on the run clock at its own rate (77 Hz, the classic tick); each player's move runs on its usercmd's milliseconds, as the protocol defines it. QC floats are 32-bit and its math builtins call `core/libm`, so a server replays to the bit from its input log (M18c, M18f) |
| Files and archives | Embedded blobs; the labs' inflater | `engine/vfs`, inflate shipped (M18a) |
| A map format with visibility and collision | A heightfield world (`games/fall_line/kits/mountain`) | `kits/bsp` (reading: M32b; clip hulls, PHS: M18b), `genres/shooter/bsp_world.hpp` (the hulls as the server's brush models) |
| Scripting for mods | `kits/quakec` (M18c), the stated exception: the VM runs assembled bytecode to the bit and drives the loop's seam through `games/shooters_edge/sim/qc_program.hpp` (`qc` lab) | The builtin catalogue, the map's entity text and the allocate rules (M18p); the compiler (M18d) |
| Player movement and weapons | `kits/move` (M28): the mover for any genre, the classic arena row among its presets, strafe jumping charted (`docs/movement.md`); `genres/shooter` (M18o1): the classic player move in floats over clip hulls, held to its recordings on every scenario (`pmove` lab); (M18e) the engine's mover and swimmer on the classic numbers (`row.hpp`) over a brush world's hulls (`hull_world.hpp`, its water, slime and lava laid as `engine/water` volumes), held to the same recordings within their own tolerance on 28 of the 35 scenarios (`pmove` lab, `docs/movement.md` § The classic row) | The weapons: `genres/shooter` (M18e) |
| A server with many clients | `engine/net` links, channels, sessions, NAT, the simulated network, captures; `genres/shooter` (M18o2): the classic loop (the server's frame on the run clock, entities by movetype, thinking, pushers, touches, the area tree, a player's packet and commands) behind a game-program seam, and `games/shooters_edge/sim`'s native program playing a scripted match that replays to the bit (`se-loop` lab) | The bytecode program on that seam (M18p); the server's clients and bots (M18f); the compatible protocol (M18g); the native one on M17f's replication (M18h) |
| Client prediction and interpolation | Planned in M17f; `genres/shooter` (M18o2): the client's commands (rate, lengths, key shares, the protocol's grids) and its prediction from the protocol's quantized state, with error smoothing and other players run forward | M17f lands the generic layer; the game's interpolation of other entities and its client over `genres/shooter` (M18h) |
| Demos | The input log (`play/inputs`), recordings (`ge record`) | Client demos and MVD read and written, seek by snapshot (M18h) |
| Rendering | Dawn, the pass table, instances with Hi-Z culling, shadows, TAA-U, bloom, post, skinning; lavapipe in the container | The static-geometry pass with lightmaps and light styles, morph meshes, sprites, sky layers, warps, the classic look, dynamic lights, PVS culling (M18i) |
| Sound | The synth, the meter, WAV writing | Sampled voices, spatial sound, ambient sounds by leaf (M18j) |
| Input | Keyboard, pointer, focus | Captured mouse with raw deltas, every key, the wheel, binds, text input (M18k) |
| 2D and text | Planned in M10 | Bitmap fonts, palette pictures, the console's view, the HUD and menus (M18k, after M10) |
| A console and settings | Fall Line's settings | `engine/console` (M18k) |
| Bots | `engine/ai`: decision records, hands, paths, sight | A deathmatch bot as a client of the server that plays through the simulation like a player: navigation over the brush world (a graph generated from the map on `ai/path`), aim hands, item timing, its decisions traced (M18r; § Playing together) |
| Hosting and the lobby | `engine/net/session` (M17d), NAT traversal and the rendezvous (M17e, M17j) | HOST and the lobby in the game's menus, a listen or dedicated server started from inside the game, the server browser (M18q; § Playing together) |
| Labs | Sim, scenario, picture, drive and bench labs; digests; `ge lab diff`, `ge graph` | Each row's labs (§ Labs) |

## The network

The two protocols the owner chose: both.

**The compatible protocol** (`games/shooters_edge/games/q1/net/qw_*`) speaks the classic protocol,
version 28, and the extensions today's servers and clients negotiate, over `engine/net`'s UDP sockets,
simulated network and pcap capture (but not its packet format, channels or handshake, which are
the engine's own):

- The connectionless messages: status queries (what a server browser asks), the challenge, the
  connect with its user info, and the heartbeats a server may send to public master servers
  (off unless the server's owner configures a master).
- The net channel: sequence and acknowledgement with the reliable bit, the client's port number
  for NAT rebinding, the reliable message resent until acknowledged.
- Server to client: the reliable messages (print, sound, the stats, the serverdata, the model
  and sound lists, spawning static entities, lightstyles, the intermission), and every frame the
  player states and the entities as deltas against the last frame the client acknowledged.
- Client to server: the last three usercmds in every packet (angles, the movement axes,
  buttons, impulse, milliseconds), each delta coded against the one before, so a lost packet
  costs no input; string commands on the reliable stream.
- The extensions in a first tier: float coordinates (maps bigger than the 16-bit range),
  transparency, more than 64 visible entities, the larger model and sound lists, and the MVD
  stream's own extension flags. The negotiation (the extension bits in the challenge and the
  connect) is a table, so the next extension is a row.
- Downloads of maps, models, sounds and player skins a client lacks, from the server, in chunks.
- Player skins: each player's user info carries a `skin` name beside the top and bottom
  colours, and the server passes it on to every client with the player's other user info.
  A client draws a player with `skins/<name>.png` from the game directory when there is one (a
  high-resolution skin on the classic skin's layout, its colour rows found by scaling the classic
  marks), else `skins/<name>.pcx` (an 8-bit picture in the palette, the size of the player model's
  skin), recoloured by the top and bottom colours like the base skin. A missing or damaged file
  falls back to the base skin, and the client
  asks the server for a missing skin when downloads are allowed.

**Built so far (M18g, the server half; `docs/goals/M18g.md`)**: the codec, the net channel, the
server endpoint over `QcServer`, lag compensation for hitscan, a scripted client and a measured
session (`qw_trial`):

- **The codec.**
  - The quantization and the CRC are held bit-exact by vectors.
  - The move checksum uses the protocol's key table, kept as a wire constant for interop
    (`qw_checksum_table.cpp`). Every move is verified by default.
  - Every svc and clc message is a table row or a hand-written form, decoded and described for
    the tests and the lab.
- **The first tier.** The extension bits in the challenge are answered either in the connect or
  through `pext`. A base-protocol client gets every base form.
- **The mod's raw bytes.** What a mod writes with the Write builtins reaches a client only when
  it reads as whole messages. A malformed message would cost that client the rest of its packet,
  so it is dropped and counted instead.
- **Downloads.** Skins (and any served file) download during the signon. Under the chunked
  extension they go in 1024-byte chunks: the first inside the packet, the rest out of band.
  Otherwise they use the classic block a `nextdl`.
- **The rewind.** `traceline` and `tracebox` call `QcServer::lag_rewind` around the trace when
  the shooter is a client and `antilag` is on. The other players move to where the shooter saw
  them, then are restored (`games/shooters_edge/server/lag_trace.hpp`). With `sv_antilag_cover` one
  who has reached cover from the gun since is spared, and the line is traced again.

`se-net` runs the session under every preset. `se-interop` is a stub until the dedicated
server's classic flag and existing programs are at hand.

**Quake II's protocol** (`games/shooters_edge/games/q2/net/q2_*`, protocol 34, M18v9) is spoken the
same way, beside the classic one and sharing its net channel:

- **Out of band**: the challenge (one number per address), the connect with the protocol, qport,
  challenge and user info, `info`, `status` and `ping`. A refusal is a print a player reads.
- **The signon** runs by the client's own string commands: `new` gets the server data and a
  stuffed `cmd configstrings`, each answer adds about 700 bytes and the next prompt, then the
  baselines the same way, then `precache`, answered with `begin`. Every prompt carries the
  level's count, and a wrong count starts the signon again.
- **What a client reads** is Quake II's own recording format: each packet's payload is one
  block, read by the recording's reader (`games/q2/client/q2_demo_dm2.cpp`), so a client records as it
  plays and its state is the demo player's.
- **Moves** carry the newest frame the client read whole, which the server deltas the next frame
  from, and three commands each delta coded against the one before. The move's checksum uses
  Quake II's own key table, a wire constant MEASURED for interop
  (`q2_checksum_table.cpp`): a live server names the byte it expected for a move it refuses,
  so one minute of moves solved all 960 non-zero bytes, one candidate each.
- **Our server** (`q2_net_server.hpp`) serves Quake II's rules through the wire the
  recordings use (`games/q2/server/q2_wire.hpp`): the prints, centred prints, stuffed lines and changed
  configstrings reliably, the frame and its sounds unreliably, whole when the client lost the frame
  it would delta from.

`se-q2-net` runs our client on our server (simulated) or on a live one (`--server=`).
Measured on a live server of Quake II: our client got through the signon and played, every move
was taken, and it walked; that server ran about three frames a second in the container, with or
without our client, so its frame rate there is the server's own.

**The native protocol** is the engine's own (`docs/networking.md`), used between our client and
our server when both ends are ours: the M17 handshake and AEAD (M17i), the snapshot ring and
deltas with interest (M17f), prediction of the local player and of projectiles, lag
compensation by rewind, voice (M17h), the session layer's lobby and chat (M17d), and NAT
traversal (M17e). Gameplay is identical under both: the server's frame and QC do not know
which protocol a client speaks, and one server serves both kinds of client at once.

**The native link (M18x, slice 1).** The classic stream is carried inside the engine's node
(`engine/net/tunnel.hpp`): the node's handshake and channel wrap the same datagrams, and the
datagrams that are not the node's are handed to the classic endpoint as they came, so one port
serves both kinds of client. Our window asks `getchallenge native`, on QuakeWorld's server and on Quake II's alike; a
server's `sv_protocol` picks
what it speaks: `hybrid` (the default) adds the `native` word to its challenge, the window connects
its node and asks again through it, and a classic client joins beside it on the same port;
`classic` offers no node, so every client joins classically (`cl_native 0` always does); `native`
refuses any client that did not come through the node, in a game's words. A server with accounts seals its
node with the host key its master gives it, and our window joins it with a connect token the
player's account buys (secure joins, `docs/goals/M18x.md` slice 2); a player with no account there
joins classically. The native protocol has a
version of its own (`kNativeVersion`, `net/native.hpp`), raised on every change with no promise to older builds until
there are players to keep: our client asks with its version, and a server of another one offers no
node, telling the player in words which side is behind (joined classically in `hybrid`, refused in
`native`). Snapshots,
secure joins, NAT traversal and the replicated moves come in the later slices (`docs/goals/M18x.md`):
on QuakeWorld's server the window's entities come on the node's snapshots and its moves go up as
the node's inputs, run as they arrive, the server stamping each datagram with the newest move run.

**Held by labs on the simulated network**: a compatible client and our server, our client and
a compatible server, under every condition preset; and, in `se-interop`, our client against an
existing server program and an existing client against ours, run as black boxes on loopback
(§ Licensing and the clean room, step 3).

## The picture

Built on the existing frame (`docs/rendering.md`), measured in the container on lavapipe like
every pass, and judged by captioned screenshots:

- **The world** (`kits/bsp/app/bsp_draw.hpp`): one static vertex buffer for the map's
  faces, sorted by kind and drawn a kind a call. **The cull** (`bsp_cull.hpp`, `r_cull`): the
  potentially visible set of the eye's leaf on the CPU (a brush model's faces always in it), then
  on the GPU each face's box against the frustum, compacted in the faces' own order by a scan so a
  frame's pixels never hang on thread order, and drawn with indirect calls. `se-world` holds it
  to the same pixels as drawing everything. **Light styles**: every style a face stores is a
  layer of the lightmap atlas, and the 64 styles' levels are a uniform the frame fills from their
  letter patterns ('a' dark, 'm' as baked, ten letters a second; `set_light_style`), so animated
  light costs no re-upload. Coloured light from a `.lit` file when the game's files hold one
  (`maps/<name>.lit` beside the map, else `lits/<name>.lit`; `client/content/files.hpp`'s `map_lit`), over
  the grey light the map carries; one made for another build of the map is refused and the map keeps
  its own.
- **Materials**: animated texture sequences ("+0" .. "+9", five frames a second, each texture
  starting at its own frame), warped liquids, the two-layer scrolling sky or the map's own sky
  box (the worldspawn's `sky` names six pictures under `env/` or `gfx/env/`, `rt bk lf ft up dn`,
  as .tga, .png, .jpg or .pcx; `client/content/files.hpp`'s `sky_box_files`, `bsp/app/sky_box.hpp`)
  drawn at infinity on the sky faces, all six or none (`r_skyname` names one for every map),
  fullbright palette colours as emissive.
- **The map's own fog** (`bsp/map_fog.hpp`, M18i13): the worldspawn's `fog` (`_fog`, `airfog`:
  density, red, green, blue, then alpha and bias; fewer numbers fill the rest) and `skyfog`; the
  `fog` command takes the same words and holds until the next map (with none, it says what it
  is); `r_skyfog` is the sky's share where the map does not set one (0.5). Drawn in both looks as
  the engine's flat fog (`render/view.hpp`'s `FlatFog`, read through `frame.wgsl`'s `local_fog`
  by every material): a surface z units out is alpha x (1 - e^-(t^2)) fog, t = max(density / 64 x
  z - bias, 0), by its distance from the eye (not its depth along the view, so turning on the
  spot changes nothing); the sky takes its fixed share; a glow added over the scene fades to
  black. **In the modern look it is the living fog** (M138, `docs/rendering.md` § The living fog;
  `client/world/world_draw_fog.hpp`): the light in it is the sky's, the lamps' and the rockets' where it
  lies, leaning to the hue of the map's colour (`client/world/world_living.hpp`'s `fog_tint`). The map's
  air is worked out beside the frames from its living light, and the light comes into the fog over
  0.6 s; a map lit by its painted light alone, and the classic picture, keep the one colour. No
  setting brings that colour back. **`r_fog_density`** (1: the level's own, 0 clears the air, 2
  shows it at half the distance, up to 4) is the player's, in the modern look alone; a map with no
  fog has none at any density.
- **See-through liquids** (M18i14): `r_wateralpha` (1: solid; slime, lava and a
  teleporter's face follow it), or the map's own `wateralpha` and kin; a player who sets
  `r_water_clear` 0 has every liquid solid (2: all but those the map paints see-through), the
  water still with its waves and what it mirrors; `r_water_under` 0 closes the surface to a
  swimmer in the modern look (its waves and light, no window onto the room above), as every
  competition ruleset has it, and a solid water is closed to him whatever it says; a server
  that sets `watervis` 0 keeps every liquid solid, the window's own match or a server joined with
  `connect` alike, and a demo played back never is (`app/look.hpp`'s `liquid_alphas`,
  `watervis_allowed`). Our server tells clients with `sv_watervis 1`. The world
  pass draws a see-through kind after the world, blended over it, testing the depth without
  writing it, and at 0 not at all (`bsp/app/bsp_draw.hpp`'s "bsp.liquids"); the window draws
  that pass after the models and the flames (`encode_bsp_over`), which would otherwise be drawn
  over a see-through face from behind it (the `se-see-through` lab). While one is
  see-through the cull leaves the map's potentially visible set out (the frustum and the depth
  pyramid still cull), since few maps were built to be seen through their water and the rooms
  under it would be missing. Where the modern look draws its own water, lava and slime, those
  passes stay as they are.
- **Player skins** (M18i15): each player wears the picture their `skin` names,
  `skins/<name>.tga`, `.png` or `.pcx`, the first that reads. A .pcx is the palette's: its shirt and
  pants rows take the player's colours and its glowing rows light themselves, as the figure's own
  skin does, its top-left 296x194 stretched over the figure (a picture over 320x200 is refused). A
  .tga or .png is drawn as painted (halved past 1024 a side). The skins are read with the map's
  models' names (`client/world/world_models.cpp`'s `read_player_skins`) and read the first time a player
  wears one into one of the morph pass's 32 slots (`worn_slot`); a skin that turns up later shows
  at the next map. `baseskin` (base) is worn by a
  player who names none or one not there, else the figure's own; `allskins <name>` puts one on
  everyone; `noskins 1` draws every player in the figure's own skin, in their colours; your own
  `skin` goes to the server with your colours. A name with `..` or a leading dot is refused, its
  extension dropped, cut to 15 characters (`app/classic_models.hpp`'s `skin_key`, `choose_skin`).
  Colours 8 to 13 read their palette rows backwards, since those rows are stored bright to dark.
- **Skins and colours by side** (M18i17): `teamskin` and `enemyskin` put one skin on every
  teammate or every enemy, and `teamcolor` and `enemycolor` (`off`, one colour, or shirt and pants,
  0 to 13) their colours. A teammate shares your team while `teamplay` is on; everyone else is an
  enemy. `allskins` still wins over both. They apply to Quake's players, live and in
  demos (`app/classic_models.hpp`'s `side_of`, `forced_skin`, `forced_colours`).
- **Player figures in Quake** (M18i18): a player's `model` names a folder
  `players/<model>/` with a `tris.md2` (drawn as painted, so Quake II's figures can be
  copied in as they are) or a `tris.mdl` (its own skins in the player's colours). Its skin is the
  folder's picture of the player's skin name, else the folder's first. The server still animates
  the game's own figure; each frame is drawn as the named figure's frame of the same kind, matched
  by the frames' names (`classic/figure_frames.hpp`). A folder you lack, or `noskins 1`, draws the
  game's own figure. Your own `model` goes to the server beside your skin. A figure copied in with
  its folder's `weapon.md2` holds that weapon, drawn on the same frame (M18i21).
- **Skins and figures from the server** (M18i19): joining a server, a client asks for the
  pictures and figures the players wear that it lacks before it begins: `skins/<skin>.pcx`, and for
  a `model`, `players/<model>/tris.md2` (`tris.mdl` only when the server has no `.md2`) and the
  folder's `<skin>.pcx`. Each is kept in the game folder it came for, so the next visit needs no
  download, and the level is drawn again once it lands. `noskins 1` fetches nothing. The server
  serves those files out of its own game folder when downloads are on, read when first asked and
  kept (`ServerConfig::read_file`), and answers `listskins` (the console's `serverskins`) with the
  skins and figures it offers (`games/q1/net/qw_looks.hpp`).
- **A map's extras from the server** (M18i20): after the looks, the same client asks for the
  map's coloured light (`lits/<map>.lit`) only while `r_loadlit` is 1 and it has no `.lit` of the
  map, and its place names (`locs/<map>.loc`) only while `tp_loadlocs` is 1 and it has none. Both
  are kept in the game folder; the light shows when the level is drawn again, and the place names
  are read again. A server offers them with its maps (`allow_maps`), a light asked for in `lits/`
  from beside the map too. `r_loadlit 0` draws every map in its own grey light.
- **Player figures in Quake II** (M18i16): a player's `skin` there is "<model>/<skin>",
  the figure a folder `players/<model>/` with its `tris.md2`, its skins as pictures beside it, and
  the weapons it carries (the files the server names with a '#', drawn in place of its weapon). Each
  folder with a figure is read with the map's models (at most 8, while the atlas holds them); a
  folder not there is the default figure's (male), a skin missing from the folder is the default
  figure's of that name (the figure turning to it), else the folder's grunt; `noskins 1` draws
  everyone as the default figure in grunt (`app/classic_models.hpp`'s `choose_look`).
- **Models and sprites**: MDL frames as morph targets in one buffer, interpolated on the GPU;
  the player's colours remapped in the shader; sprites as instanced quads by orientation type.
- **Effects from the game's files** (`client/effects/world_fx.hpp`, M18l): a file `particles/<any>.fx`
  in the game's files (a mod's over its base game's) defines effects as text
  (`engine/particles/effect.hpp`, lengths in map units); one named `explosion`, `gunshot`, `spike`,
  `blood`, `teleport`, `lava`, `rocket_trail` or `grenade_trail` is thrown in place of the classic
  effect of that name (its light as strong as a classic light that far reaching). A file that
  does not read is named on the console with its line and the fix. The `se-timedemo` lab's
  `--particles=sample` plays the match with a mod's own blast and rocket trail.
- **Effects, classic** (`games/shooters_edge/app/effects.hpp`): the classic client's effects in
  its own numbers, drawn as unlit specks of the pack's own palette colours (the engine's shining
  particles, read from `gfx/palette.lmp`) that run along the palette's ramps as they age: an
  explosion's 1024 specks off a 32-unit box at up to 256 units a second (half speeding out on the
  bright ramp, half slowing on the second), a rocket's speck every 3 units on the fire ramp rising
  as it greys and a grenade's from the ramp's greys, 20 dark grey specks a pellet and 10 a nail,
  20 dark red ones a wound, a teleport's grid of 896, lava's 1024; all falling at 40 units a
  second squared. The pack's own models stand in for the rest (`client/world/world_models.hpp`'s
  `kEffectModels`, loaded by the window whether the program precached them or not): the
  explosion's sprite (its 6 frames at 10 a second) and the lightning bolt's model laid every 30
  units from the player's origin to the end, each segment turned to a fresh roll every frame.
  The classic look also draws each weapon's own flash frames, not the engine's muzzle fire.
- **The monsters' attacks** (`games/shooters_edge/app/monster_fx.hpp`, roadmap row M47f): the
  pack's shot models named in classic-enhance's replacement table (`missile.<kind>`), or a model's
  tracer bits, are drawn by `client/effects/world_fx.cpp`'s `monster_missiles`. The classic look lays the
  classic tracer specks (green, orange or purple either side of the line, the lava ball the
  rocket's trail) and the spit's coloured splash (codes 7 and 8). The modern look draws them, and
  what every creature does with its body, as THE CREATURES' ATTACKS below (`r_missiles`). Lab
  `se-monster-fx`.
- **Effects, enhanced** (`games/shooters_edge/app/weapon_fx.hpp`, the modern look, each behind
  its classic-enhance switch: `r_muzzleflash_smoke`, `r_explosions`, `r_trails`, `r_hits`, `r_beams`): a
  LAYERED fireball of the engine's (`render/explosion.hpp`: the main ball, then three smaller
  billows born round it a few hundredths of a second later, a dome when it goes off against a
  surface), the classic's ember ball kept as glowing embers that cool from yellow to a dull red,
  white-hot sparks, dark chunks and smoke that lingers, its light white-hot then orange; a rocket
  burns a short flame out of its motor (the muzzle fire's march stretched back along its flight);
  the arc gun's beam is the engine's bolt (`render/beam.hpp`) in ONE look every player sees
  (no style to pick, so nobody plays with a worse one): as thin as the classic's bolt, a hair-thin
  white-hot core in a narrow blue sheath, its brightness keyed to the eye so it reads the same by
  day and in a dark room at night, rooted on the gun's own muzzle, and the brightest light in the
  room along it and where it lands (`bolt_lights`, boosted over `r_fx_lights`' share; the landing's
  lamp stands off the wall, up the bolt, since one on it burns the wall white and hides the fingers
  there). While it fires, the same bolt crackles across the gun's two prongs (`prong_arc_look`, between the ends `find_arc` reads off the pack's
  own arc), in place of the file's flash; where it lands on the map its fingers crawl over the face,
  at its full reach it ends in the air, and in water it boils a line of bubbles.
  EVERYTHING ELSE A SHOT DOES IS AN EVENT of the engine's, written once and aged by the GPU
  (docs/rendering.md § Strikes, Strands, Energy balls, Cases, Gas globes); the game's part is saying
  which, where and in what light:
  - A ROUND'S HIT (`client/effects/world_fx_strikes.cpp`, `r_hits` what flies and `r_decals` the hole): which
    round each message stands for (`struck_round`), the way it came (its own line, or the missile
    that flew there), the face it broke on the map, its stuff by its texture's name in that game's
    own words (`classic/content/struck.hpp`: Quake's copper, Quake II's world of steel, Quake III's
    folders), its colour from the texels where it went in, its light from the lightmap; a message that stands for a whole shot
    has each pellet on the wall it reaches. A hit on a door or a lift throws and leaves no hole. A
    blast leaves a crater, a BFG's ball a great burnt dish, a rail's slug and a bolt a molten one.
  - THE TRAILS (`client/effects/world_fx_trails.cpp`, `r_trails`): the strand each missile lays by its entity,
    one bullet or pellet in three its bubbles under water (nothing in the air), the rail's thread under `r_beams`, and the
    wisp off a barrel just fired; a line is cut where it goes through the water's surface.
  - THE ENERGY BALLS (`client/effects/world_fx_orbs.cpp`): plasma, blaster bolts, the BFG's ball and the
    creatures' shots, in place of the game's sprite or model. The BFG's lines to what it reaches are
    thin green lightning (`bfg_laser_look`), and its burst is a ball of green plasma
    (`BlastOf::plasma`, `great_plasma`: no soot, no crater, its own shining motes).
  - THE LIGHT OF A HOT HIT (`light_glow`, `hot_light`): a molten or white-hot hole flashes in its
    round's colour and then glows orange while it cools, and a rail lights the room along its line
    for a moment (`rail_light`); hits beside each other share one light, so a held gun costs one.
  - WHERE A BEAM OR A THREAD BEGINS: Quake III's lightning and rail leave the tip of the gun its
    holder is drawn with (`materials_beam_muzzle`, `TrailLine::gun_of`), a figure's or the hand's.
  - THE SPENT CASES (`client/effects/shells.hpp`, `client/effects/world_fx_shells.cpp`, `r_shells`): which gun throws
    which; the flight is solved whole against the map's faces the moment a case leaves its gun, so
    its landings are known ahead and heard on time. A nail has no case.
  - A BLAST UNDER WATER (`blast_under_water`): a globe of gas in place of the fireball.
  - THE CREATURES' ATTACKS (`client/effects/world_fx_creatures.cpp`, `client/world/world_draw_creatures.cpp`,
    `r_missiles`; docs/rendering.md § Creatures' attacks), each read three times: before, during and
    where it lands. What a creature does with its BODY is a row of its game's module
    (`games/q1/defs/q1_creature_moves.hpp`, `games/q2/defs/q2_creature_moves.hpp`, the mission packs' own among
    them): over which of its model's frames it draws its power in, swings something, holds something,
    tears something off itself or reaches out, and where on the model, named as a point of one of its
    frames and followed through every pose (`nearest_corner`, `posed_spot`); a row may wait for a
    skin (`wearing`: the eel that brightens as it charges). A new monster is new rows. What it THROWS
    is a glob of its stuff in its model's place (`fly_glob`; a fire bolt and a laser are energy balls) with a strand behind it, and leaves a splat on the face it flew into
    (`land_splat`) or a scald (`burn_in`); on a body, only what it throws up. A tongue or a cable is
    held from its first message until it is not told again (`hold_tether`), out of the spot and in the
    look of its creature's `grip` row where it has one. A rail or a laser is seen to leave the barrel
    that has just drawn its charge in (`leave_barrel`). No rule reads any of it.

  Under `r_decals` the weapons leave
  their MARKS too (`client/effects/world_fx.hpp`): engine/detail's decals pressed onto the map's own faces,
  the bolt's burns where it lands, and WOUNDS on a body: a hole with blood
  splattered round it, pinned to the triangle of the figure's skin the round's line crossed, riding
  its frames until it comes back to life; a pool of 128, drawn as
  the beams' pass's burns (soot and ember). The classic drew none, so its look shows none. Smoke is lit as the room round it is
  (`render::BlastLight` off the lightmap under it and the open sky over it), not by the sun
  through the roof. A match's temporary entities (the gunshots, spikes, beams and blood the
  baseline mod multicasts) reach these effects as a campaign's do. The `se-weapon-fx` lab fires
  every weapon at a wall in both looks, from the eye and from beside the line of fire; with
  `--game=<install>/id1 --map=e1m1` the pack's own maps and weapons, for private pictures.
  A gun's shots can be filmed frame by frame, 38 a second, to make a before and after of: Quake
  II's from the eye with `se-client --game=<baseq2> --map=q2dm1 --views=1488,-48,664,315,10
  --weapon=3 --hand=1 --fire=100 --fire-film=180 --fire-frames=1`, Quake III's from behind its
  figure with `se-q3-world --shared=1 --film=1 --figure=sarge "--act=give shotgun; give ammo;
  weapon 3|+attack" --act-ms=2400`.
- **Dynamic
  lights** (`set_dynamic_lights`): the classic adds them to the lightmaps' light, falling off in
  a straight line to their radius; the modern draws them as point lights. **The screen's blend**
  (`render/post.hpp`'s `set_post_blend`): the liquid round the eye, the powers held and a hurt's
  fading red folded into one colour and share the post pass mixes in after its grade.
- **Two looks, one renderer** (`games/shooters_edge/classic/app/look.hpp`, every shooter's on classic maps, its
  cvars registered with each game's own defaults; the game's joins in
  `games/shooters_edge/app/look.hpp`): the classic look (crisp
  texels, the lightmaps and their styles, the map's own sky, no bloom, and the post pass's grade
  pulling every colour to the nearest of the palette's 256) and the modern look (filtered,
  our sky and liquids, bloom). THE MODERN LOOK KEEPS THE CLASSIC'S LIGHT: the map's own lightmaps
  (the cache's rebake under `r_rebake`), multiplied with the painted colours in the display's
  values as the classic games multiplied them (`Options::painted_light`), a fully lit face
  showing its painted colour, a game's own light level kept (`painted_gain`, Quake II's coloured
  light at its brightest colour's level); `r_shadows_live` adds the figures' shadows to that
  light. A room is as dark and as bright at every quality level as at level 0: the levels add
  to the picture and never relight it (the `se-client` lab draws both looks side by side). In the window
  (`client/world/world_extras.hpp`) the modern look also draws the water, the lava and the slime as
  real liquids, the torches' burning gas and the weather through the open sky, and the map's
  textures come from classic-enhance's cache when the pack was enhanced, each behind its
  switch. A mission pack is enhanced laid over its base game (`ge tool enhance -- run
  <install>/hipnotic` finds `id1` beside it): its cache is keyed by the base game's packs then the
  pack's, the key the window reads with the pack mounted (`content_cache`), falling back to the
  base game's own cache until the pack's is made (M63b);
  `make lab LAB=se-client ARGS="--game=<folder> --map=<name>"` draws a pack's map in
  both looks, for private pictures only. The `se-world` lab pictures every named view in both. The player sets the picture with
  cvars: `vid_classic` (classic mode: 1 the classic look, 0 the modern), and for the modern look `r_fx_lights` (the light the
  effects throw, default 0.2 of the classic's; a gun's flash and an explosion are boosted over it), `r_fx_lights_bold` (how far each is raised again under the living light so it throws the shadows of whom it passes, by its kind, `effects::kBold*`), `r_fx_glow` (a spark's glow, default 0.15) and
  `r_bloom_strength` (default 0.3), `r_lava_glow` (the lava's light on the walls round it, default 0.2)
  and `r_slime_glow` (the slime's faint green light, default 1), `r_lava_bright` (the lava's own glow, times its default) and
  `r_slime_fumes` (how high the fumes stand over the slime, times its default, 0 none); the modern's exposure and bloom
  wash a room out at the classic's strengths, so its defaults turn them down. The classic keeps
  its own, with the pools' light baked in its lightmaps. The lab takes the same cvars:
  `make lab LAB=se-world ARGS='--cvars="r_lava_glow 0"'`.
- **Headless**: a CPU raster view of any map from above (the leaves, the PVS of a point, the
  hulls) for the labs, like Fall Line's map views, with no GPU at all.

## Playing together

The owner asked for three things beyond a server and a client: a lobby on the network, servers
hosted from inside the game, and bots that use the simulation code, so improving the simulation
improves them.

**The server (M18f).** One host (`games/shooters_edge/server/host`) runs a server on the
classic loop: its slots are empty, a remote client's (its packets handed to the frame in arrival
order) or a bot's, filled by a command source (`kits/shooterbots/cmd_source.hpp`) that reads the
server and returns a usercmd; the host puts it on the protocol's grid and packs it into a packet
like a client's, so a bot's commands run exactly as a person's. Every frame is logged (the slot
events, the packets, the hash after it), and the log replays the run to the bit with no bot at
all, naming the first frame that leaves it. The host on the engine's server core
(`server/dedicated.hpp`), its slots filled by a seeded stand-in that wanders the arena and fires
at whoever is ahead, is what the `se-server` lab runs and replays. The headless
`sesv` binary is the engine's dedicated process (`engine/server`, docs/servers.md)
over the PLAYABLE server (`games/q1/net/qw_game.hpp`): the baseline mod's deathmatch served over the
classic protocol on the game's port, so a classic client connects and plays; it reads
`server.cfg` in layers and its flags (the mod's rules among them: `+set fraglimit 20`, or a line
in `server.cfg`; a map from the game folder under `--root`, loose or in a pack; at a match's end
the next map, `sv_maprotation`'s when set, every client signing on to it again), prints a status line every few seconds and the digest at
the end, and `--realtime` paces it to the wall clock. Its bots come with the engine's lobby
(M53c). The `se-dedicated` lab has classic clients join it under each network preset.

**Hosting from inside the game (M18q).** The menu's HOST page starts a server with its settings
on one page: the map and the rotation, the mode, the mod, the frag and time limits, the player
cap, the bots and their skill, a password, and public or LAN only. Two ways to run it, picked on
the page:

- A listen server: the server's frame runs in the player's own process beside the client, on
  the same run clock, and the host plays over a loopback link like any other client (no special
  case in the game program). The match ends when the host leaves.
- A dedicated server: the game spawns the same `sesv` binary M18f builds as its
  own process, hands it the settings as a cfg, and joins it. It keeps running after the window
  that started it closes; the menu finds it again by its local address and can stop it.

Either way the server registers with the LAN discovery and, when public, with the rendezvous
(M17e, M17j), and answers the classic status queries, so one server browser lists ours and
existing ones.

**The warmup (M18q1).** Every match map opens in the lobby's warmup (`server/lobby.hpp`): the
players and bots are on the map and play it freely, but nothing counts: the frag and time limits
are held off, and when the match starts the map is restarted with every seat on it, so scores,
items and the clock begin new. Each seat is on the red or the blue team (a new one joins the
smaller; `team red|blue|auto|switch`), and says `ready` or takes it back with `break`; once every
seated player is ready (and at least `sv_minplayers` are seated) a countdown of `sv_countdown`
seconds runs, stopped by a break or a player joining unready; the leader (the listen server's own
player) may `start` it whoever is ready. When the match's map changes, everyone is back in warmup,
unready. The lobby is a screen of its own, full screen over the main menu's night
(`hud/lobby_page.hpp`), never over the game: both teams, each player's place (IN WARMUP or IN
LOBBY), his frags so far and READY, and the keys: F4 join the warmup, F1 ready or break, F2 the
other team, F5 and F6 a bot more or less (`addbot`, `removebot`), ENTER the leader's start. The
player opens on it; F4 (`warmup`) puts him on the map in the warmup, where the others fight and
frags are scored, and F4 again (`sitout`) takes him back. On the map only a banner is left (the
phase, how many are ready, F1 and F4) and the countdown's seconds. The match needs at least
`sv_minplayers` seated (2; a bot counts), and starting it restarts the map, which resets every
frag the warmup scored and puts every seat on the map. `sv_lobby 0`, the default, starts the match
with the map; `sv_lobby 1` opens the lobby. On the dedicated server `sv_countdown` sets the countdown's seconds (5) and
`sv_intermission` keeps the scores up that many seconds after the mod ends a match, before the
next map (0, none: the mod's own end alone). When the player's packs carry the classic menu's pictures, the lobby is drawn in
them (`menu/lobby_screen.hpp`): the screen and the banner in the menu's text boxes, the words in
the glyph sheet's two sets, the countdown in the big figures, as the ESC menu is; without them it
keeps the modern look.

**Hosting from the window (M53a).** The window's match is the dedicated server's game run in the
window's process (`client/listen/listen.hpp`, `games/q1/net/qw_game.hpp`): the same server core, the same
lobby and bots, the player a seat of it. With `sv_port <port>` set before `map <name>`, others join
it over UDP with a classic client (`connect <address>:<port>`) as they would `sesv`;
`sv_maxclients` is its slots (32). `sv_port 0`, the default, keeps the match the window's alone.

**Who is on, and the easy jump for one player (M53f).** `users` lists every player on the
server by user id (`userid frags name`); any client may ask it, so a player can tell the
administrator his id. `status` is the administrator's table: slot, id, name, frags, ping, loss,
minutes on, address (`bot`, `local` for the window's player) and the easy jump (`-`, `asks`, the
share `pm_speedjump` allows, or `<share> granted`). `speedjump <id|name> on|off|<share 0..1>`
grants the easy jump to one player (a player whose disability makes strafing hard) while
`pm_speedjump` stays as it is for everyone else, `speedjump` alone lists who has it. The grant is
the server-only key `*speedjump <share>` in that player's user info: every client sees it and
everyone is told, a client cannot set it (one sent in a connect is removed), it stays across map
changes and goes when the player leaves; the player still turns it on with `cl_speedjump 1`. In
the window these are console commands for the match it hosts (`sv <line>` too); on a dedicated
server set `rcon_password` and send `rcon <password> <line>` from a joined window (`rcon secret
speedjump 3 on`) or any classic client. Without a password the remote console is refused. The
words and the remote console are `games/q1/net/qw_admin.hpp`.

**The rocket jump helpers (M18e).** `+rjump` does a rocket jump for the player: one press asks
the server, and on the first command the rocket launcher can fire the server fires a real rocket
80 degrees down at his own yaw as he jumps (the launcher chosen for it; a press inside the refire,
or while Quake II raises the launcher, waits up to a second with his jump held back). `+rrjump`
is the reverse rocket jump: the shot turned half round at his own pitch (look down to throw
yourself forward). Nothing is added: the rocket, its ammo, the blast's damage and push are a
hand-made rocket jump's, and his screen never turns. An aid for a player whose hands cannot turn,
jump and fire at once. The request is impulse 164 (156 the reverse) sent with the jump, the
numbers a classic match mod uses for its own helpers, so the buttons work on such servers too.
The server decides: `sv_rjump` and `sv_rrjump` (0 or 1, in the server info, 0 on a dedicated
server, on in the window's own match) are rules a vote may change for the map; a player granted
the helpers (the server-only user info key `*rjump 1`, visible to all) may use both anyway. A
refused press is told in a game's words ("The rocket jump helper is off on this server.", "You
have no rocket launcher.", "You have no rockets."). One code for both games' rules
(`server/rjump_rules.hpp` over `genres/shooter/rjump_assist.hpp`); a compiled module answers its
own impulses.

**The lobby (M18q).** Before the match, on M17d's sessions: the players and their pings, teams,
ready, chat to all or the team, a map vote, kick, and the host's start; at the end of the match
everyone returns to it. Joining is from the server browser, an invite (M17j's friends), or an
address, with NATs crossed by hole punching or the relay (M17e). A client speaking the
compatible protocol skips the lobby and joins the match, as it would on an existing server.

**The server browser (M18q, M150).** MULTIPLAYER ▸ JOIN A GAME (`menu_servers`) is the engine's
browser (`engine/serverlist`, docs/networking.md § The server browser page) with what the loaded game
hands it (`net/game_browse.hpp`), over the whole window in the game's own letters
(`menu/servers_letters.hpp`, on the sheet DEMOS shares: `menu/letter_sheet.hpp`). Beside the list
stand the selected server's players by team, with scores and pings, and what else it says of
itself; Quake III's look adds its map's picture. The columns are the player's to arrange (C, or a
press on their heads; `sb_columns`: name, map, mode, players, ping, and mod, state and address
when asked for), and a narrow window drops the least needed first. It lists the servers on the
LAN (the status query broadcast to ports 27500 to 27505, `sb_lan`), at the masters (`sb_masters`,
the ones each game ships, `games/<id>/defs/<id>_masters.hpp`, the files of the data folder's
`servers/masters`, and the masters the loaded install's own `<folder>/sb/sources.txt` lists), at the community masters
our own servers announce themselves to (`sb_hubmasters`, the engine's master that `sesv +set
sv_master <host>` beats to and a hub reads, port 27900 by default; M18q3b) and the player's own
(`sb_servers`): any server answering the classic status query, ours or another program's. Each row
is the name (`*` when it wants a password), the mode (the server's `mode` key, else coop, team,
ffa or single from its `coop`, `deathmatch` and `teamplay`), the map, people over slots (bots
apart) and the ping. Favourites stand first, then the servers friends are on, the recent ones and
the rest. UP and DOWN choose, LEFT and RIGHT sort and O turns the order, R or F5 refreshes, ENTER
runs `connect <address>`; its partner `observe <address>` joins to watch, that one time, and leaves
the player's `spectator` as it is (`reconnect` comes back to watch too; alone, `observe` is the
server's own word). The keys (W, A, S, D and R move and refresh, so no letter here is one of
them):

| Key | What | Kept in |
| --- | --- | --- |
| F, or UP from the first row | the search row: words found in names, maps, modes, mods, players and settings; `ping:<60`, `key:value` | |
| 1 to 9 | a saved search on or off | `sb_filter1` to `sb_filter9`, `sb_filters` |
| K | the words searched for kept under the first free number (kept again: the number free); 1 (somebody plays) and 2 (near) start filled | the same |
| V | every filter beside the list, LEFT and RIGHT step it | |
| U, E, M, P | full servers, empty ones, the mode, the ping bound (50, 100, 150, 250 ms) | `sb_hidefull`, `sb_hideempty`, `sb_mode`, `sb_maxping` |
| L | the server a favourite, or no longer | `sb_servers` and the address book |
| N, with a server looked at (SPACE) | the player UP and DOWN pick, named at the foot, a friend or no longer | `sb_friends` |
| Q | wait for a place on a full server, with the menu closed too; joined when one is free | |
| T | join as a spectator (`observe <address>`, by the fastest way found: `observebr`); a server that takes none is said at the foot | |
| J | quick join: the best server the search and filters leave (a free place, no password, the map here, people on it, near); `quickjoin` in the console does it from anywhere | |
| X | look for faster ways through forwarders, or no longer; a faster way is said at the foot and taken by the join | `sb_findroutes` |
| C | the columns | `sb_columns` |
| SPACE | the server over the window: its map with the game's own scoreboard, live; LEFT and RIGHT the server before or after, UP and DOWN a player, ENTER joins, SPACE goes back | |

The line under the search says which filters are on, and the state line how many servers they hide.
A game with marks of its own hands its filters in beside its server query (`ServerAsks::filters`,
`net/server_asks.hpp`; none by default): each is on a word its servers answer with and kept in the
game's own setting, stepped by a click or in the panel, and said and counted with the others. A
look that draws the page by itself reads them (`ServersPage::filters`, `filter_words`) and hands
back a `LookButton` with `Press::filter` and its place in the list. 
Our server's info carries what a browser lists: `map`,
`deathmatch`, `teamplay` and `coop` when set, `skill` where monsters play it, `needpass` when a
password is set. `connect` takes a host name as well as an address.

**Joining opens the server's game (M150i).** Whatever game is loaded, a server joined or watched
(`connect`, `observe`, JOIN A GAME, a hub's link, a friend's game from Discord) makes its game the
one played. Beside every join the server is asked each built game's status question
(`net/join_game.hpp`); when another game's reader takes the answer, the window leaves the join,
opens that game as SELECT GAME does (`fs_basegame` becomes it) and says the same line again
(`client/window/main_join.cpp`). The loaded game's own servers are joined without waiting. An address with
no port is asked at each game's own port. A game that is not added is said so, SELECT GAME opens to
add it, and the join goes on once it is there.

**Demos from anywhere (M18k2, M149).** DEMOS on every game's main menu (`menu_demos`) is the
engine's recordings page (`engine/replay/recordings_page.hpp`; its keys, lists and settings are in
docs/console.md § The recordings page) over the engine's library of what the player has
(docs/replays.md § The recordings library). It stands over the whole window, not on the menu's 320 x
200 screen: no plaque, frame or logo. A game here hands it four things:

- **Its recordings** (`client/demos/demo_library.hpp`). The game's adapter lists each by its
  metadata (`client/demos/demo_facts.hpp`, the same as `secli demos show`), beside the menu and never
  while a level is played, packed ones too (`match.mvd.gz` is a recording, `maps.zip` is not). They
  lie in the game's own folder, in the player's (`demo_folders`) and in the packs, whose bytes are
  read once the page is opened. A game lists only its own kinds. What was read and what the player
  marked are kept in `recordings/` and `recordings.marks` in the preferences folder. His own matches
  go by `name` and the names in `demo_my_names`.
- **What is in one** (`client/demos/demo_story.hpp`, `page_story`): the highlights the play bar marks, the
  players to watch from, and the match's timeline (`genres/shooter/match_timeline.hpp`: each side's
  score as a line, the powers held as bars, the highlights as ticks).
- **What the window can do** (`client/window/main_videos.cpp`, `wire_demos`): the check before anything
  starts (`client/demos/demo_check.hpp`: the bytes, not the name; unpacked, then read to its level's map),
  videos, a file shown in its folder, and the map's picture behind the scores: the packs' own (Quake
  III Arena's `levelshots`), else one the game's program draws once from the map's intermission
  view, beside the window at the lowest priority (`-mapstill <map> <file>`), kept in `map-pictures/`
  in the player's data folder (`client/content/map_pictures.hpp`).
- **Its look.** `OwnLook::letters` lends the page the game's letters, title, mark and cursor as the
  engine's `PageLetters` (`menu/page_letters.hpp` turns a letter sheet into them; Quake III Arena's
  is in `games/q3/menu/q3_look.cpp`). A game with a glyph sheet and no look of its own gets them from
  that; the modern look draws in the engine's own letters.

Recordings on the net (`demo_sources`) are the engine's too (docs/replays.md § Recordings on the
net); `client/demos/demo_sites.hpp` tells it a game's endings, what a file's name says of a match, and the
games' own archives. One fetched lands in `net-demos/` in the game's own folder. Pictures: the
`se-demos` lab, with `--basedir= --dir=` for a real install and real recordings.

**A classic game in its own look, picked from SELECT GAME (M18k2).** SELECT GAME is the main
menu's first row, so ENTER on a fresh start goes straight to it (`menu_games`;
`menu/games_page.hpp`). It lists the classic games whose
install its `fs_basedir_<id>` names (`client/content/installs.hpp`), a row of ordinary text each: the
game's name and the install's edition ("Quake (full game)"; without the profile's `full_game` file,
Quake's shareware, every other game's demo). ENTER on a game opens its own list: "Original
Quake", then its mission packs by their names (never its mods, which the console's `gamedir`
plays); ENTER there opens that one, and ESCAPE goes back to the games. Rows that do not fit scroll
with the focus, so neither list reaches the foot's line about whose the games are. ADD GAME, the
last row, is the window's
folder chooser, and the folder is taken by whichever game's base folder it holds (`install_of`). Picked, a game starts as the
classic games start (`client/window/game_start.hpp`): the menu goes, the console covers the screen with the
packs added, and once the game's first recording plays (or its first map has loaded) the console
slides up at `scr_conspeed`, the game's own name and unit for the speed (Quake's lines a
second of its 200-line screen, 300 by default; Quake II's screens a second, 3), turned into the
console's `con_speed`. Once a classic
game is open, the title's night gives way to its own recordings played in turn, with no play bar,
(`menu_attract`: auto, the game's own list, demo1 to demo3 for Quake and q2demo1 from Quake II's `demos/` folder; "" keeps the night), ESCAPE opens the menu over the
recording, and closes it again, and nothing modern is left on screen: the console is written in the
game's glyph sheet over its own console background (`menu/classic_console.hpp`, the engine's
`ui::sheet_font`), the HUD's words in the same sheet (`hud::hud_style(art)`), and DEMOS, JOIN A
GAME and SELECT GAME are drawn in the game's letters under carved titles (`menu/classic_pages.hpp`;
SELECT GAME's own row and title and DEMOS set by code in the strips' carved letters:
`games/q1/menu/q1_carved_letters.hpp` cuts each letter it knows out of the strips into its own picture when the
pack loads, dropping any speck of a neighbour a letter's box caught, and a word is laid out from them
on one 20 px line with a pixel between letters; on an enhanced menu each letter is drawn large in relief,
`classic/letters_relief.hpp`, never cut from the enhanced strips). Lab `se-attract` draws
the menu, SELECT GAME, OPTIONS, the watched recording, the console, DEMOS and JOIN A GAME over a
played recording (`--basedir` a player's install; `--demo=none` over the title's dark, for a game
whose recordings cannot play yet).

Quake II's menu is drawn in its own pictures too (`games/q2/client/q2_adapter.cpp` reads its
`pics/*.pcx`; `ClassicArt::plates`, `menu/classic_view.hpp`). They are drawn on a 320 x 240
screen with the 320 x 200 one in its middle. The root is its main menu: the plaque and the logo
down the left, a plate for each row, the lit plate and the spinning cursor on the focused row.
Each page under it has its banner over the top. SELECT GAME and DEMOS have no plate of
their own, so each is built from the other plates' letters cut out as see-through ink, the
missing ones pieced from them or drawn (on an enhanced menu all of them drawn as strokes in the pack's
steel, `games/q2/menu/q2_steel_letters.hpp`), laid on a tag of the banners' dirty metal as wide as the word
(`games/q2/menu/q2_plate_letters.hpp`, held to the plates' print). The lobby and the scoreboard stay
modern in Quake II until their pictures are read.

**Bots on the simulation (M18r).** A bot is a client of the server like any player. Its only
output is a usercmd a frame (the look angles, the movement axes, the buttons, the impulse),
which goes through the same move and the same game program as a person's, so a bot can do
nothing a player cannot, and any change to the movement or the game program is a change the
bots play under at once. A bot never reads the client's prediction or edits the world. What it
knows, it learns through the server's own queries: the hull trace for sight, the sounds the
program starts for hearing, and the items and players the program exposes, the same facts a
player's client receives. Its parts are the engine's (`engine/ai`): navigation generated from
the map on `ai/path` (where a player can walk, jump, fall, swim and ride a plat), sight and
memory, aim and movement on `ai/hands` with skill profiles, the fights and items chosen on
`ai/choose`, and the strafe-jump and the rocket jump as moves it plans. Every decision is
recorded for `ge why`, and its play is measured against people's input logs with `ai/human`,
so a change to a bot is shown before and after: frags, deaths, items held and humanness.

**Bots as a team (M18r7).** With `teamplay 1` the bots of one team share a plan
(`bot/brain/team.hpp`), redone every half second, built on how a team game is
won: equipment and survival before frags, the best armour's area held, the quad timed and taken
before the other team, the quad carried to where the enemy was last called out, items left to
the teammate who needs them, backpacks taken to stack ammunition, and no shot fired across a
teammate. Each player's part is a role (hold, rush, carry or free), and the rest of his choices
stay his own fighter's. `run_team_match` (`bot/q1/match.hpp`) plays eight of them as clients
of our server and records the match as a multiview demo; the `se-team` lab runs it and writes
the demo with `--save`, which the game plays with `-playdemo` and turns into a video with
`-demovideo`.

**What a bot knows, and what a team says (M18r8).** A bot knows the map by its skill
(`shooterbots/knowledge.hpp`): the expert knows every item and times the key ones he sees taken, the
average player knows every item but times only the small ones, and the novice learns the map by
sight over the match. A team talks over `say_team` ("quad in 10, get quad!", "have quad!",
"enemy at RA", "need help", "took RA"); the server sends a team's words to its own players and
the multiview recording keeps them, so a demo shows the team talk in each player's view.

**A mind of his own, team messages and place names (M18r9).** No two bots share anything: each
reads the team lines his own client is sent, a person's as well as a bot's, and plans his own role
from what he saw and read (`shooterbots/mind.hpp`). The words are a team game's usual message keys
(`bots/talk.hpp`): a status report (`ra:150 h:100 rl [quad]`), `took ra`, `safe [ra]`, `lost
[ra]`, `help [mh]`, `coming quad`, a point (`rl at [rl]`: "you take it"), `enemy at [quad-low]`,
`have quad`, `get quad`, `quad over` and timers (`quad in 20`, `ra in 10`), read back in whatever
order and spelling a person types them, colour codes and braces included. An expert reads every
line and times the key items exactly; an average player misses half the lines said once but
reads a repeated one, and his timers are a few seconds out; a novice reads one line in six, only a
line said three times with any care, and nothing in a fight. At the start each expert or average
player takes on the nearest of the launcher, the best armour and the quad that no teammate called
`coming` for, and calls it `safe` once he stands on it; the quad is called by whoever timed it,
again every few seconds while no teammate is believed near it. A player gives an item up to a
teammate near it when he has no use for it (armour no better than his, a weapon he holds, rockets
he is full on), and the best armour, the launcher and the lightning gun to a teammate with the
quad, pointing at it with his status; the quad's carrier sweeps the key areas.

**Ears, a map of the team, and an area kept (M18r10).** A bot hears what his client is sent, by
his skill (`kits/shooterbots/hearing.hpp`, the game's samples in `shooterbots/ears.hpp`): an expert takes in
every sound, knows every sample and judges the distance to a tenth; an average player takes in a
close or unique sound (a pickup, a power, a spawn) most of the time and a far shot seldom; a novice
hears only what is close and never what a sample means. A pickup heard is put on the item of that
pickup nearest where it seemed to come from, so the listener knows which armour went, times it as
if he had seen it, and knows where its taker is; a spawn (the baseline mod plays the fog's sound
where a deathmatch player comes in) is put on the spawn point. An enemy heard is chased for a
moment like one lost from sight. The mega health is timed only by an expert who took it, from the
moment his own health is back down to 100. An expert keeps where each teammate last was for ten
seconds; knowing where all of them are, he knows where they are not, and a key area none of them
is in is likely lost, to be taken back by a strong free player (an average player goes by a
teammate's `lost` line). An expert holding an area whose item is away and not due for a while,
with 20 or more rockets, steps out to fire at the teleporters' exits and the powers' spawns near it
(`shooterbots/spam.hpp`). Each map's key items are rated by how scarce they are, by an expert only (a lone
200 armour, the 150 where there is no 200, the grenades where there is no launcher). A map's
buttons (`shooterbots/buttons.hpp`) come off its own entities: a `func_button` with health over 0 is shot,
the rest touched, and the items within reach of the doors it opens are gone for through it by an
average or expert player; a novice now and then shoots at, or walks into, any button he sees.

**Temperaments (M18r11).** Beside his skill, a bot has a temperament (`kits/shooterbots/temper.hpp`)
that decides which fights he takes, sizing each up as might against might: his body (health and
what his armour saves) times his arms (the weapon's factor, three for the quad), against what he
believes of the enemy's (`shooterbots/foe_ledger.hpp`). That belief is built from what he hears: the weapon an
enemy fires, the armour, the mega health, a weapon or the quad he takes, his pain and his death;
it fades back to a fresh spawn's in 30 seconds, and a novice reads none of it. An AGGRESSIVE bot
takes every fight, goes after every sound as a novice (after arming himself as a better player),
stays in a fight down to 25 of body, never holds an area for his team and never gives an item up. A
BALANCED bot takes a fight his skill wins (an expert's edge is twice an average player's, so a fresh
enemy falls to his scattergun; a novice's is 0.7) and turns at 50. A COWARD fights only at two and
a half times the enemy's might, his edge counted (the big armour, the mega and the launcher), never
goes after a sound and turns at 70. A bot outmatched by an enemy he sees turns for any item he can
reach away from that enemy, or for his nearest teammate. An enemy in sight within 192 units is fought whatever the
odds: turning away only shows him a back. The labs take `--tempers` (`a`, `b`, `c`).

**Personalities (M18r11b).** A bot is a set of traits (`kits/shooterbots/traits.hpp`), each from 1
to 10: its aim with each kind of weapon (the scattergun, the spikers, the grenades, the rockets, the
arc), its reaction, its timing of items, its knowledge of the map, camping, discipline, moves,
hearing, communication, teamplay, aggression and the dodge. Novice, average, expert and perfect are presets
(every trait 2, 5, 8 or 10), and the temperament sets aggression (9, 5 or 2) and an aggressive
player's teamplay at most 3, so the presets play exactly as the skills did. A trait read in steps
reads 1 to 3 as a novice, 4 to 6 as average and 7 and up as an expert: knowledge (where items and
buttons are and what they are worth), timing (which items are timed, from sight, sound and a
mate's line), communication (what is said and read, the team's map), teamplay (areas held, help,
the quad's rush, items left to a mate; 3 and below plays for himself), hearing (what a sound
means), camping (rockets at the spots an enemy comes in), moves (the hop and its hands),
discipline (3 and below runs at every sound) and aggression (the temperament). The aim and the
reaction are read smoothly, the hands taken up anew with each kind of weapon. The labs take
`--traits` (each player's changes over his preset, `aim_rl=9/timing=3`) and print every bot's
traits.

**Reactions (M18r11c).** A reaction is drawn for each sighting (`kits/shooterbots/aim.hpp`
`draw_reaction`): another enemy taken up, or the same one back after 0.3 s out of sight. Half of
the draws lie evenly between the low and the median, the rest thin out to the high, since people's
reaction times are skewed to the slow side: a reaction trait of 8 draws 140 to 220 ms round 160, a
5 180 to 300 round 230, a 2 240 to 420 round 300 (10: 120 to 190 round 140). The view holds where it
was until the hands' own tracking lag (120 ms at 8, 150 at 5, 200 at 2) makes up the rest, and the
fighter does not fire before the reaction is over (`bot_reacting`). A sighting the view was already
on, within 5 degrees (pre-aimed at a doorway), takes half the draw: the only way under 100 ms. A
sound takes longer to act on than a sight: a chase after an enemy only heard starts the median
reaction plus 100 ms (a quick player, trait 8) to 200 ms (a slow one, trait 2) after the sound.
`se-team` prints each player's sightings, their mean reaction and the share pre-aimed.

**The dodge and the watch.** In a fight a bot does not run its route under the enemy's crosshair:
it steps across the line to him, left and right, turning back at drawn times (an expert's dodge
trait 8 every 0.2 to 0.6 s, seldom running straight; a 2 every 0.45 to 1.35 s, half the key, half
the time straight at him), and never to a side the player's box would leave the floor, meet a wall
or stand in a liquid on (`bot/brain/dodge.hpp`). Not on a jump the route proved, a lift, at a
door or in the water. Every bot's hit rate fell from 30 % to 27 % on e1m2 with it. Standing (on an
item, waiting for one), or holding its area, a bot with nobody in sight watches the ways in
(`shooterbots/watch.hpp`): for each of the area's entries in the map plan, the first node of the way in it
sees, one after another for 1.5 to 4 s, the one nearest a sound first; the view goes there on the
aim's hands (`Bot::look`), so a man coming in is pre-aimed at. `se-team` prints the share of the
fight spent dodging, the dodge's turns a minute, the share of the match spent watching and each
weapon's share of the match.

**Hit rates (M18r11d).** A team game counts every player's shots and hits by weapon
(`games/shooters_edge/games/q1/net/qw_hits.hpp`), the way a match's statistics do, and `se-team`
prints them per player and per skill (`team.hits.<skill>.<weapon>`). A shot is ammunition spent on
the weapon held (the scatterguns count pellets, 6 and 14 a shot; the arc counts cells; nothing in
a frame its player is dead in or comes back from, when the mod empties his ammunition); a hit is
health and armour an enemy lost to whatever last hurt him (`dmg_inflictor`: a player's hitscan
by the weapon he holds, or a missile counted once however many it hurt). A rocket's direct hit is
a blow of exactly the mod's direct damage, or one that killed a player the rocket was next to;
any other rocket that hurt an enemy hit by its blast. The bands the bots are held to, a division's
players in percent (Div1 / Div2 / Div3): the arc 38–45 / 28–35 / 15–25, a rocket's direct hit
30–35 / 22–28 / 10–18 and its blast 18–25 / 15–20 / 12–15, the double scattergun 35–45 / 25–35 /
15–25, grenades 8–15 / 5–10 / 2–5. A **weapon drill** (`se-team --drill=arc`, `TeamMatchOptions::drill`)
cuts every player's weapons to one, its ammunition topped up, so a match measures that weapon
alone: on a map whose every item a route reaches (dm6), two seeds of six minutes give each skill a
few hundred shots or more.

The trigger is a finger, not a filter: a fighter fires while his view is within the target's width
and a slack his weapon's aim trait sets (10° at trait 2, 7° at 5, 3° at 8, 2° at 10; the arc's beam
held down longer, 14°, 9°, 6° and 4°), measured on the view the command carries, which a swim or a
button may have turned. The double is fired within 350 units and chosen under 250, the launcher
within 1200, a rocket at a man within 400 aimed at his middle and at his feet farther off.

**Bots on an existing server (M18r14).** The bots are tested where it matters: a team of them
joins a live classic server running the common match mod and plays a 4on4 against people, and
every match leaves data that is read here, learnt from, and played again. The server is an
existing one, built beside the checkout and never in the tree; the bots are ours.

- **One process, one team.** `sebot connect <host:port> --count 4` (docs/sebot.md) runs a whole team: each
  bot is its own classic client (`games/q1/net/qw_client.hpp`) on its own UDP socket, one move a tick
  at the server's rate, paced by the wall clock as the window's remote client is. The map is
  loaded from the player's own packs by the name serverdata carries, and its nav built as
  `run_team_match` builds it. Two processes can play the two teams of a bots-only match; each
  knows nothing of the other but what its clients are sent.
- **A bot knows only its own client.** On our server a fighter reads the server's world; on
  someone else's there is none. So the fighter's world is rebuilt from what its client was sent
  (`bot/q1/mirror.hpp`): its own player and stats, the other players' places and dead flags,
  the entities of the newest frame, the frame's sounds, the frags and the prints. Nothing else
  reaches it, and a fact a client is never sent (another player's health) has no field to read.
  Where the server culls by the map's visibility, an item that stops being sent counts as taken
  only when its spot is in the client's own visibility set. What a bot knows of its team is what
  its teammates said on `say_team`, as before (M18r9): four bots in one process share no memory.
- **The match mod's ways.** The team and colours it stuffs are taken, `ready` and `break` are
  said on the owner's word or once every person is ready, the countdown and the match's end are
  read off its prints, and a map change is followed by the reconnect and a new nav.
- **Watching the team.** `sebot connect <host:port> --count=4 --view=<file.mp4>` records the
  team's world as its bots believe it (`bot/squad/team_view.hpp`): the map from above, each bot's
  route, goal and the enemies it believes in, the item timers, the enemies the four clients were
  sent together (which no single bot knows), each bot's plan and the team's lines;
  `--snapshot=<file.png>` keeps one picture of it fresh. Its console drives the bots: a line goes
  to every bot, `bot<N> <line>` to one (`bot1 skill expert`, `ready`, `status`). The game's window
  has no bot mode of its own (`se --bots` says to run `sebot`): no game links `bot/`.
- **The narrator.** The process describes its own team's game, read off its bots' beliefs and the
  public scores and never written back into them: the score and its trend; each area by its
  place name (held, lost, contested, last seen when) and the key items' believed timers; each
  member's role, goal, health, armour, weapons, mode and last words. It prints every few seconds
  and on `status`, and keeps a timeline. It knows no more than the team does; what the team
  believes wrongly, it reports wrongly, and that is the point.
- **The match folder.** Each bot's client recording (every packet read and every command sent),
  its decisions, the team's lines and the narrator's timeline. A bot is a function of the packets
  it was sent and its seed, so a fresh fighter fed its recording gives back its commands bit for
  bit: `ge why` answers a live match's decisions here, and a changed bot run over the same
  recording shows where it would have decided otherwise.
- **The match's video.** `shooters_edge -demovideo <mvd> <file> --autotrack` follows the hottest
  player (`client/demos/demo_autotrack.hpp`): his kit (armour, the best weapon, powerups, frags) and his
  kill streaks, cut to a challenger that beats him by a margin after a dwell, to the hottest alive
  two seconds after he dies, and at once to one who takes the quad or the shield or kills twice
  quickly. The plan reads the whole demo first, so a cut lands before the fight.
- **Read against the truth.** The server's own multiview recording is the truth. The `se-live`
  lab sets each bot's beliefs against it (where each enemy was against where he was believed,
  each key item's timer against its respawn, the team lines read and missed), and draws the kill
  map by area, item control over time, and hit rates per weapon and humanness for the bots and the
  people of the same match side by side; given a folder of matches, it sets them side by side so a
  change to a bot is read against the same people.

**Place names (`.loc` files).** `games/shooters_edge/classic/locs.hpp` reads a map's place names in the
community's `.loc` format (one point a line, `x y z name`, coordinates in eighths of a unit, the
`$loc_name_<key>` macros expanded) and names any point by its nearest. The files themselves are
the community's and carry no licence this repository can take, so none is committed: a game folder
with `locs/<map>.loc` in it is read (the `se-team` lab's `--locs` names a file), and a map without
one is named off its own items (`ra`, `rl`, `quad`, `mh`).

## Modern features

Today's community clients and servers added much since the original release. Grouped by what a
player of today expects, then what makes it better, then what can wait. The research behind the
list is in `porting/shooters-edge/survey.md`.

| Tier | Feature | Row |
| --- | --- | --- |
| Expected | Rendering at the display's rate independent of the network and physics rate | M18h |
| Expected | Smooth interpolation of other players and projectiles; prediction of the local player | M18h |
| Expected | A configurable HUD built from elements (each a position, a size, a style), a scoreboard, frags and teamplay readouts | M18k |
| Expected | MVD demos recorded by the server, demo playback with seeking, rewinding and speed control, a demo browser | M18h |
| Expected | Spectating and following a player; a server-side record of every match | M18h |
| Expected | Raw mouse input sampled at its own rate, independent of the frame | M18k |
| Expected | Lag compensation on the server for hitscan weapons (rewinding the other players) | M18g |
| Expected | Larger maps and limits (BSP2, float coordinates, more entities, more models and sounds) | M18b, M18g |
| Expected | A server browser over LAN discovery, our rendezvous, status queries and the public masters | M18q |
| Expected | Hosting a listen or a dedicated server from the menu; a lobby before the match | M18q |
| Expected | Bots that fill a server, at a chosen skill, playing by the same rules as people | M18r |
| Better | Coloured lightmaps, replacement textures, skyboxes, fog, transparency | M18i |
| Better | Real-time shadows from the engine's shadow passes on models | M18i |
| Better | Voice chat on the native protocol (M17h) | M18l |
| Better | Skeletal models (IQM) beside MDL: read into the engine's model, baked into the model pass's frames (glTF later) | M18l |
| Better | A mod's own particle effects by name (point and trail builtins), drawn from the game's `particles/*.fx` | M18l |
| Better | A data-driven particle system for mods (effects named in a script) | M18l |
| Better | The common QC extension builtins and fields (string handling, tracing, the extra entity fields), registered by name | M18c, M18l |
| Later | Client-side QC (a mod drawing its own HUD and predicting its own entities) | M18m |
| Later | Single-player campaigns and co-op on the single-player `progs` | M18s |
| Better | The easy jump: `cl_speedjump 1` hops and gains on forward and jump alone where the server's `pm_speedjump` allows it, and on any other server by the client strafing for the player, disclosed in the user info (`docs/movement.md`) | M18e |
| Better | The quick weapon: `cl_quickweapon 1` makes +attack fire the best weapon carried of `cl_quickweapon_prio` and put `cl_quickweapon_default` back; +attack2 the same off the hitscan guns; the weapon a press would fire shows see-through in hand, or with `cl_quickweapon_hide 1` no weapon at all (§ The quick weapon) | M48i |
| Better | Weapon groups: `cl_weapongroups 1` makes each number key pick the best weapon of its group (`cl_weapongroup<n>`, the game's own by default), the next on a second press, with a HUD column that opens on the key and folds into the weapon in hand (§ Weapon groups) | M48j |
| Later | Splitscreen; touch controls for phones and tablets | M18m |

### The quick weapon

A fire key that fires the best weapon carried, then puts the usual one back, all on the client
(`genres/shooter/quick_weapon.hpp` for any shooter, `client/held/quick_fire.hpp` the game's wiring),
so it works in the window's own match and on any server joined: it asks only for what a player
could, a weapon by its key (`impulse`) and the attack.

| Cvar | Default | What it does |
| --- | --- | --- |
| `cl_quickweapon` | 0 | 1: +attack is a quick fire off `cl_quickweapon_prio` |
| `cl_quickweapon_prio` | `7 8 5 6 3 2 4 1` | +attack's weapons, best first, by weapon key |
| `cl_quickweapon_default` | `2 1` | the weapon put back: the first carried with ammunition |
| `cl_quickweapon_hide` | 0 | 0: the weapon +attack would fire held see-through in hand, turning solid as it fires and back; 1: no weapon drawn while +attack would switch |

+attack2 fires the hitscan guns (lightning, super shotgun, shotgun: `8 3 2`), best first.

+attack2 is bound to no key: `bind mouse2 +attack2` (MOUSE2 jumps by default). A press asks for
the weapon with the attack in every command until it is in hand, so a server that keeps an ask
only for the command it came in still switches and fires the moment the weapon in hand is free; a
tap holds the attack until the shot shows (the ammunition fell) or a second passes; the way back
is asked every 0.2 s for 1.5 s; a weapon key the player presses wins. The preview is the held
weapon drawn with `HeldDraw::opacity` below 1: a screen door that moves each frame, which the
frame's TAA-U averages to a see-through gun. Through a tap of +attack the hand keeps holding the
quick weapon: the ghost turns solid in 0.06 s, fires, stays solid 0.15 s more and eases back to the
ghost over 0.25 s while the kept weapon comes back unseen, so no weapon switch is drawn. +attack2
switches as any weapon key does. Test: `tests/shooter_quick_weapon_test.cpp`.

### Weapon groups

The number keys pick from groups of weapons instead of one weapon each, on the client
(`genres/shooter/weapon_groups.hpp` for any shooter, `client/held/weapon_groups.hpp` the game's
wiring), so it works in the window's own match and on any server joined.

| Cvar | Default | What it does |
| --- | --- | --- |
| `cl_weapongroups` | 0 | 1: a number key whose group is set picks from it |
| `cl_weapongroups_1` .. `cl_weapongroups_9` | empty | the key's weapons, best first, by weapon key; empty: the game's own group; `0`: no group (the key picks its own weapon) |

Quake's groups are 1 `7 6` (the rocket launcher, then the grenade launcher), 2 `8` (the
beam gun), 3 `3 2` (the shotguns), 4 `5 4` (the nailguns), 5 `1` (the melee weapon); keys 6 to 8
have none, so they still pick their own weapon. Quake II's, by its own keys, are 1 `8 7 6` (the
explosives), 2 `10` (the railgun), 3 `3 2` (the shotguns), 4 `9 5 4` (the rapid-fire guns), 5 `1`
(the blaster) and 6 `11` (the BFG). A key asks for the best weapon of its group carried with a
shot's ammunition; pressed again within 2 s it asks for the next, round to the first. The number
key's `impulse` (the default binds) is read as the group, before the quick weapon sees it.

The HUD's `wgroup` element, in every look (moved and sized by its `hud_wgroup_*` cvars), is a column
on the right edge: on a key it opens to the group's weapons carried, best first, the one asked for
framed; the attack, or 2 s without a press, folds the others down into it over 0.2 s; folded it
shows the weapon in hand alone, with a gold `+` while its group holds another weapon carried. A
weapon without ammunition shows faded. Test: `tests/shooter_weapon_groups_test.cpp`.

## Labs

Every row lands its labs (G9), and every lab runs headless in the container:

| Lab | Kind | What it shows |
| --- | --- | --- |
| `pak` | sim | Archives mounted in order, every file's winner, lookup cost; digest of the file table |
| `bsp` | picture | A map from above: leaves, the PVS of a point, hulls, entities; lump sizes and limits |
| `qc` | sim | A progs run: the test program's statements and calls per function at five sizes (a heatmap), builtins hit, a fault's QC stack trace, opcode throughput by group (a box chart) (built, M18c) |
| `pmove` | scenario | Scripted movement on fixture maps: ground acceleration, air control, strafe jumping, bunny hopping, stairs, ramps, water; trajectories charted against the committed recordings (built, M18o1) |
| `framemove` | scenario | The original player move (`genres/shooter/framemove.hpp`) against its 35 recorded scenarios (`tests/golden/shooter_framemove.txt`) over the classic move's scenes: each scenario's worst position and velocity error and first step out, a chart of the worsts, every path from the side over the scene's brushes (built, M18s3) |
| `se-loop` | scenario | The classic loop on the test arena: two clients over latency and loss, a rocket, a bouncing grenade, a door a player blocks, a plat; the program's events and the loop's counts, paths from above and the side, the door and the plat against the clock, the prediction's corrections; the thrown entities against their recorded vectors (built, M18o2) |
| `se-parity` | scenario | The same scripted inputs through our movement and an existing server's, measured against each other within a tolerance (`--server` and `--ours`; without them "not run" with its commands; the parity hall map, built, M18e) |
| `se-baseline` | scenario | The baseline mod compiled from its sources and played by bots on the arena with its door and plat: the build's counts, frags and deaths, obituaries by weapon, pickups, every path and missile from above, the frags and the movers' heights against the clock (built, M18d) |
| `se-mod` | scenario | A mod (the test mod, or a player's progs from `--progs`) played by bots on the test arena to its time limit: the hooks it was called on, the builtins it called, frags, every path from above, the hooks' timeline (built, M18p) |
| `se-campaign` | scenario | A single-player program (crc 5927: the player's own from `--game`, or the test mod's single-player stub) on its layout table: the program, the layout check entry by entry, the builtins it declares against what the server installs for its form, whether the full game's packs are there; the two forms' offsets compared name by name, the autoaim on the arena from the side; the campaign host on the campaign stub (a level change, a restart: the parms and runes carried) and, with `--game`, on the pack's own map (`--map`, `--skill`, `--then=changelevel e1m2`, `--forward` and `--yaw`: the player walked on the server's move; the monsters and secrets counted, the faults, the player's parms; `--exit=1`: the player stood in the map's exit, the level's end read as the window reads it, the attack held on to the next map; `--fire=1`: the attack held on the walk; the client data on the walk charted: the ideal pitch, the punch, the health and every blow; the effects on the walk counted by kind, and anything left unread; `--save=<s>`: the game saved after the walk, loaded into a second campaign and both walked on that long with the same commands, their digests compared every frame and charted as `save-continue`; then the classic text save written, read into a third campaign and written again (the same text?), and that game walked on beside the original: its faults, the players' distance, the entities live; on the stub always: a save after the restart run on 200 frames) (built, M18s1 to M18s5) |
| `se-coop-episode` | drive | A co-op episode played through on the player's own pack (`--game`; without it the coop hall with an exit): a leader bot finding each map's way out (`shooterbots/way_through.hpp`) and companions beside him, map after map; a row a map (out or not and how long, the monsters and who killed them, the deaths, the companions' share of the time near him, what his plan went for), each map from above with everyone's track, the exits and the kills, the leader's changes of plan (`--plan=1`) and a digest of every frame (`--first`, `--maps`, `--map-seconds`, `--skills`, `--leader`, `--seed`) (built, M18s6a) |
| `se-coop` | scenario | Co-op companions beside a scripted leader on the coop hall (our campaign in coop: the arena with a button, coop starts and monsters): the trails, the monsters and where each fell from above, each companion's distance from the leader against time (his waits shaded, the button, the door and the kills marked), a ribbon of each one's mode and idle act against the leader's legs, and how near it kept, its kills, its held shots and its idle acts tabled (`--skills`, `--traits`) (built, M18s6a) |
| `mod` | scenario | The engine's own C++ mod format: the sample mod's match beside the plain match (the loader's verdict, rockets, bounces, the mod's log, both matches' missiles, the rocket's distance and the grenade's height), and the modded match replayed to the bit (built, M52a) |
| `se-server` | drive | Eight bots deathmatch on a free map for a minute: frags, items, the server's frame cost, its digest |
| `se-nav` | scenario | Where a player can go on a map by the player move's own proof: the nav graph from above to scale (the floor shaded off the point hull, every node and link by kind, what a mover closes), the quickest routes as the proofs moved a player, from above and the side; on the nav course and the test arena (built, M18r1) |
| `se-way` | scenario | Ways found on a map with no bot map (`kits/shooterbots/way.hpp`) and played to their ends by the game's own move: trips between its starts and items, how many have a way, how many he walks to the end and at the first asking, which door shuts off the rest (then opened and tried again), what a first look and a trip cost, the made nav's routes beside them, and the trails from above; the lab's own map, or a pack's (`--game=<basedir>/<folder> --as=q1\|q2 --map=a,b`; `--trip=N` one trip leg by leg) (built, M77df) |
| `se-pilot` | scenario | Whether the pilot plays a nav route through the move as fast as the graph proved it: every course route with plain and human hands, the trails from above coloured by mode, times against proven, the strafe jump's speed on a straight, the human axes against a person's bands; on the server's arena the pilot in a bot slot through the door, up the plat and barring the door shut from the east (built, M18r2) |
| `se-senses` | scenario | Whether a bot sees only what a player's client could and aims by its skill: on the server's arena a seer and a runner visit the goals once per aim skill; the trails from above with a sight line every quarter second it saw, the aim's error against time, how often it saw when a line joined them, the error's median and p90, the reaction and the goals kept (built, M18r3) |
| `se-bots` | scenario | Whether fighters play the baseline mod's deathmatch like players: four fighters on the arena, the trails, items and deaths from above, each one's mode through the match as a strip, the frags against time, and a table of frags, deaths, shots, pickups, switches, the share in each mode and the weapon held most (built, M18r4) |
| `se-moves` | sim | A demo's player followed through a real map (`--file`, `--player`, `--map` or `--basedir`): the map as a wireframe from above and at an angle with his path coloured by speed and his jumps marked chained or not, the longest chain close up with the view's ticks, the chain's speed and turn against the most the move allows, a chase view from inside the map and its GIF, every player's hops tabled, the lag and ground-frame histograms; on the fixture halls without a demo (built, M18r12) |
| `se-hop` | scenario | The demo player's longest trips replayed by the pilot from his start and speed: walk, strafe, the expert hop, the average's simple hop, the hop with human hands, the ideal hop, each one's time and hop reading against his; the trips from above and from inside; trips his time beats the bots' by a quarter flagged as tricks or shortcuts (built, M18r12) |
| `se-kills` | sim | Kills and rocket flights compiled from many demos of one map (`--dir`, `--map`, `--weapon`): every kill as a line from killer to victim over the wireframe, added up into a density, from above and at an angle; the GOLD SHOTS (killer and victim in the same `--cell` cubes at least `--gold` times) as numbered arrows with their xyz tabled; one small map a weapon; heat of deaths and of rocket and grenade landings; every flight, hit or miss, with the lanes flown most; the top gold shot from inside the map; distances by weapon; `kills.tsv` and `gold.tsv` for a bot's tables; four scripted matches on the fixture halls without demos (built, M18r13) |
| `se-lobby` | sim | The warmup on the listen server: bots seated on teams, the free roam, ready, break, the countdown and the map restarted for a clean match (built, M18q1); later clients find a hosted game on the LAN and through the rendezvous, fill the lobby, chat, start, play and return, and a dedicated server outlives the client that started it |
| `se-net` | sim | Compatible and native clients on the simulated network under every preset: bandwidth, prediction errors, corrections (the compatible server half built, M18g: scripted clients under every preset, bytes a second, loss, downloads, the digest) |
| `se-interop` | drive | Our client and server against existing programs on loopback (cache-gated like `se-parity`; a stub reporting "not run" with its commands, M18g) |
| `se-weapon-fx` | picture | Every weapon's effects in the window's frame, classic beside enhanced: the player handed every weapon, aimed at the wall nearest 9 m off, each weapon fired and pictured after its shot (a launcher's after its blast), from the eye and from a camera beside the line of fire; the fixture halls, or a pack's map and its own weapons with `--game` (private); the births, the blasts and the beams each look drew |
| `se-client` | picture | The `shooters_edge` window's frame without a window: the fixture halls from a pack, the baseline mod as a listen server, a rocket jump; the frame from the player's eyes with the weapon in hand, the HUD and the effects at the spawn, the blast (its sparks, light and red flash) and the top of the jump; the rise, the health it cost, the effects thrown and the shots the hand saw (built, M18h first slice) |
| `se-world` | picture | Named views of free maps in both looks, with captions |
| `se-models` | picture | The things a map places, as the window draws them: the armour, a health box, an ammo box, a weapon, a torch or a flame, the quad, the shield, another player in his colours and one holding both powers, each from a clear spot near it in both looks; a lift lowered and up, a door shut and open (M18i6); the things placed by kind and the light under each (built, M18i3; `--pak` and `--map` for a pack's own maps) |
| `se-menu` | picture | The main menu's pages in the modern look and in the classic look (the fixture's pictures, or the player's pack with `--pack`), every row the game cannot do yet dimmed, classic-enhance's menu under OPTIONS; at desktop, wide and phone sizes; the campaign's screens (the intermission, a finale typed part way, the solo scorebar with the level's figures) and a match's scoreboard (the players, the teams, the large game) in the engine's type, the fixture and the pack (built, M18k2, M18k3, M18s4) |
| `se-audio` | sim | Sounds of a scripted fight rendered, metered and written as WAV |
| `se-viewmodel` | picture | The game's eight free weapons in first person on the engine's corridor stage: every one held at rest, each fired in the dark lit by its own muzzle light, the shotgun switched to the rocket launcher, and the player's view-model cvars; each weapon's share of the picture, its muzzle on the screen, its flash's lift and the switch's time (built, M48d) |
| `se-ambient` | sim | A walk through rooms under sky and by water: the ambience by leaf charted, mixed and written as WAV (built, M18j2) |
| `se-demo` | sim | A demo of any format read headless (`--file` a real one, plain or gzip): the recording's counts, every player's path from above, each one's health and the view's over the demo's clock, a table of who played (built for reading, M18h); then seeked and re-recorded, with the digest of its frames |

## The `ge` tooling it needs

The port is also a test of `ge` (G6). These are the commands an agent will need to iterate on
it quickly; each is added to `ge` as the row that needs it starts, and any further gap found
during the work is added when it is found and recorded in `docs/goals/ge-backlog.md`.

| Command | What it answers |
| --- | --- |
| `ge pak ls/cat/extract/build <archive or dir>` | What a search path holds, which archive wins a file, a file's bytes; a fixture pack built from a directory |
| `ge bsp info/ents/shot <map>` | A map's lumps and limits, its entity lump as text, a top-down picture of leaves, PVS from a point and hulls, all on the CPU |
| `ge qc build/disasm/run/trace/profile` | Compile QC, disassemble a progs, run a function headless, trace a step's QC calls with arguments and results, time every function (`disasm`, `run`, `trace` and `profile` built in M18c; `build` in M18d) |
| `ge qc diff <progs-a> <progs-b>` | Which functions and fields changed between two builds of a mod |
| `ge server --map=<m> --for=<s>` | A headless dedicated server, its input log and digest, for `ge replay`, `ge state` and `ge diverge` |
| `ge demo info/frames/shot/diff <demo>` | A demo decoded to text frame by frame, a frame pictured, two demos compared to their first difference |
| `ge net inspect --protocol=classic <pcap>` | A capture decoded as the classic protocol's messages (the net channel, every server and client message, the deltas) |
| `ge pmove [<scenario>]` | A recorded movement scenario's trajectory as a table (each line's recorded origin beside the classic move's and the engine row's errors, the worst of each against the tolerance) and, with `--chart=<prefix>`, its path from above and from the side and the errors by command as SVG and PNG; no scenario lists the recording's (the shooter plugin's `shooter` tool, `genres/shooter/pmove_tool.hpp`) |
| `ge bot run/compare/sweep` | Bots on a map for a time, two bot builds or profiles against each other, a knob swept; frags, humanness and the decisions behind a fight |
| `ge console <server> "<command>"` | A command or cvar run in a headless server or client, its output returned |
| `ge play` with angle axes | An agent at the controls of a first-person game: look angles on the protocol's grid, the usercmd's milliseconds, several players a run |

## Rows

The roadmap rows are `docs/goals/M18*.md` (M18 and its lettered rows), after Fall Line. The order:
content (M18a) and the map (M18b) first, then QC (M18c, M18d), movement (M18e), the game loop and
multiplayer mods (M18o, M18p), the server (M18f) and its bots (M18r), the compatible protocol (M18g), the client (M18h), the picture (M18i), sound
(M18j), input and the 2D layer (M18k), hosting and the lobby (M18q), the modern features that need all of it (M18l), the
single-player campaign and the movement setting (M18s), the classic games as profiles (M18t) and what can wait (M18m).
