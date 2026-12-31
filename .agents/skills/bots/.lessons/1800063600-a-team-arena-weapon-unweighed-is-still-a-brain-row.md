---
title: A weapon the bot folder never weighs still needs a brain row
date: 2026-12-10
scope: games/shooters_edge/games/q3/server/q3_brain.cpp
concepts: [team-arena, prox-mine, nailgun, brain-arms, avoid-spot, se-q3-serve-bots, m96f]
---
Team Arena's own weight file has no weights for the nailgun, chaingun or prox launcher, so its
bots (and ours) never choose them; still, a missile is told apart by its weapon number's brain
row (`lies` for a mine that waits where it lands), chat names a kill by its row, and a button's
weapon order reads `opens`. A weapon with no row is invisible to all of those. Rows named only in
chat (a stuck mine's "Prox mine") carry no `held`, so they are never weighed, and `any_weapon`
only picks rows the bot folder lists, so the base game never names a pack's weapon. The mines
cannot be measured with bots alone (none fire them): check the clearing order in the brain test.
On the dedicated server, `se-q3-serve-bots --root --mod=missionpack --set="g_gametype 5"` plays
a pack's game type beside a network client; `--set` puts `sv_` names among the server's rules and
the rest among the match's settings.
