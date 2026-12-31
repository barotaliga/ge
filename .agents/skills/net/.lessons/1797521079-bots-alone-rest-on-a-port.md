---
title: A game that counts its people makes every bots-alone match on a port rest
date: 2026-12-17
scope: games/shooters_edge/games/q1/net/qw_game.cpp, games/shooters_edge/games/q2/net/q2_game.cpp, games/shooters_edge/labs/, tests/
concepts: [bots-rest, rest, people, bots, lab-digest, sim-network]
---

`sv_bots_rest` is on by default: once a game fills `ServerGame::people`, a server opened on any
port, the simulated network's included, stops its match while only bots are on. Every test and
lab that runs a match of bots alone on a port then records a standing match (no commands, a
moved digest: se-admin, se-dedicated-lobby, se-inputs, se-server-record, the commands-ran test
when Quake's and Quake II's servers learnt it). Set `ServerConfig::bots_rest = 0` there, with a
comment saying the match must play before anyone joins, and check the digest is main's again
rather than writing a new one. Count the window's own player (the listen host's local seat) as a
person, or a hosted match with bots rests under its host.
