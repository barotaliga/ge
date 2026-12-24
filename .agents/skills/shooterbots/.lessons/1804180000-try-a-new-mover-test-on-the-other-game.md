---
title: A test written for one game's mover must be tried on every map of the other
date: 2026-12-24
scope: bot/brain/nav_sunk_stair.cpp, bot/brain/map_nav.cpp, bot/brain/party.cpp
concepts: [hung-bridge, func-door, lift, regression, e1m1, god-mode, crush, stuck, sweep]
---

`hung_bridge` was scanned over every Quake II map and shipped to Quake's untried: e1m1's first lift
is a block over a drop, passed every one of its checks, and three bots stood in the first room for
ten minutes. After any change to what a mover is, run e1m1 and base1 first (a minute each).
A player in god mode holds up whatever would crush him. "Runs and does not move" and "his box is in
a mover" both misread a cart he rides; what the rules did not do to him (`crush_spared_at`) is exact.
