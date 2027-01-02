# A player's game CLI

Every game on the engine gets a command line for its **players' agents**: `<game>_cli`
(`secli` for Shooter's Edge). It does everything a player does with a game except
the playing: change a setting, find a server and who is on it, host a game or join a friend's,
run a command on a server's console, read what went wrong. A person asks their agent ("host a
game for four of us on e1m2", "join Ann's server", "turn my mouse down"), and the agent runs the
CLI and reads one JSON object back.

`ge` (engine/cli/ge) is the developer's command line: it builds, tests and grows a game repo. The
game CLI is the player's: it ships beside the game's window and dedicated server and never needs
the source.

## The layers

The CLI is built in the three homes every feature lives in (docs/architecture.md § Plugins):

| Layer | Where | What it gives |
| --- | --- | --- |
| Engine | `engine/cli/game/` (`ge::gamecli`, `cmake/GameCli.cmake`) | The frame (the command table, the parser, the answer, `help`, `help --json`, `skill`, `install-skills`) and every generic command: `path`, `settings list/get/set/reset/check/format`, `server settings/set/check/format`, `servers`, `servers find/filters/join`, `server info`, `players`, `rcon`, `route`, `host`, `host list`, `host stop`, `host send`, `join`, `logs`, `account signup/signin/code/recover/show`, `friends list/add/remove/block/unblock/invite/invites/status`, `ranked find/status/leave` |
| Toolkit | `engine/cli/toolkit/` (`ge::toolkit`) | The command groups `ge` and every game's CLI share, run under the program's own name: `pak ls/extract/build/convert/sum`; `qc build/disasm/run/trace/profile` where the game links the quakec plugin; `mod check/pack/key/sign` where it loads C++ mods; `map info/ents/liquids/slice/check` where it links the bsp plugin; `replay export` where it has demo writers and `replay merge` where it has readers of single-view demos (`docs/replays.md` § Export to a game's own demos, § Merging views); `bug find/report` (§ Reporting a bug) |
| Plugin | `genres/<name>/cli/` or `kits/<name>/cli/` (built into `ge_<name>_cli`) | A group of rows any game linking the plugin adds, with the flags each row takes (`Spec::command_flags`): classic enhance's `content` (the install's packs, their release by SHA-256, the enhanced cache) and `upscale` (everything of a game upscaled into one folder or pack, for ezQuake or a friend); the brush maps' `map build` and `map plan` (a map compiled from a plan or an SVG floor plan, docs/levels.md) |
| Game | `games/<game>/cli/` | The game's `Spec` (its programs, ports, protocol, places, launch words, the settings it registers) and its own rows: Shooter's Edge's `demos`, `demos find/play/fetch/sources`, `demos pack`, `demos unpack`, `demos fetch-files` |

### The toolkit

A command a modder or a player needs without the engine's source (read a pak, pack a mod, check
a cfg) is written once in `engine/cli/toolkit/` as a `Row` (its words, flags, summary, example and a
`run` over a `Call`) and both front doors list and run it: `ge pak ls` and `secli pak ls` are
the same body. A row never writes `ge` into its answer: the next step and the usage line name
`Call::program`, so a player's agent is told `secli pak extract …`, never a tool it lacks. A row
whose body is a plugin's (the `qc` rows: the quakec plugin's tool; the `map` rows: the brush
plugin's) names that tool, and each front
door runs it its own way: `ge` builds the game repo's tool executable and hands it the words, a
game's CLI that links the plugin calls it in its own process (`Spec::offers` and `Spec::tool`,
`kits/quakec/cli/`, `kits/bsp/cli/`). A row may also need something the game has (`Row::needs`: the `mod`
rows need a game that loads C++ mods), and a CLI lists only the rows whose need its `Spec::offers`
names, so Fall Line's has neither `qc`, `map` nor `mod`. The groups moved in one at a time (M60c):
`pak`, `qc`, `mod`, `map`. The settings were shared already (both doors check and tidy a cfg
through `engine/console/cfg.hpp`), and the two demo packers do different jobs (`ge demo pack`
wraps any recording in zstd; `secli demos pack` writes the game's replay file), so neither moved.

A generic command works for a game through its `Spec`; a field it leaves null makes the
commands that need it say the game lacks it. A game's main is one line:

```cpp
int main(int argc, char** argv) { return ge::gamecli::main(argc, argv, my_spec()); }
```

`ge_add_game_cli(<target> OUTPUT_NAME <game>_cli SOURCES main.cpp LINK <libs>)` builds it at the
build's root beside the window and the server, which the CLI starts from there (`--bin=<dir>`
points elsewhere).

## The answer

Text by default, a few lines; with `--json`, one object:

```json
{"command":"settings set","ok":true,"result":{"name":"sensitivity","before":"0.066","value":"0.09",...},"summary":"...","next":"..."}
{"command":"settings set","ok":false,"exit":1,"error":"no setting is called 'sensitivty'; the nearest is 'sensitivity'","next":"secli settings list sen --json"}
```

Exit codes: 0 done, 1 refused (the error says why, `next` the step), 2 a usage error (an unknown
command or flag is refused, never ignored). `<command> --help` is `help <command>`. `help --json` is the catalog. `skill` prints a
`SKILL.md` generated from the same rows (the loop, every command, the rules an agent keeps): a
player's agent gets it as a topic of the skill `install-skills` writes.

## The player's skill

`secli install-skills` writes what an agent needs to know of the game where agents look for it, with nothing
but the built programs. It is ONE skill with topics in it, so an agent loads only what the request needs:

| File | |
| --- | --- |
| `shooters-edge/SKILL.md` | the index: what the skill is for, each topic's file and when to read it, the rules that always hold, where the programs are |
| `shooters-edge/topics/<name>.md` | one topic: films (`movie`), moves from a text file (`move-scripts`), settings, keys and configs (`player-config`: § The player's configs), a bug
reported (`bug-report`: § Reporting a bug), every command of this CLI (`secli`), and the others as they land |

| Where | |
| --- | --- |
| (nothing) | the folder one is in: `.agents/skills` (Codex, Gemini CLI and others) and `.claude/skills` (Claude Code) |
| `--path=<dir>` | the same two in that folder |
| `--global` | the same two in the home folder, for every folder |

Run again after an update of the game it brings the files up to date and takes away older ones of ours (a topic
that is no more; `movie` and `move-scripts` as skills of their own). Each file's last line carries its hash, so
one the player changed, or their own by the same name, stays and is named until `--force`. `--dry-run` says
what would be done.

**To add a topic** write one markdown file; nothing lists it. Its front matter makes it a topic:

```
---
name: hosting                        the installed file's name: topics/hosting.md
topic: "host a game or a server"     what a player asks for, at most 90 characters: in the description and the index
description: "Use when ..."          its first sentence is when to read it: the index's third column
---

# Hosting
```

- The engine's: `consumer-skills/<name>/SKILL.md` (a game repo gets it from `ge skills sync` too). It names the
  programs `<game's CLI>` and `<game's program>`.
- The game's own: anywhere under `games/<game>/cli/`, embedded by `ge_embed_topics(<target> <function> <glob>)`
  (`cmake/EmbedTopics.cmake`) and handed in as `Spec::topics`.
- A long topic is more files: the further ones have `part-of: hosting` in place of `topic:`, and the main one
  names each (`hosting-tv.md`) where it is needed.
- It needs only the built programs: no `docs/` page, no `ge` command.

`gamecli::skill_faults(spec)` says what is wrong with them (one missing from the index, a part nothing names, no
front matter, words of the source tree). `tests/gamecli_skills_test.cpp` holds the engine's to it; a game with
topics of its own holds its `Spec` to it in a test.

## Reporting a bug

`secli bug report "<title>" --what="<what happened>"` (and `ge bug report`, the same row:
`engine/cli/toolkit/bug.hpp`) makes an issue at github.com/barotaliga/ge out of a bug an agent met. `bug find
<words>` lists the open ones.

```sh
secli bug find rocket lift
secli bug report "Rockets pass through the lift" --what="..." --steps="..." --game=quake --log=listen-27500
secli bug report ... --yes=3fa91c20                 # the same words, the code it was shown with
```

- **The player sends it**, through GitHub's `gh` signed in as them; our programs hold no key. Without `gh` the
  answer is a link to GitHub's new-issue page filled in, and the report in a file.
- **Shown first.** Nothing goes out without `--yes=<code>`, and the code is a hash of the very text, so a text
  the command never printed cannot be sent.
- **Public, so masked** (`bug_text.hpp`): home folders, addresses of servers and people, e-mail, links, passwords,
  keys, the player's own name, and the words of `--hide`. Of a log only its warnings and errors are taken, so
  chat is not. It is a net and not a proof, which is why the text is shown.
- **Inert.** Control and invisible characters go, Markdown is escaped, mentions and issue numbers are broken, a
  log stands in a fence longer than any in it.
- **Not twice.** An open issue that sounds the same must be answered with `--add-to=<n>` or `--new`. The same
  report never goes out again, and at most five do in a day, counted in one folder for every program of ours
  (`ge/bug-reports` in the system's state folder).

The tests use a stand-in (`Call::github`). To try it by hand put a script called `gh` first on the PATH; never try
it on the real repository.

## Finding games on a disk

`secli games find <folder>...` looks through a folder, and everything under it, for games to add:
installs of any shop, copied discs, packs lying loose under another name, zips and disc images. A
game is told by the maps and files inside its packs, never by a folder's name.

```sh
secli games                                # the games added
secli games find ~/Downloads /Volumes/Old  # what is there, each pack checked
secli games add ~/Downloads                # what would be copied, and from where; copies nothing
secli games add ~/Downloads --only=quake2 --yes
```

- **Checked:** a released pack is known by its SHA-256. One with a released pack's size and other
  bytes is read file by file, and the damaged files are named. Any other pack (a later release, a
  repack) passes when every file in it reads. `--quick` skips the reading.
- **Each game's status:** `ready`, `added`, `damaged`, `incomplete` (what is missing is named) or
  `not_played` (this build has no such game). One game's packs found in two folders are put together
  and said so; a second copy is a line under the first.
- **Nothing found is changed.** `games add` copies into the data folder, prints its plan until
  `--yes`, and leaves a game already there alone. A damaged pack the game plays without is left out.
  One pack found later joins the game already added.
- Links are followed once, a folder that cannot be opened is listed, and the system's own folders are
  passed over.

The code: `games/shooters_edge/cli/games.cpp` over `classic/content/find_games.hpp`. The player's
skill (`secli skill`, `secli install-skills`) tells an agent the same.

## Textures, charsets and packs

`secli files` answers where a game's files are, which of two wins, and puts a downloaded pack in so that it
comes out again ([`own-textures.md`](own-textures.md) is the player's page).

```sh
secli files quake                             # the folders and packs in the order they win, and what was added
secli files list quake sounds rocket          # every kind of file a game loads, or the names of one kind
secli files which quake city4_2 --map=dm3     # the file drawn, those behind it, where the player's own may lie
secli files check quake pack.zip              # what would go where, and how much of it this game has
secli files add quake pack.zip --yes          # put in; without --yes the plan
secli files remove quake pack                 # out again
```

- **Nothing of the game's is written.** A pack becomes one `.pk3` of its own in the folder we keep for that game
  (`se/<folder>` in an install of the player's), named in `files-added.txt` beside it; `remove` takes only those
  files, and leaves one that changed since.
- **A download is not trusted:** only pictures, sounds and models are taken, sizes and names are checked before
  anything is unpacked, and configs are named to be read, never copied.
- A pack that fits no name of the game is refused (`--anyway`), with its charsets named
  (`--charset=<name>`).
- `known` is counted against the maps, models and pictures the player has, so a wall of a map he lacks counts as
  not known.

The code: `cli/files.cpp` over `classic/content/own_packs.hpp`, `known_pictures.hpp` and
`asset_kinds.hpp` (the table of kinds a new game adds its rows to).

## Settings

- **The player's config** is the game's own `config.cfg`, read on a console of the CLI's own. A
  change edits the one line that sets the setting (`engine/console/cfg_edit.hpp`: replaced where
  it stands, added, or taken out by a reset) and leaves every other byte alone, since the CLI
  knows neither the game's default binds nor every tier. A setting `autoexec.cfg` also sets is
  named, since it wins at the start. The game reads its config at its start and writes it at its
  quit: change settings while it is closed, or in its console while it runs. A game of a series
  (`Places::series`: Shooter's Edge's one config for every classic game) reads the series' file,
  then its own `config.cfg`, then the config the player saved for it (`Places::own`); a change
  goes to the last of them that sets the setting, else to the series' file. Files the game reads
  before them all (`Places::first`: a kind of setting kept in a file of its own) are shown and
  never written.
- **Its names** are the game's too: with `Spec::add_game_layer` a game's own spelling of a setting
  reads and sets it.
- **Described and checked** by the game's registration: the settings the CLI links itself
  (`Spec::add_cvars`: everything the game's libraries without a window register) and the
  **catalog** the window writes beside the config each time it saves (`cvars.txt`,
  `engine/console/catalog.hpp`: every cvar's kind, flags, default, range and help). With the
  catalog a value is clamped and refused by tier as the game would; an unknown name is refused
  with the nearest. A word for a number or a switch, and a word that is none of a setting's, are
  refused. Without a catalog, an unknown name is kept and the answer says so.
- **A server's settings** (`sv_` names, the game's rules) are refused by `settings set` and
  written by `server set` into the base game directory's `server.cfg`, the line that sets it
  rewritten in place (under `Places::keep`, when the game keeps what its servers write apart from
  the install: both folders' files are read, that one last). `server settings` works them out exactly as the dedicated process does
  (`engine/server/config.hpp`'s layers, in this process) and says where each value came from. A
  CLI that serves several games names the one meant with `Spec::server_game_of`, and tells the
  dedicated program with `Spec::dedicated_words`.
- **A running server is asked in its game's language** (`server info`, `servers`, `players`, `rcon`,
  `route`): a CLI that serves several games gives the protocol and the ports of the one meant with
  `Spec::asks_of`.
- **Checked and tidied** without running (`engine/console/cfg_tidy.hpp`): `settings check` and
  `server check` read a cfg (every config of the player's above, the install's `server.cfg`, or a file
  named) and list each line that sets a setting the game lacks (with the nearest name), a value
  none of the setting's own values fit (with what it takes, from the catalog's `values`) or a
  setting set twice; they exit 1 when they find one. `settings format` and `server format` write
  it back tidy: `--comments` puts each setting's one sentence above it, `--pretty` groups the
  settings into sections in one fixed order, each opened by a blank line and a
  `// UPPERCASE - what it holds` header, one a line with their values in one column and
  their sentences beside them in another, binds by key, then
  aliases and the other commands as written; `--defaults` (with `--pretty`) adds every setting
  the file leaves alone (a player's saved settings, a server's own), each at its default;
  every comment is the setting's sentence, the values it names with what each does, and
  "(Default: x)."; `--write` rewrites the file in place.
- **Imported** (`settings import <file>`): a classic config read through the layer of the game
  `--fs_basegame` names (`Spec::add_game_layer`: Quake's when it names none) and written in our
  names: each game's spelling of a setting by the setting's own name, a mapped or scaled value as
  ours (Quake II's `cl_gibs 0` becomes our `cl_gibfilter "1"`), every other line as written, so
  it sets what the original did. It prints the result, or with `--write=<file>` saves it to a new
  file (never over the one it read) and lists what it renamed. Classic configs still run as they are:
  importing is a choice, for a player who wants one config in one set of names.
- **How scripts are written** (`engine/cli/game/script.cpp`): `script help [<topic>]` prints the
  console language's guide (lines, settings, aliases and binds, `bindif`, `if` and its blocks,
  expressions, variables, functions, conditions, the limits), and its topics list what this game
  runs, read live off a console with the game's own scripting registered (`Spec::add_script`):
  `commands` (the language's, with their help), `values` and `functions` (the game's and the
  built-in ones, those of the player's own state marked: a strict ruleset holds them) and
  `rulesets` (the book of the game `Spec::rulesets` names, each saying what it limits). `--json`
  gives every topic's rows at once, for an agent helping a player write an `autoexec.cfg`.

## The player's configs

For an agent that sets a player up without the menus (`engine/cli/game/config.cpp`, `config_change.cpp`; the skill
`player-config` is how it goes about it):

| Command | Answers |
| --- | --- |
| `settings search <words>` | the settings and commands whose name, help, values or classic names hold the words |
| `settings trace <name>...` | the value the game ends up with, every line that set it, the one in force, and why it has no effect; `--with=<config>` as if that one were loaded; for a command, what it does and the configs' lines that run it |
| `config list` | the configs the game reads at its start, in order, the ones it looks for in vain, and the others |
| `config show [<name>]` | the active config as the game has it after its start, or one file |
| `config try <name>` | what would change if it were loaded, the commands it runs, and what it asks for in vain; nothing is saved, even by a `cfg_save` in it |
| `config save <name>`, `config use <name>` | written by the game itself (`cfg_save`, `cfg_load`) |
| `config bind`, `config alias`, `settings set`, `settings reset` | one line changed; `--file=<config>` in that config |
| `config get`, `config set`, `config remove` with `--path=<file>` | any config file's own lines, by name (§ Any config file) |
| `config backups`, `config restore <id>` | every config as it was before each change |

- **Whose settings, and which game's** (`sides.hpp`). Every `settings` and `config` command takes
  `--side=<client|server|tv|proxy|hub|forward>` and `--game=<name>`. The player's is the default, so one who doesn't
  host sees no server's settings; a search says how many more the other sides have. `server` reads `server.cfg` and,
  with `--port`, `servers/<port>.cfg` by the server's own code and order, `hub` the `hub.cfg` by the hub's; both are
  listed, shown, traced, tried, saved and changed as a player's config is. The TV, the proxy and the forwarder keep
  no config: their command line's words are found and listed (`Spec::programs`). `settings search` takes
  `--side=all` and `--game=all`; a setting two sides or two games have names both. `server settings`, `server set`,
  `server check` and `server format` are the server's side of the same. A word that names one of
  the games picks it; where the game has a `--game` of its own (a mod's folder), any other word is that.
- **One game or all.** Where games share a config a plain set reaches them all, and says so; `--one-game` writes
  the picked game's own value (`<scope>:<name>`), and a key or an alias to the game's own config beside the shared
  one (`config.<scope>.cfg`, `duel.<scope>.cfg`). `settings set` and `server set` take several pairs, all or none.
- **Any config file** (`config_file.cpp`, `console/cfg_lines.hpp`). `config get|set|remove --path=<file>` read and change
  a file where it lies, a player's or a server's, with the game there or not; `settings set` and `config bind` find the
  player's own file themselves. `--from=<file>` (`-`: the standard input) takes many lines in at once, `--dry-run` says
  each value before and after with its line, `--create` makes the file. Everything is checked before the one write: a
  setting the game or its server has (`--side`, `--game` pick whose) is held to its range (`--force` takes it anyway), any
  other name is a mod's and is written as given. `q2:timelimit` is the line by that
  name and the one inside `scope q2 { }`, by any name of the game; `timelimit` is neither (§ One game or all). A line
  in a scope for several games is left, and the one game's own goes below it. A line that sets the same setting by
  another name is left and named. Only the named lines change: the
  word before the name, comments, order and line ends stay, and a line in another command's block is that command's.
- **Passwords are never printed** (`secret_name`): an answer says `(set)` (only `config get` with the
  name itself shows one). A new server.cfg or hub.cfg, one given a
  password, and every backup are their owner's alone to read.
- **The game answers, not a copy of its rules** (`config_ask.hpp`). The CLI starts the window by
  `Spec::report_words`: no window shown, the whole start the player's own start makes, then the lines of a file
  (`console::answer_lines`) and its end, with nothing saved. The lines are `cfg_report "<file>"` (every value with
  what set it, the configs read, the keys, the aliases, as JSON: `engine/console/report.hpp`), the `cfg_load` being
  tried, and a second report. It also writes the
  catalog, and the CLI keeps its commands (`<state>/commands-<game>.json`), so a player's first `settings search`, before the game was ever started, knows every setting and command. `--args="+set fov 110"` adds the command line the player starts with. For a game
  that gives no `report_words`, or whose program is not there, the CLI works it out from the files in the
  engine's order and says so in `note`.
- **Nothing is lost by a change** (`player_config.hpp`). The file as it was is kept in `<state>/config-backups` (the
  newest 200; for a new one, that there was none), then one line is replaced: comments, keys and lines the CLI does not know stay. A config the
  game writes itself when it quits is refused while it runs, which the window tells by the lock it holds on
  `Places::running` (`engine/core/running_mark.hpp`); `--while-running` writes anyway.
- **What a game hands in**: `server_game_of`, `hub` (its `HubSpec`; `Places::hub_cfg` when its hub.cfg has a place),
  `programs` and `game_words` for the sides and games; `report_words`, `Places::configs` (the folders `cfg_load <name>` reads, the first the one
  `cfg_save <name>` writes), `Places::running` with a `RunningMark` in its window, and `Console::set_idle_note`
  (a mode of its own that overrides a setting).

## Servers

`servers find` is JOIN A GAME without a window: each game's own page (`serverlist::ServerBrowser`) opened on
the player's settings and folders, driven by the wall clock until every reply is in or `--wait` passes, its rows
printed (`engine/cli/game/server_finder.hpp`). So the lists (the LAN, `sb_masters`, the servers folder's masters
and hubs, web lists, favourites, a rendezvous, `--master`, `--server`), the filters, the search words, the saved
searches, friends and the ping through forwarders are the page's, and a filter added to the page needs only
its flag here.

- **Every game at once**: `servers find` asks for every game the player has (`Spec::game_words`, those whose
  files `locate` finds); `--game=<word>` for one, `servers` for the game the CLI is on. A server that speaks
  two games' languages is one row, the first game's.
- **Nothing hidden unsaid**: the player's own switches are set aside (`--my-filters` keeps them), and
  `left_out` counts what the search left out. `servers filters` lists the flags, the search words, the
  saved searches and each game's own filters with their choices.
- **A game hands in** what its window gives its page, through `Spec::browser_game`: its filters, its words,
  which maps and files the player has, how it is watched. Left null, the game is searched by every shared filter.
- **Names are strangers' text**: printed through the page's own plain letters, one line, cut at 60.
- `servers join <address>` asks the server with each game's query, so the game need not be named, and refuses
  before the window opens when there is no answer, a password, no slot, something the player lacks or the game
  open already, each with the way round (`--password`, `--when-free`, `--spectate`, `--anyway`). A map that must
  be fetched is said and no reason to refuse. It then starts the window as `join` does
  (`Spec::join_words`, `spectate_words`). A password is masked in everything printed.

`players` and `server info` ask one server; `rcon` sends the game's
remote console request (`--password`, else the player's `rcon_password`) and gathers the reply's
packets. `route <address>` runs the same refresh, then asks every forwarder it found for its list
and answers the lowest summed ping to the server (`engine/hops/forward/routes.hpp`): straight, or the
forwarders to go through, nearest first, with the chain the game's route setting takes.

`masters` lists those the game ships and the files of that folder (docs/networking.md § Masters every
program shares),
`masters add <host:port>` keeps one for the game, its servers and the hub (`--type`, `--game`,
`--name`; `--dry-run` only says what it would keep; `--announce` lists the servers you run there) and `masters remove <name>` takes it out,
or switches it off when the game ships it (`masters add` with its address puts it back).

The rendezvous's list is read beside them when the game lists there (`ServerQuery::listing`): the
player's `sb_rendezvous`, or `--rendezvous=<host:port>` (`engine/net/directory.hpp`). A match it
lists is a row even when it never answers the status query, as one behind a home router does
(`from` "rendezvous"); its `reach` (the session, and a sealed host's id and its master's tag) is
what `join --reach` takes, and the answer's next step names the join for the first such row.

## Hosting and joining

- `host --dedicated` starts the game's dedicated server detached through the engine's launcher
  (`engine/server/spawn.hpp`: its own session, so it outlives the CLI and a closed terminal) with
  `--root=<install> --port --for=0 --realtime` (`--keep=<Places::keep>` with them when there is one) and the flags asked, a cfg file's lines handed over
  with `--cfg=<file>`, its output in `<logs>/dedicated-<port>.log` (line-buffered, so the log
  reads as it runs). The CLI then asks it for its status for up to ten seconds and answers
  whether it serves, or with the end of its log when it died. With no `--port` it is the served
  game's own (`Spec::server_game_of`'s `default_port`, where a CLI serves several games).
- `host --open-port` also asks the home router to forward the port (the server's
  `sv_open_port 1`, docs/servers.md § The port opened on the home router; `--gateway=<address>`
  names the router when the default route's is not it), for a dedicated server and for the
  window's own alike. The answer is the server's own line: the public address friends join, or
  why no router answered (`router` and `forwarded` in the JSON). The window asks once its match is
  up, which can be after the CLI's wait: `logs listen-<port>` then says it.
- `host --listed=<rendezvous>` lists the game at that rendezvous (`sv_rendezvous`,
  `sv_visibility listed`), for a dedicated server and the window's own alike, so players find it
  with `servers --rendezvous` or JOIN A GAME and join it through the rendezvous, even when no port
  is forwarded.
- `host send <port> <line>` sends a console line to a dedicated server or a hosting window the
  CLI started, through the console file beside its record (`console-<port>.txt`, read by
  `engine/console/commands_file.hpp`: the server's `--commands`, the window's `-commands`).
  `host send 27500 mod arena` switches a server's mods (the settings' layers read again, the
  match restarted under them); `host send 27500 sv_countdown 4` changes the window's setting live, as
  if typed on its console. Either prints its answer to its log (`logs listen-<port>`).
- `host` alone starts the window as a listen server, with the game's own words
  (`Spec::listen_words`: Shooter's Edge's `+sv_port`, `+sv deathmatch 1`, `+map`). `--name`
  and `--password` reach the window's hosting settings (`+sv_hostname`, `+sv_password`: the
  dedicated server's names), so either kind of server takes the same flags. No flag seats bots:
  the game's bot program (Shooter's Edge's `secli bot`, docs/sebot.md) joins them as clients.
- Each is recorded in the state folder (`hosted-<port>.txt`): `host list` says which still run,
  `host stop <port>` (or `--all`) ends them. A second server on a port the CLI runs is refused.
- `join <address>` starts the window on a server (`Spec::join_words`: `+connect <address>`).
  `join <address> --reach=<reach>` joins a listed match through its rendezvous: Shooter's Edge's
  words set `cl_reach` to `<reach>@<address>` (and `sb_rendezvous` when `--rendezvous` names one)
  before the `+connect`, as JOIN A GAME does.
- `--dry-run` says what would start and starts nothing. A password asked of a host is never
  printed back.

## Servers started as people come

`secli scale` (`games/shooters_edge/cli/scale.cpp`) is for `sesv --scale` (`docs/servers.md` § Servers that start as they
are needed): `scale init` writes `servers/scaling.cfg` with every setting explained and starts
nothing, `scale check` reads it as the server's program does and says what would be served on which
port or the line that is wrong, and `scale` alone tells the program's state file: each game's port,
its servers and who is on them, what is used, and why no more start. Each takes the file's path when
it is somewhere else.

## Servers from a template

`secli host templates` and `secli host new` (`games/shooters_edge/cli/host_templates.cpp`) make a server's config for one mode of one
game or mod, ready for a competition, as `dotnet new` makes a project:

```sh
secli host templates [words | <name>]
secli host new ktx-4on4 --name="Ann's league" --map=dm3 sv_antilag=1 --rcon [--as=<name>|--out=<file>] [--dry-run] [--force]
```

- **A template is one text file** in `games/shooters_edge/games/<id>/templates/`, which nothing lists: front matter (`topic:` its name, `title:`,
  `about:`, `game:`, `kind:` the game in scaling.cfg, `source:` where the values come from, `note:`; for a mod `mod:` its folder,
  `get:` where it is from, `mod-settings:` the settings only it knows, `mod-sets:` those it sets itself), a line `---`, then the config, which
  runs as it stands. There are no placeholders: a parameter replaces the line of the setting it names and keeps its comment.
- **What is checked:** every setting against the game's server (`console::check_cfg`), before anything is written. A setting the mod would
  overrule is refused, a password on the command line too: `--rcon` and `--private` make one up in the file, which is then its owner's alone.
- **Where it goes:** `servers/<name>.cfg` beside the game's server.cfg, so no running server changes; the same file is a kind of play for
  `sesv --scale`, and the answer holds its scope. `--as=server` and `--as=<port>` write the files a server reads by itself.
- **A new one:** start it on `sesv`, look at what `secli server info` answers, and name its sources.
  `tests/shooters_edge_cli_templates_test.cpp` reads every one and holds its settings to the server's.

## Demos

`secli demos find 9 vs dr` then `secli demos play 1`: a recording is found and the game started on it.
The commands are Shooter's Edge's (`games/shooters_edge/cli/demo_finder.cpp`) over what the DEMOS page
uses: the same folders and sites (`demo_folders`, `demo_sources`, both kept per game), the same library
index, reader and fetcher (`engine/replay/library.hpp`, `net_recordings.hpp`), the same search
(`library_search.hpp`), so a demo one finds the other lists. Nothing opens a window before `play`.

| Command | What it does |
| --- | --- |
| `demos find [words]` | Searches every added game (one by `--game=`), its folders and the sites in `demo_sources`. `a vs b` is who met, clans or players; `--player= --team= --map= --mode= --date= --event= --server= --score=` narrow it; `--source=<address>` asks one site this once, `--known` the ones the game knows of too, `--here` none. Each answer says how it fits (`fits`), and each source whether it answered |
| `demos play <number, name or file>` | A number of the last search. Fetches it if need be, reads it, and starts the game on it. Refuses, with the reason, when the game is not added or the map is not in its files (`--anyway`); `--dry-run` says the command. One player's view is joined by the others' of its match (below); `--one` leaves them, `--all` has no bound |
| `demos fetch <number or name>` | Brings one from a site and says where it lies |
| `demos sources [add\|remove <address>]` | The sites of each game and the known ones |
| `demos moments <number, name or file>` | The demo's best moments, the best first: from when to when, whose and what, and every player's slot |
| `demos video <number, name or file> [<out>]` | The demo, or `--from= --to=` of it, as a video with sound (below) |

- **Who met.** Whole names on both sides first, then the file's name, then parts of names; `fits` names the
  rung. A question nothing meets is answered with nothing, never with the nearest.
- **Every view of a match** (`cli/demo_views.cpp`). An old archive keeps each player's own recording of a
  match as a file of its own and says nothing of it but its name, and the names do not tell which are of one
  match. So `demos play` of one player's view fetches what lies in the same folder at its source, one file at
  a time, until every player's is here or nothing is left, has DEMOS' library group them by what they say
  (`engine/replay/library_groups.hpp`), and starts the window with each (`-playdemo` once a view). A source
  that says what its recordings are is asked only for those of the same map and day. Over 200 files or
  300 MB nothing is fetched unless `--all` says so; `--dry-run` counts them. What was fetched stays; what
  would not come (`<state>/demos-tried.json`) is not asked for again for a week. `demos find` shows one
  match he has through several eyes once, `--each` every recording.
- **Known sites.** A game's module names them (`ClientModule::demo_sites`): the QuakeWorld Hub's archive,
  read with the key its own page hands every visitor and never kept (`games/q1/client/qw_hub_site.hpp`),
  and the Challenge-TV collections at archive.org. They are asked with `--known`, once added, and when a player without sources finds nothing in his folders.
- **Gently.** A list is kept in `<data folder>/recordings/sites`: ten minutes for a hub, a day for an archive.
- **A video** (`cli/demo_to_video.cpp`) is the game's own `-demovideo` (docs/shooters-edge.md § A demo as a
  video) started without a window, with the demo found, `--player=` turned into the one followed (or the file
  of the one who recorded the same match, beside it or joined in a `.geds`, with the times put on his clock),
  and the answer read off its log. An `.mp4` holds H.264 and AAC,
  which play on a phone: the system's encoders on macOS and Windows; on Linux, where the game writes AV1 and Opus,
  `ffmpeg` makes it over when it is installed, and `plays_anywhere` is false when it is not.
- **Converting and joining** are `demos convert`, `demos export`, `demos pack` and `replay merge`. What
  goes into what, what is lost, and how to tell that demos are of one match stands in the player's skill
  (`games/shooters_edge/cli/skills/demos/demos-convert.md`; videos in `demos-video.md`).
- The last search is `<state>/demos-found.json`; what was fetched lies in `net-demos` beside the game's own
  folder, where DEMOS lists it.

## A service

`service add <name> -- <program> [<its arguments>...]` has the system keep one of the game's programs
running: started at once, again when it fails, and after a reboot. The program is named without its
folder and stands beside the CLI: a dedicated server, a TV, a proxy, a forwarder, a hub; never the
window, never another program (`engine/cli/game/service.cpp`).

```
<cli> service add friday --dry-run -- <server> --port=27500     # shows all of it, writes nothing
<cli> service add friday -- <server> --port=27500
<cli> service list        # and show, start, stop, restart <name>
<cli> service remove friday
```

| System | What is written | Starts |
| --- | --- | --- |
| Linux | `~/.config/systemd/user/<cli>-<name>.service` | with the machine once `loginctl enable-linger` was run (the answer says when it was not), otherwise at the log in |
| macOS | `~/Library/LaunchAgents/<cli>-<name>.plist` | at the log in |
| Windows | a task `<cli>-<name>` of the Task Scheduler, running `<cli> service run <name>`, which keeps the program up | at the log in |

- **As the user, never as an administrator.** Root is refused: the program would run as root.
  `--system` is for a start before anyone logs in: the CLI writes the file to its state folder and
  answers with the `sudo` commands (on Windows, those for an administrator's prompt) that put it in
  place; the program still runs as the user.
- **No password in it.** A word that sets one is refused, since the file and the list of programs
  are read by others. A server's goes in its own cfg (`server set`), a hub's in its settings file.
- **Where it runs.** In a folder of its own, `<state>/services/<name>/`, or `--folder`: a program that
  reads a cfg from its folder reads it there. Files named in its arguments are made whole paths.
- **A server** gets what `host --dedicated` gives one, unless the words say otherwise, and
  `host list` and `host send` know it. `host stop` leaves it to `service stop`.
- **A failed start leaves nothing:** a program that ends within its first seconds is taken out
  again, and the answer holds the end of its log. A port another program holds is refused first.
- **`remove`** takes out the system's file, the record and the empty folder. The log stays, and so
  does a folder with files in it.

## A hub's links

A hub's Join, Spectate, Watch and Play buttons are links in the game's scheme (`<scheme>://join/...`, the game's id with `_` as `-`, `link_scheme`,
`engine/hub/link.hpp`, docs/hub.md § Open in the game). `link register` makes the system hand them
to this CLI (a desktop entry and `xdg-mime` on Linux, a small handler app built by `osacompile` on
macOS, the scheme's keys under HKEY_CURRENT_USER on Windows; `--dry-run` shows the files and the
commands). `link open <link>` reads a link strictly (a host, a port, a stream number or a hash,
nothing else reaches a command line) and starts the window: `Spec::join_words` for Join,
`Spec::spectate_words` for Spectate (Shooter's Edge: `+observe`),
`Spec::tv_words` for Watch, and for Play the demo fetched from the hub into
`<state>/demos/<sha256>.ged`, checked against its hash, kept for the next time, and handed to
`Spec::demo_words` (Shooter's Edge unpacks it into the recording its demo player reads and adds
`-playdemo`). A link that names its game (`?game=q2`) starts Shooter's Edge in it when the player has
added it. When not, Join and Spectate leave it to the window, which asks the server what it plays and
opens SELECT GAME, and Watch starts in the game named, which asks for its folder. A game without a row's words is refused with what it cannot open yet.

## An account

`account signup <name>`, `account signin <name>`, `account code <name>`, `account recover <name>
<recovery code>` and `account show` reach a master's account service (`docs/accounts.md` § The
service on the wire): a hub run with `--accounts`, or a server that is its own master.
`--master=<host[:port]>` names it once (port 27901 by default); the CLI keeps it, the service's
key and the last ticket in `<state>/account.txt`, readable by its owner alone. The key is learned
at the first contact and checked at every later one: a service that answers with another key is
refused, unless `--key=<hex>` names the new one. The password comes from `--password` or one line
of standard input. `account code` prints the line a classic client's console takes (`login <name>
<code>`), good once within 15 minutes. After `signin` it asks no password: the ticket kept buys the
code (the service's `ticket_code`), and our own client logs itself in the same way, so neither the
password nor the ticket ever crosses a classic game's plain-text wire.

## Friends

`friends list`, `friends add <name>`, `friends remove <name>`, `friends block <name>`, `friends
unblock <name>`, `friends invite <name> --where=<host:port> --note=<words>`, `friends invites` and
`friends status <offline|online|lobby|playing> --where= --words=` reach the same service with the
ticket `account signin` kept (`docs/accounts.md` § Friends); without one they are refused with the
`account signin` to run. `friends list` walks every page of the list; `friends invites` takes the
invites waiting, so a second call shows none.

## Ranked games

`ranked find <mode>` asks the master's matchmaker for a ranked game of this game in that mode
(`docs/accounts.md` § The matchmaker), the mode as the game's servers report it: `1on1`, or `2on2`
with `--duo=<your duo's name>`. The game is the one its ladders name (the server game's folder).
Alone it asks once and answers `waiting` (with the seconds waited and the rating window) or
`matched` (the server's address and both sides' names); `--for=<s>` keeps asking every 3 seconds
until matched or the time is up. `ranked status` looks without asking again; `ranked leave` stops.
Each uses the ticket `account signin` kept.

## Places

The game's `locate` says where its install, settings, logs and state are, and adds the game's own
places (`Places::more`: Shooter's Edge's game folder, the player's files, screenshots, recordings,
saves, console dumps, the server browser's lists, classic enhance's cache, the data folder, the
hosted servers' accounts). `path` prints every one and which exist; `path <name>` prints one and
lists a folder's files newest first, only those with the endings the place keeps (pictures for
`screenshots`, the game's recording formats for `demos`). A CLI that serves a series names its
games (`Spec::game_words`): a first word scopes the command to that game (`secli path quake3
screenshots`), read as the flag it stands for (`--fs_basegame=q3`); a game with no install named is
looked for where the window took it in (`<data folder>/<id>`). For a script, `--path-only` prints
the bare path (exit 1 when it is not there yet), `--files` with it the files' paths one a line, and
with no name each place as `<name>` TAB `<path>`:

```sh
cd "$(secli path q3 screenshots --path-only)"
secli path quake demos --path-only --files | head -1   # the newest recording
```
 Shooter's Edge's are the window's own: the game `fs_basegame` names and the
install its `fs_basedir_<id>` names, read from the series config and set over it by
`--fs_basegame=<id>` and `--fs_basedir_<id>=<dir>`, the game folder over it, the
settings in `<install>/<game folder>/settings/`. Logs and state default to the per-user folder
(`~/Library/Application Support/gameengine2/<game>/` on macOS, `~/.local/share/...` on Linux,
`%APPDATA%\...` on Windows). `--settings`, `--logs`, `--state` and `--bin` override each.

## The lab

`make lab LAB=gamecli` runs the sessions through the same code the executable runs and draws each
as a terminal: the settings, a friend's server (a stand-in on the loopback answering the status
query and the remote console, or `--server=<host:port>` a real one), hosting and joining as dry
runs, the JSON answers and the skill. `--basedir=<install>` adds the packs' `content`. The digest
is each command's exit code; the terminals carry pings and ports, so they are measured.

## Not yet

- Listing a hosted game with a rendezvous (M18x).
- Talking to a window the CLI did not start (one a player opened): `host send` reaches only the
  windows `host` started, which were handed their console file.
