---
title: Hold an end to datagrams measured from the other program's own channel code
date: 2026-12-02
scope: games/shooters_edge/games/q3
concepts: [measured-bytes, channel, mask, connect, packed, which-side, scratch-driver, interop]
---

Two ends of our own that talk to each other prove they agree with each other. Before a live
session against the original program is wired, the cheap proof is bytes: build the original's
message, channel and mask sources in the session's scratch folder with a small driver (stubs for
its console, cvars and send call; never committed), let its own transmit calls print a client's
datagram and a server's, and paste the bytes into a test where our end, planted with the same
challenge and commands, reads them and reports every field. Pick contents that reach the corners
(a command text with a percent sign and letters above 127 for the mask's key, a whole snapshot
with one entity).

What only this found: our reader of connectionless packets unpacked anything that began with
`connect`, and the server's plain answer begins with the same letters. Only a server unpacks a
connect, so the reader takes which side it is (`q3_read_oob(..., by_server)`).

Two units, not one: the original's client and server headers cannot share a translation unit, so
the driver is two files linked together.
