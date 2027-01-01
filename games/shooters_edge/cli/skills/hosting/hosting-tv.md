---
name: hosting-tv
part-of: hosting
description: "TV for a server so any number can watch, a forwarder that gives players a better way to a server, and a proxy pair for a line that loses packets."
---

# TV, forwarder, proxy

| They want | Run | What it does |
| --- | --- | --- |
| Many people watching a match | `setv` | One watcher on the server, sent on to everyone, 45 s behind so nobody can tell a player anything |
| A better way to a server far off, or play from a web page | `sefwd` | Passes players' packets on from a machine with good lines |
| Play over a line that loses packets | `seproxy` | A pair, one at each end, that sends everything more than once |

Each runs in the foreground until stopped: try it so, then `secli service add <name> -- <its line>` keeps it (`hosting-machine.md` § After a reboot).
They print what they do every ten seconds; `--status=60` is quieter for good.

## TV

The server needs a seat for it: `sv_maxspectators` at least 1 more than the people who watch there. Quake II's server list counts the TV as a player
(`1/8` on an empty server).

**Quake**, any server, yours or another's with its owner's leave:

```sh
setv --port=27950 --watch=127.0.0.1:27500 --web=27951 --name="Ann's TV"
```

Viewers: `se -tv <host>:27950`. `--web` is the TCP port browsers and a hub use. "in the match" in its output says it is watching.

**Quake II** and **Quake III**, to the game's own programs, which connect as to a server:

```sh
setv +set fs_basegame q2 --port=27911 --server=127.0.0.1:27910 --name="Ann's TV"
setv +set fs_basegame q3 --port=27961 --server=127.0.0.1:27970 --name="Ann's TV"     # the server's sv_tvport, set to 27970
secli server info 127.0.0.1:27911 --fs_basegame=q2                                  # the TV answers, with the server's map
```

Viewers, in Quake II or III, ours or the original: `connect <host>:27911`, as to a server.

`--server` is for people with the game; for browsers and a hub: `--watch=<server>` with `--web=<port>` in its place, in those two games as well. Quake III's `--watch` needs `--content=<the folder
holding baseq3>`, since most servers check a watcher's files.

- The delay: `--delay=<seconds>`. Less than 45 on a match that counts lets a viewer help a player: say so when they ask for 0.
- A server with a password: the TV reads it from a file, `--server-password-file=<file>` (its first line, `chmod 600`). Make it the
  watchers' own (`sv_spectatorpassword` on the server), never the players'. `--password-file=` locks the TV itself the same way.
- A channel of recordings in place of a match: `--playlist=<a file naming a recording a line>`.
- Ports to open: its `--port` as UDP for the game (27950, 27911, 27961 above), its `--web` as TCP for browsers.

Quake servers record every match for the demo page with `sv_autorecord 1`; the TV is for live.

## Forwarder

Ask for which servers. **Never `--open` unless the user asks for it knowing what it is**: an open one sends anyone's traffic to anywhere in this machine's name.

```sh
sefwd --port=30000 --allow=127.0.0.1,203.0.113.7:27500        # only to these servers
sefwd --port=27810 --server=203.0.113.7:27910                 # everyone to this one: for Quake II and the others
```

A QuakeWorld player goes through it with `setinfo prx <forwarder>:30000` and then `connect <server>`; through the second form by connecting to the forwarder
itself. `secli route <server>` says which way is quickest from where one sits. It helps only when its machine has the better line to both: measure before you promise.
Prove the second form with `secli server info <forwarder>:27810`, which the server answers through it; the first with a game that joins.

Play from a web page: `--websocket=4434` (TCP) and `--webtransport=4433` (UDP), for a hub (`hosting-hub.md`).

## Proxy

Far end beside the server, near end beside the player:

```sh
seproxy far --port=27701 --allow=203.0.113.7:27500              # on a machine near the server
seproxy near --port=27700 --far=<that machine>:27701 --server=203.0.113.7:27500    # on the player's
```

<<<<<<< HEAD
The player joins `127.0.0.1:27700`. Both ends must be the same new version: an older pair loses the largest packets, and a join sticks before the map is there. It uses several times the traffic and mends loss, not distance: with no loss it does nothing, so look at the player's loss first.
=======
The player joins `127.0.0.1:27700`. Now and then a join through the pair sticks before the map is there: leave and join again, and if it still sticks, join the server directly. It uses several times the traffic and mends loss, not distance: with no loss it does nothing, so look at the player's loss first.
>>>>>>> origin/main
