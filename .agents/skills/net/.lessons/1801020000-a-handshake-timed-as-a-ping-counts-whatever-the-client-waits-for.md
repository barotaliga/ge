---
title: A handshake timed as a ping counts whatever the client waits for between the two packets
date: 2026-12-23
scope: games/shooters_edge/q1/net, games/shooters_edge/q2/net, engine/server
concepts: [join-ping, challenge, token-wait, sv_join_maxping, download-chunks, sv_download_maxrate, rate]
---

The join ping is the time from the challenge to the connect. Our client held the connect back for up
to five seconds, waiting for a sealed node's token, and would have been refused for a ping of 5000.
Before timing a step of the handshake, find every place a client of ours pauses in it, and have it
ask again after the pause. In the same way a cap on a client's rate holds only what goes through its
channel: QuakeWorld's download chunks go out of band by a count a frame, so they need
`channel_spend` to count. Measure the bytes a second in a test for each way a file can go down.
