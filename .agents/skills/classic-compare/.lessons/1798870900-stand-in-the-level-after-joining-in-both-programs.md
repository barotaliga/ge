---
title: Join one server with the original and with our window, and compare what stands in the level
date: 2027-01-02
scope: games/shooters_edge/games/rtcw/client/rtcw_scene.cpp
concepts: [rtcw, join, flag, parity, before-after]
---

Wolfenstein's capture flags were missing from our window on every multiplayer map for months: the
server's tests and the score's were green, and no test asks which kinds of entity are not drawn. One
picture from the same spot in both programs, on the same server, showed it at once. Do that for each
multiplayer map type before calling a game's picture done. Where a state needs a match to reach (a
flag taken), start a throwaway server build in that state, and take the edit out again at once.
