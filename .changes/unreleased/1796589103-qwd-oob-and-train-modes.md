---
type: Fixed
title: Client recordings that open on a short out-of-band packet play, and bots train tells 1on1, 2on2, 4on4 and ffa apart
---

Client recordings whose first record is a short out-of-band packet (the server's 5-byte replies before the connection, written by some clients) were refused as damaged; they now play, convert and train like any other. `secli bots train --modes` takes `1on1`, `2on2`, `4on4` (any team size) and `ffa` beside `duel` and `team`, and a recording's mode is now told from the players named in its first minute rather than one frame. Each recording read prints a line as it goes, and the trainer prints each rows file it loads and its progress through each epoch; it holds the rows as half floats, half the memory it took.
