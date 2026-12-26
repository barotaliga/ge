# work-beside-a-game: answers

"Read" is read in the reference or in its own notes of measurements, "measured" was run for this round,
"derived" follows from what was read but nobody has shown it running, "open" has no answer there.
Times are an optimised build in the 4-core container unless said otherwise.

## 1

- The caller hands in how many pieces there are, the work to do for piece number i, and, if it likes, the
  most threads to use. (read)
- A piece is one index. There is no range: a user whose items are too small groups them himself. Groupings in
  use: 32 areas of a map, 64 bands of a table, 2 MiB of a texture fill, bands of rows. (read)
- Pieces are handed out in the order of the list, the next one to whichever thread is free. So a user puts
  the longest first, and none is begun last. (read)
- Every piece runs exactly once. Nothing is promised about which thread runs it or in which order they end.
  (read)

## 2

- The caller's thread takes pieces like the others and returns when all are done. (read)
- The others are started for the one call and ended before it returns. None is kept. (read)
- The start is put at "some tens of microseconds", with the advice to use it only for pieces of a
  millisecond or more. (read)
- Starting and joining three empty threads on an idle 4-core container: 60 microseconds in the middle case,
  77 at the 95th percentile. With every core already busy: about 4 ms, 8 at the 95th, since a new thread
  waits for its turn. (measured)
- Never more than 16 threads, never more than the machine has, never more than there are pieces. (read)

## 3

- The shared pool serves one call at a time. A second call made meanwhile runs on its caller alone. (read)
- That happened: a map's textures, its rebaked light and its models are read at the same moment, and the
  building of far land held the pool through a whole load. Whoever came second lost all his threads. (read)
- The pool also stops at 8 threads. (read)
- The other way round it would hurt more: work of ten seconds would hold the pool that the game's own short
  jobs need in every frame. (derived)

## 4

- No pieces: nothing happens and no thread starts. One piece, or one thread asked for: all on the caller, no
  thread starts. A machine that will not say how many threads it has counts as one. (read)
- Asked from inside a piece, it works: the inner call starts threads of its own. A test does 4 pieces of 5.
  The counts multiply, and nothing holds the sum down. (read)
- A thread that cannot be started: not provided for. The system's error reaches the caller, but only after
  the threads already started have worked through the list. (derived)
- A piece must not fail by throwing; this is stated as a rule and not checked. If one does on another thread,
  the caller gets it after his own pieces; the rest of the list is still worked through. Pieces that can fail
  write their outcome in a place of their own, and the caller looks through them afterwards. (derived)

## 5

- No two pieces write the same thing. Each has its own place for its result, laid out before the start.
  (read)
- Whatever depends on order is done after the loop by the caller, in the order of the list: parts of a tree
  joined, tallies summed, links numbered. (read)
- What pieces share is only read. Scratch memory is a piece's own or a thread's own. (read)
- How the work is cut into pieces never depends on the number of threads. (read)
- Tests hold it: the same map built with 1 and with 8 threads, and watched and unwatched, gives the same
  bytes. (read)

## 6

- No. The priority is the ordinary one and no piece pauses for the game. The only manner of giving way is the
  smaller number of threads. (read)

## 7

- Half the threads the machine reports, rounded down, at least one: 2 gives 1, 4 gives 2, 8 gives 4, 16 gives
  8; a machine that will not say gives 1. The loop's own limit of 16 comes on top, so 64 gives 16. (read)
- The number includes the thread that starts the work. (read)
- When someone waits for the work (a load, a tool) all threads are taken, at most 16. The user chooses: the
  bot map's build takes half when it is given a watcher and all when it is not. One table made during a load
  always takes half, since a game may be on the same machine. (read)
- The number is of threads, not of cores: on a machine with two threads a core, half the threads can fill
  every core. (derived)

## 8

- Open. No measurement of a game's frame rate with and without the work beside it was found. Half is a
  judgment. Measure it before it is written down as a rule.

## 9

- The watcher tells the work one thing: stop. It may be said from any thread, once or often, and cannot be
  taken back. (read)
- The work tells the watcher one thing: the share done, 0 to 1. It may be read from any thread at any time.
  No stage name, no time left. (read)
- One watcher serves one build. Both values can be read and written without a lock. (read)
- Inside the work it is one question, asked with the share done and answered with go on or stop. A work that
  nobody watches never asks. (read)
- How often: serial loops at every 32nd round, the loop over ways after every group of 32 areas, the joining
  of clusters every round. See 12 for the thread. (read)

## 10

- Each stage has a fixed part of the whole and turns its own 0 to 1 into that part. A stage inside a stage
  does the same again, to any depth. (read)
- The weights are constants, set by whoever wrote the build from where the time went on one large map. They
  are not measured on the player's machine or changed by the map. (read)
- The bot map's: the space 0 to 0.62, the areas 0.62 to 0.78, the ways 0.78 to 1. Inside the space, the tree
  takes the first three quarters, the portals nearly all the rest. (read)
- A tree has no known number of steps: a node's part is divided between its two children by how many pieces
  of the map each holds. (read)
- It never goes back because the work writes the larger of the old and the new value, and never above 1. A
  loop that is gone round again may report less than before; the watcher does not see it. (read)
- The value 1 is written at the very end only. (read)

## 11

- The promise is "within a moment". No time was measured: open as a number. (read)
- What is held by tests instead: stopped at each of its questions in turn, the work answers at once and never
  asks again. (read)
- Left behind: nothing. No half result, no file, and every thread has ended before the call returns. (read)
- A stopped result is empty and carries a fixed reason saying that it was given up; a failure carries its own
  reason. The caller compares the reason. (read)
- A stop that comes after the last question is looked for once more before the result is kept, so whoever
  said stop never finds a result. (read)

## 12

- The fault itself is written down nowhere that was read: open.
- What the rule protects: the one who answers need not be safe to call from several threads at once, and the
  shares arrive in the order of one thread. (derived)
- The other threads learn of it from a flag that the caller's thread sets. They look at it before each piece,
  and inside a tree before each node. (read)
- The weakness: once the caller's thread finds no more pieces it only waits, and asks no more. A stop is then
  not seen until the last pieces of the others are done. With few and long pieces that is the length of the
  longest one. (derived)

## 13

- A long loop inside a piece reads the stop flag, not the watcher: at each node of a tree, at each area.
  (read)
- In serial stages, every 32nd round is the usual step. (read)
- The cost of asking was not measured apart: open. The bytes are the same watched and unwatched. (read)
- Reading a flag that nobody writes costs next to nothing; the question with the share is the dearer part,
  since it goes through all the nested stages. (derived)

## 14

| Work | Its time | Beside a game | What it alone needs |
| --- | --- | --- | --- |
| A game's bot map built from the map | 5.7 to 24.1 s over eight large multiplayer maps; one of 11.9 s spends 5.7 on the tree, 1.9 on portals and checks, 1.6 on areas, 2.8 on ways; 384 to 969 MB | Not measured | The watcher, stages, a stop, a deep tree cut over threads |
| A map compiled from its brushes | The same tree | Runs in a tool; all threads | No watcher |
| Which places hear each other, a table a map | 82.9 to 38.4 ms on one map, 62.9 to 12.4 ms on another; 15 s before on one very large map | Always half the threads | Neither watcher nor stop; short bands |
| A map's textures read | 112 to 55 ms | Part of a load, all threads | Largest first |
| A rebaked light smoothed | 122 to about 44 ms | As above | Bands of rows |
| Models and their skins unpacked | 113 to 47 ms | As above | Runs while the scene is read by another thread |

- All of the table is read. The three reads run side by side, each with threads of its own; the whole read
  went from 274 to 157 ms. (read)
- Two parts of the bot map's build still run on one thread: the portals (0.7 to 2.6 s) and the joining of
  areas (0.8 to 3.3 s). (read)
- A build that is not optimised takes minutes. (read)
- One of the games may already pass a watcher in a part under a licence this reader may not open: open.

## 15

Two candidates, and a third to leave alone.

- **Rebaking a map's light: the second user.** 21 small maps take about 4 minutes on four cores, so some 11 s
  each. (read; the division is derived) It runs while the player is in the menu or in a game, started from
  the menu, on a thread of its own and not on the game's. (read)
  - Its inner loops go to the shared pool, up to 8 threads, for the whole of those minutes. So it takes every
    core of a 4 to 8 thread machine, and any bake the game itself starts meanwhile is left to its caller
    alone: the case of answer 3. (derived)
  - The bake can already be stopped between points of light, but this user does not hand it a stop. A
    cancel is seen only between maps, so it can take some 11 s. (read; the time is derived)
  - It has countable items with stages of unlike length (setting up, direct light, each bounce, the
    finish), so it tries out the share done, the stop and the half rule at once. It
    has no deep tree, so it is simpler than the first user, and different enough to show whether the piece
    is general. (derived)
- **The bots' navigation of a map.** About 0.7 s for the graph alone on a small duel map; "up to a minute"
  for a big one. (read) It runs in the bots' own program on a thread of its own; there is a stop, looked at
  at every node, and no share done. (read) It takes the shared pool of that program with up to 8 threads. When
  a player's game starts the bots on the same machine, that is every core. (derived) It would gain the half
  rule and a share to show; a good third user.
- **The other packs' stages** (textures, sounds) have a loop of their own over all threads but one, which
  stops at the first piece that fails. (read) That is a second rule for the same question, "all but one"
  against "half". Decide on one. (derived)

None of these runs on the game's own thread today. (read)

## 16

Known faults and gaps:

- A stop can wait for the longest piece still running (12).
- Nested calls add threads without a limit (4).
- Neither a thread that will not start nor a piece that throws is provided for (4).
- The half rule rests on no measurement (8), and the priority is left alone (6).
- Fixed weights suit the map they were taken from; on another, the share moves unevenly. (derived)

What this reader would do differently (all derived):

- Let the caller's thread go on asking while it waits, by a wait with a short time limit, a few times a
  second.
- Make "stopped" an outcome of its own beside done and failed, not a reason to compare.
- Give the loop the stop itself, so that no user has to look at a flag at the top of each piece.
- When a thread cannot be started, go on with those there are. The caller alone is enough to finish.
- Let the one who starts the work say "someone waits" or "beside a game", and keep the number in one place.
- Measure a lower priority against the half rule: on a machine of 2 threads, half still takes one of the
  two.
