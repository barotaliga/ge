---
id: 1797974688
date: 2026-12-22
title: fire every gun at a far wall in both programs before calling the weapons done
type: technique
scope: [games/shooters_edge/, genres/shooter/]
concepts: [weapon, spread, rate, measure, original, agent_ents, impact]
source: M77ck
---
Dump `tempEntity` and the player's state every 50 ms while the trigger is held 4.5 s, and turn each
impact into its angle from that moment's eye. Rounds, gaps and rms spread then compare in a table,
and a fault common to all guns (a shot spread by its own kick) shows at once though each function's
tests pass. Stand the original's player on the ground at `getpos`'s own height: in the air a match's
spread doubles. Send our commands each 11 ms: a gun's heat is whole numbers and depends on the step.
