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
reads, in its order, those it does not read, and some it would read if they were there; `secli settings trace
<name>` prints every line that set one setting. Both are the game's own answer. This page is for understanding it
and for choosing where a thing belongs.

## The places

`secli path <game>` (`secli path quake2`) prints them for the game meant. `<data>` is its `data` line, `<game>` its `gamedir` line:
`<data>/q1/id1` for Quake and QuakeWorld, `<data>/q2/baseq2` for Quake II, `<data>/q3/baseq3` for Quake III, and a
mod's folder beside it (`<data>/q1/mymod`).

| File | For | Written by |
| --- | --- | --- |
| `<data>/settings/config.cfg` | **The shared config**: what the player chose, for every game | the game, when it quits and on `cfg_save`; `secli settings set` |
| `<game>/settings/config.<folder>.cfg` (`config.id1.cfg`, `config.baseq2.cfg`, `config.baseq3.cfg`) | **One game's own config**: it stands over the shared one in that game alone. Most players have none | the game: `cfg_save_game` makes it, and once it is there the game saves into it **instead of** the shared one |
| `<game>/settings/config.cfg` (the plain name; not the one above) | the few settings that mean something else in this game than in the others | the game; leave it alone |
| `autoexec.cfg`, in `<game>/settings/` or in `<game>/` | the player's own lines, read at every start | the player; the game never writes it |
| `<data>/settings/<name>.cfg`, `<game>/settings/<name>.cfg` | configs by name (`duel.cfg`): for every game, or for one | `cfg_save duel`, `cfg_save_game duel`; `--file=duel` (every game, also with `--game=`), `--file=<the whole path>` (one game) |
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
| 3 | `<game>/settings/config.cfg`, then the game's own `config.id1.cfg` | the same, `config.baseq2.cfg` | the same, `config.baseq3.cfg` |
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

## Lines for one game

In any config, a player's or a server's, `scope` says which game the lines are for:

```
sensitivity 3              // every game
scope qw {                 // Quake and QuakeWorld only
  fov 110
  bind f "impulse 7"
}
scope q2 q3                // two games: from here to the next `scope`, or to the end of the file
fov 100
scope                      // from here on every game again
```

- The names: `qw` or `q1` for Quake and QuakeWorld (one game here, with one set of settings), `q2` for Quake II, `q3`
  for Quake III, `rtcw` for Wolfenstein; the folders (`baseq2`) too. A name that is no game's gives a warning, and its lines are passed over.
- A setting in it is that game's own value, the same as `--one-game`: it is kept while another game is played, and it
  beats a plain line read later.
- A key, an alias or any other command in it runs only when that game is the one started.
- It ends with its file: a config run with `exec` inside it has none of its own. Typed in the console it does nothing.

So one config can serve all the games: `<data>/settings/mine.cfg` with a scope for each, run by
`secli config alias f_start "cfg_load mine"`. The game's own files never have scopes: it writes a game's value as
`baseq2:fov "100"`.

## What the game saves, and where

When it quits, the game writes down every setting, key and alias that differs from the defaults **as they are at that
moment**, wherever they came from: a menu, the console, `autoexec.cfg`, or a config loaded for the evening. It writes them

- into the shared config, so **every other game has them at its next start**, or
- into the game's own config (`config.id1.cfg`) when there is one; the shared config is then left alone.

So a line in Quake's `autoexec.cfg` does not stay in Quake: `fov 90` or `bind F5 ...` there is in Quake II after the next
quit. What is meant for one game needs one of these:

- a **setting**: `secli settings set fov 120 --game=quake2 --one-game`, and no line for it in `autoexec.cfg`;
- **keys and aliases** of one game: `secli config bind F5 "cfg_load duel" --game=quake --one-game` (`config alias` the
  same). It goes into that game's own config, which is made when there is none. Tell the player what that means: from then
  on what they change in that game stays there, and what they change elsewhere does not reach the settings it has of its own;
- an **`autoexec.cfg`** of one game: give that game its own config first, by such a key or by `cfg_save_game` in its console.

`cfg_save_auto` says what quitting saves: `1` as above, `0` nothing (only `cfg_save` does), `2` always into the game's
own config. A config for an occasion can begin with `cfg_save_auto 0` and the one that undoes it end with
`cfg_save_auto 1`: quitting in between then keeps nothing of it.

## Read and change a config where it lies

`settings set` and `config bind` find the player's own config. For a file you name, a config by name, a server's or one
the player sent, give its path; the game need not be there:

```sh
secli config get --path <data>/settings/duel.cfg                 # all it says, with the lines
secli config set --path <data>/settings/duel.cfg fov 110 --dry-run   # fov: "120" -> "110"  line 2; writes nothing
secli config remove --path <data>/settings/duel.cfg v_blend
secli config set --path <data>/q1/id1/servers/27501.cfg --side=server --create --from=- <<'EOF'
hostname "Friday duels"
timelimit 10
EOF
```

Only the named lines change: comments, the order and everything else stay. All the values are written or none. A line
inside `scope q2 { }` is named `q2:fov`; a plain `fov` leaves it alone. This reads and changes the file, not the game:
what the player ends up with is still `settings trace`'s answer. Writing a new config of many lines with comments, write
the text file itself, then `secli settings check <path>`. The flags are in `player-config.md` § Any config file.

## Add a config

1. Make it: `secli settings set sensitivity 4 --file=duel --game=q1`, or write the text file. Give it a name of its
   own; never one of those above.
2. Put it where it is found. `cfg_load duel` looks in `<data>/settings/`, `<game>/settings/` and `<game>/`.
   `exec duel.cfg` does not look in `<data>/settings/`. For every game: `<data>/settings/`. For one: `<game>/settings/`.
3. Check it: `secli settings check <path>` for its lines, `secli config try duel --game=q1` for what it would change.
4. Have it run:

| When | How |
| --- | --- |
| Now and then | `cfg_load duel` in the console, or a key: `secli config bind F5 "cfg_load duel"`: in every game. In one: into that game's own config (§ What the game saves) |
| At every start, over everything | `secli config alias f_start "cfg_load duel"` |
| At every start of one game | the line `cfg_load duel` at the end of that game's `<game>/settings/autoexec.cfg` (Quake II: `<game>/autoexec.cfg` when that is there). `secli` writes no such line: make or open the text file, then `secli config list`. Give the game its own config too, or quitting hands it all to the others |
| As part of another config | `exec keys.cfg` in that one |
| This time only | start the game with `+cfg_load duel` after its other words |
| In place of the saved settings | start it with `-config <path>`: nothing of theirs is read or changed |

5. Look: `secli config list` now has it in the order, at the place where it runs.

## A setup switched on and off

Two named configs, each on a key: one sets, the other puts back. `secli config try duel --game=qw` prints every old value:
those are the lines of the second. Write them by hand as text files. Duels in QuakeWorld, as `<game>/settings/duel.cfg`:

```
cfg_save_auto 0            // quitting keeps nothing of this
fov 120
r_viewmodel 0              // no gun on the screen
v_blend 0                  // no tint when hurt or under water
v_kicktime 0               // the view does not jump when hit
enemyskin base             // everyone else in the plain skin,
enemycolor 12 12           // in yellow (a command: no setting search finds it)
bind mouse2 "weapon 7"     // the rocket launcher
bind q "weapon 8"          // the lightning gun
echo Duel setup on.
```

`duel_off.cfg` has the old values (`enemycolor off`, `enemyskin ""`, `unbind q` where the key had nothing), then
`cfg_save_auto 1`. Look first what the keys do now (`secli config bind mouse2`) and say which of them the player loses.
Put both keys in that game's own config. Test with `secli config try duel` and `secli config try duel_off`. A match's ruleset may refuse some of it:
`secli script help rulesets`.

To undo a setup, delete the files you made and `secli config restore <id>` the
ones you changed (the id of a file `secli` made takes it away again); `secli config backups` has the ids.

## How to divide it

Fewer files are easier: most players need the shared config alone. Split only for a reason:

- **What is true for the player** (mouse, name, volume, keys to move): the shared config. Say it once.
- **What is true in one game**: a setting with `--one-game`; keys and aliases in that game's own config (§ What the game saves). Never copy a whole config into each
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
3. It is read, and a later file wins: `secli settings trace <name>` names it and the line. Setting the value again in the
   shared config changes nothing. Take the later line out: `secli settings reset fov --file=autoexec --game=quake` (it
   deletes the line and keeps a backup), or change it there.
4. It is read, and the value is not taken or has no effect: the trace says why. Classic mode (`vid_classic 1`, which
   `r_quality 0` turns on) holds every later picture setting off, and a ruleset holds some.
5. The change was made while the game ran: it wrote its own over it when it quit.
