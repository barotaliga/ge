Status: in progress
Milestone: **The player run ahead shared by the third generation**: a game on the kit hands in its move and gets the replay, the misses, the solids in the way and the events
Exit: `kits/gen3/run_ahead.hpp` runs a client's own player ahead of the server for any game's state, and Quake III Arena's prediction is its move and what the body touches, its tests and its lab's digest unchanged
Labs: `se-q3-predict`

**Built (2026-12-22).** The replay from each new snapshot, the answer held against the guess, the
glide, the put mark, the snapshot's solids (a lift that carries among them) and the events told once
read nothing of one game, so they are templates over the client end now. A game whose move keeps
something outside the player's state gives it as `Beside`: each guess keeps a copy, and a replay
starts from the one made with the move the snapshot answers. A trace may stand its box for a capsule
against brushes. A toy game's test holds each rule by a number.

Next: none.
