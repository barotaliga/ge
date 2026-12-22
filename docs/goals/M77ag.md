Status: done
Milestone: **A new game state starts the moves afresh**: a level started again in place with its clock gone back (a save loaded) takes a client's first moves at once
Exit: the kit's client end forgets the moves made before a game state (`ClientEnd::moves_before`) and its server end begins a client at a move of the new clock
Labs: none (`tests/gen3_client_end_test.cpp`, `a_new_game_state_starts_the_moves_afresh`)

**Built (2026-12-22).** A client sends its last few moves again with each message, and the server
skips every move no later than the last it ran. Over a new game state both ends kept what they had:
the first message named moves of the old clock, the server took the oldest of them as the last one
run, and refused every move until the level's clock had caught up. Now the client end clears its
moves with the game state, and the server end, for a client that still sends old ones, begins at the
first move no later than the message's newest.

Next: a game that cleared the last move's time itself when a player begins, or held a move's time to
the level's clock for this, can drop that.
