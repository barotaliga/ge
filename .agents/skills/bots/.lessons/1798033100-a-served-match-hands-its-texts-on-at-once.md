---
title: Bots on a served match hear through `Q3Serve::bots_hear`; a lab on the plain server cannot show them deaf
date: 2026-12-23
scope: games/shooters_edge/games/q3/net/q3_serve_bots.cpp, games/shooters_edge/games/q3/server/q3_brain_chat.cpp, kits/gen3/serve_impl.hpp
concepts: [q3-bots, dedicated-bots, team-leader, heard-lines, serve-carry]
---

The brain reads what the rules told the players off `Q3Game::out`. On the lab's server
`drain` lets it listen before the list is cleared; the served match (a dedicated server, a hosted
window) clears the list in `serve_carry`, so whatever reads it has to be called from
`rules_out`. Every bot test and lab ran the plain server and passed while the bots of real servers
heard nothing. The sign was every bot of a team saying "I'm the team leader": the original's
settle on one. Check a bot's talk on `sesv` (`sv_bots_rest 0`, or the match rests with no player).
