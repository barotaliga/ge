Status: done
Milestone: **One player's eye of a match's recording in the window, for any game on the kit**: the file opened as an eye, a change of player at the same moment, and the live eye, written once
Exit: a kit header over a game's traits holds what Quake III Arena's own file did (the recording kept beside the eye taken out of it, the new eye caught up by the level's number and the server's time, the live eye of a TV wire); Quake III Arena keeps only its traits; a game whose scoreboard text carries more than scores (a class, lives left) says when it is told again
Labs: `se-q3-demo` (its digest unchanged)

**Built (2026-12-23).** `games/shooters_edge/client/demos/gen3_demo_eyes.hpp` is `Gen3DemoEyes<E>`: the
three functions a game's client module row takes as they stand (`unwrap`, `follow`, `live_eye`) and
the hand-over from its network code. The traits `E` are one function, the server stream behind a
demo. It is the shell's and not in `kits/gen3`, since it is written over the shell's `Demo`. The
makers are `gen3_replay_eye<C>` and `gen3_live_eye<C>` (`client/tv/gen3_live_eye.hpp`), over the traits a
game's conversion already has. Quake III Arena's `q3_demo_eyes.cpp` is gone: its traits are three lines
in `q3_demo_play.hpp`.

What changed for a player of Quake III Arena on the way:

- the eye is caught up by the server's number for the level first, then its clock; the level already
  loaded is not counted as a new one when the two players joined at different levels;
- a player who left the match before this moment is refused and the eye stays (it ran to the
  recording's end before);
- the players' keys, a demo series and a cut file's mark are kept through a change of eye;
- the scoreboard over an eye is told again when an award or a capture moves, not only a score.

`TvDemoOut` keeps what `C::scores_line` compares with in the game's own `C::Told` when it names one.

Next: M77ew, Return to Castle Wolfenstein's match moved onto it (a session of its own licence).
