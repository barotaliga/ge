# The console and cfg files

Every setting a player, a server's owner or a developer may change without a rebuild is a
**cvar** (a console variable), set from text: a cfg file, the drop-down console, the command
line's `+set`, or the server. A cfg is a plain text file of commands, one a line (or several
split by `;`), that a player writes, keeps and shares. The language is the engine's
(`engine/console`, `ge::console`), so every game on the engine reads the same cfgs. The roadmap
is `docs/goals.md` § M21; the procedure for adding a setting is the `console` skill.

## Names

A cvar's name is short, lower case and starts with the prefix of whoever owns it. After the
prefix comes the thing in one word, abbreviated when it is long: `r_shadowsize`, not
`r_shadow_map_size_texels`. Every name follows one pattern (row M21g, `docs/goals/M21g.md`):

1. **The prefix is the category, and holds only it** (the table below).
2. **A sub-setting extends its parent's full name with `_`**, so Tab completes a family to its
   parent and lists the rest: `r_particles` → `r_particles_scale`, `r_blood` →
   `r_blood_amount`, `r_viewmodel` → `r_viewmodel_fov`.
3. **A switch is named for what it turns on** (`cl_predict`, not `cl_nopred`).
4. **One thing is one setting**: never two settings for the same job.
5. **A classic game's spelling is that game's synonym** (§ Synonyms): when one of our names that
   a classic game also spells so is renamed, the old spelling stays in that game's layer. A game's
   own setting keeps the game's own name; a key the classic protocol or its mods read (`name`,
   `rate`, `deathmatch`, `pm_*`) keeps it too.

| Prefix | Owner | Examples |
| --- | --- | --- |
| `sv_` | the server's rules, decided for everyone | `sv_seed`, `sv_hour`, `sv_weather`, `sv_maxclients`, `sv_cheats` |
| `cl_` | the client: prediction, what it asks of the server, its weapon keys, chat | `cl_view`, `cl_run`, `cl_updaterate` |
| `v_` | the first-person view's motion and tints: bob, roll, kicks, sway, the tints | `v_bob`, `v_rollangle`, `v_kickpitch`, `v_blend` |
| `cam_` | every camera but your own eyes: the chase camera, the one following a player watched | `cam_chase`, `cam_dist`, `cam_autotrack` |
| `demo_` | demos watched and recorded, and the video made of one (the relay is `tv_`) | `demo_clock`, `demo_info`, `demo_speed`, `demo_video_fps` |
| `r_` | the picture, the held weapon among it (`gl_` is not used) | `r_bloom`, `r_taa`, `r_scale`, `r_picmip`, `r_viewmodel_fov` |
| `s_` | the sound | `s_wind`, `s_effects`, `s_mute` |
| `vid_` | the window and the display | `vid_width`, `vid_height`, `vid_vsync` |
| `in_` | input devices | `in_joystick` |
| `m_` | the mouse | `m_pitch`, `m_yaw` |
| `net_` | the network's plumbing, mostly for developers | `net_fakeloss`, `net_fakelag` |
| `con_` | the drop-down console | `con_height`, `con_speed`, `con_chat` |
| `hud_` | the HUD | `hud_scale` |
| `scr_` | the screen as a whole: its overlays and the screenshots taken of it | `scr_levelstats`, `scr_format`, `scr_quality` |
| `fs_` | the files: which game is played, where each is installed, where the player's own files go, the shell's own config files | `fs_basegame`, `fs_basedir_q1`, `fs_artifacts_basedir`, `fs_autoexec` |
| none | a few names everyone knows | `name`, `rate`, `sensitivity`, `volume` |

`ge cvar ls <prefix>` lists a game's cvars with a prefix; a new name matches its neighbours'
style.

### Synonyms

A setting other software already knows by another name (a classic game's `maxclients` for
`sv_maxclients`) gets that name as a SYNONYM, never as a second cvar that could disagree:
`Cvars::add_synonym(name, target)` makes `find`, `set` and the console's query and set by the
synonym reach the target. A live setting's name is refused; a retired one's (dropped with its layer,
or `set` by hand and removed) is free. `add_synonym(name, target, part)` names one word of a setting that
holds several, space-separated (`flood_persecond` for the second word of `sv_floodprot`'s
`"N S T"`): setting it replaces that word and sets the whole, and querying it shows the word and
the setting it is part of. `add_mapped_synonym(name, target, values)` names a setting whose values a
game writes its own way: each of the game's values stands for one of ours (QuakeWorld's
`cl_nopred` 1 is our `cl_predict` 0). Setting it writes the mapped value and prints both,
`cl_nopred 1 (cl_predict: 0)`, so the player sees the setting it reached; querying it reads ours back in the
game's words and lists the map; a value the map lacks is refused with the values it takes. A
config's line sets it silently. `add_scaled_synonym(name, target, scale, cheat)` names a game's
spelling in another unit (Quake II's `fixedtime` in milliseconds is `host_framerate` in seconds
times 1000): it prints and reads the same way, and with `cheat` it is refused by that name while
cheats are off, and what it reaches goes back to its default when they go off.
`add_inverse_synonym(name, target, scale)` names one that runs the other way: its value is
`scale` over ours (a game's brightness where higher is brighter is 1 over our `gamma`, where
lower is); 0 is refused. A game's setting that must write others when it moves (a video mode's
number writing the window's size) puts `Cvars::on_change(name, fn)` on it: `fn` runs after each
change of the value, whoever set it, and is the game's to clear when it goes if the cvar is not
its own. the setting it is part of. A synonym is refused when its name is a cvar of its own, the target
does not exist, or the name already stands for another setting. A server game lists its names
in `ServerGame::names` (`docs/servers.md`).

**`con_synonyms` (0, 1, 2) switches every synonym at once**, setting and command synonyms alike
(`Cvars::set_synonym_level`). At 1, the default, they work and a save writes each setting by the
name the player last set it by (`Cvar::spelled`), so a config written with another client's names
keeps them. At 2 they still work, typed and in configs, but completion and its notes leave them out
and a save writes the game's own names, so a player's configs move over to them. At 0 only the
game's own names work: a synonym is an unknown name. A game's own meaning of one of our commands
(`add_command_own`) is not a synonym and always runs. "Synonym" is the word because an alias is
the player's own command (`alias`).

### Layers: one name, one meaning

A program registers its cvars in LAYERS: the engine's first, then a genre plugin's, then the
game's (`CvarLayer guard(cvars, "shooter")`; a registry starts in `engine`). Each cvar keeps the
layer that registered it. When a later layer registers a name an earlier one has, its spec says
what the two are (`CvarSpec::overlap`):

| `overlap` | Meaning | What happens |
| --- | --- | --- |
| `same` | One setting: the same effect, units and direction | The later layer's default, help, values and range replace the earlier's; both fields are written; a value the player set stays. Another `kind` is refused as a clash |
| `own` | The game's own setting under that name: another meaning | The earlier setting is set aside, unreachable while the layer lasts; the name means the game's |
| `none` (the default) | Not declared | A CLASH: nothing is merged. The earlier cvar stays, the later field is never written, and `Cvars::clashes()` records it (`clash_text` says what to do) |

`Cvars::drop_layer(layer)` takes a layer away, as when a window loads another game: the layer's
own cvars are retired (hidden from every lookup, `cvarlist` and the catalog; registering the name
again revives it at the same address) and what it replaced or set aside comes back with its value.
A command has synonyms too (`Console::add_command_synonym(name, target)`, registered in the
cvars' current layer); `Console::drop_layer` takes a layer's cvars, setting synonyms and command
synonyms away together. When the layer of a `same` row is dropped, a value the player set stays (one setting) and an unset
one goes back to the earlier layer's default. A player's value equal to the first layer's default, but not to
the loaded game's, is saved as `set <name> <value>` (`Cvar::default_chosen`), and stays saved while any game is loaded. The same layer registering a name twice gets the
first, as it always did. Clashes are never printed to a player; a test fails on them. The rule
for placing a setting and declaring a name, and another game's spelling of one of ours as a
synonym, is `docs/porting-games.md` § One name, one meaning.

**The game's own defaults** (`Cvars::begin_defaults`, `keep_defaults`). A game's own files (its
`default.cfg`) may set another value than the one registered. A program that loads a game calls
`cvars().begin_defaults()`, runs the game's own files, calls `cvars().keep_defaults()`, and then
reads the player's configs. What those files set is that game's default: a save leaves it out, the
next game's `begin_defaults` puts the registered default back, and `reset` goes back to it. The
player's choice of the registered default over it is saved as `set <name> <value>`, and a value one
of the player's configs says stays saved even where the game's files set the same. `console::start`
makes both calls itself for an order with a `keep_defaults` step.

**A settings pack is defaults too** (`Cvars::defaults_from`). A pack of settings the player turned
on is a layer over the game's own files: between the two calls the program names it
(`cvars().defaults_from("nQuake")`) and runs its files. Its values are defaults, never the player's,
and everything the player sets stands over them. An answer then says both defaults, and marks both
in the list of values:

```
"r_muzzleflash" is "1" (default, nQuake default "0")

  0: off (nQuake default)
> 1: on (default)
```

A pack may also say what a map named with no rules set is (`HomePreset::plays_match`): with
nQuake's settings on, `map dm3` in Quake is a deathmatch, and `deathmatch 0`, `coop 1`, `newgame`
or a menu's choice still give the single player's or a coop game.

**Saving one part** (`Console::save_text(SaveScope)`, `cfg.hpp`): the binds or not, and only the
settings of the layers a filter accepts, each with the value it has there (a set-aside `own`
definition's kept value; a `same` setting in the layer that first registered it). A series of
games keeps one config of every layer but the loaded game's, and each game a file of its own
layer (Shooter's Edge: `docs/porting-games.md` § One config for the series).

### Scopes: a game's own value

A series of games keeps one value per setting, and each game may keep its OWN value over it
(`Cvars::set_scope`, `cvar.hpp` § SCOPES). The scope is the loaded game's name (Shooter's Edge:
the game's folder, `client/window/cvar_layers.hpp` `game_scope`); `game` stands for the loaded one.

| Line | What it does |
| --- | --- |
| `<game>:<name> <value>` | That game's own value: shown while it is loaded, the common one kept for the rest. |
| `<game>:<name>` | Prints that game's own value, or says it has none. |
| `unset <game>:<name>` | Takes that game's own value away; the common one shows again. |
| `<name> <value>` typed, or on the command line | The common value; the loaded game's own value of it is given up. A game's own spelling typed does the same. |
| `<spelling> <value>` in a config | A game's own spelling (a synonym of its layer) read from a file is that game's own value, whatever order the file has it in; our name in the same file sets the common value under it. |

So a config may say `gamma 1` for every game and `vid_gamma 0.9` for the game that spells it so,
in either order. Only reading a file works this way; a value typed in the console or given on the
command line (`+gamma 1.2`), by an alias or a function it runs too, is the player's and replaces
the game's own. Saved, each game's own value is a
`set <game>:<name> <value>` line after the common ones; a split save sends the loaded game's
lines to its file and the others' to the series' (`SaveScope::scopes`).

#### Scopes in a file

Many lines for one game are said once (`engine/console/scope.hpp`), in any config file: a player's, a
server's, `scaling.cfg`, a hub's, a film's.

```
sensitivity 3          // every game
scope qw {             // QuakeWorld only
  sensitivity 4
  bind f "impulse 7"
}
scope q2 q3            // two games, to the next `scope` or the end of the file
fov 100
scope                  // everybody's again
```

- **A setting** in a scope is that game's own value, exactly `<game>:<name> <value>`; kept for a game
  that is not loaded. So the trace, a save, `<game>:<name>` and `unset` know no second form.
- **Any other command** (`bind`, `alias`, `exec`, `map`) runs only when that game is the one loaded,
  and is passed over quietly otherwise; so is a setting that only another game registers.
- **The names** are the game's folder and its id (`Cvars::set_scope_names`, `know_scope`; `GameSwitch`
  tells the loaded one's; Shooter's Edge: `know_scopes`, every game's id and folders, `qw` and `q1`
  being one game), `game` for the loaded one, and on a server its mods' folders too. A name
  no game has is a warning with its line, and its lines are passed over.
- **It ends with its file.** A file run by `exec` inside a scope starts with none; a typed line has
  none. The innermost scope counts; the `{` may stand on the line below.
- **An older config** reads as before: `scope` is only a scope with names after it, so an alias called
  `scope` still runs.
- **Saves** write `<game>:<name>` lines, never scopes: those are for files written by hand.
- **A tool** asks `scope_parts(text)` for every command with whose it is; `cfg_with` changes the
  loaded game's line where it stands, never reads another game's as everybody's, and adds no line
  inside an open scope.

#### Settings each game keeps for itself

Some settings say something of one game: the folders its demos are in are not another game's. Such a
setting is registered with `kPerGame` and is never a value the games share:

- **Set by its plain name** (typed, picked in a menu, by a command such as `demo_folder_add`) it is
  the loaded game's own value. Typed before any game loads (the command line), it is the next one's.
- **Saved** in that game's own file. A program with a config the games share and one of each game's
  saves the first with `SaveScope::per_game = left_out` and the second with `own`; one with a single
  file keeps `named`, each line under its game's name.
- **In a config**, `<game>:<name> <value>` is that game's. The plain name is the loaded game's in the
  game's own file (`Cvars::set_reading_own_config`) and an old save's common value in a shared one.
- **An older shared config** has the setting's one common value: `Cvars::give_shared_to(game)`, asked
  once the shared config is read, makes it that game's own and leaves the others the default. One
  registered with `kOldToAll` too goes to every game named beside it (favourite servers and a
  player's looks: a list cannot be told apart by game, and none should lose what it had). The
  line waits in the shared config under the game's name until that game loads and saves its file.
- **`cfg_trace <name>`** says which file each game's value came from.

Which settings: `demo_folders`, `demo_sources`, and JOIN A GAME's favourites and filters by mode and
mod (`sb_servers`, `sb_mode`, `sb_mod`), and in Shooter's Edge the player's `model` and `skin`
(`client/window/settings.cpp`; Quake's weapon order, `w_rank`, is a setting of Quake's layer). One is made so when the same value cannot be right for two
games, not because a player might like it to differ: `<game>:<name>` already does that for any setting.

**A named save is a pair.** Under a loaded game, `cfg_save <file>` writes the common values (and
other games' own) to `<file>.cfg` and the loaded game's own values to `<file>.<game>.cfg`;
`exec <file>` and `cfg_load <file>` read both (`console.hpp` `game_file`).

### Switching games (M106h6)

A program that loads several games (Shooter's Edge plays Quake, Quake II and Quake III) keeps
each loaded game's own settings in a layer on top of its own, takes that layer away when another
game loads and puts the new game's in its place (`console::GameSwitch`, `game_switch.hpp`). The
program keeps its layer names, what each game registers and what its settings bind to; the switch
is the same for any program.

- **The game's layer** is `game:` and the game's id (`layer_for_game`); a layer is a game's
  exactly when its name starts so (`names_a_game`). Before any game loads there is none.
- **The game's scope** (Scopes above) is its base folder's name in lower case, or its id when it
  has none (`scope_for_game`), set before anything of the game registers.
- **A game loading** (`add_game`): its layer and scope noted; the settings every game of the
  program shares registered in a lower layer the first time (found missing by one name, then kept
  across switches); the game's layer opened; the program's values that only some game sets reset
  (`GameSwitchCalls::reset_program`); every other game's kept state rested; the game module's own
  registration; and what follows it (`after`). Each name a game registers says how it meets the
  layers under it (Layers above); nothing is printed to the player.
- **Kept state**: a module's state that must outlive a switch (a log file and the sink it wraps)
  is a `KeptGameState` held by game id (`keep`, `kept`); while another game is loaded it is rested,
  and its own game's registration takes it up again.
- **The switch** (`switch_to`): the game layer there is dropped, the new game added, and the count
  of settings and names that moved returned (the ones dropped plus the ones gained).
- **A config in the series' meanings** (`read_in_series`): the settings whose value is the game's
  own (its own names, and names it set aside with `own`; a `same` setting's value is the series')
  are noted, the game's layer dropped, the config read, the game added again, and the noted values
  set back as local changes. So a shared config is read in the meanings every game shares, and the
  game's own values from an earlier config come back.

### A setting's words

Every cvar says what it does in ONE SENTENCE where one will do, two where it needs them and THREE
AT MOST for the hardest (`help`: a capital first, a full stop last; `kMostSentences`) and what each
value does (`values`), in one grammar `engine/console/words.hpp`
reads: entries `<pattern>: <meaning>` separated by `; `, a pattern a literal (`0`), a range
(`1..32`), `""` (the empty value), `N` (any number), `TEXT` (any text) or several of them
(`N N`), the default's meaning marked `(the default)`. A setting's name typed alone, and `help
<name>`, print the same ANSWER (`cvar_answer`): its value and default, the help, then each value's
meaning, the one its value takes now marked `> `; a command's `help` prints its usage (its help up
to the first `: `), the rest of its help, and what each value does where it has values of its own
(`Console::set_command_values`, as `r_quality`'s levels); a blank line sets the help apart, and a
last `Related:` line names the settings and commands that go with it: a help never sends the player
to another name itself. `related_names` (cfg.hpp) builds that line, at most eight names: the ones
stored with it first (`CvarSpec::related`, `Console::set_command_related`, or `Console::set_related`
for either, as a table registered in a loop sets them after it), then each setting or command its
help or values name, its parent (`hud_ammo` of `hud_ammo_x`), its own sub-settings, and its family
(the names that share its stem when the stem is more than a category's prefix). A table a game
registers from carries the list in a field of its own (`server::GameWord::related`,
`server::GameRule::related`, the shooter's `Setting::related`). The reference manual writes the same
line for each entry (`ManualEntry::related`, the source's optional last field).
`cfg_save` and a game's own save write the config pretty (`saved_pretty`, below), each setting's
words beside it, and `format_cfg` writes the same words as a cfg's comments, and `value_fits` is what a cfg check asks of each
line. `words_fault` names what is wrong with a cvar's words; a game's test runs it over every
cvar it has (Shooter's Edge's server: `classic_game_every_server_setting_explains_itself`).
A command's help is how to type it, `: `, then one to three sentences ("bind <key> [<command>]:
Makes a key run a command when you press it."); `command_fault` names what is wrong with one, and
the same tests run it over every command (`every_builtin_command_explains_itself`). `make manual`
lists every setting and command of every game, so it is where a whole count is taken.

A text setting whose values are all plain words (`classic: ...; forge: ...`) is a CLOSED LIST: a line,
a menu or a config that gives another word is refused and the value stays (`r_weapon_models has no
"warden". It takes classic or forge.`), a capital being no difference. A list with a number, a
placeholder (`TEXT`, `NAME`), a phrase or `""` alone is open and takes anything
(`engine/console/words.hpp`, `closed_list`). So a new text setting lists every word it reads.

### A cfg checked and tidied

`engine/console/cfg_edit.hpp` changes one setting's line in a cfg's text and keeps every other byte.
`engine/console/cfg_tidy.hpp` reads a cfg without running it, against a console's settings:
`check_cfg` finds a setting the game lacks, a value that fits none of a setting's values (above)
and a setting set twice; `format_cfg` writes the same commands back one a line, a setting as
`name "value"`, with `comments` each setting's help above it (its sentence, the values it names
with what each does, and its default: "(Default: 1).") and with `pretty` the settings in
sections by their prefix (`cfg_section`) in one fixed order, by name, each opened by a blank line
and its header (`// SEATS - Who may join, how many, and who is refused`), one a line with the values in one column and each setting's help beside it in
another, then binds by key, aliases and the other commands in
the order written; with `defaults` (pretty only) every setting of the given flags the cfg leaves
alone joins its section at its default, so the file lists everything it could set. Formatting a
formatted cfg changes nothing. A player's CLI runs both
(`settings check`, `settings format`, `settings import`, `server check`, `server format`:
`docs/gamecli.md`).

## Tiers

Each setting has one of three homes, set by its flags (`engine/console/cvar.hpp`):

1. **The player's** (`kArchive`). The player chooses it: the picture, the sound, the camera, the
   controls. `cfg_save` writes it to `config.cfg`, and any cfg the player runs may change it.
2. **The server's** (`kServer`, usually with `kServerInfo`). The server decides it for everyone:
   the map, the rules, the tick rate. Only the server's own console or `server.cfg` (or a listen
   game's host) sets it. With `kServerInfo` every client gets its value in the server info and
   follows it. A client's own `set` of it is refused, with the reason.
3. **Code's.** Everything else a game reads stays a constant in the code. Not every number is a
   setting, and a setting nobody will tune is noise in `cvarlist`.

The other flags:

- `kCheat`: changes only while the server's `sv_cheats` is 1.
- `kLatch`: a new value waits until the game applies it (a restart or a new map), for what is
  read once when something is made (the window, a pipeline).
- `kReadOnly`: only code sets it.
- `kUserInfo`: rides in the user info a client sends the server (`name`).

LOCKS AND RULESETS (`engine/console/ruleset.hpp`). A competition's rules are data: a RULESET holds
some settings at one value, keeps others inside a range and refuses some commands (always, or only
while a match is played). The player picks one by name (`ruleset smackdown`; `rulesets` lists the
game's book, `rulesets <name>` says what one holds), and it changes only while not connected. A
held setting refuses every set with the ruleset's words ("cl_hud is locked by the smackdown
ruleset."), a set into a range is clamped into it, and the value asked for is kept as the
player's: `cfg_save` writes it and leaving the ruleset gives it back. A server's stuffed text is
never refused by a ruleset. The classic games' books are `games/shooters_edge/classic/rulesets.hpp`:
every game has `competition`, which turns off everything we add that helps a player and that the
original game did not have, and every league's ruleset holds that same shared list. Our deaths and
gibs are on it too (`v_ragdoll`, `r_blood_gibs`): there the dead die as each game made them,
or are hidden by the player (`cl_deadbodyfilter`, `cl_gibfilter`).
The idea is the one of Quake's `smackdown`: how the game looks is the player's, what plays, times or
counts for him is refused (`exec`, `play`, `packet`, `set_calc` and their kind in a match). In Quake
`competition` holds just what `smackdown` holds.
A ruleset may also keep scripts off TEAM MACROS (`add_macro(..., MacroKind::team)`: the `$` words
for what a player holds and where they are): a line that expanded one runs only the ruleset's
team commands (`say_team`, `if`, the canned reports), and what an allowed command runs (`if`'s
branch) is held the same way, so `if $health < 50 then impulse 7` does nothing; any other command
or setting answers "impulse cannot be used with team macros under the smackdown ruleset." It may
keep TRIGGERS QUIET while a match is played (`msg_trigger`, `re_trigger` and a game's event
triggers ask `Console::triggers_quiet`; sound triggers keep quiet at all times), and cap the
`wait`s in a row a script may spread over frames (`Console::limit_waits`).

A server's stuffed text may run only the commands marked as safe to stuff (`echo`, `set`,
`wait`, `say`, `say_team`, `say_near`) and set only the server's cvars. It never touches a player's files,
binds or archived cvars. Over a network the session carries the server info, the user info and
the stuffed text (`docs/networking.md` § Configs over the session).

`cvarlist` prints the flags as letters: `A` archive, `U` user info, `S` server info, `V` server,
`C` cheat, `L` latch, `R` read only, `*` created by a cfg (no code reads it), and `G` after them for
one each game keeps for itself (§ Settings each game keeps for itself).

## Startup

A game reads, in order:

1. `default.cfg`: the game's shipped defaults and binds.
2. `config.cfg`: what `cfg_save` last wrote. The settings, binds and aliases `default.cfg` left are
   kept as the defaults first, so a save holds only the player's.
3. The config layers a program added (`Console::add_config_layer`): a game's own
   `config.<game>.cfg`, standing over `config.cfg`.
4. `autoexec.cfg`: the player's own file, which the game never writes.
5. The command line's commands: `+set r_bloom 0 +exec race.cfg`. A `+` starts each command and
   the first needs none, so `coopgame 2 expert` and `set r_bloom 0 +exec race.cfg` work too.
6. The player's START HOOK, the alias `f_start`, when they made one (nothing is said otherwise):
   `alias f_start "cfg_load empezar"` in `autoexec.cfg` loads their own config at every start.
   Every order ends with it, a classic game's too. Its pair, `f_exit`, runs when the program quits,
   before its own save (`run_exit_hook`): `alias f_exit "cfg_save empezar"`. Both run with
   no gate; only a team's events wait for a teammate.

### Which config set it

`cfg_trace` (`engine/console/trace.hpp`) answers from the console's first line on, in every program
with an engine console: a game's window, a server's terminal and its remote console. Alone it lists
every config in the order it ran, with how many settings it gave a value, where it lies and which
line ran it, the command line among them, then the startup files that were looked for and not there:

```
Configs read, in this order (a later one wins):
  1. default.cfg: 31 settings (/games/data/default.cfg)
  2. config.cfg: 12 settings (/games/data/config.cfg)
  3. autoexec.cfg: 2 settings (/games/data/autoexec.cfg)
  4. video.cfg, run by autoexec.cfg line 4: 3 settings (/games/data/video.cfg)
  5. the command line: 1 setting
```

With a setting's name (or any other name it has), every place that set it, oldest first, the one in
force marked:

```
fov is "110", set by autoexec.cfg line 3.
    default: "110"
    1. default.cfg line 12: "100"
    2. config.cfg line 40: "105"
  > 3. autoexec.cfg line 3: "110"
```

- Every source is listed: a config's line, the command line, a typed line, a key or a menu, a
  remote console, the server, the game itself. What set it when that was no plain set is named
  (`by r_quality 3`, `by the alias duel`), and so is the name the line used.
- A set that does not count says why: refused (`not taken: ...`), a common value under the loaded
  game's own (§ Scopes), another game's own, one that waits for a restart. A lock (a ruleset) or a
  macro setting over them all is said in the first line. A value moved by something no line did is
  said to be the game's, never pinned on a config.
- A setting that changes nothing as it stands says so: `It has no effect now: r_bloom, which it belongs
  to, is 0 (off).` A setting's parent by its name (§ Names) is known to the engine; a game adds its own
  reasons, a mode that overrides the setting, with `Console::set_idle_note`.
- `cfg_report <file>` writes all of it for every setting at once as JSON, with the configs read, the keys
  and the aliases (`engine/console/report.hpp`): what a player's CLI asks the game
  (docs/gamecli.md § The player's configs).
- The last 32 sets of a setting and 256 configs are kept; a slider dragged is one set, counted.
- A program that reads a config itself and runs its text says so with `Console::append_file`, or the list
  leaves the file out.
- A program whose own reader finds the files (`Console::set_files`) says where they lie with
  `Console::set_file_paths`. A dedicated server prints its settings' sources before it starts with
  `--explain` (docs/servers.md).

**The default config and named ones.** What a program saves on its own (on quit, when a menu
closes) goes to `config.cfg`, and a game's own part to `config.<game>.cfg`. A named config is
written only when the player asks (`cfg_save empezar`) and read only when they ask (`cfg_load
empezar`, or the start hook), and loading one never makes the program save to it, so a change
made for one session is gone next time unless it was saved on purpose. `.cfg` may be left off
every name (`cfg_file_name`), and a name that leads out of the config folder is refused. A game
keeps its own named configs in a folder it picks with `save_named(con, dir, name, scope)` and
`load_named(con, dir, name)` (`engine/console/cfg.hpp`).

**What is saved without asking: `cfg_save_auto`** (`engine/console/auto_save.hpp`). A program that
saves on its own (a menu closed, another game about to load, the quit) registers the setting with
`add_auto_save` and asks `auto_save(con)` where to save each time:

| Value | What the program saves on its own |
| --- | --- |
| 0 | nothing: only `cfg_save` and the other save commands write |
| 1 (the default) | the config in force: `config.cfg`, or the loaded game's own config while it has one |
| 2 | the loaded game's own config, made when it has none; `config.cfg` stays as it is |

The choice is about the program, not one game, so it is kept in `config.cfg` alone, at once and
even at 0 (`keep_setting`, which changes that one line of the file). It is registered with
`kProgramWide`, and a game's own config is saved with `SaveScope::program_wide` false: read last,
a copy there would stand over the player's. A choice from the command line or a named config holds
for the session. `f_exit` runs at every value.

**The classic games' configs** (`games/shooters_edge/classic/game_configs.hpp`,
`client/window/settings.hpp`). Every classic game reads the series' one config (`<data
folder>/settings/config.cfg`; a game played from a folder of the player's own reads and saves the one
in that folder's `se/`, `docs/shooters-edge.md` § A game folder that carries everything) and then its own file of the meanings only it has (`<game
folder>/settings/config.cfg`). Each game's folder is in neither, but in `<data folder>/games/<id>.cfg`,
read first (`client/content/kept_games.hpp`). Over both, a game may have its OWN CONFIG, `config.<game>.cfg` in
the same folder (`<game>` the game's scope: `config.baseq3.cfg`):

| Command | File | Written |
| --- | --- | --- |
| `cfg_save` | the series' config (and the game's own file) | by the player, and by the game on its own (menu closed, game left, quit) with `cfg_save_auto 1` |
| `cfg_save empezar` | `empezar.cfg` beside the series' config, for every game | only by the player; `cfg_load empezar` reads it |
| `cfg_save_game` | `config.<game>.cfg`, read last, so it wins in that game alone | by the player, then kept by the game's own saves while it exists; made by them with `cfg_save_auto 2` |
| `cfg_save_game empezar` | `empezar.cfg` in the game's settings folder | only by the player; `cfg_load_game empezar` reads it |
| `cfg_save_global` | the player's own series' config, even when the program keeps one of its own | by the player |

The window's own saves ask `cfg_save_auto` (`auto_save_settings`); what the player types saves at
every value, and so does a game added (`games/<id>.cfg`). At 2 the series' config still gets the two
lines that are about the program and in no game's own config (`kProgramWide`): `cfg_save_auto` and
the game played, `fs_basegame`. The menu's row is SAVE ON EXIT (OFF, YES, PER GAME) beside
the RULESET row of each game's pages. Tests: `tests/shooters_edge_auto_save_test.cpp`.

While the loaded game has its own config, the game's own saves write the changes there and leave
the series' config as it was, so the other games never see them; loading another game in the same
window puts the settings and keys back to the defaults and reads the series' config again first.
`cfg_reset_game` puts the game's settings and keys back to the defaults and
saves at once (a game with its own config keeps it, saying the defaults there, and the series'
config stays as it was; with none the series' config is the one reset), but keeps the games set up (the games added on SELECT GAME, their folders, the game
played: `fs_basegame`, `fs_basedir_<id>`, `fs_artifacts_basedir`, `fs_game`), so a restart comes back
to the same game; with a name it deletes that named config alone. `cfg_reset` is everything: every
config (the series', each game's own file and own config) and the games set up, so the next start is
a first run. Only the player's own word does that (typed, a key, a menu, the command line). In a
file (a mod's `autoexec.cfg`, someone's config run with `exec`) either command puts the settings and
keys back, keeps the games and deletes and saves nothing; in the files read at the start or when a
game is loaded it is left out, with a line saying so (`ConfigsRunning`, `classic/game_configs.hpp`).

**The config opened.** `cfg_open [name]` opens the player's config (the one the settings are saved
to; with a name, `<name>.cfg` beside it) in the program the system opens a .cfg with, and
`cfg_open_dir [name]` shows it selected in its folder, so it is one command to read it or paste it
to whoever helps (`engine/platform/reveal.hpp`: `add_config_open_commands`, the game naming the
files to try in order).

**A save holds only the changes.** `cfg_save` and every program's save write the binds the player
changed or unbound, the aliases they made or changed, and the settings whose value is not the
default (and every variable a `seta` made). A setting left at its default is not written, so a
later change to the shipped default reaches every player who never changed it. `SaveScope`'s
`bind_changes` and `setting_changes` set false give a whole snapshot instead. `cfg_reset` deletes
`config.cfg`; `cfg_reset` then `cfg_save` writes a config of the defaults (that is, nearly empty).

A missing file is skipped. A dedicated server reads `server.cfg` in place of the first three. A
latched value set during startup is applied once it is over.

**One startup path.** Every program starts through the engine's `start` (`engine/console/cfg.hpp`),
which runs an order given as data: files, the command line's `+set` pairs, its other commands, and
steps of the program's own. The order above is `client_order`, a bare server's `server_order`; a
classic game passes its own (Quake runs its bundled client's config with `autoexec.cfg` before and
after it, Quake II its mod's and base folder's files and `postinit.cfg` last:
`games/shooters_edge/classic/content/load_order.hpp`), and a server with layers passes its base, mods,
profile and command line (`docs/servers.md` § The settings).

**A saved config cleans itself.** `cfg_save` writes a setting the game archives by its name alone
(`r_bloom "0.5"`), and only what a `seta` made (a player's own variable, as a HUD layout kept in
cvars) or archived with `seta`. So when a setting is renamed or taken away, its line in a saved
`config.cfg` is an unknown command once, with the nearest name suggested, and the next save is
without it; no old name is kept as an alias. A config saved before this (its first line `// written
by cfg_save: every archived cvar, alias and bind`) has its `seta` lines of names no game has left
out as it is read, in one line that names them.

**A session's own config.** Every game window's `-config <file>` (`engine/play/session_flags.hpp`,
`Console::set_config_file`) puts that file in
place of `config.cfg`: it is read at startup, every save of the settings (`cfg_save`, the menu
closing, quitting) writes it, and `autoexec.cfg` is skipped. The player's own files are neither read
nor written, so a measurement, a test or an agent's run cannot change them. A file that is not there
yet starts from the defaults and is made by the first save.

## The language

- **Commands** are words split by blanks; `"..."` groups words with blanks into one; `//`
  starts a comment; `;` ends a command (outside quotes). A line is at most 4096 characters.
- **Lookup.** The first word is looked up as a command, then an alias, then a cvar. A cvar's
  name alone prints it; with a value it sets it (`r_bloom 0.1`).
- **Expansion.** `$name` and `${name}` become a macro's or a cvar's value (a macro wins); `$$`
  is a `$`. An alias's body gets its arguments as `$1`…`$9`, `$*` (each quoted as needed), `$@`
  (joined by blanks), `${N-M}` and `${N-}` (a run of them) and `$0` (its own name); a body with a
  `%` in it also takes `%1`…`%9`, `%0` (all of them) and `%%` (a `%`), the form older teamplay
  configs write. `$qt` is a double quote and `$sc` a semicolon.
- **The buffer.** Commands are queued and run once a frame. `exec` and an alias put theirs at
  the front, so they run before what followed them. `wait` leaves the rest for the next frame.
  An alias or a trigger that calls itself is stopped after 64 nested calls in one frame, with a
  problem naming it; a loop that waits is a loop on purpose and runs on.
- **Problems.** Every refusal is printed with the file and line it came from and the next
  action; an unknown name gets the nearest known one ("did you mean 'r_bloom'?").

## Binds

`bind [-<mode>] <key> [<command>]` sets what a key runs.

- **Keys** are named in lower case:
  - `a`…`z` and `0`…`9`, `f1`…`f12`;
  - `space`, `enter`, `tab`, `escape`, `backspace`;
  - `up`, `down`, `left`, `right`;
  - `shift`, `ctrl`, `alt`;
  - `ins`, `del`, `home`, `end`, `pgup`, `pgdn`;
  - the keypad: `kp_0`…`kp_9`, `kp_enter`, `kp_plus`, `kp_minus`, `kp_star`, `kp_slash`,
    `kp_del`, `kp_numlock`, `kp_equals` (a Mac keyboard's);
  - `command`: a Mac's Command key, a PC's Windows key;
  - the punctuation keys by their character (`[` `]` `,` `.` `/` `\` `'` `-` `=` `` ` ``), and
    `semicolon`;
  - the mouse: `mouse1`…`mouse8`, `mwheelup`, `mwheeldown`;
  - the gamepad: `pad_a`, `pad_b`, `pad_x`, `pad_y`, `pad_lb`, `pad_rb`, `pad_lt`, `pad_rt`,
    `pad_back`, `pad_start`, `pad_ls`, `pad_rs`, `pad_up`, `pad_down`, `pad_left`, `pad_right`.
  - older spellings in players' configs are read as the key they name: `uparrow` and the other
    arrows written out, `lctrl` and `rctrl` (both `ctrl`, as are the alt and shift pairs),
    `kp_home` (`kp_7`) and the other keypad keys by their arrows, `~` (`` ` ``), `esc`; `;`
    in quotes (`semicolon`); a character typed with shift (`+`, `_`, `{`, `?`, `!`…, as in the
    classic games' own configs) is shift and its key on the US layout: `+` is `shift+=`, `_` is
    `shift+-`.
  - a game's own spellings, while that game is loaded: the game hands `set_game_key_names` a
    function that answers our name for each of its names (a numbered joystick button as a
    `pad_` key, say), and clears it when it goes; a name it answers with no key of ours names
    nothing, so its bind is refused like any unknown key.
- **Modifiers** come before the key: `ctrl+s`, `alt+shift+f1` (kept in the order ctrl, alt,
  shift). A key held with modifiers runs its modified bind if it has one, else its own.
  A press no bind takes (in the mode it was pressed in) is told to the game through
  `Console::on_unbound_key`, once per press and by the key's name, so it can say so in its own
  words.
- **Modes**: `game` (the default), `console`, `menu` and `demo` each keep their own table.
- **Buttons.** A bind that starts with `+` runs that command when the key goes down and the same
  command with `-` when it comes up: `bind space +jump`, or `bind v +voice_prox` to talk to the
  players near you while the key is held. Any other bind runs on the press. A game registers
  its held actions as buttons (`Console::add_button`).
- **Only buttons take a `+`.** Every other command is typed bare, in the console and in a cfg
  (`coopgame 2 expert`, `map e1m2`). A `+` typed on a plain command (or alias) is dropped, so
  `+coopgame 2 expert` runs `coopgame 2 expert`, and the `-coopgame` a key bound to it sends on
  its release runs nothing.

The backquote key (under the tilde) is bound to `toggleconsole` in the game and console modes
by default.

**A game's own keys and the player's.** Once a game's defaults have run, its binds are kept as
its defaults (`Binds::keep_defaults`), and a config saved with `bind_changes` holds only what the
player changed from them: each key bound anew or rebound (`bind`), each default key unbound
(`unbind`), and no `unbindall`. Shooter's Edge's series config is saved so (client/window/settings.hpp):
each classic game keeps its own default keys (Quake's weapons on 1 to 8 and its scores on TAB,
Quake II's `use` commands and inventory there) and the player's changes are laid over them, at the
start and again when another game is loaded.

## Built-in commands

### Variables

| Command | What it does |
| --- | --- |
| `set <name> <value>` | Sets a cvar. A name no code reads is created (marked `*`). |
| `seta <name> <value>` | The same, and archives it, so `cfg_save` writes it. |
| `reset <name>` | Puts a cvar back to its default. |
| `type <name> [<level>]` | What a name is, as the shell's `type` says (engine/console/type.hpp): a PRESET such as `r_quality` as a grid (a row a setting, a column a level, the value each has now) and the level the settings make; a META-CVAR's levels with their includes opened; an ALIAS and, under it, each alias, preset or meta it calls, opened in turn; a SETTING's value and default, the values it takes and what each does (the one it holds marked), and every preset and meta that sets it; a function, a command, or another name for one. With a level, a preset's or a meta's: every setting that level would change, from its value now to the level's, and nothing is set. |
| `cvarlist [<prefix>]` | Every cvar, its value, flags and help; `[macro]` marks a macro setting, `[by <macro>]` a value one set. |
| `macro <name> <level> "<name> <value>; ..." ...` | Declares a MACRO SETTING (a meta-cvar in the code): each level of `<name>` sets the cvars in its quotes, unless a cfg, the console or the command line set them first or later (explicit beats implied); a level that leaves one out puts it back to what it was under the meta. A level may include another meta's level by naming it (`comp 1`); a loop of includes is refused, named. `macro <name>` alone shows it. Code declares one with `Cvars::add_meta` (docs/servers.md § Meta-cvars). |
| `setu <name> <value>` / `sets <name> <value>` | Sets a cvar (every word after the name its value), created when nothing reads it, and makes it part of the user info (`setu`) or the server info (`sets`), the other mark taken away. |
| `resetall` | Every cvar back to its default, but the read-only ones and `game`. One held by a lock (classic mode, a ruleset) is passed over without a line; its default waits for the lock's end. |
| `cfg_reset [all]` | Every setting back to its default (as `resetall`), every key bind back to the game's defaults, and `config.cfg` deleted, so the defaults rule (new ones too); `all` also deletes the config layers (each game's own config). Aliases stay; `cfg_save` afterwards writes a config again. Shooter's Edge always resets everything, its games set up too (`cfg_reset_game` keeps them). |
| `userinfo` | "User info settings:" and each user-info cvar with a value, its name padded to 20. |
| `setinfo [<key> <value>]` | Shows or sets a key of this player's user info. |
| `serverinfo [<key> <value>]` | Shows the server's info (the keys that have a value, the map the one being played) or sets a key of it. |
| `help <name>` | What a cvar, command or alias is: its value, default, range and help; a meta-cvar's levels, and the meta behind a value it set. |
| `undo` | Puts back every setting the last line changed and prints each with the value it leaves and the one it had (`  r_scale 1 (was 0.5)`). One typed line is one step, whatever it ran: `r_quality 3` (dozens of settings), an alias, an exec'd file, several commands with `;`. Again goes a step further back; 64 steps are kept. Lines from the startup config, the command line, the server and the game are no steps. |
| `redo` | Changes again the settings the last `undo` put back, printed the same way. A new change forgets what was undone. |
| `cfg_report <file>` | Writes every setting, its value and what set it, the configs, keys and aliases as JSON (§ Which config set it). |
| `cfg_trace [<name>]` | Which configs were read, in order, and with a setting's name every place that set it (§ Which config set it). |

### Aliases and files

| Command | What it does |
| --- | --- |
| `alias <name> "<commands>"` | A new command that runs the commands. With no body, prints it. |
| `tempalias <name> "<commands>"` | The same, but `cfg_save` does not write it. |
| `unalias <name>` / `unaliasall` | Removes one alias, or every alias. |
| `aliaslist` | Every alias and its body. |
| `exec <file>` | Runs a cfg file's commands (`.cfg` is added when there is no extension). |
| `cfg_save_game [<name>]`, `cfg_load_game [<name>]`, `cfg_reset_game [<name>]` | A classic game's own config, `config.<game>.cfg` (or a named one) in its settings folder, over the series' config (§ Startup, the classic games' configs). |
| `cfg_save [<name>]` | Writes what the player changed from the defaults (binds, aliases, settings; § Startup) to `config.cfg`, or to the named config (`.cfg` optional), each setting the game archives by its name alone and a player's own with `seta`; a named file under a loaded game also writes `<name>.<game>.cfg` (§ Scopes). |
| `writeconfig [-a] [-b] [-c] [-m] <file>` | A cfg of the player's own: binds (`-b`) and archived cvars (`-c`) by default, aliases with `-a`, every changed cvar with `-m` in place of the archived; `// generated by writeconfig` on top, `.cfg` added. |
| `cfg_load [<name>]` | Runs a saved config (default `config.cfg`, `.cfg` optional), and its `<name>.<game>.cfg` when there is one. Later saves still go to `config.cfg`. |
| `unset <name>` | Takes away a setting `set` made (a setting the game registered stays: `reset` sets it back). |
| `unset <game>:<name>` | Takes a game's own value of a setting away (§ Scopes). |
| `cmdlist [<prefix>]` | Every command and what it does. |
| `cvarlist_re`, `cmdlist_re`, `cvar_reset_re`, `toggle_re`, `unset_re`, `unalias_re` `<pattern>` | The list, reset, flip, removal or alias removal over every name a regular expression matches (anywhere in the name, without case: `^cl_` for a prefix). `unset_re` takes plain names only, never a game's own value. A pattern the console cannot read changes nothing. |
| `echo <words>` | Prints the words with one blank between each. |
| `_echo [-e] [-n] [-c <colour>] [-l <level>] <text>` | Prints the text as written, its spacing kept; `-e` reads backslash escapes (`\n` splits the line), `-h` the options. |
| `text <words>` | Runs the words as the next command, before the rest of the buffer. |
| `complete <name>` | A command the game knows (sent to the server when typed, completed with Tab); refused for a cvar's name. Typed with no server, "Can't "<name>", not connected". |
| `writemanual <file>` | Every setting, command and launch flag of the program written for the reference manual (§ The reference manual). |
| `lasterror` | The last refusal printed again. |
| `wait [frames]` | Leaves the rest of the buffer for the next frame, or for that many frames on (`wait 10`: ten frames). |

### Scripting

| Command | What it does |
| --- | --- |
| `if <a> [<op> <b>] [then] <commands> [else <commands>]` | Runs one branch. The ops are `==` `=` `!=` `<>` `<` `<=` `>` `>=`, `isin` `!isin` (a substring of b), `isini` `!isini` (the same in any case), `eq` `ne` (text, any case) and `=~` `!~` (b a regular expression found in a). With no op, `a` is tested as true (not empty, not 0). `then` may be left out after `a op b`, as old configs write it. |
| `if (<expression>) then <commands> [else <commands>]` | Runs one branch on an expression (below). |
| `if_exists <cvar\|alias\|trigger\|command> <name> <commands> [<else>]` | Runs the first commands when the name exists, else the second. |
| `eval <expression>` | Prints the expression's value and its kind: `Result: 3.5 (number)`. |
| `set_eval <name> <expression>` | An expression's value into a cvar. |
| `set_calc <name> <a> <op> <b>` | A calculation into a cvar. The ops are `+` `-` `*` `/` `%`, `div` (whole numbers), `and` `or` `xor` (bits) and the comparisons; a division by zero stores 999, which old configs test for. Also `set_calc <name> strlen <s>`, `substr <s> <from> [<count>]`, `strstr <s> <find>` (or `pos`), `int <a>`, `tobrown <s>` and `towhite <s>` (the font's coloured and plain halves). |
| `inc <name> [<by>]` / `dec <name> [<by>]` | Adds to or takes from a cvar (by 1). |
| `mul <name> [<by>]` / `div <name> [<by>]` | Multiplies or divides a cvar (by 1); dividing by 0 keeps it. |
| `toggle <name> [<v1> <v2> ...]` | Flips a cvar between 0 and 1; with values, sets the one after its own (matched without case, wrapping); a value not in the list is refused, "can't cycle". |
| `cycle <name> <v1> <v2> ...` | Sets a cvar to the value after its own in the list. |
| `msg_trigger <alias> <match> [-l <level>]` | A game line of that print level (0 low, 1 medium, 2 high, the default; 3 chat; `t` the team's chat) holding `match` runs the alias; `$triggermatch` is the line (a chat line's words after its speaker), until the next map. Alone, the list. A line that asks or answers a version query fires none. |
| `alias_in <alias> <cvar> [<options>]` / `cvar_in <cvar1> <cvar2> [<options>]` | A cvar's value put at the start of an alias's text or another cvar's value; options, a sum: 1 at the end, 2 not when it is there already, 4 say so, 8 make the alias or cvar. |
| `alias_out <alias> <cvar> [<options>]` / `cvar_out <cvar1> <cvar2> [<options>]` | The first place the value is found taken out; options 1 only test, 2 quietly. |
| `set_alias_str <cvar> <alias>` / `set_bind_str <cvar> <key>` | A cvar set to an alias's text or a key's bind. |
| `hash <text>` | The text's hash, a whole number (letters in either case alike). |
| `msg_trigger_remove <alias>` | Stops a trigger. |
| `re_trigger <name> <pattern>` | A game line a regular expression finds runs the alias `<name>` at once; `re_trigger_options`, `_delete`, `_enable`, `_disable`, `_match` and the macros `$re_trigger_match_0..9` (`console/re_triggers.hpp`). |

**Clock macros** (`engine/console/clock_macros.hpp`, a game adds them with its clock):
`$com_date` and `$com_time` by `con_dateformat` (`%Y-%m-%d`) and `con_timeformat` (`%H:%M`),
the date letters of the C library; `$com_uptime` (`MM.SS`, `H:MM.SS`, `D+H:MM.SS`),
`$com_uptime_long` ("1 day, 2 hours, 5 secs") and `$random` (a digit from the console's seed);
the older clients' fixed forms `$time` (14:05), `$date` (22.11.26), `$timestamp` (20261122-1405),
`$dateiso` (2026-11-22_14-05) and `$rand` (0 to 1, six decimals);
`level_clock` (`$cl_timer`, "4:05", "1:4:05") and `tenths_clock` (`$cl_demopos`, "3:07.4") are the
forms a game's own clocks print in. A joined server's macros (Shooter's Edge,
`net/remote_macros.hpp`): `$cl_ping` (also `$ping` and `$latency`), `$cl_lag` ("1.25%"),
`$serverip`, `$connectiontype` (disconnected, spectator or player), and the last whole second's
`$cl_pps`, `$cl_mps`, `$net_uprate`, `$net_dnrate` (`engine/net/rates.hpp` over the transport's
counts). **The files and the network** (`engine/vfs/search_commands.hpp`, `engine/net/net_commands.hpp`):
`path`, `dir <folder> [ext]`, `fdir <pattern>`, `whereis <file> [all]`, `dns <name>` and `net_stats`.
**Draw strings** (`engine/hud/draw_strings.hpp`): `draw <name> <x> <y> [colour]` keeps a cvar's or a
macro's value on the screen (a negative place counts from the right or bottom), `draw` alone
lists them, `undraw <name>|all` takes them off.

**Expressions** (`engine/console/expr.hpp`): numbers (an integer stays one through `+ - *`; `/`
gives a fraction), text in `"..."` or `'...'` or a bare word, `%name` for a cvar's value (`$name`
is expanded first, as on any line), `+ - * /` (`+` joins text), the comparisons above, `and` `&&`
`or` `||` and brackets. A comparison gives 1 or 0. A fault (an unclosed bracket, a division by
zero) is a problem naming it.

**The corpus.** Players' configs as advanced as the ones they carry (weapon scripts, team
reports and triggers, a HUD layout kept as cvars, an old config with no `then` and upper-case
keys, computed scripts) are run from startup through a script of keys and game lines and held
golden with the config they save: `tests/golden/console_configs/`, `tests/console_configs_test.cpp`.

### Functions, conditions, variables and game values (M21h)

The language a config is written in grows here and stays a config language: a call always ends in
the frame it started. Variables, functions, conditions and blocks are built (`engine/console/
funcs.cpp`, `tests/console_funcs_test.cpp`, the `functions-conditions-variables-blocks` fixture);
conditional binds too (`engine/console/console_binds.cpp`), and the game values and functions
marked built below (Shooter's Edge's: `games/shooters_edge/client/module/game_values.hpp`).

- **Blocks** (`{ ... }`): a `{` written as a word of its own opens a block that runs to its
  matching `}`, over as many lines as it needs; the lines and `;`s inside stay one command, at most
  64 KB (`lex.hpp`). `if <condition> [then] { ... } [else { ... } | else if ... | else <command>]`,
  with `} else {` on one line; `alias <name> { ... }` (saved back as a block); `func`. A `{` inside
  a word (`say {red}`) or in quotes is text, so classic configs read as before. A block never closed
  swallows the rest of the file, and the command holding it says so.
- **Variables** (`var <name> <value>`, `var <name> = <expression>`, `unvar`, `vars`): a value a
  script keeps, never a cvar, so it is not in `cvarlist` and never saved (`seta` keeps a value from
  one session to the next). A name is a-z 0-9 _ (a letter first) that no command, setting, alias,
  function or game value has. Read as `$name` in any command, or by its bare name in an
  expression. Inside a function, `var` sets the call's own variable when it has one (its
  parameters are), else the session's when that has one, else makes the call's own, which ends with
  the call.
- **Functions** (`func <name>(<a>, <b>) { ... }`, `unfunc`, `funcs`): the console's commands, `if`
  and `return [<expression>]` (none: an empty value). A call is a command line (`greet bob`, the
  words its parameters, a missing one empty) or an expression (`if (half(%x) > 2)`). It runs at
  once in a buffer of its own: the commands its body queues (an alias, an `if`'s branch) run inside
  it, and the caller's buffer waits untouched. A function never waits: a `wait` or `sleep` in one
  stops it and says so. One that calls itself is stopped at 64 nested calls, and one that runs
  100,000 commands is stopped too. A server's stuffed text runs no player function.
- **Conditions** (`cond <name> <expression>`): a function of no parameters whose body is one
  expression, answering 1 or 0. Its bare name is its value: `if low { ... }`, `if (low and
  %health > 10)`, `if low then ...`.
- **Functions built in**, in any expression: `min` and `max` (any number of values), `clamp(x, lo,
  hi)`, `abs`, `len`, `lower`, `contains(text, part)` (any case), `exists(name)` (a command, alias,
  function, setting or variable). No function or variable may take their names.
- **Conditional binds** (`bindif [-<mode>] <key> <condition> <commands> [else <commands>]`): the
  key's bind becomes `if <condition> then <commands> [else <commands>]`, and any bind that is an
  `if` takes its branch as the key goes down: the release lets go of the `+` button that branch
  held, so `bindif mouse1 (ready == 1) +attack else +jump` never leaves a button held when the
  condition changes in between. The condition is a condition's or variable's name, a word, or an
  expression in brackets; write text inside it in single quotes, since the bind is saved in
  double ones. An alias needs no `aliasif`: `alias x "if (...) ..."` is the same thing.
- **No loops but bounded ones.** A config cannot hang a frame.

**Game values**, read only, filled by every game from its own state (a value a game has not is 0
or ""): a game value is a macro (`Console::add_macro`), so `$health` in a line and `health` in an
expression are one value. The body's values are what the client is told: every game's local
play has them all, Quake II's stream its speed, air and crouch, QuakeWorld's its speed; the rest
read 0 there. A bare name in an expression is a variable first, then a game value,
then a condition, else text: write a word that names a value in quotes (`ammo('rockets')`, since
a bare `rockets` is `$rockets`).

| Group | Built | Next |
| --- | --- | --- |
| The player | `health`, `armor`, `armor_type` (0 none, 1 green, 2 yellow, 3 red), `weapon`, `weapon_num`, `ammo` (the weapon in hand's), `dead`, `speed`, `in_air`, `crouched` (Quake II), `spectating` (joined to watch) | |
| Where | `location`, `death_location`, `water_level` (0 to 3), `in_water`, `in_slime`, `in_lava` (in QuakeWorld online and in recordings of Quake, read off the level at the player's feet, waist and eyes) | |
| Powerups | seconds left: `quad`, `pent`, `ring`, `suit`; Quake II's `invuln`, `enviro`, `rebreather` and `silencer` (its shots); joined to a server, Quake's count 30 s from the frame one came and Quake II's read its timer | |
| The match | `map`, `game` (q1, qw, q2), `frags`, `players`, `rank`, `connected`, `mode` (sp, coop, dm, team), `team`, `team_size`, `time_left`, `warmup`, `demo` | |
| The client | `time` (the clock, as ever), `cl_ping`, `cl_fps` (the connection's, 0 with nothing joined) | |

**The game's functions** (`Console::add_game_func`): `has_weapon(n)` and `can_fire(n)` (carried,
and with the ammunition for one shot) by the weapon's number key, `ammo(kind)`, `best_weapon()`,
`held(button)` (a `+` button down; `is_firing()` is `held('attack')`), `key_down(key)`, and
`random(a, b)` (a whole number, off the console's own seeded stream, where the clock macros are).
Next: `has_item(name)`, `weapon_ready()` (the next shot can go).

**Rulesets.** Every game has every value and function. Only a ruleset limits them, and only for
what that competition's rules forbid: a value or function of the team kind (the player's own
state and hands) is what a ruleset's team macro limit (`Ruleset::team_macro_commands`) holds, so a
line that read one, itself, through a function or condition it called, or in a `bindif`'s press,
runs only the team's commands (`if (health < 50) { impulse 7 }` is refused, `say_team` is not).
Single player, coop and the default ruleset hold nothing. A refused line names the ruleset.

### Binds

| Command | What it does |
| --- | --- |
| `bind [-<mode>] <key> [<command>]` | Sets what a key runs; with no command, prints it. |
| `unbind [-<mode>] <key>` | The key runs nothing. |
| `unbindall` | Every key in every mode runs nothing. |
| `bindlist [-<mode>]` | Every bind. |

### The list page

`engine/ui/list_page.hpp` draws any page of many rows: DEMOS and the server browser stand on it. It
fills its window from a phone held upright to a very wide screen: the title, how the list stands, a
search box with buttons beside it, columns under their heads, a panel about the row picked, a line
of news and the keys.

- **The game lends its letters** (`PageLetters`): how high they are, how wide a text is, and how
  words, the title, the picked row's mark and a box are drawn. The page measures through them, so
  letters of one width and of many both stand in columns. `style_letters` lends the engine's own.
- **The player's language.** `PageLetters::told` turns a page's title and its columns' heads into the
  game's own words where its install is translated ("MAP" to "KARTE"), in the lists, the scoreboards
  and the panel that arranges the columns. What a player types in the search stays as it is.
- **The foot** has the keys, each in an ink of its own (`LetterRole::key`) and what it does faded
  after it, "ENTER PLAY": the first word is the key. Over them stand the news, and "3-12 of 200"
  while some rows are out of view. A game with buttons in the foot's corners says how wide they are
  (`PageLetters::corner_left`, `corner_right`, `corner_high`): the keys and the news keep clear of
  them, and stand above them in a narrow window.
- **Columns** are as wide as what they hold. Where they don't all fit they move closer, then the one
  that `rests` gets narrower, then the ones with the highest `goes` leave. Of two names in one cell
  (`pair`) the shorter stays whole while the longer keeps four letters. `read_column_choice` and
  `write_column_choice` keep a player's order and what he hid in a setting (`menu_demo_columns`,
  `sb_columns`), and `column_choice_lines` is the list he arranges them in.
- **The panel** stands beside the list, or under it in a narrow window. A window wider than tall has
  it beside from about 75 figures across, both a little narrower. A small window has none unless
  the page needs it.
- **The look at one row** (`draw_look_page`) fills the window with a picture, cropped and never
  stretched, puts words on a dark band above and below, and a board between: the game's own, or
  rows in the same letters.
- **Where things stand** comes back in `PageBoxes`, for the pointer. With `check` it also names words
  outside the window or over other words; the tests hold both pages to none in windows from 300 to
  1920 pixels across.
- **Pictures of maps** (`engine/serverlist/map_pictures.hpp`): `MapPictures` gives a map's picture or
  nothing, and never waits. A map wanted for a third of a second gets its picture made by a program
  the game starts at the lowest priority, one at a time and never during a match. The picture is
  kept on disk under the map's name, its file's size and a version of the drawing.

The `server-browser` lab pictures the page in both kinds of letters and in three window shapes.

## The drop-down console

| Command | What it does |
| --- | --- |
| `toggleconsole` | Opens or closes the console. |
| `clear` | Empties the scrollback. |

### Talk: chat and voice, for a multiplayer game

A single-player game has no chat. A multiplayer game opts in with `console/talk.hpp`'s
`add_talk` and a `TalkSpec` naming the routes it has (a team, the players near, one player); the
lines go to the view's chat sender, which the game points at its network, and the game reads the
voice keys each frame (`talk_voice`, the narrowest route held winning). Keys are bound only where
the player bound nothing.

| Command | Key | What it does |
| --- | --- | --- |
| `say <text>` | | A chat line to everyone. |
| `say_team <text>` | | A chat line to your team. |
| `say_near <text>` | | A chat line to the players near you (the game's server decides how near). |
| `whisper <nick> <text>` | | A chat line to one player. |
| `messagemode` | T | The chat line opened for everyone: Enter says it, Escape drops it. |
| `messagemode2` | Y | The chat line for your team. |
| `messagemode3` | U | The chat line for the players near you. |
| `+voice` | V | Talk to everyone while held. |
| `+voice_team` | B | Talk to your team while held. |
| `+voice_near` | N | Talk to the players near you while held. |

### Ignore lists: chat a player stops reading

`console/chat_ignore.hpp` (`add_chat_ignore`): `ignore <name or number>`, `ignore_id`, `unignore`,
`unignore_id`, `ignorelist`, `ignore_team`, `unignore_team`, `unignoreall`, `unignoreall_team`, and
the settings `ignore_opponents` (0..2), `ignore_spec` (0..2) and `ignore_tv`; an ignored
player's team chat still shows. The game
reads each incoming chat line into a `ChatLine` (who said it and how) and keeps a `ChatRoster` of the
players; `chat_ignored` says whether the line goes, and `chat_new_level` clears the players' flags
on a new map. A dropped line reaches nothing: not the console, the chat sound or a trigger.

The filters: `ignoretext <words>` drops a chat line that is wholly those words (`*` any run, `?`
one character, `\` the next as written; case counts; 3 characters at least), `ignorenick <name>`
a line said by that name (`name: `, `(name): `, after a leading `[...] `), whoever has it;
`unignoretext` and `unignorenick` take one away (`all`: every one), and either alone lists them
with the lines each dropped. They are kept until quit and need no roster.

## Menu rows bound to the console

A game's option pages are one table of rows (`engine/ui/menu_settings.hpp`, `ge::ui::SettingsMenu`,
M106h1a) over the menu model. Each `SettingRow` names its page, id, words and kind, the name the
console must know for it to be lit, and its route: nowhere, the client's settings (written at
once as `<name> <value>`), the local server's (`sv <name> <value>`, held on the hosting page until
`start`), or the hosting settings (written at `start`). The game wires `SettingsConsole` to its
client console and, when one runs, its local server's, calls `refresh` when the menu opens and
after the console changed something, and passes each frame's menu events to `handle`.

- **Lit**: built, a game open if the row needs one, its needed name known as a setting or command
  (a key row also needs its command's first word). Labels are always lit; back rows go dim in a
  look without them, except on the pages in `keep_back_on`. A dim row is skipped by the focus and
  lights by itself at the refresh after its name registers.
- **Reading and writing**: toggles by a non-zero number, choices by equal numbers or equal words
  ignoring case, sliders clamped (or shown reversed, as the percentage from the highest), an empty
  value written as `""`. A bit row holds one bit (a toggle) or as many as its highest choice takes
  of the number setting it needs, folded into a fresh read of that number. A mode list's choices
  are its own then the words of `modes_from`, its setting the picked position.
- **Key rows** show `???`, the key, or `<first> or <second>`, and a change asks the game to bind the
  next key press (`SettingsOutcome::rebind`).
- **Typed rows** read their setting when their page opens and while it is not on top, and write
  `<name> "<words>"` (quotes taken out) on enter or on leaving the page when they changed. A
  console field shows its words, two spaces and the value (`SET` for a set secret), cut to its
  label column (`field_text`).
- **Actions** run their line with each `{id}` replaced by that row's words on the page (text typed,
  a choice's words, or its value when the table fixes them), each stripped to one console word;
  nothing runs when a row is missing, dim, unpicked or empty. A `tab:<page>` row swaps the page on
  top. `reset` puts back the default keys, then every client row's setting, then reads again.

- **Held** (`SettingsConsole::why_held`): a setting the player cannot change now (a classic look, a
  ruleset, the server) dims its row, and the word it answers stands where the value was.
- **Reset one page** with `reset_page`; its keys stay.

## What every menu shares

The parts of a menu that are the same in every game (`engine/ui/`, M169); each game draws them in its
own look. A game that uses none of them keeps the menu it had.

- **Simple and advanced.** A row marked `advanced` is shown only while `Menu::show_advanced` is on. A
  heading goes with its rows. `Menu::shown` is the one answer, so a game that draws its own pages
  skips every row it says no to. `Menu::hidden_changed` counts the rows a page hides that are not at
  their defaults (`Item::changed`, filled from `SettingsConsole::changed`), for the page to say.
- **The screen's rows** (`screen_rows.hpp`). `ScreenRows::add(page)` puts Display Mode, Display, Aspect
  Ratio, Resolution, Refresh Rate and Apply on a video page, filled from what the display lists; the
  game hands in a `ScreenDesk` (`platform::WindowDesk` over its `WindowCvars`), calls `refresh` each frame
  before the menu's input, and passes the events to `handle`. Apply shows the choice and opens the page
  that asks to keep it; unanswered, it goes back after 15 seconds, and until it is kept no setting has
  changed.
- **The microphone's rows** (`mic_rows.hpp`). `MicRows::add(page)` puts Mic Device, Mic Test and the line
  that says what is wrong before `voice_threshold` on an audio page; the game hands in its
  `platform::Microphone`, calls `refresh` each frame and passes the events to `handle`.
- **Search** (`menu_search.hpp`). `search_menu(menu, text)` gives the rows on every page a player can
  reach, best first, with the way there ("Video > Effects"). It looks at names, setting names, the
  row's other `words`, values, help and page titles; every word typed must be found. It finds
  advanced rows too. `Menu::show_row` opens a result with the focus on it, and keeps an advanced row
  in sight until its page closes. The page that shows results sets `Page::searched` off.
- **Size** (`menu_size.hpp`). The slab view takes it in `MenuStyle::size`; a game that draws its own
  pages asks `menu_space` for the pixels in a unit and the units it has.
- **A word for one value of a slider.** `Item::word` stands in the number's place while the value is
  `Item::word_at` (0 unless said): a slider whose 0 switches the thing off says "Off", not "0%".
  `item_value` gives it, so a game that draws its own rows by it has nothing to do.
- **A picture drawn live.** `Item::paints` draws in the picture's place beside the column while the row
  has the focus, each frame, so it can answer the row's slider.
- **Brightness** (`brightness.hpp`). `brightness_row` makes the brightness slider show a test picture
  (marks a little lighter than black, marks a little darker than white, a grey scale, a dim passage)
  and the line that says what should just be seen; with a word it dims the row instead, for a look
  that holds the brightness. The game hands in what its renderer makes of a colour now
  (`docs/rendering.md` § Post); `draw_brightness` draws the picture for a game with its own pages.
- **The settings** (`MenuOptions::bind`, `menu_options.hpp`):

| Name | Default | What it does |
| --- | --- | --- |
| `menu_scale` | 1 | how large the menu is, 0.25 to 1; 0.5 is half as large |
| `menu_fill` | 1 | a smaller menu uses the room it frees: more rows, more width for words |
| `menu_padding` | 0.05 | the share of the window's height a smaller menu keeps free at each edge, 0 to 0.25 |
| `menu_align` | 0 | where a smaller menu stands: 0 in the middle, 1 at the top |
| `menu_advanced` | 0 | the settings pages show their advanced rows |

A game whose pages are drawn for one size binds with `sized` off and has only `menu_advanced`.

## The config and controls pages

Two more menu pieces any game with a console uses (`engine/ui/menu_config_pages.hpp`,
`engine/ui/menu_controls.hpp`).

- **Configs.** `cfg_choices` gathers the runnable files: names ending `.cfg` (matched without
  case, a bare `.cfg` refused) from each console folder in turn, then the content's top level,
  sorted with case folded and one of each name kept (a folder's copy first). `ConfigPages` fills
  the load page with a row per file (an empty-list row when there are none) above what the page
  held already; pressing one runs `exec <file>` and closes the menu. The save page's typed name,
  cleaned by `cfg_typed_name` (no slashes or quotes, no trailing `.cfg`), goes to
  `writeconfig <name>`, which closes the menu too. `guard` dims the rows that open either page
  while a level is running.
- **Controls.** A game lists its moves (`Move`: the bound command, the row's words, an optional
  tab, older spellings of the command). `ControlsPage` builds one page per tab (`<page>`, then
  `<page>_<tab>`), each led by a row per tab (`tab:<page>`, swapped with `swap_to_tab`), then a
  row per move (`c<n>`). A row shows the move's game-mode keys (`keys_label`: `---` for none,
  upper case, `WHEEL UP`/`WHEEL DN`, as many as fit twelve characters), counting a key bound to
  any spelling or synonym of the command. A changed row asks the game for a key; `bind` sets it
  (a move holding two keys loses both first) and `clear` unbinds every key of the move. A game
  that builds its own rows calls `keys_of`, `bind_key` and `clear_keys` on the `Move` itself.

## The recordings page

`engine/replay/recordings_page.hpp`'s `RecordingsPage` is DEMOS: every recording a player has, found
by typing and watched. It stands on the recordings library (`docs/replays.md` § The recordings
library). A game hands it a `RecordingsSetup` (its library and library settings, the recordings
inside its paks, and a check run on the chosen one) and calls `open`, then `input` once a frame
until it says `play` (`chosen`), `leave` or `pick_folder`.

- **The list** is what the library knows, in the order of `menu_demo_sort` (newest first unless the
  player says otherwise), with date, map and score. Typing narrows it: a map, a player, a team, a
  score, a date. While the library reads on, the row the player picked stays picked;
  till he picks one it is the first. The panel beside it shows
  the picked match's scores, with its map's picture dim behind them; a small window leaves it out.
  Recordings inside the game's own files may come later: `set_packed`.
- **Scores.** SPACE opens the picked match's scores over the whole window, the map's picture behind
  them; SPACE or ESC closes them. A game's own scoreboard goes there with `RecordingsSetup::board`;
  where it says no, the page lists each team with its players under it.
  While the player types, SPACE is a letter; a step to another row ends the typing.
- **One match, one row.** Recordings of one match (`docs/replays.md` § The recordings library) are one
  row, by the best of them, with how many views there are ("3 views"); any of them answers a search,
  and favourites, tags and notes are the match's. `chosen_copies` gives a game the other files.
- **A player's name** in the scores or on the board is lit under the pointer when the match can be
  watched through him, the foot says "Click to view x's perspective", and a click plays it. He can be
  when he made one of the recordings, which then plays, or when one is everybody's view and has him.
  `start().who` is his name in the file `chosen()` is. P lists the same players for the keys. A look
  gives back where it drew each name (`Boxes::names`) and asks who is lit (`lit_player`); a game's
  own board does both through `RecordingsSetup::named_board`.
- **Its pictures.** A `.ged` that carries small pictures (`docs/ged/README.md` § 9) shows them over the
  scores in the panel: the closing scores' one, and its moments in a row with their times. A moment is
  framed under the pointer, the foot says "Click to watch 4:46: the last flag", and a click plays from 5 s
  before it. A game does nothing for it; one that takes all of the panel's room for its scores keeps it.
- **Folders.** TAB lists the folders searched: the game's own, which stay, the player's
  (`demo_folders`), and a row that adds one. ENTER asks for the system's folder chooser:
  the game opens it (`platform::pick_folder`) and answers with `folder_picked`. DELETE takes a folder
  off the list; the files stay.
- **Demos on the net.** A game that hands in a `NetRecordings` (`docs/replays.md` § Recordings on the
  net) gets the player's sites (`demo_sources`) in the same page. They are asked when the page opens,
  and what they list stands among the player's own files in the page's order; each site is a place
  LEFT and RIGHT reach. ENTER fetches the picked one, the foot tells how much of it is here, and it
  plays once it is, if it is still the one picked; otherwise it only comes. H, P, V and X fetch first
  in the same way. In the folders' list the sites follow the folders, each with how many it lists,
  ASKING or NO ANSWER; ENTER on one, or on ADD FROM THE NET, types an address.
- **Playing.** ENTER runs the game's check: a refusal shows its reason and the page stays.
- **Videos.** V asks the game for the picked one's (`RecordingFilms::make`), and takes it back while
  it waits or is being made (`standing`, `stop`). X offers the file, written out by the game when it
  is inside its own files (`write_packed`), and a clip of the best moment through its player's eyes.
- **The pointer.** A press on the columns' heads opens the columns' list, one on the scores opens them
  over the whole window, and the button that names the place turns back on its left half.
- **A line of the game's** goes in the foot with `say`.
- **Looks.** The page is drawn on the engine's list page (`docs/console.md` § The list page), in the
  letters a game lends (`draw(out, letters, caret)`) or in the engine's own (`draw(out, style)`).
  `problems` lists what did not fit.

The `recordings` lab pictures every view over made-up matches, and over a site on this machine.

## The drop-down console

The backquote key (under the tilde) slides the console down from the top of the screen over the
game. It holds everything that happened, each line coloured by its kind: the console's own
output, the commands typed (after `]`), chat to everyone, to the team, to the players nearby and whispers, the server's
messages and the game's events. Closed, the newest few lines show at the top of the screen for
a few seconds (the notify lines).

While a game loads, the game can hold the console over the whole screen (`set_full`, as the
classic games start); let go, it slides up at `con_speed` to where it was.

The input line edits in place (left, right, home, end, backspace, delete). Page Up and Page
Down scroll the lines. Up and Down walk the history while no list of suggestions is showing
(and Up while the list shows with no row selected); a line recalled from the history lists
nothing until it is edited. Ctrl-P and Ctrl-N, and the wheel with Shift held, walk the history
whatever is listed. The wheel scrolls the lines three at a time (a page with Ctrl held);
Ctrl-Home and Ctrl-End go to the oldest and the newest line. Ctrl-L empties the scrollback, and
Ctrl-C the typed line when no text is selected (with a selection it copies). Insert switches
between typing into the line and typing over it. Ctrl-V (Command-V on a Mac) and Shift-Insert
paste the clipboard, each line break a `;`.

**Autocomplete.** While the first word is typed (after a `/` or `\`, or bare while `con_chat` is not 1),
every command, alias and cvar it starts is listed under the input line: the one submitted most
often from this console first, then the shortest, then by name, at most `con_suggest` of them.
In the rows left under those come the names the word finds more widely, each step's further down and
each name once (`console/find_names.hpp`): the names that contain it, then those with its letters in
that order with anything between, then those whose help text says it, with what the help says in the
row. Tab, Right and the dim rest of the word go by the names the word starts; when it starts none,
Tab selects the first row, and Tab again takes it.
Each row shows a cvar's value after `=`, an alias's body after `:` or a command's help. The rest
of the word that Tab would add is drawn dim after the cursor. Tab takes the only match: `/sv_dea`
and Tab gives `/sv_deathmatch `, ready for `1`. With several matches Tab completes the word to
what they all start with and keeps the list open (`/r_part` and Tab gives `/r_particles` while
`r_particles` and `r_particles_scale` both match: a sub-setting extends its parent's name); when that adds nothing, Tab selects the first
row, and Tab again takes it. Right does what Tab does when the cursor is at the end of a typed
line (so the dim rest of the word is taken with it); anywhere else it moves the cursor. Down steps into the list and down it, stopping at its last
row; Up goes back up it and, from its first row, out to the typed line, where typing goes on (the
hint follows the selected row; a key typed lets the selection go). Tab takes the selected one,
also under a game's own Tab (Quake II's `com_completion_mode`), and Enter on it fills in a
cvar's name for its value or runs a command or an alias. A blank after the word ends the list, unless the word is a setting
of a few values.

**A setting's few values.** A cvar that takes at most eight values (literal words in its values
text, a whole-number range of an integer cvar spelled out, a boolean's 0 and 1; `value_choices` in
`console/words.hpp`) lists them in its row, `r_tone = modern  (classic, modern)`. Typed with a blank
after it, `/r_tone `, the list becomes its values in their own order, each with what it does and the
one it has now marked `(now)`; the typed text narrows them, Tab takes one and Enter runs the line.

**A game's spellings.** A game's own name for one of ours (a cvar synonym or a command synonym, §
Layers) is listed too, with the setting's value and its few values, and says whose it is: `gl_tone
= modern  (classic, modern)  alias of r_tone`. Our name says the game's: `r_tone = modern  alias
gl_tone`.

Enter submits the line:

- a line starting with `/` or `\` is a command, with that character dropped: `/r_bloom 0`,
  `/say hi`;
- a line starting with `//` is a note: shown in the scrollback, never run or said;
- any other line is a chat message to everyone while `con_chat` is 1 (a multiplayer game sets
  it), a command while it is 0 (single player has nobody to chat to), with 2 a command when
  its first word names a command, alias or cvar (in any case), else a chat message, and with 3
  a message to the team. A game with its own rule for this (`ConsoleView::game_chat`: 0 command,
  1 everyone, 2 the team; Quake II's 0) rules over `con_chat`.

`clearnotify` lets the notify lines so far go. `remotemode [address [password]]` sends every line
typed without a slash to the game's `rcon` command (setting `rcon_address` and `rcon_password`
when given and the game has them), the prompt `#` in place of `]`; `remotemode` again ends it. A
game joining a server shows what is coming on the console's FOOT (`set_foot`): a bar and the file's
share and size, or "Loading <map>...".

WHAT RUNS IN THE BACKGROUND stands at the panel's top right while the console is down, a row a job:
two or three words ("Upscaling HUD"), a bar and the share done; a job that cannot say how far it is
has a bar with a piece going to and fro. A job says so itself, from the thread it runs on, by
holding a `core::Busy` (`engine/core/busy.hpp`) for as long as it runs, so every game on the engine
shows it with nothing to wire. A job over within half a second never shows, and with none running
nothing is drawn. The engine's own: "Reading demos" (`replay/library.hpp`, not while it waits for a
match to end) and "Downloading demo" (`replay/net_recordings.hpp`).

`condump [name]` writes the scrollback to `<folder>/<name>.txt` (`condump.txt` with no name), the
folder being the game's (`set_dump_folder`); a name with a folder in it is refused.

Its cvars:

| Cvar | Default | What it is |
| --- | --- | --- |
| `con_height` | 0.5 | the share of the screen it covers when down |
| `con_speed` | 3 | how fast it slides, screens a second (0: at once) |
| `con_lines` | 1024 | the lines of scrollback kept |
| `con_notify` | 1 | 0: no notify lines at all |
| `con_clearnotify` | 1 | 1: opening or closing the console lets the notify lines so far go (the scrollback keeps them) |
| `con_notify_lines` | 4 | the newest lines shown at the top while it is closed (0: none) |
| `con_notify_time` | 4 | how long a notify line stays, s |
| `con_chat` | 0 | a line typed without a `/`: 0 a command, 1 said to everyone, 2 a command when its first word is known, else said, 3 said to the team |
| `con_scale` | 0 | the text's size against the console's own (0: 1) |
| `con_suggest` | 8 | the suggestions listed under the input line (0: none) |
| `con_bgalpha` | 0.85 | how much of the game the panel hides, 0 to 1 |
| `con_font` | mono | the charset the console writes in (`docs/charsets.md`: `terminal`, `mono`, ...); empty for the UI font, and a name no charset has draws in the UI font too |

The view (`engine/console/view.hpp`) is a model that holds no pixels. `ui::draw_console`
(`engine/ui/console.hpp`) turns it into the 2D layer's draw list, which the game draws over its
frame and the `console` lab draws on the CPU (`make lab LAB=console`). A game sets the look (the
sizes, each kind's colour, the list's colours) in a `ConsoleStyle`.

The keyboard reaches it through `ui::feed_console` (`engine/ui/console_keys.hpp`): each frame's
key events go to the binds by their bind names (`console::usage_key`, held modifiers spelled
before the key), in the `console` table while the view is down and the `game` table while it is
up, so the key under the tilde opens and closes it; while it is down the input line also takes
the edit keys (with a held key's repeats) and the typed text, and `ConsoleKeys::held` tells the
game to read no keys that frame. Fall Line's window does exactly this: the tilde drops the
console over the run, the skier coasts on with no hands while it is down, Escape closes it
(rather than quitting), and the 2D pass draws it after post. The `world` lab's `console` still
(`--console=1`, the default) photographs it over the game's own frame.

### Text markup: glyph escapes and colour codes (M21k)

Two passes, at two times (`engine/console/markup.hpp`):

- **Glyph escapes** turn typed text into glyph cells once, when a command takes the text in:
  `echo` (every escape) and the chat commands (the dollar escapes only: a caret in chat is sent
  as a caret), while `con_escapes` is 1. What comes out is plain text, kept, sent and logged as
  it is. A cell is a byte of the classic 16 by 16 glyph sheet; in the engine's text the cell c is
  the code point c, which a sheet font draws (`cells_text` and `text_cells` cross to raw bytes).

  | Typed | Gives |
  | --- | --- |
  | `^c` | c in the sheet's second set (its cell plus 128); `^` before a space or at the end stays, `^^` is the second set's caret |
  | `$xHH` | the cell the two hex digits spell (either case; `x` lower case); `$x00` a space |
  | `$:` `$\` | a line break (10), the arrow mark (13) |
  | `$[` `$]` | the gold brackets (16, 17) |
  | `$0` .. `$9` | the gold digits (cells 18 to 27) |
  | `$,` `$<` `$-` `$>` | a small dot (28) and the first set's bar (29 to 31) |
  | `$$` `$^` | a dollar sign, a caret |
  | `$(` `$=` `$)` `$a` | the second set's bar: left end, middle, right end (128 to 130), knob (131) |
  | `$W` `$G` `$R` `$Y` `$B` | the round lamps: white (132), green, red, yellow, blue (134 to 137) |
  | `$b` `$c` `$d` `$.` | the solid block (139), the small arrow (141, twice), the second set's dot (156) |

  The pass reads left to right once and never reads what it wrote (`$^h` is a caret and an `h`;
  `$$x41` is `$x41`). A dollar sign before anything else, a bad digit, or one at the end stays as
  typed. A command line's own `$name` expansion runs first and only outside double quotes, and it
  keeps a `$word` that names nothing; so write escapes inside quotes: `echo "$1$2$3 frags"`.
- **Colour codes** stay in the text and are read each time it is printed or drawn: `&cRGB` (one
  hex digit a channel, drawn as 17 times the digit) colours what follows, `&r` gives the text its
  own colour back, and the engine's ten `^0` .. `^9` colours read alongside. The codes take no
  room: wrapping, centring, selection and clicks count only the letters. A colour lasts to the
  next code or the end of the print, across its line breaks, and tints every glyph, the second
  set's too. A code that is not whole is shown as typed. The console's lines, notify lines and
  centre prints (`ui/marked_text.hpp`) and the HUD's draw strings read them.

| Setting | Default | What it does |
| --- | --- | --- |
| `con_escapes` | 0 | 1: echo and chat read the glyph escapes (a game whose players write them turns it on) |
| `con_colorcodes` | 1 | the `&` codes: 0 shown as typed, 1 coloured, 2 removed but drawn in the text's own colour |

A game reads the escapes wherever else its players write such text (a name, a HUD element's
words) by calling `glyph_escapes` itself.

## Recipes

A RECIPE is a cfg an agent writes to drive a game's window with no one at the keyboard: join a
server, open a page, press keys, read the page back, take a picture, quit. It is the console
language run with `+exec`; the `window-recipes` skill is the procedure and keeps recipes to start
from. Its commands exist only in a window started with `-recipes` (`se -recipes ... +exec r.cfg`):
a player's console has none of them, so no cfg, bind or server can press the menu or sleep past a
ruleset's wait limit (`add_recipe_commands`, `GameMenu::add_cvars(con, true)`).

| Command | Home | What it does |
| --- | --- | --- |
| `sleep <seconds>` | engine (`console_builtins.cpp`) | The rest of the buffer runs once that many seconds of the host's clock have passed. A host with a clock hands it in with `Console::set_time` each frame (a window's wall time); with none, `sleep` is a `wait`. A host's own line (`execute`) runs past a sleep and leaves the held commands where they were |
| `con_type <line>` | engine (`console_builtins.cpp`; the console's typist, set by `ConsoleView`) | The console opened and the line typed into it as a player would, then Enter: the line echoed, its answer under it. How a recipe pictures what a typed name or `help` prints |
| `menu_press <key>...` | Shooter's Edge's menu (`engine/ui` `menu_key` names the keys) | Keys pressed on the menu, one a frame: `up` `down` `left` `right` `enter` `escape` `del` `refresh`, a letter or `space` (the scores or the look at a server on DEMOS and JOIN A GAME, `enter` elsewhere). `escape` on a closed menu opens it, as the key does |
| `menu_select <item>` | Shooter's Edge's menu | The item with that id on the page up focused and pressed |
| `menu_bind <key>` | Shooter's Edge's menu | The key a CUSTOMIZE CONTROLS row waiting for one is given the next frame, as if pressed (any key `bind` names; `escape` leaves the row, `backspace` or `del` clears it). Press the row with `menu_select` first, and a frame later |
| `menu_list` | Shooter's Edge's menu (`engine/ui` `describe_page`) | The page up printed: its id and title, then a line an item: `>` the focus, `-` disabled, the id, the words, `= value`, `-> page` it opens |
| `entlist [radius]`, `enthide <number\|model>...`, `entshow [...]` | Shooter's Edge's window (`client/view/entity_debug.hpp`) | The entities in view listed nearest first (model, origin, effects, alpha, scale); those named left out of the picture, or drawn again |
| `screenshot <name>`, `condump <name>` | engine | The next frame as a picture; the console's lines as a text file |

A recipe takes its arguments as cvars set before it (`+set recipe_server 127.0.0.1:27500 +exec
my.cfg`, read as `$recipe_server`). `sleep` is wall time, so a recipe never feeds a digest: a lab
is the deterministic tool, a recipe the window's.

## Tooling

```sh
ge cvar ls [<prefix>]            # every cvar of the game: value, default, kind, range, flags, help
ge cvar get <name>...            # the named ones (an unknown name: the nearest known)
ge cfg check <file>... [--server]   # every problem at file:line, and each name nothing reads
ge cfg exec <file>... [--cmd=...]   # the same, then what changed and what it printed
ge cfg dump [--out=my.cfg]       # every player setting, commented: a cfg to start from
```

`--server` checks a cfg as a dedicated server's, where the server's cvars may be set.

## The reference manual

The player's manual of every setting, console command and launch flag is generated from the
programs' own registrations, never kept by hand, so it cannot fall behind the code
(`engine/console/manual.hpp`, `manual_page.hpp`; row M21f):

1. **Each program describes its live console** (`describe`): every setting with its layer, kind,
   default, range, flags, help and values; every setting synonym and command synonym (a game's
   own spelling of ours); every command with the layer it was added in; and the flags the program
   documented (`Console::set_manual`'s `FlagDoc`s, the same table its parser refuses unknown
   flags by). A program with games writes one PASS per game: Shooter's Edge's window loads each
   game's own layer in turn as a game switch does (`se -manual <file>`, client/window/manual.hpp; the
   Quake pass is QuakeWorld's too), the dedicated server writes the game it serves
   (`sesv [+set fs_basegame q2] --manual=<file>`); any console writes its one pass with `writemanual`.
   A dedicated server's GAME words (its rules' `map`, its admin's `kick`, the relay's and the
   lists' words), which the game takes through `ServerGame::console`, are declared as
   `ServerGame::words` (`GameWord`, Shooter's Edge's `net/server_words.hpp`) and registered on the
   server's console in the game's own layer (`add_game_words`), so Tab, `cmdlist` and the manual
   know them; a word the game takes but does not declare still runs, unlisted. The RULES' own
   settings (`deathmatch`, `coop`, `skill`: the game's rules' cvars, made with each map and set
   through the same hook) join a pass through `ManualInfo::more`: Shooter's Edge makes each
   game's rules with no map (`server/rules_manual.hpp`) and describes them in the game's layer.
   The SCRIPT'S WORDS join every pass too: each game value (a `$` macro: `add_macro`'s `help`),
   each function an expression calls (the expressions' own, `Console::builtin_func_docs`, and
   the game's, `add_game_func`'s `args` and `help`), each marked `team` when it reads the player's
   own state (a strict ruleset's limit holds it). A game's MISSION PACKS are games of the source
   that take in their game's rows (`# game q1-hipnotic Scourge of Armagon | q1`) with a NOTE that
   says how to play one (`# note q1-hipnotic ...`): a pack brings no settings of its own.
2. **`ge manual <source>...`** merges the passes into rows: a name's COMMON definition (the layer
   under the games'), each game's own where its layer met the name (`same`: the game's default and
   words; `own`: the game's own meaning under the same name), its spellings per game, the games it
   is in (none named: all) and the programs that have it.
3. **The page** (`user-manual.html`, one file with no outside script, and `manual.json` beside
   it) opens with the console language's guide (`console/script_guide.hpp`, the same words as a
   game CLI's `script help`), then searches names, spellings and help, filters by game (a mission
   pack's filter says its note), kind (settings, commands, launch flags, game values, functions),
   layer and program, shows the picked game's own default and meaning in place, and links every
   row (`#setting-gamma`, `#function-has_weapon`).

`make manual` runs all three into `build/manual/` (`tools/manual.sh`). The window needs one game to
start: Quake's shareware release, fetched once and checked by the enhance tool
(`GE_MANUAL_GAME` names another source); every other game's own layer is loaded without its
files. Each release carries the page as one of its files
(`shooters-edge-<version>-user-manual.html`, the `release` workflow's `manual` job). A new setting, command or flag needs nothing
more than its registration, its help and, for a flag, its row in the program's flag table; a
dedicated server's game word, its row in the game's words; a game value or function, its words
in `add_macro` or `add_game_func` (a test fails Shooter's Edge's value left without them).

