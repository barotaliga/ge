---
title: A client recording's clock starts at the server's time; measure a window from its first frame
date: 2026-12-06
scope: games/shooters_edge/cli/bots_train.cpp
concepts: [bots-train, modes, demo-state-time, client-recording, training-store, old-share]
---

`DemoState::time` in a client recording is the server's clock, so a recording often starts past
60 s: a probe written as `time < 60` read one frame and called nearly every team game a duel. Take
the first frame's time and measure from it. Count players by their userinfo (`names`, `teams`,
`spectator`), never by `present`: a client only sees the players in its view. Before claiming that
a training choice helps, score nets on recordings none of them saw (a scratch evaluator over the
trainer's `read_rows` and `read_net`); the held-out share the trainer prints comes from the same
recordings it trained on. Measured that way, going on with no old rows forgets a map the new day
lacks (63.5% to 58.8% on unseen dm3), which is why `--old` stays 0.2.
