Status: open
Milestone: **The kit's side of playing with a game's own programs**: five small faults of the third generation's kit and the window over it, found by playing against the original programs
Exit: each fault below is fixed for every game on the kit and held by a test in `tests/gen3_*_test.cpp` or the window's own; Quake III Arena's interop lab reads the same as before
Labs: `se-q3-interop`, `se-rtcw-interop`
Priority: 50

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
