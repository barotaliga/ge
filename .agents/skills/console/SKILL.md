---
name: console
description: "Use for settings, cvars, cfg files and the console in gameengine2 or a game on it: engine/console (cvars and their tiers, the console language, aliases, scripting, binds, cfg_save and the startup order, the drop-down console's model), a game's cvars (GameSpec::cvars, Fall Line's cfg/cvars.hpp), naming a new setting, ge cvar and ge cfg, and the `console` lab. Load it before adding a setting, a console command or a bind, or when a cfg does not do what it says."
---

# The console

Every setting a person may change without a rebuild is a CVAR, and every cvar is set from text:
a cfg file, the drop-down console, the command line's `+set`, or the server. The design and the
whole language are [`docs/console.md`](../../../docs/console.md); the roadmap is `docs/goals.md`
§ M21. `engine/console` is `ge::console` (target `ge_console`, no platform, no clock).

## Adding a setting

1. **Decide its tier first** (docs/console.md § Tiers). Does a player choose it (the picture, the
   sound, the camera, the controls)? `kArchive`. Does the server decide it for everyone (the
   rules, the map, the tick rate)? `kServer | kServerInfo`. Does it only make sense while
   developing (fake lag, a debug draw)? `kCheat`. Is it read once when something is made (the
   window, a pipeline)? add `kLatch`. Anything else stays a constant in code: not every number
   is a setting, and a setting nobody will tune is noise in `cvarlist`.
2. **Name it** by its owner's prefix (docs/console.md § Names): `sv_` `cl_` `r_` `s_` `vid_`
   `in_` `m_` `net_` `con_` `hud_`, then the thing in one short word, abbreviated when long
   (`r_shadowsize`, not `r_shadow_map_size_texels`). `ge cvar ls <prefix>` shows the neighbours;
   match their style.
3. **Bind it to the struct the subsystem already reads** (`cvars.bind(spec, &settings.field)`),
   so the subsystem never includes the console and reads its field each frame for free. Give the
   range (`min`, `max`, the kind) and a `help` phrase with the unit: `help <name>` and
   `ge cfg dump` print it, and that is how a player meets it.
4. **Register it where the game registers its cvars** (Fall Line: `games/fall_line/cfg/cvars.cpp`),
   which is both the app's and the play executable's, so `ge cvar` sees it. Engine subsystems
   offer an `add_<subsystem>_cvars(Cvars&, Settings&)` the game calls.
5. **Register it in its layer and declare a name another layer has** (docs/console.md § Layers):
   `CvarLayer guard(cvars, "shooter")` around a plugin's registration, the game's layer around a
   game's. A name a lower layer already registers is `.overlap = Overlap::same` (one setting, the
   game's default) or `Overlap::own` (the game's own meaning), never left undeclared: that is a
   clash, nothing is merged, and a window's census test fails (Shooter's Edge's
   `tests/shooters_edge_cvar_layers_test.cpp`). What a classic game means by a name comes from its
   source, read (`porting/shooters-edge/cvar-meanings.md`), not from the name.
6. Test it the way `tests/fall_line_cvars_test.cpp` does: a cfg line reaches the field (after
   `apply_latched` when latched), and a client refuses a server's cvar.

## The reference manual

Every setting, command and flag reaches the player's manual by itself (docs/console.md § The
reference manual, `make manual`): give each a help phrase a player reads, register commands on the
console (not in a game's own dispatcher), and add a launch flag to its program's flag table.

## Changing the language

The fixtures in `tests/golden/console_script.txt` ARE the language's specification by example.
A new command or a changed behaviour adds or moves a fixture: write the cfg, run
`GE_GOLDEN_WRITE=1 build/debug/tests/console_script_test`, read every moved line in the diff,
and say in the PR why each is right. `docs/console.md` lists every built-in command; keep it in
step.

Commands live by subject: variables, aliases, files (`console_builtins.cpp`), scripting
(`script.cpp`), binds (`console_binds.cpp`), the drop-down console's own (`view.cpp`). A command
whose words must not be expanded when it runs (it stores a body to run later) is `kNoExpand`;
a command a server may stuff into a client is `kStuffable`, and nothing that touches the
player's files, binds or archived cvars is.

## Which config set it

`cfg_trace` and `cfg_trace <name>` (`trace.hpp`, docs/console.md § Which config set it) answer it
in the running program: use them before reading configs by hand. A new way for a value to move
that is no `Cvars::set` (a direct `store`) must tell the trace (`Cvars::traced`), or the answer
says the game moved it. A game's mode that overrides a setting says so with `set_idle_note`. From outside the
program: a game's CLI, `settings trace <name>` and `config try <config>` (docs/gamecli.md § The player's configs).

## Checking a cfg

`ge cfg check <file>` runs a cfg in a fresh console of the game and lists every unknown command,
refused set and name nothing reads as findings at file:line (with `--server` for a server's
cfg). `ge cfg exec <file> --cmd="..."` says what it changed. `ge cfg dump --out=my.cfg` writes
every player setting, commented, to start from.

## Looking at the console

`make lab LAB=console` pictures the drop-down console (down, down in each of the ten charsets,
sliding, closed with the notify lines, and autocomplete's list, selection and value prompt) from the same `ConsoleView` model the
app draws. The pixels come from `ui::draw_console` (`engine/ui/console.hpp`), the draw list the
GPU's 2D pass draws in the game, so a change to the console's look is made there, in its
`ConsoleStyle`, and nowhere in the lab. Change the view, run it with
`--tag=before` first and `--compare=before` after, and look at the three pictures.

Over the game's own frame, `make lab LAB=world ARGS="--views=vista --moments=15"` adds a
`console` still: the console down over the last scene, drawn by the 2D pass after post as the
window draws it. The keyboard's path (tilde, typed text, the edit keys, the binds) is
`ui::feed_console` (`engine/ui/console_keys.hpp`), held by `tests/ui_console_keys_test.cpp`: a
window or a lab that drives the console feeds it the input layer's queue and nothing else.

The console's letters are the charset `con_font` names (`ui::charset_font`, a grid `ui::Font`
built from the charset's atlases; `tests/ui_charset_font_test.cpp`). A `ConsoleStyle::font` set
by the caller wins over it. A pixel charset draws at a whole multiple of its grid, so it can stand
taller than the style's text size: `draw_console` sizes its rows from the font's drawn height,
never from the style alone.

## Rules learned

Promoted from the lessons (`skill-reflection`): each held once in a real change, now always true.

- `Args::rest` keeps the quotes the player typed; take a[1] for one quoted argument.
- Only a button takes a +; tell a player the bare command.
- A shared cvar takes its default from the game's settings, and its words follow.
- A config feature lands with a player in the corpus that uses it.
- A game wraps an engine command by keeping its fn, not by copying its body.
- A meta-cvar sets values under the explicit ones; a set outside code is explicit.
- A series' one config saves each setting with its value outside the loaded game.
- A cvar lives at the layer of everything that reads it; a game extends the engine's struct.
- A game's setting whose values mean other things binds an override field, not a synonym.
- A game's own command is our command under our name, the game's spelling a layer synonym.
- `msg_trigger` fires only on lines the game feeds it, each with its level.
- A Quake mod's default.cfg in its pack runs as what it adds; its quake.rc gives only the title's demos.
- A saved setting is written by its name, so a gone name leaves the next save.
- A preset command takes a word of its own by being wrapped, not by growing the engine's.
- A cvar added in code is a number unless its spec says text, and a fallback reader comes last.
