---
name: hosting-on-demand
part-of: hosting
description: "Several games, or servers that should cost nothing while nobody plays: one port a game, servers started as people join, the most servers, processor and memory they may take."
---

# Servers that start as people come

One program, `sesv --scale`, holds one port for each game and runs no server until somebody joins. The port answers in
the server lists all the same. Who joins gets a server; when it is full or in a match, the next one gets another, on the
same port; each ends a minute after the last one left. The user says how many servers, how much processor and how much
memory it may take in all. It is the right way for more than one game, for a server that is mostly empty, and for a
machine that does other things too. One server for one evening: `hosting.md` § 4 is enough.

It runs Quake, Quake II and Quake III. Wolfenstein joins them once `secli scale check` lists it.

## 1. Each game first

Do `hosting.md` § 2 and § 3 for every game: its files found, its `server.cfg` with a name, an rcon password and how it
plays. Those settings are for all servers of that game; the second one's name ends in ` #2`.

## 2. What to serve

```sh
secli scale init          # writes scaling.cfg, every setting with what it does, and starts nothing
secli path data           # it is in servers/ there
```

Read the file, then change only what the user wants otherwise:

```
scale_games "qw qw_duel q2"     // which games, by their ids: qw, q2, q3
scale_max_servers 8             // all together
scale_max_players 40            // places for players on all of them together; 0: no limit
scale_max_cpu 50                // percent of the whole machine; 0: all but one core
scale_max_memory 2000           // megabytes; 0: half of what is free at the start
scope qw {
  scale_args "--map=dm4"        // more words for its servers; never a password
}
scope qw_duel {                 // QuakeWorld again, played by servers/duel.cfg over its server.cfg
  scale_port 27501
}
scope q2 {
  scale_max_servers 2
  scale_args "--map=q2dm1"
}
```

- **Ask what they want beside the play**, in one message: should people watch (a TV), do players come from far away (a
  forwarder), do they want the web page? All but the page are off until they have a port:
  `scale_tv_ports "27950-27953"` in a game's scope (one a server; `scale_tv_web_ports` the same for browsers),
  `scale_forward_port`, `scale_proxy_port`. Somebody who joins through those two starts a server just the same. A TV
  shows the match 45 seconds late, so leave `scale_close_after` at 60 or the viewers miss the end. The page is the hub, on port 28080: `scale_hub 0` leaves it out.
- A kind of play of its own (`qw_duel`) needs its file first: `servers/duel.cfg` in the game's own folder, beside its `server.cfg`
  (`secli server settings --fs_basegame=q1` names it), with what differs. `secli host new qw-1on1 --as=duel` makes a whole one for a
  competition and answers with the scope to add, a mod's words among them (`secli host templates`: duels, teams, flags...).
- **Recordings to watch when nobody plays**: `scale_demo_tv_port 27990` is one TV that always stands ready and plays the page's
  recordings, of every game; `scale_demo_tv_web_port` the same for browsers. It needs the page (`scale_hub`) and a first recording:
  `sv_autorecord 1` in a game's `server.cfg` makes them. Without one it tries again later, at most ten minutes apart.
- **A limit on players** counts places, not heads: a server takes up all its `sv_maxclients`, since it may fill. Ten duels are 20 places, two
  servers for 4on4 are 16, so each kind's file must set `sv_maxclients`. Inside a scope `scale_max_players` is for that game's servers alone.
- `scale_keep_warm 1` keeps one server of each game up, so the first one to join waits for nothing.
- A game whose files were not found by `secli path <game>`: `scale_args "+set fs_basedir_q2 /srv/quake2"` in its scope.

```sh
secli scale check         # what would be served on which port, or the line that is wrong
```

## 3. Start it

```sh
secli host stop 27500                     # a server started by hand on one of its ports
sesv --scale --commands="$HOME/scale.in"  # in a terminal, to see it once; end it with quit
secli scale                               # the games, who is on, what is used, why no more start
```

It starts one server a game for a few seconds to learn what its port should answer, then they end: wait until `secli scale` says
`asleep` for each. Then have it stay, with the user's yes (`hosting-machine.md` § After a reboot):

```sh
touch ~/scale.in && chmod 600 ~/scale.in          # whoever can write here commands the servers
secli service add games -- sesv --scale --commands="$HOME/scale.in"
```

A line added to that file is typed on its console: `echo 'tell qw map dm6' >> ~/scale.in`, `tell q2#1 ...` for one server, `tell all say ...`.

**Change something:** edit `scaling.cfg`; it is taken while they run and nobody is thrown out. A game's `server.cfg` is read by
its next server.

**Update the programs** without throwing anybody out: `echo drain >> ~/scale.in`. Nothing more is started, each server ends when it
is empty, and the program with the last one (`secli scale` then says none run). Then `secli service restart games`.

## 4. Let people in, and prove it

One port a game to open (`hosting.md` § 5), not one a server. The TVs, the recordings' TV, the forwarder and the page each need theirs.

1. `secli server info 127.0.0.1:27500 --fs_basegame=q1` answers while `secli scale` says `asleep`.
2. Join from a game. The first one to come waits about two seconds longer than usual. `secli scale` now shows the server and one player.
3. Leave: after a minute it is asleep again.
4. From outside, as for any server: `hosting.md` § 6, step 3.

"The machine has no room for another one" is what a player reads at a limit: `secli scale` says which (`No more are started: ...`).
Raise it only if the machine has the room.
