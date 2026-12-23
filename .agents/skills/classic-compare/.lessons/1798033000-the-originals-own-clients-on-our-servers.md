---
title: Join the originals' own clients to our dedicated servers and steer them by gdb; the same client on both servers gives weapon rates
date: 2026-12-23
scope: games/shooters_edge/q1/net, games/shooters_edge/q2/net, games/shooters_edge/q3/net, games/shooters_edge/server/bin/main.cpp
concepts: [original-client, dedicated-server, gdb, weapon-rate, qwcl, spectator, dedicated-bots]
---

A lab that plays both ends of our own wire agrees with itself. The bugs were found with one end
the original: `qwcl` (`make qwcl` in the Quake reference), `quake2`, `quake3 +set dedicated 1`.

- **Typing into a client with no window**: `gdb -p <pid> -batch -ex 'call (void)Cbuf_AddText("say
  hi\n")'`; reading it, `print cl.stats[...]`, `cl.validsequence`, `cls.state`. Each attach stops
  the client for half a second and more, so time nothing between two of them: put `+attack`, a
  number of `wait`s and `-attack` in a cfg and send one `exec`.
- **Weapon rates**: the same client, the same cfg, on the original's server and on ours; compare
  the ammunition gone. Within one shot is the phase.
- **Two `qwcl` on one machine** both bind port 27001: give each `-ip 127.0.0.2`, `-ip 127.0.0.3`.
- A client that joins and shows no match has no valid frame: `cl.validsequence` stays 0. On
  QuakeWorld the server's reply must carry the number of the packet it answers.
- **A bot team's words**: run `addbot` on both dedicated servers and compare the consoles.
  A player named after a word in the chat files' synonyms ("Boss") is rewritten in both: pick a
  plain name. A client is on no team until `forceteam <name> red`, and a watcher's `say_team`
  reaches watchers only.
