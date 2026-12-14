# tv-growing-recording: answers

## 1
Everything is reset: the output so far, the count handed over, the bytes waiting, the clock's start
(none), the current block's start time, the block count, the byte count, the last time, and the
ended flag. Then the replay file's header is written into the output: the game's name (the game
supplies it), metadata "format" = "bytes", "bytes" = "0" (zero means live, size not known) and
"keyframe_seconds" = "0", followed by any metadata the caller passes, in that order; and one track:
number 2, kind messages, codec zstd, named "recording" (the same track number and name a finished
recording is packed on, so the same unpacking reads both). The broadcast object must not move once
begun, because the writer appends to its output. (read)

## 2
After the end nothing is taken. Otherwise the bytes are appended to this second's waiting bytes and
added to the total count. They are never parsed. (read)

## 3
The recording's clock is given in milliseconds by the caller. After the end it is ignored. The
first time given becomes the start; the last time is now minus the start. When the last time is at
least 1000 ms past the current block's start, the block is closed and the next block starts at the
last time. Closing a block: if nothing is waiting, nothing happens; else the waiting bytes are added
as one message on track 2 at the block's start time, the block is ended (marked as a keyframe only
when it is the very first block), the waiting bytes cleared and the block count raised. (read)

## 4
After the end nothing more happens. Otherwise the waiting bytes are closed as a last block (if any),
and the file is finished with closing metadata "duration_ms" = the last time and "recording_bytes" =
the total count, then any final metadata the caller passes; the broadcast is marked ended. (read)

## 5
A count of output bytes already handed over is kept. Asking for the fresh bytes returns the output
from that count to its end and moves the count to the end, so each byte goes to the node once, in
order, header first. (read)

## 6
The recording's messages are deltas against what came before them, so only the first block is a
keyframe and a viewer who joins late is sent the match from its start. (read)
