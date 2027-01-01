---
name: hosting
topic: "host a server of any game, its TV, proxy, forwarder or a hub"
description: "Read when a user wants others to play or watch on something they run: host qw, a Quake II server for friends, a duel server, a TV for our match, a forwarder, a hub for our community, why can nobody join my server. Takes them from nothing to a server someone outside has joined."
---

# Host a server

You take the user from "help me host" to people playing. Do the work yourself and ask only what you
cannot find out. Everything goes through `secli`; `secli help <command>` has a command's flags and `--json`
makes any answer one object.

Two rules before anything else:

- **Say it before you do it** when it opens the machine to others (a router port, a firewall rule, a listing
  in a public server list) or changes the machine (a service, a package, a user). One sentence each, then wait
  for their yes. The rest (starting a server, editing its settings) just do, and tell them.
- **A password never leaves this machine.** It goes in the server's own `server.cfg`, readable by its owner
  alone, never on a command line (so not `secli host --password=` either), in a file they share, in a repository,
  or in your summary. Make one up for them (`openssl rand -hex 12`) and say which file holds it.

The other files of this topic, each read when you get there:

| Read | When |
| --- | --- |
| `hosting-machine.md` | The programs are missing, it is a rented machine, a port must be opened, it must survive a reboot, or it is time to update |
| `hosting-on-demand.md` | More than one game, or servers that should take nothing while nobody plays |
| `hosting-tv.md` | People should watch, or players far away need a better way in: TV, forwarder, proxy |
| `hosting-hub.md` | They want a website with live matches and demos |

## 1. Look, then ask

Find out by yourself what is there:

```sh
secli path                       # where things are; "server" says whether sesv is installed
secli host list                  # what already runs
secli path quake                 # a game's install: quake, quake2, quake3, wolfenstein
```

Then ask in ONE message only what is still open. Offer the default, so "yes" is an answer:

1. **Who plays?** Friends, or anyone who finds it? (friends: a password and no listing)
2. **What kind of play?** Free for all, duel, teams, capture the flag. (free for all)
3. **Here or on a rented machine?** Here is fine for an evening; a rented one for a server that is always on. (here)

Do not ask about ports, slots, maps, rates or rcon: choose, and say what you chose.

| They say | The game | `--fs_basegame=` | UDP port |
| --- | --- | --- | --- |
| quake, qw, quakeworld | Quake. Every QuakeWorld client can join | `q1` | 27500 |
| quake 2, q2 | Quake II | `q2` | 27910 |
| quake 3, q3, team arena | Quake III Arena | `q3` | 27960 |
| wolfenstein, rtcw | Return to Castle Wolfenstein, multiplayer | `rtcw` | 27960 |

Pass `--fs_basegame=<id>` to EVERY command below. Without it the command is about whichever game the window
plays, or about Shooter's Edge itself, and a setting lands in another game's file.

## 2. The game's files

A server needs the game's own packs (`id1/pak0.pak`, `baseq2/`, `baseq3/`, `main/`). They are the user's own copy:
never fetch them for the user from anywhere but a shop or the free release.

```sh
secli path quake                                  # "install" is where it is; (missing): none is there
secli games find ~/Games                          # look for games in a folder, and what each lacks
secli games add ~/Games --only=q1 --yes           # copied in (several hundred MB); the commands then find it
```

For one run with a folder you know, `--fs_basedir_q1=<the folder holding id1>` (`_q2`, `_q3`, `_rtcw`) does it too,
on every `secli` command; `sesv` itself takes `--root=<that folder>`. Quake alone has a free release with the first episode's maps; a player can only join a map they have or the
server sends. Quake's deathmatch maps (`dm1` to `dm6`) are in `pak1.pak`, the full game's.

## 3. Its settings

They live in one file, `server.cfg`, which the server reads when it starts. `secli server settings --fs_basegame=q1` ends with its
path. Close it to others BEFORE a password goes in (not needed on Windows: the user's own folder is private), then
write all of it at once:

```sh
touch <that server.cfg> && chmod 600 <that server.cfg>
```

```
sv_hostname "Ann's Friday frags"
rcon_password "..."     // yours: runs any command on the server
sv_password "..."       // the players' to join; leave it out for an open server
// and the play, from the table below, a setting a line
```

```sh
secli server check --fs_basegame=q1                        # a wrong name or value, and its line
secli server settings sv_ --fs_basegame=q1                 # what each ends as, and which file says so
```

One or more settings later: `secli server set timelimit 10 fraglimit 30 --fs_basegame=q1`. The user's file is theirs: change lines, never start it over.

**Always set an rcon password or leave it empty. Never a guessable one.** Empty means nobody has it.

**A server for a competition, or for one mode played properly, starts from a template**: the settings leagues play by, and where each comes from.

```sh
secli host templates                       # every one, by game: duel, 2on2, 4on4, capture the flag, clan arena, midair...
secli host templates ktx                   # those about KTX, the mod QuakeWorld's leagues play; a whole name shows one
secli host new ktx-4on4 --name="Ann's league" --map=dm3 --rcon --dry-run    # what it would write
secli host new ktx-4on4 --name="Ann's league" --map=dm3 --rcon              # written; the answer ends with the line that starts it
```

It writes a file of its own (`servers/ktx_4on4.cfg`; `--as=friday` another name, `--as=server` the `server.cfg` itself) and never over one
that is there. What you leave out stays at the template's value; any other setting goes behind it as `name=value` (`sv_antilag=1`).
`--rcon` and `--private` make up the passwords in the file, so none passes through you. A mod that is missing is said, with where it is free
to get: fetch it only when the user says so. To change a value in the file later:
`secli config set timelimit 15 --path=<the file> --side=server --dry-run`, which shows the old value and the new one, then the same line without
`--dry-run` (`player-config.md` § Any config file, by its path).

For an evening with friends start from these. They are starting points: the words of the user win.

| Play | Quake | Quake II | Quake III |
| --- | --- | --- | --- |
| Free for all, 8 to 16 | `sv_maxclients 12`, `timelimit 15`, `fraglimit 50`, `sv_map dm2`, `sv_maprotation "dm3 dm4 dm6 dm2"` | `sv_maxclients 12`, `timelimit 15`, `fraglimit 30`, `sv_map q2dm1`, `sv_maprotation "q2dm3 q2dm8 q2dm1"` | `sv_maxclients 12`, `g_gametype 0`, `timelimit 15`, `fraglimit 30`, `sv_map q3dm6`, `sv_maprotation "q3dm7 q3dm17 q3dm6"` |
| Duel | `sv_maxclients 2`, `deathmatch 3`, `timelimit 10`, `sv_lobby 1`, maps `dm2 dm4 dm6` | `sv_maxclients 2`, `timelimit 10`, `sv_lobby 1`, `q2dm1` | `sv_maxclients 2`, `g_gametype 1`, `timelimit 10`, `g_dowarmup 1`, `sv_map q3dm6`, `sv_maprotation "q3tourney2 q3tourney4 q3dm6"` |
| Teams of four | `sv_maxclients 8`, `teamplay 2`, `deathmatch 1`, `timelimit 20`, `sv_lobby 1`, maps `dm2 dm3` | `sv_maxclients 8`, `dmflags 64` (one skin, one team), `timelimit 20`, `sv_lobby 1`, `q2dm8` | `sv_maxclients 8`, `g_gametype 3`, `timelimit 20`, `g_dowarmup 1`, `q3dm7` |
| Capture the flag | the mod, § Mods | the mod `ctf` | `g_gametype 4`, `capturelimit 8`, `q3ctf1` |

Wolfenstein: `g_gametype 5` objective, `6` stopwatch, `7` checkpoint; `sv_maxclients 16`; `g_usertimelimit 20` (each map brings its own
`timelimit`, which wins over yours); `sv_maprotation "mp_beach mp_base mp_assault mp_village mp_depot mp_destruction mp_castle mp_sub"`; `mp_beach` is the
one everyone knows. `sv_pure 0` unless its folder has the 1.41 update's `mp_bin.pk3`.

In the others set a `timelimit`: with none and no `fraglimit`, a match never ends and the map never changes. `sv_maprotation` is the maps after the first, in
turn; the first is `--map=` or `sv_map` at the start, named again last so the round closes. In Quake and Quake III the scores stay up
until a person presses a button, as in the original games: a server with only bots on it waits there, which is no fault.

- `sv_lobby 1` opens every map in warmup: each player types `ready`, a countdown, then the match. Until then the server shows a
  `timelimit` of 0. Tell the user, or their friends stand there waiting.
- Room to watch: `sv_maxspectators 8`. A TV needs a seat there as well. In Quake II a watcher counts as a player in the server's list.
- Only for a competition, in Quake and Quake II: `sv_ruleset competition` (Quake also `smackdown`, Quake II also `duel`). It shuts out everyone
  who has not picked the same rules in their own game (`ruleset duel` in its console), so never for an evening with friends.
- Every match recorded: `sv_autorecord 1`, into `demos/` in the game's folder. With `sv_lobby 1` each match is a file of its own; without it one file runs on over
  every map until the server stops. Cap it: `sv_demo_maxdirsize` (kilobytes)
  with `sv_demo_clearold`.
- A name the server does not know is taken in silence: `secli server check` is what finds it. Search, never guess. `secli settings search <words> --side=server --fs_basegame=q1`, and
  why one has its value: `secli settings trace <name> --side=server`. `player-config.md` § A server's config has the rest.

## 4. Start it

```sh
secli host --dedicated --fs_basegame=q1 --map=dm4 --dry-run      # what would run
secli host --dedicated --fs_basegame=q1 --map=dm4
secli server info 127.0.0.1:27500 --fs_basegame=q1               # it answers, with the name and map you set
```

If it stopped as it started, its last lines are in the answer and say why. It runs on when the terminal closes,
not after a reboot: for that, `hosting-machine.md` § After a reboot, now or when they say it should stay.

While it runs: `secli host send 27500 "map dm6"` types a line on its console (no password: it is this machine's own; what it thought of the line is in the log), `secli logs dedicated-27500` reads it,
`secli host stop 27500` ends it. A changed `server.cfg` is read at the next start, so stop it and start it; a single
setting can be sent at once with `host send` and written with `server set` as well.

**From their own game**, on the server: `rcon_password <yours>` in the console once, then `rcon map dm6`, `rcon kick <name>`, `rcon status`. Give them
this; nobody wants to go back to a terminal to change the map.

**Several servers**: give each its `--port`, and what differs goes in `servers/<port>.cfg` beside `server.cfg`
(`sv_hostname "Duel"`, `sv_maxclients 2`). More than one game, or servers only while somebody plays: `hosting-on-demand.md`.

## 5. Let people in

| Where they are | What it takes |
| --- | --- |
| The same home network | Nothing. They join this machine's address there (`hostname -I`; on a Mac `ipconfig getifaddr en0`), or find it in the server list |
| The internet, a server at home | The router must send the UDP port to this machine: `hosting-machine.md` § At home |
| The internet, a rented machine | Its firewall and the provider's must let the UDP port in: `hosting-machine.md` § A rented machine |

**In the public lists?** Only when they want strangers. Nothing is announced until you say so, except a Quake III server, which tells three public
lists at its start: for a private one put `sv_master1 none`, `sv_master2 none` and `sv_master3 none` in its `server.cfg` before it first runs.

```sh
secli masters --game=q1                                                    # where its servers are listed
secli masters add master.quakeservers.net:27000 --game=q1 --announce       # announced there from its next start
```

Quake II: `master.quakeservers.net:27900 --game=q2`. Quake III: `master.quake3arena.com:27950 --game=q3`.

## 6. Prove it

It is done when someone OUTSIDE has joined, not when it answers here. In this order:

1. `secli server info 127.0.0.1:<port>`: it runs. Whether the password holds is not seen from here: Quake III and Wolfenstein ask none of a player on the
   machine itself.
2. The same with this machine's network address, from another machine at home if there is one: the machine's own firewall lets it in.
3. From outside: a friend, or the user's own laptop on their phone's connection, runs
   `secli server info <public address>:<port>` or joins. From inside the same house the public address often does
   not work even when everything is right, so a failure there proves nothing.
4. Announced: after a minute or two `secli servers --fs_basegame=q1 --has="<its name>"` finds it. That says the list
   heard from it, not that players get in; step 3 still counts.

You cannot do step 3 from this machine. Say so, give the user the exact line to send a friend, and wait:

> Start `se +set fs_basegame q1`, or any QuakeWorld client. In the console: `password <the one I sent you>`, then
> `connect 203.0.113.7:27500`.

The same two words work in every game (Quake II, Quake III, Wolfenstein), in ours and in the original programs. The user sends the password
themselves, in a private message; no password on the server, no first line. The public address is what the router answered (`hosting-machine.md` § At
home) or the one of the rented machine; with neither, the user reads it on a page such as their provider's.

Nobody gets in? Work outward: step 1, step 2, the router's forward, the provider's firewall, then whether the
provider of the home connection gives a public address at all (`hosting-machine.md` § At home).

## Mods

A mod is a folder beside the game's (`ctf`, `arena`, `missionpack` for Team Arena), and `--game=<folder>` runs it:

```sh
secli host --dedicated --fs_basegame=q3 --game=missionpack --map=mpteam1
```

Its own `server.cfg` is read after the game's. A mod made as a Windows or Linux library for the old program cannot run
here (Rocket Arena 3, Quake II's mods); Quake's mods (`progs.dat`, `qwprogs.dat`, `qwprogs.qvm`) and Quake III's (`qagame.qvm`) can. Players need the mod's files too, or a server that sends
them (below).

## Maps players lack

Quake and Quake II send them through the game's own slow way (`sv_download 1`). For a fast one, `sv_http_port 27580` serves them over
HTTPS to our own players: that port is TCP and needs opening like the other one. Quake III and Wolfenstein: `sv_allowdownload 1`.
The game's own packs are never sent: those are what each player has to own.

## Bots

```sh
nohup secli bot connect 127.0.0.1:27500 --fs_basegame=q1 --count=3 --skills=average > bots.log 2>&1 &
```

They are players like others: each takes one of `sv_maxclients`, so leave room for the people. They learn a new map first (seconds to a minute), and
play until the command is stopped (`kill` it), `--seconds=` have passed or the server ends. `--skills=` is `novice`, `average` or `expert`; the default is a mix that beats most
friends. In team play `--team=<name>` is their side. A server with a password: `--password-file=<file>`, whose first line is the `sv_password`; `chmod 600` it too. Not in Wolfenstein yet: its bots are refused by a server with a password, and the program says so.

Quake III has its own as well, and for it they are the better ones: `bot_minplayers 4` in `server.cfg` keeps that many in the match, people counted
(in team play it is per team). They rest while nobody is on, so an empty server shows none: `sv_bots_rest 0` keeps them playing.

## Tell them

End with what they need and nothing else: the address to give friends, where the settings are, how to stop and start it, what you
opened or installed and how to undo each, and what is not proven yet. No passwords.
