---
title: A recording says least of the player who made it, so ask player_look and player_turn
date: 2027-01-01
scope: games/shooters_edge/client/demos/demo_players.hpp
concepts: [recorder, facing, direction, pitch, body-lean, outside-view]
---

A QuakeWorld server sends everyone's command but the receiver's own, so the recorder's figure kept
angles of zero: right through his eyes, and one fixed way from any other camera. His look is in the
recording's own command records. The other trap is the pitch: QuakeWorld sends where a player looks
up or down, Quake and Quake II send the body's lean, a third of it, and Quake's has the other sign.
Read `e.angles` of a player only through `player_look` (where he looks) or `player_turn` (how his
figure is drawn). To see it: a film with `camera front ahead of <player> 110 looks at <player>` and
`movie_sheet`; his face must stay in the picture.
