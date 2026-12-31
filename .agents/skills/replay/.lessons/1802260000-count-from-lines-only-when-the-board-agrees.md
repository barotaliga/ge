---
title: Believe frag messages only where they add up to the scoreboard
date: 2026-12-30
scope: games/shooters_edge/client/demos/demo_metadata_write.cpp
concepts: [demo-metadata, obituaries, scoreboard, statistics, unknown]
---

Kills and weapons counted from frag messages come out a little low in most old recordings: a client's
demo loses packets, a team kill does not name its victim, a message came before the recording began. A
figure that is one off looks as sure as a right one. Kills less team kills, suicides and world deaths
must equal the score on the board: only then are a player's counted figures written, else they stay
unknown. Two traps beside it: a match's length by the demo's clock runs up to 5 % short of the limit on
a lagging recording, and a client disconnecting clears the board, so the scores are the ones held when
the match ended, not the last ones in the file.
