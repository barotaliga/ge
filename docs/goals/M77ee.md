Status: in progress
Milestone: **Long work beside a game is the engine's**: a build that takes seconds runs on threads of its own that leave the game its half of the machine, says how far it is and can be given up, for any game
Exit: the engine holds the pieces loop on own threads, the thread count beside a game and the watch (stop, share done, never going back) with its asking inside long loops; the brush kit's reads and the bot map's build use them with the same bytes; one more game's long work (the bots' navigation of a Quake or Quake II map, or a baked light) runs on it, watched
Labs: `se-q3-botmap`; the second user's own lab before and after

Today they are `kits/brush/own_threads.hpp` (`on_own_threads`, `threads_beside_a_game`), the kit's
`Onward` and `kits/gen3/botmap.hpp`'s `BotMapWatch`. They are GPL-2.0-or-later and the engine is
MPL-2.0, so the lift goes through the clean room (`lift` skill), in a session that has read no
GPL source. Keep the rule that a piece asks for the stop on the caller's thread only.

**The engine's half is in**: `engine/core/side_work.hpp` (pieces on threads of the call's own, a
job's share done and giving it up), `bake::Options::leg` and `beside_a_game`, and `labs side-work`.
Measured, not assumed: the lowest priority on every thread beats half the threads at the usual one,
for the game's frames and for the job, so that is the rule beside a game.

**Left**: the brush kit's reads and the bot map's build moved onto it, their own pieces deleted; the
rebaking of a map's light watched, stopped within a few points of light and beside the game;
`bake::Options::stop` dropped once its users hand in a leg.
