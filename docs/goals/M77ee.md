Status: open
Milestone: **Long work beside a game is the engine's**: a build that takes seconds runs on threads of its own that leave the game its half of the machine, says how far it is and can be given up, for any game
Exit: the engine holds the pieces loop on own threads, the thread count beside a game and the watch (stop, share done, never going back) with its asking inside long loops; the brush kit's reads and the bot map's build use them with the same bytes; one more game's long work (the bots' navigation of a Quake or Quake II map, or a baked light) runs on it, watched
Labs: `se-q3-botmap`; the second user's own lab before and after

Today they are `kits/brush/own_threads.hpp` (`on_own_threads`, `threads_beside_a_game`), the kit's
`Onward` and `kits/gen3/botmap.hpp`'s `BotMapWatch`. They are GPL-2.0-or-later and the engine is
MPL-2.0, so the lift goes through the clean room (`lift` skill), in a session that has read no
GPL source. Keep the rule that a piece asks for the stop on the caller's thread only.

Next: `node tools/lift.mjs plan kits/brush/own_threads.hpp --to=engine/core`.
