# Recordings, TV and replays of the games: what cost a round, by subject

Folded from the skill's lessons on 2026-12-27.

## Writing a match

- **What a game hands out a frame is asked ONCE a frame** and kept on the `Server` (`tv_frame_bytes`, the
  commands): `--record`, the TV and a match's file run side by side. The list is started over by the
  frame's owner, never its reader.
- A recording begun on a running server keys off this frame; a match's begins the frame AFTER the turn
  (`MatchRecorder::due`).
- Keep commands where each runner has RUN them (`sv.ran`), not where the packet arrived; Quake III Arena's
  dedicated server skips the runner (`arrived`).
- A game whose wire is per client writes a view for every slot from the rules' rows; keyframe and
  frame are the same bytes, and zstd packs the repeats.
- A block's deltas start over at the block, on both sides: test the last block alone, fresh.
- **A new track or field**: a reader names the tracks it takes and passes by the rest; a full mask grows by a
  section after the chunk, present only when used, carried over in run order.

## Converting

- An eye of a server's file holds more entities than the player was sent: compare his state bit for bit
  and ask that each entity he was sent is there.
- A keyframe is the match BEFORE the block's first frame. Strings travel in the state, not as lines.
  A comparison of strings starts with as many empty ones as the match has.
- Prove a written recording in the ORIGINAL (`agentshot.py --demo`): same frame count, same picture.

## Watching

- Three faults hide behind "drawn between frames": an eye with no player entry, a clock that starts hours
  on, a straight line that changes speed at each frame. Run `se-demo-smooth` on one real file of each format
  and count players, things, shots and the view's turn apart; judge a curve by its largest change.
- A recording's stamps are not the players' times: follow the clock slowly, and take each player's own
  time from the way he really moved.
- Replaying commands: run them until the next one's player stands at the time the frame has him
  (`command_time`), never by the chunk's time. A hit's push must be told apart.
- A series' next recording clears the snapshots (they lend the bytes) and sets `levels` to 0; the series
  itself is a shared pointer.
- The keys over a demo (`demo_commands`) are never read from inside `open_demo`.
- `end` is said on EVERY frame after the last: latch what it opens. Check an overlay's key against the
  demo player's own table.
- Automatic replays: after changing a rule or a weight, count them over a whole real match
  (`labs se-replays --film= --seconds=1800`).

## TV

- A live spectator lags the delay plus one block (3 s for a 2 s delay), and joins at the newest keyframe
  already out. Give the net node every link and let the TV node refuse with a reason.
- A broadcast of files is a clock: say which entry and how far in; a viewer plays the file as any demo. Live
  has two slacks, the shorter at an entry's end. Wait for every answer before choosing what to open.
- A window started with a game asked for joins the broadcast only once that game is open.
- A remote archive is read by its directory: ask ranges, cap the answer, take the piece from the offset
  it came at. A long list is sent as a count and a key.
- `games/shooters_edge/web/viewer.cpp` is compiled by the `web` preset only.
