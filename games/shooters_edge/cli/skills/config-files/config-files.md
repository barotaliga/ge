---
name: config-files
topic: "how the config files work: which there are, the order, adding one"
description: "Use when the question is about the config FILES of Shooter's Edge and not one setting: which files there are and what each is for, in which order they are read and which wins, where a new config goes and how to have it run, how best to divide settings between the games, a mod, a duel setup and servers, moving an old config in, or a file that seems to be ignored."
---

# How the config files work

A config is a text file of console lines: `name "value"`, `bind key "command"`, `alias name "commands"`,
`exec other.cfg`, and `//` comments. The game runs several when it starts, one after the other, and **the last one
to set something wins**. Changing and tracing one setting is `player-config.md`. Paks, textures, charsets, skins, sounds and where they go are `files.md`.

Never work the order out by hand for one player: `secli config list --game=<game>` prints the files this game
reads, in its order, those it does not read, and those it would read if they were there; `secli settings trace
<name>` prints every line that set one setting. Both are the game's own answer. This page is for understanding it
and for choosing where a thing belongs.

## The places

`secli path <game>` (`secli path quake2`) prints them for the game meant. `<data>` is its `data` line, `<game>` its `gamedir` line:
`<data>/q1/id1` for Quake and QuakeWorld, `<data>/q2/baseq2` for Quake II, `<data>/q3/baseq3` for Quake III, and a
mod's folder beside it (`<data>/q1/mymod`).

| File | For | Written by |
| --- | --- | --- |
| `<data>/settings/config.cfg` | **The shared config**: what the player chose, for every game | the game, on `cfg_save` and when it quits; `secli settings set` |
| `<game>/settings/config.<folder>.cfg` (`config.id1.cfg`, `config.baseq2.cfg`, `config.baseq3.cfg`) | **One game's own config**: it stands over the shared one in that game alone | the game, on `cfg_save_game`; `secli settings set ... --one-game` when it is there |
| `<game>/settings/config.cfg` | the settings that mean something else in this game than in the others | the game; leave it alone |
| `autoexec.cfg`, in `<game>/settings/` or in `<game>/` | the player's own lines, read at every start | the player; the game never writes it |
| `<data>/settings/<name>.cfg`, `<game>/settings/<name>.cfg` | configs by name (`duel.cfg`): for every game, or for one | `cfg_save duel`, `cfg_save_game duel`; `--file=duel` |
| `<data>/games/<id>.cfg` | where each game's own files are | the game; use `secli games` |
| `folders.cfg`, in `secli path home` | a data folder somewhere else | the game |
| `default.cfg`, `q3config.cfg`, `config.cfg` in `<game>/` itself | what came with the game or with another program | never ours: the player's old files |

**A game folder with a folder `se` in it** is portable: it carries its own settings. There the shared config is
`se/settings/config.cfg` and everything of the game's own is in `se/id1/settings/`. The usual data folder is not
read, so a change made there does nothing here. `secli path` run for that game shows which one is in use.

## The order

Read from the top; a later file wins. A file that is not there is passed over.

| | Quake, QuakeWorld | Quake II | Quake III |
| --- | --- | --- | --- |
| 1 | `default.cfg` of the paks | `default.cfg` of the paks | `default.cfg` of the paks |
| 2 | the shared config | the shared config | the shared config |
| 3 | the game's own config | the game's own config | the game's own config |
| 4 | **`autoexec.cfg`** | **`autoexec.cfg`** | **`autoexec.cfg`** |
| 5 | | `postexec.cfg` | |
| 6 | the command line | the command line | the command line |
| 7 | | `postinit.cfg` | |
| 8 | `f_start` | `f_start` | `f_start` |

What to remember of it:

- **An old config lying in the game's folder turns it round.** When Quake II's `baseq2/config.cfg` or Quake III's
  `baseq3/q3config.cfg`, left by another program, is there, the game reads it first, then `autoexec.cfg` (and
  `postexec.cfg`), and only then the saved settings. So `autoexec.cfg` then loses to them. The cure is to take the old
  config in (below) and rename it. Quake never reads a `config.cfg` lying in `id1/`.
- **`f_start` wins everywhere.** It is an alias that runs last; put it in the shared config and it works in every game.
- **A value kept for one game beats a plain one wherever it stands.** `--one-game` writes `baseq2:fov "99"` (the game's
  folder, a colon, the setting), and no plain `fov` line read later, in `autoexec.cfg` either, changes it in that game.
- Of two `autoexec.cfg` one is read: in Quake and Quake III the one in `<game>/settings/`, in Quake II the one in
  `<game>/`.
- Nothing is read from `<data>/settings/` by itself but the shared config: an `autoexec.cfg` there is ignored.
- **With a mod**, its folder's files are read in place of the base game's: the shared config, then the mod's own
  `autoexec.cfg`. What was saved with `--one-game` for the base game is not read.

## Add a config

1. Make it: `secli settings set sensitivity 4 --file=duel --game=q1`, or write the text file. Give it a name of its
   own; never one of those above.
2. Put it where it is found. `cfg_load duel` looks in `<data>/settings/`, `<game>/settings/` and `<game>/`.
   `exec duel.cfg` does not look in `<data>/settings/`. For every game: `<data>/settings/`. For one: `<game>/settings/`.
3. Check it: `secli settings check <path>` for its lines, `secli config try duel --game=q1` for what it would change.
4. Have it run:

| When | How |
| --- | --- |
| Now and then | `cfg_load duel` in the console, or a key: `secli config bind F5 "cfg_load duel"` (`--file=autoexec --game=quake2`: in that game alone) |
| At every start, over everything | `secli config alias f_start "cfg_load duel"` |
| At every start of one game | the line `cfg_load duel` at the end of that game's `autoexec.cfg` |
| As part of another config | `exec keys.cfg` in that one |
| This time only | start the game with `+cfg_load duel` after its other words |
| In place of the saved settings | start it with `-config <path>`: nothing of theirs is read or changed |

5. Look: `secli config list` now has it in the order, at the place where it runs.

## How to divide it

Fewer files are easier: most players need the shared config alone. Split only for a reason:

- **What is true for the player** (mouse, name, volume, keys to move): the shared config. Say it once.
- **What is true in one game**: a setting with `--one-game`, keys and aliases in that game's `autoexec.cfg`. Never copy a whole config into each
  game: the copies drift apart.
- **What is true for an occasion** (duels, team games, recording films): a named config that holds only what
  differs, with a second one that puts it back, each on a key or an alias.
- **Long hand-written scripts** (aliases, team messages): a file of their own, `exec`ed from `autoexec.cfg`.
- **What a server must have**: never in a player's config; a server does not read it.
- **The picture**: `r_quality 6` is a command, not a setting: it sets dozens of picture settings at once, and the game
  saves those, not the command. Put it in a named config before the few that should differ from it, and `secli config try` shows all it does.
- Comments: the game writes its own configs over again when it saves, so keep explanations in `autoexec.cfg`
  and in named configs you write by hand.

## Take an old config in

Ask for the file. `secli settings check old.cfg` says which lines this game does not know. Copy it to
`<game>/settings/old.cfg`, never over ours, then `secli config try old`: it shows what would change. If the player
likes it, `secli config use old`. Keep what it has no name for out, and tell them which lines those were.

## A server's files

`secli config list --side=server --game=<game>` shows them in order:

| | File | For |
| --- | --- | --- |
| 1 | `<game>/server.cfg` | every server of this game |
| 2 | the mod's `server.cfg` | what the mod needs different |
| 3 | a profile: `duel.cfg` with `--cfg=duel` | a kind of match |
| 4 | `<game>/servers/<port>.cfg` | that one server (its name, its password, its maps) |
| 5 | the server's command line | this run |

Two servers that differ in their name alone share one `server.cfg` and have a short file each under `servers/`. A
server reads none of the player's configs, no `autoexec.cfg` either. The hub has one file, `hub.cfg`, in the folder
it starts in. The TV, the proxy and the forwarder have none: their settings are the words they are started with.

## "My file is ignored"

1. `secli config list`: is it read? If not, it has the wrong name or the wrong folder (§ The places).
2. Is the right game meant, with the right mod? A mod has its own folder, and a portable game its own `se`.
3. It is read, and a later file wins: `secli settings trace <name>`. Change that one, or move the line later.
4. It is read, and the value is not taken or has no effect: the trace says why. Classic mode (`vid_classic 1`, which
   `r_quality 0` turns on) holds every later picture setting off, and a ruleset holds some.
5. The change was made while the game ran: it wrote its own over it when it quit.
