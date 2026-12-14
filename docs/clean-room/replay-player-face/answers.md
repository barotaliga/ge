# replay-player-face: answers

## 1
Settings: the speed (1), the skip forward (15 s) and back (5 s), when the bar shows (0 hidden, 1 for
a while after the pointer moves or a key, 2 always; default 1), the tracked player's slot (-1 the
lowest slot playing), the smoothing between frames (0 none, 1 straight, 2 with the speed carried
across; default 2), whether a jump leaves the messages it passes over unshown (1, default), and how
often the playing recording is stored for seeking back (every 10 s; 0 none). State: paused or not.
Asks, cleared once the step uses them: a time to seek to (-1 none), seconds to skip either way (0
none), a count of highlights to jump on (positive) or back (negative), the end (two seconds before
it), and a share of the length to seek to (0..1, -1 none) or to skip by (either way). (read)

## 2
The words keep the names players type today: demo_speed, demo_track, demo_pause, demo_seek,
demo_jump, demo_jump_end, demo_skip, demo_next, demo_prev, demo_highlights; the settings
demo_skip_forward, demo_skip_back, demo_bar, demo_jump_skip_messages, demo_snapshots.
speed <x>: clamp to 0..20, then print the speed (0 holds it still). track <slot>: set the slot, tell
the game, print it (noting when negative that it means the lowest slot playing). pause [0|1]: with
a number, 1 pauses and 0 plays; with none it toggles; it prints the new state unless a number left
it as it was. seek <time>: a time in seconds or minutes and seconds (answer 3) into the seek ask;
when unreadable it prints how to write one. jump [+|-]<time>: at most one colon; a sign makes it a
skip on or back by that time, else a seek; otherwise it prints its usage. A game may route its own
spelling of the jump word to its own reader, which can also ask a share of the length (absolute,
capped at 100 percent, or on or back). jump-to-end: asks the end. skip <s>: adds to the skip ask
(any number, negative back); with no number it prints its usage. next and prev: add one to or take
one from the highlight ask. highlights [all]: prints the game's list (answer 10). Settings, all
numbers: skip forward and skip back (0..3600 s), the bar (0..2), unshown messages (on or off,
saved), the storing interval (0..3600 s, saved). (read)

## 3
Parts are split at colons; there may be one, two or three. Each part must be a whole non-empty
decimal number with nothing left over, not negative (a fraction is allowed). The total starts at
zero and, part by part, becomes total times 60 plus the part, so "83", "1:23" and "1:02:03" read as
83, 83 and 3723 seconds. Anything else, empty text or more than three parts reads as "not a time".
(read)

## 4
The keys, by their platform numbers (USB HID usage): Space or K toggles pause; Right or L adds the
skip forward to the skip ask, Left or J takes the skip back from it; Up steps the speed up, Down
steps it down (answer 5); Page Down or N asks one highlight on, Page Up or P one back; Home asks a
seek to 0; End asks a seek to one second before the end (never below 0). Each key acts on the frame
it went down. Any of them pressed keeps the bar showing for three seconds more. While the face runs
the pointer is free, so the bar can be pointed at. (read)

## 5
The steps are 0.25, 0.5, 1, 2, 4 and 8. Up picks the first step greater than the current speed plus
a billionth, or the top step when none is. Down picks the last step smaller than the current speed
minus a billionth, or the bottom step when none is. A speed typed by hand (any value 0..20) steps
from where it is to the nearest step that way. (read)

## 6
The pointer's position moving at all (any change from last frame) keeps the bar showing for three
seconds from now, on the app's clock. The bar is on when its setting is 2, or when it is 1 and
either now is within that window or the recording is paused. While the bar is on, or a drag is
under way, the engine's play bar pointer handling runs on the bar's layout (raised above the HUD
by the game's inset): a press on the button toggles pause; the end of a drag asks a seek to where
the drag landed. While the bar is off and nothing is being dragged, only the button's state is
remembered, so a press held from before does not count as new when the bar appears. A game may
override when the bar shows with its own setting (one shows it always or never, with the share
played and optionally the clock). (read)

## 7
The length is the larger of the scan's length and the time played so far. Order: a share ask (seek
to the share times the length, clamped 0..1) and a share skip (adds its share times the length to
the skip ask) are taken only when the scan's length is known; otherwise the player is told a share
cannot be used. Both are then cleared. The end ask next (answer 8). A skip ask becomes a seek from
the pending seek if any, else from where the playhead stands, never below 0. Then the highlight
ask, one highlight at a time: from the pending seek or the playhead, the next highlight whose
window starts later (or earlier, going back) beyond a small slop, the nearest such; found, the seek
becomes that window's start and the console says its time and words; not found, the console says
there is none after or before, and the rest of the ask is dropped. Finally, a pending seek is
clamped to 0..max(0, length - 0.5), cleared, keeps the bar showing three seconds, marks that a jump
happened (the window clears its notify lines), tells the game whether to print what it passes over
(the setting), and the game seeks; if the recording is then at an intermission and the asked time
was more than half a second past where the seek stopped, playback pauses there. With no seek, the
game plays the step for the wall time at the speed (zero while paused). (read)

## 8
Asked for the end: the target is the length rounded up minus 2 seconds. If that is less than 2
seconds ahead of the playhead (10 seconds when the match is already at its intermission), the
player is told the recording is too close to its end and nothing happens; otherwise it becomes the
seek, and the game is told to stop the seek at an intermission met on the way unless one is already
showing. When playback reaches the end and the hold-at-end setting is on, it pauses on the last
frame instead of ending (keeping the bar showing three seconds if it was playing) and goes on as a
normal frame. (read)

## 9
The bar's view: the length, the position (the time played), playing or paused, the speed, the
highlight markers (each with its time, window, colour by kind and words), the pointer's place, the
drag's landing while dragging (else none), and a title: for a one-player recording the map; for
others the watched player's name, a separator dot with two spaces each side, then the map; then the
same separator and the number of highlights with "highlight" or "highlights". The clock (a setting:
0 none, 1 time since the recording began, 2 the recording's own clock) prints whole seconds as two
digits each of hours, minutes and seconds joined by colons, the hours wrapping past 99, negative
times as zero. It is placed in cells (a cell 1.3 times the caption size) from the safe area's left
(or, negative, from its right, right-aligned) and from its top (or, negative, up from the HUD's
top), drawn in the caption face with a shadow at half the style's drop. (read)

## 10
One line a highlight in list order: for the tracked player's list, a number from 1 (as the video
export's highlight option counts them), two spaces, then the time as the play bar writes it, two
spaces, the subject's name, two spaces, the words; for everyone's list the same without the number.
An empty list prints one line saying none were found. (read)
