---
type: Added
title: Quake III Arena connection settings in the window
---

Joined on a Quake III Arena server, the window takes `cl_packetdup`, `cl_nodelta` and `cl_timeout` (200 seconds in this game, 0 for never), and `cl_shownet` and `cl_showsend` print a line for each message read or sent. A packet that arrives out of turn (a connect answer from another address, a second one, a packet too short to be one, a file nobody asked for) is named on the console and ignored.
