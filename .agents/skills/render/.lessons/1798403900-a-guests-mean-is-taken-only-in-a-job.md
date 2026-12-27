---
title: A tile's mean of a guest is written only when the tile has a job, so what the mean holds must raise one
date: 2026-12-27
scope: engine/render/relight_guests
concepts: [relight, guest-lamp, bounce, means, spot-beam, flashlight, stale]
---

`relight_guests.wgsl` writes `means[tile]` in the same dispatch that traces the tile. Whatever goes
into the mean beside the shares (a spot's cone) goes stale until the CPU queues the tile again:
queue it with no channel to trace (`again` 0) and the shares it kept are summed anew without a
ray. `a_beam_that_turns_asks_only_the_walls_it_comes_to` turns a beam step by step and holds the
bounce to that of one that never pointed elsewhere, which is the check that finds it.
