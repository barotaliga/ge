---
name: window-recipes
description: "Use to drive a game's WINDOW with no one at the keyboard in gameengine2: a recipe (a cfg run with +exec) that joins a server, opens menu pages, presses keys, reads the page back as text and takes screenshots, then quits. Owns the recipe commands (the console's `sleep`, Shooter's Edge's `menu_press`, `menu_select`, `menu_bind`, `menu_list`, with `screenshot` and `condump`), the runner scripts/run.sh, the recipes kept here (SERVER SETTINGS read and changed), and checking a menu against live or local servers (a local QuakeWorld or Quake II server, files that match the server's). Load it before asking a person to click through a menu or to look at the screen."
---

# Window recipes

A RECIPE is a cfg that drives the window as a player would: the console language and nothing
more, run with `+exec`, so it needs no build of its own and works for any game the window loads.
`docs/console.md` § Recipes is the reference; this skill is the procedure. Ask a person to click
or look only when a recipe cannot answer (sound, feel, a GPU fault the picture does not show).

## The commands

| Command | What it does |
| --- | --- |
| `sleep <seconds>` | The rest waits that long in wall time (the window's clock). Use it, not chains of `wait` |
| `menu_options`, `menu_main`, `pushmenu <page>` | A page opened directly |
| `menu_select <item>` | The item with that id focused and pressed (ids from `menu_list`) |
| `menu_press <key>...` | Keys, one a frame: `up down left right enter escape del refresh space` or a letter; `space` is SPACE on DEMOS and JOIN A GAME, `enter` elsewhere |
| `menu_bind <key>` | The key a CUSTOMIZE CONTROLS row is waiting for (`menu_select c6`, `sleep 1`, `menu_bind shift`): any key `bind` names; `escape` leaves the row, `backspace` clears it |
| `menu_list` | The page up as text: `>` focus, `-` disabled, `id "WORDS" = value -> page` |
| `entlist [radius]` | The entities in view, nearest first: number, model, origin, distance, frame, skin, effects, alpha, scale |
| `enthide <number\|model>...`, `entshow [...]` | Those entities left out of the picture, or drawn again (none named: all) |
| `screenshot <name>` | The next frame as a picture in the game's `screenshots/` |
| `condump <name>` | The console's lines to a file: the recipe's whole record |
| `connect`, `disconnect`, `quit` | As a player types them |
| `togglewarmup`, `toggleready`, `team switch`, `addbot`, `removebot`, `start` | The lobby's keys as words (F4, F1, F2, F5, F6, ENTER): a listen game that opens on its lobby (Quake II's `base1`) needs `togglewarmup` before the map shows |
| `sv <cvar> <value>` | A setting on the window's own server (`sv sv_cheats 1` before `cmd setpos X Y Z`) |

Arguments are cvars set before the recipe (`+set recipe_server host:port`), read as `$name`.
`sleep` and the `menu_` recipe commands exist only when the window starts with `-recipes`
(`run.sh` passes it); without it each is an unknown command, so a player's cfg never reaches them.

## The loop

1. Build the window: `cmake --build --preset release --target se`.
2. Pick or write a recipe (`recipes/` here). Read pages by id with `menu_list` first, then
   `menu_select` by id: ids are stable, counted `down` presses are not.
3. Run it: `.agents/skills/window-recipes/scripts/run.sh <recipe.cfg> --game=q1|q2
   --basedir=<dir> recipe_server=<host:port> --out=<name>`. It prints the console's dump (each
   `menu_list` page in it) and the screenshots' paths.
4. Judge from the text first, then the picture. Put both on the report's page.

## Rules that cost a round each

- **The main page goes away by itself.** A window that starts with no map opens its main page;
  a recipe's `map`, `playdemo` or `connect` closes it, as the same words typed in the console do,
  so a recipe never presses ESCAPE to see the game (`menu_press escape` after them would open
  the menu again). A picture with the page over the game is a bug: say so.
- **Give the window time.** The first `sleep 3` lets the window open before `connect`; a join takes
  10 s or more on a stock server (the map, the model checks, a match mod's greeting).
- **Match the server's files.** A stock QuakeWorld server checks the map's checksum and drops a
  client whose map differs, saying "Map model file does not match". A rerelease install's maps
  are not the originals: join with the game's `fs_basedir_<id>` set to the server's own files (`--basedir=` here).
- **A change on a public server is felt by its players.** `server-settings-change.cfg` is for a
  server of your own only; on a public one run the read-only `server-settings.cfg`.
- **A sleeping recipe holds every other word.** While it sleeps, a bound key's words and any word
  that runs another (`tell_target`, an alias) wait behind the whole recipe, `quit` included, so they
  look dead. To test keys, end the recipe at `connect` and bind the rest (`screenshot`, `condump`,
  `quit`) to keys pressed with `xdotool` once the server's log shows the join. On a first start, wait
  for the import's last line before `connect`, or the main menu stays up over the game.
- **Local servers first.** A local stock server (a QuakeWorld server with its match mod, a Quake II
  server) answers the same as a live one and can be changed freely. Start it only with the
  person's go-ahead when they have asked not to run it.
- **Escape is not always the menu.** In a level, `escape` may put a screen away first (Quake II's
  help computer). `menu_options` opens OPTIONS in every game.
- **A stray shape in a joined game: list, then hide.** `entlist 200` names what stands near the
  eye; `enthide` one number at a time, a screenshot after each, finds the one that draws it.
- **A recorded demo of a joined server may not draw its world on playback** (the console stays
  down over the title): rejoin and look live rather than trusting the playback.
- **The window runs in the container too**, under a virtual display with no sound device and the
  debug build's leak report off: `SDL_AUDIO_DRIVER=dummy ASAN_OPTIONS=detect_leaks=0 xvfb-run -a
  -s "-screen 0 1280x800x24" scripts/run.sh <recipe> --preset=debug ...` (SDL's `offscreen` video
  driver gives the GPU no surface). Read the page from `menu_list`'s text: a `screenshot` is
  written some frames later, so it may show a later state than the line before it.
- **The debug window enhances slowly.** The shareware pack took about an hour in the container
  (lightmaps about 7 minutes a map), and a map about 3 minutes to load from the cache: sleep 300
  after `map` before the picture, or the console still covers it. Classic enhance has no menu
  page: `enhance` starts a run and the console prints its end line, which `condump` keeps.
- **A menu's picture needs no enhanced map**: `r_quality=0 fs_enhance_auto=0` on `run.sh`'s line
  loads a map in about 10 s in the debug window (Quake III Arena's in two minutes or so).
- **A stock server is the owner's.** With no match mod a player has no word that changes a rule:
  the page turns the owner's rows only with `rcon_password` set, over the remote console. A stock
  QuakeWorld server may take only the hashed password (the window's `cl_crypt_rcon`, on by
  default) and logs "Bad rcon" for the password sent as it is.

## Recipes kept here

| Recipe | What it answers |
| --- | --- |
| `recipes/server-settings.cfg` | OPTIONS ▸ SERVER SETTINGS on a joined server, read and pictured, nothing changed |
| `recipes/server-settings-change.cfg` | The same, the second row stepped once and the page read back (own servers only) |
| `recipes/server-settings-owner.cfg` | A stock server with no match mod: the owner's rows dimmed, then turned with `recipe_password` over the remote console and read back (own servers only) |
| `recipes/enhance-and-play.cfg` | A loaded install enhanced (`enhance` in the console; its end line in the dump), then `recipe_map` started from the cache; rerun until the run's end line shows (the run resumes from its journal) |
| `recipes/menu-pages.cfg` | Every page of the modern menu and the ESCAPE page in a level, a picture and a listing each (`recipe_map=dm3 recipe_wait=10 r_quality=0 fs_enhance_auto=0 --timeout=400`) |
