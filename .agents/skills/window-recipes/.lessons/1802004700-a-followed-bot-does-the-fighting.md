---
title: Follow a bot to see what a fight sets off
date: 2026-12-24
scope: games/shooters_edge/games/rtcw/client
concepts: [recipe, follow, hits, kills, blows, hosted-match, bots]
---

A recipe cannot aim, so its own player lands no hits. `cmd team s`, then `cmd follow <slot>` and a `sleep 50`: the
window is told the bot's own state, so its hits, blows and kills set off the beep, the blood and the medals as a
player's do. What lasts under a second is caught by a burst of `wait 2` and `screenshot`, not by `sleep 1`.
