Status: done
Milestone: **The kit's side of playing with a game's own programs**: five small faults of the third generation's kit and the window over it, found by playing against the original programs
Exit: each fault below is fixed for every game on the kit and held by a test in `tests/gen3_*_test.cpp` or the window's own; Quake III Arena's interop lab reads the same as before
Labs: `se-q3-interop`, `se-rtcw-interop`

A lift row from M77cj, for a session that has not read version 3 source. Behaviour only:

- **A recording's packs.** A game with two programs has two sets of packs (`load_order.hpp`,
  `two_programs`). Joining a server mounts the right set (`main_window::mount_program`); playing a
  recording does not, in `-demovideo` or in the window. A multiplayer recording (`.dm_60`) then stops
  with "no map maps/mp_beach.bsp". Mount the set by the recording's kind before its map is read.
- **Foreseen steps while the match stands still.** At a round's end some servers stop the player's
  clock while snapshots go on. `gen3/run_ahead.hpp` then holds the same old guess against each new
  snapshot, counts a miss every time and starts to smooth an error that is long over. One answer
  should be weighed once: a snapshot whose player clock has not moved says nothing new.
- **A level's data on a line that reorders.** To a client on the server's own network the pieces of a
  large message go out one each pass, 5 to 10 ms apart. When the line swaps two of them the message
  is lost, sent again whole, and lost again: with 40 ms of jitter a client never gets in. The
  original sends one piece each game frame (50 ms), and gets through. Paced clients are fine.
- **Limiting what a client types, by game.** The kit lets one line through each second for all
  games. Which words never wait, and how long the wait is, should be the game's to hand in
  (`rtcw_serve`'s `paces_words` and `next_word_ms` show the need).
- **The line said when a player leaves** should be the game's to word: Return to Castle Wolfenstein's
  has marks round the part that is translated.

**Built (2026-12-23).**

- *A recording's packs.* The window already followed a recording's program (`demo_folder`, M77ba);
  `-demovideo` now does too, before it opens a sound or a picture (`demo_program`,
  `client/demos/timedemo.hpp`; `tests/shooters_edge_demo_kept_test.cpp`). The `.dm_60` recording of
  mp_beach becomes a video with only the retail packs in place.
- *Foreseen steps.* An answer whose player clock has not moved is no miss
  (`RunAhead::weighed_time`; `tests/gen3_run_ahead_test.cpp`).
- *A level's data.* A game state that has to be sent again to a near client goes a piece every 50 ms
  (`kPieceGapMs`). A line that keeps its packets' order still gets one a pass, so nobody else waits
  longer (`tests/gen3_client_end_test.cpp`: 40 ms of jitter, eight seeds, all in within 6 s).
- *Typed words.* `ServerConfig::words` (`WordPace`: the wait, the words that never wait, and whether
  those start the wait for the next). The default is the wait of a second for every word.
- *The leaving line.* `ServerEnd::leave_line`. The default is `<name>^7 <reason>`.

Left as it was, for whoever tunes bad lines: the two seconds after which a silent client is sent the
game state again run from its first piece, also to a paced client whose pieces are still going out.
Run from the last piece, `se-q3-net`'s `bad` network sent 6 game states in place of 9 and ran 89.7 %
of the moves in place of 82.0 %. It changes Quake III Arena, so it is not in here.

Next: Return to Castle Wolfenstein's module hands in its words and its line, in
place of the pacing it keeps itself. Then M77dw.
