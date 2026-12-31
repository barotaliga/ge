Status: done
Milestone: **One script player for every game's online checks**: several of our clients play a written script on any server, and what each was told is kept as text to compare
Exit: `se-q3-interop` and `se-rtcw-interop` are each a table of the game's own words over one shared player; a script runs unchanged on the original's server and on ours; a third game on the kit adds only its table
Labs: `se-q3-interop`, `se-rtcw-interop`

**Built (2026-12-27): the shared player and Quake III Arena's table.** `games/shooters_edge/labs/`:
`gen3_play_script.hpp` (the words, read and checked), `gen3_script_player.hpp` (the players, their
hands and what they were told as text), `gen3_interop.hpp` (a lab's flags and its run on a server) and
`bad_line.hpp`. A game adds one struct: `games/q3/labs/q3_play_game.hpp` is Quake III Arena's. One script
with two players, on q3dm17 on the original's dedicated server and on our `sesv`: the same lines told
(joined, chat, a vote), the same health a second, the same damage from falls and jump pads, the same
shots counted down and the same death in the void, each within a snapshot of the other. The spawn
point is drawn at random on both, so two runs stand in different places. At most two foreseen
steps of about 240 are wrong, by 9 units at most, on both servers.

**A line made worse** needs no relay in `engine/net`: `bad_line.hpp` holds each packet of a player's
socket back, both ways, by `ge::net::decide`, so it works on any
server: with a tenth lost, 80 to 100 ms late and a twentieth sent twice, both players kept up on the
original's server and on ours, no snapshot was thrown away and at most four steps were wrong.

**Built (2026-12-27): Wolfenstein's table.** `games/rtcw/labs/rtcw_play_game.hpp`: a match's hands, a
player's state as text (side, class, health, weapon and what is in it, waiting for the next wave,
watching whom), the round's stages, and his steps foreseen by `games/rtcw/net/rtcw_ahead.hpp` on what
the server says of the move (`rtcw_ahead_told`, shared with the window's join).
One script with two players (a side each, shots, a jump, lines to all and to the side, a death by
hand, a line cut) on mp_beach on the original's dedicated server and on our `sesv`: the same lines
told, the same health a second as the medic fills up, the same shots counted down and the same
wait for the wave, each within a snapshot. None of about 700 foreseen steps is wrong on either.
