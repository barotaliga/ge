---
title: An eye that wraps another must pass on how far ahead its commands are
date: 2027-01-01
scope: games/shooters_edge/games/rtcw/net/rtcw_tv_eye.cpp, games/shooters_edge/games/rtcw/net/rtcw_remote.cpp
concepts: [controls-record, tv-eye, ahead-ms, held-parts, key-speed]
---

A watched player's commands came out 350 ms early off a live stream and right off a file: the wrapper
that picks the live or the recorded eye did not forward `ahead_ms`, whose default is 0. Nothing failed;
only lining his speed up against ours showed a steady lag. When a virtual has a harmless default, check
every wrapper of it. And a key held for a part of a frame is that part of the key's WHOLE speed
(`cl_forwardspeed` times `cl_movespeedkey`), not of the body's top speed, or small steps grow 2.5 times.
