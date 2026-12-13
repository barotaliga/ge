# scoreboard-model: audit

Auditor: the GPL-tier refactor thread for shared code and labs, 2026-12-13.
Our code: draft PR 2557, branch `claude/project-thread-ua1ez5`, read read-only at its head.
Method: each file of ours was read side by side with every file the reference read covers, and
`node tools/similarity.mjs compare` was run blind for every pair of ours against each of them.

| File of ours | Verdict | Notes |
| --- | --- | --- |
| `engine/hud/scoreboard.hpp` | no resemblance | The similarity tool gives 0 fail and 1 warn, a struct shape score of 0.39 on the player row of ours. Shared names score 0.11, numbers 0, and the comments are its own. The row's fields are the facts the answers fix (name, score, ping, loss, minutes, team, spectator, local), so a struct that holds them must look alike. Ours renames all the fields but two, carries no colours, and adds a clock type, team summary defaults from named constants, the compact flag as a class and the query declarations. Its layout, comments and order are its own. |
| `engine/hud/scoreboard.cpp` | no resemblance | 0 fail and 0 warn against every reference file. Rows are ordered by a stable sort over a sequence of positions, which is the behaviour the answers name. Team lookup, the trade pass (written with an iterator and a lambda), the ping total kept in the mean field until the end, and the local mark are all its own structure and names. |

Verdict: no resemblance. The record can be kept, and the draft can land once the record itself is on main.
