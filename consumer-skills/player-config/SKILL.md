---
name: player-config
topic: "settings, keys and configs, yours or a server's: change, try, find out why it is so"
description: "Use when a player of a game on this engine wants their settings, keys or configs looked at or changed without going through the menus: set me up for duels, bind this key, make the picture brighter, why is my field of view 90, why does this setting do nothing, which configs do I have, what would this config change, save my config, put it back as it was, which setting does a server or a hub have for this. Finding a setting by what it does, tracing what set it, trying a config before using it, and changing one with every comment and key kept."
---

# A player's config, and a server's

Everything here goes through `<game's CLI>`. Add `--json` to any command for one object: `ok`, `result`,
`summary`, `next` (on a refusal `error` and `next`). Where there are several games, name the one meant:
`--game=<name>` on any command here (a wrong name lists them).

**Whose settings.** Every command is about the player's own game unless you say `--side=`: `server`, `hub`, `tv`,
`proxy` or `forward`. Leave it out for someone who only plays: they are shown nothing a player cannot use.
For someone who hosts: § A server's config.

Values come from the game itself: the commands below start it without a window, let it read its configs as
it always does, and ask it. That takes a few seconds. When the answer says it was worked out by the CLI
instead, tell the player so.

## Look

| Question | Command |
| --- | --- |
| What is set, and by what? | `<game's CLI> config show` (`--all`: also what is at its default) |
| Which configs are there, and which does the game read? | `<game's CLI> config list` |
| What is in this one? | `<game's CLI> config show duel` |
| Which setting or command does this? | `<game's CLI> settings search field of view` |
| Which game has it? | `<game's CLI> settings search autojump --game=all` |
| Why is it that value? Why does it do nothing? | `<game's CLI> settings trace fov` (several names at once are quicker; a command's shows the lines that run it) |
| What would this config change? | `<game's CLI> config try duel` |
| Why would it be that value with this config? | `<game's CLI> settings trace fov --with=duel` |
| What does a key do? | `<game's CLI> config bind mouse2` |
| Is a config right? | `<game's CLI> settings check duel.cfg` (a path) |

If the player starts the game with words of their own (`+set fov 110` in a shortcut), pass them:
`--args="+set fov 110"`. They win over every config, so ask when nothing else explains a value.

## Read a trace

Every line is one place that gave the setting a value, the oldest first; `>` marks the one in force. Below a
value you may find why it was not taken: outside the range, held by a ruleset, waiting for a restart. `It has
no effect now` names another setting that switches this one off or takes its place: change that one, or tell
the player what they would give up. A setting nobody set is at its default, and the line says whose.

The order is the whole story: later wins, and `config list` shows the files in the order this game reads them.
It starts with defaults and ends with the command line and then `f_start`, an alias of the player's that runs
last of all. Where `autoexec.cfg` stands differs: some games read it after the settings the player saved, others
before, so never assume that it wins. A value that comes back at every start is set by a later file: the trace names it.

## Change

1. **Know what they want.** Search for each setting; read its help and its range. Never guess a name.
2. **Look at what they have**: `config show`. Keep what they chose; change only what was asked for.
3. **Make the change**, then trace it. A change is done when the trace shows the new value in force.

```sh
<game's CLI> settings set fov 110
<game's CLI> settings set fov 110 sensitivity 4.5      # several in one call
<game's CLI> settings set sensitivity 4.5 --game=<name> --one-game   # that game alone
<game's CLI> settings reset fov                       # its default again
<game's CLI> config bind mouse2 "+jump"               # "" makes the key do nothing; --remove gives the default back
<game's CLI> config bind mouse2 "+jump" --game=<name> --one-game     # that game's key alone
<game's CLI> config alias zoom "fov 30"
```

Several games may read one config: a plain `settings set` then changes them all, and the answer says so. When the
player spoke of one game ("my Quake mouse"), add `--one-game`. A setting then stands in the config with the game's
name before it, and a key or an alias in the game's own config beside it (`config.<game>.cfg`; with `--file=duel`,
`duel.<game>.cfg`), which that game reads with it. Once a game has a
`config.<game>.cfg`, what the player changes in that game is saved there: say so.

Some things are commands, not settings: a search marks them `(command)`. They go in an alias, on a key, or as a
line in a config the player writes; `config try` lists the ones a config runs.

Each edits one line, and keeps every comment, key and unknown line. With `--file=duel` (or `--file=autoexec`) it
goes into that config instead, made when it is not there.

**A wrong line in autoexec.cfg** (the trace names it) is taken out with `settings reset <name> --file=autoexec`, or
put right with `settings set <name> <value> --file=autoexec`. A key's: `config bind <key> --remove --file=autoexec`.

**The game is running?** It writes its config when it quits, over what you changed, so these refuse. Ask the
player to quit it, or give them the line to type in its console. `--file=` with a config of their own works
either way. Use `--while-running` only when they say so.

## A setup for an occasion

For "set me up for duels", make a config of its own, so their usual one stays:

1. `config show`, and ask only what you cannot find out (the mouse speed they like, the keys for weapons).
2. `settings set <name> <value> --file=duel` and `config bind <key> "<command>" --file=duel` for each.
   For one game only, add `--game=<name> --one-game`.
3. `config try duel`: what changes, the commands it runs, and under `Asked for, but without effect` what does not and why. Fix those.
4. Tell them: `cfg_load duel` in the console loads it for now. To have it at every start, either
   `config use duel` makes it their config, or `config alias f_start "cfg_load duel"` loads it after everything
   else, in every game. To have it on a key: `config bind f9 "cfg_load duel"`, and one for the usual config.

`config save <name>` keeps the config they have now under a name: do it before a big change.

## A server's config

The same commands with `--side=server`; the server's own code answers, from `server.cfg`.

```sh
<game's CLI> settings search password --side=server
<game's CLI> config list --side=server                        # server.cfg, each port's file, the others
<game's CLI> settings trace sv_hostname --side=server --port=27501
<game's CLI> settings set sv_hostname "Friday frags" --side=server              # in server.cfg: every server here
<game's CLI> settings set sv_maxclients 8 --side=server --port=27501            # in servers/27501.cfg: that one alone
<game's CLI> settings set timelimit 10 fraglimit 30 --side=server
<game's CLI> config try duel --side=server                    # duel.cfg, as a server started on it would have it
```

- A server reads its configs when it starts. One that runs takes a change at once by the line the answer gives
  (`host send <port> ...`); a setting that waits for a new map takes it there.
- `--side=hub` is the hub's `hub.cfg` (`--args="--cfg=<file>"` for one elsewhere); start the hub again after a change.
- The TV (`tv`), the proxy (`proxy`) and the forwarder (`forward`) keep no config: `settings list --side=tv` shows
  the words for the line they are started with.
- Passwords are never printed: an answer says `(set)`, and the file holds them. A new server.cfg is its owner's alone
  to read.
- A setting both a player's game and a server have says so (`sides`). Ask which one is meant before changing it.
- Starting, listing and stopping servers is the `hosting` topic's.

## Any config file, by its path

For a file you know the place of (a server's own, a mod's, one the player sent), with the game there or not. To
change the player's own settings use `settings set` and `config bind`: they find the file.

```sh
<game's CLI> config get --path=server.cfg                                # all it says, each with its line
<game's CLI> config get --path=server.cfg timelimit "bind f1"            # these; exit 1 when one is not there
<game's CLI> config set --path=server.cfg timelimit 10 --dry-run         # timelimit: "20" -> "10"  line 4
<game's CLI> config set --path=server.cfg timelimit 10 fraglimit 30
<game's CLI> config remove --path=server.cfg fraglimit
<game's CLI> config set --path=server.cfg --from=- --dry-run <<'EOF'
timelimit 10
set k_mode 2
bind f1 "say ready"
EOF
```

1. Run it with `--dry-run` first and read each line: the value it has, the value it would get. Show the player what matters.
2. Run the same without it. All of it is written or none, in one go with one backup (the answer's `backup`).

- `--from=<file>` takes config lines from a file, `--from=-` from the standard input. Quote the `'EOF'`, so the shell leaves
  a `$` alone. `config remove --from=` takes a name a line.
- Only the lines you name change. A name the file says twice has its last line changed and the others taken out.
- A value the setting does not take is refused, with what it takes. `--side=server` and `--game=<name>` pick whose settings
  check it. A name the game does not know is written and named in the answer: right for a mod's, a typing error else.
- A file may hold lines for one game: `q2:timelimit 20`, or `timelimit 20` inside `scope q2 { }`. Both are `q2:timelimit`
  here (`"q2:bind f1"` for a key), or the plain name with `--game=q2 --one-game`. A plain `timelimit` is everybody's
  line and never touches those; the answer names the line that says otherwise for one game.
- `--create` makes a file that is not there. A command (`map`, `exec`) is changed only where the file has one line of it.
- A password shows as `(set)`; `config get` with its exact name prints it: only when the player asks for it.

## Put it back

Every change kept the file as it was: `<game's CLI> config backups`, then `config restore <id>`. Say so to the
player after a change, with the id from the answer's `backup`. Putting back a config that was new takes it away.

## Tell them

In their words: what the setting does (its help), what it was, what it is now, which file. Never JSON. When you
found a cause, name the file and the line. A server may hold some settings while they play on it, and says so in
its rules; no config changes that.
