---
title: Whoever moves a peer between servers must leave a challenge with the server that made it
date: 2027-01-01
scope: engine/server, engine/net
concepts: [scaling, front, challenge, connect, trial, namespace, masters]
---

Most classic games connect in two steps: a challenge asked for, then `connect` with it. A front that
moved a waiting player to another server between the two left him refused for good ("no or bad
challenge"): only a fresh ask may move him (`front_answers_challenge`). It showed only with real
clients joining a full server, never in the simulated network's tests.

Run such trials in a network namespace with only loopback up: `sv_master ""` does not silence a
game whose protocol keeps its own list of masters, and a trial server must never be announced.
