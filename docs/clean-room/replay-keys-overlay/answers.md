# replay-keys-overlay: answers

## 1
It reads the replay file's commands track: the layout (which bit names which button, and how the
view is written) and every timed command (a time in milliseconds; the player's slot; the buttons
pressed, one bit each; the move as forward, right and up; the weapon selected; the view angles;
the raw pointer counts, x and y, zero when not recorded). The commands are put in time order with
a stable sort (equal times keep their order). Two facts are then noted over the whole list: whether
any command moves down (up below zero: a game whose players crouch, so a crouch key is shown), and
the union of every command's buttons (only buttons someone pressed at some point get a key). A file
that is not a replay file, or whose track is missing or empty, gives nothing. (read)

## 2
The game may give a second source: a reader that pulls its own client recording's commands into the
same layout and list (each recorded frame's commands at that frame's time). When the file is a
replay file without a track, the game may first unpack the packed recording inside it and read
that. Either way the same sort and the same two facts follow. When nothing yields commands the
overlay is not shown and the caller gets a sentence for the player; the game supplies the
sentence (one says the server had input recording off or the recording is too old; one says only a
player's own recording or a server's with input recording on carries keys). The window says it
once. (read)

## 3
The time is rounded to whole milliseconds. Every command after it is ignored. Walking back from the
last command at or before it, only the asked player's commands count. The first one met is the
shown command: its buttons, move and selected weapon are what the keys show. The walk keeps
collecting that player's commands while each is no more than the trail length (half a second by
default, a parameter) older than the shown one, then stops. They are then put oldest first. No
command for that player at or before the time means nothing is lit and there is no path. (read)

## 4
If any collected command has a non-zero raw pointer count, the path is in raw counts: it starts at
(0, 0) and each command adds its counts (x right, y down), one point a command, the first included.
Otherwise the path is in view degrees: it starts at (0, 0) and, from the second command on, each
point moves by the change of the view between that command and the one before, taken the short way
round (the difference wrapped into -180..180 by subtracting 360 times its rounded quotient): a yaw
change to the left moves the point left (x minus the yaw change) and a pitch change downward moves it
down (y plus the pitch change). The first command adds no point here. (read)

## 5
A key is `size` pixels tall; the gap between keys is 0.12 size and a step is size plus the gap.
With the overlay's top-left at (x, y): the forward key labelled W at (x + step, y); A at
(x, y + step); S at (x + step, y + step); D at (x + 2 step, y + step), all size by size. W lights when
the forward move is above zero, S when below; D when the right move is above zero, A when below.
The next row, at y + 2 step, holds two wide keys, each 1.5 size plus half a gap wide: JUMP at x,
lit when the button the layout names "jump" is pressed or the up move is above zero; FIRE right of
it after one gap, lit when the button named "attack" is pressed. A button is found by its name in
the layout, so one drawing serves every game. The row after that starts one step lower. (read)

## 6
Every other bit from 0 to 31 that has a name in the layout, is not "attack" or "jump", and is in the
union of pressed buttons (answer 1) gets a key, in bit order; then a DUCK key when some command
moved down, lit while the shown move is below zero. The label is the name in capitals. A key's
width is the larger of size and the label's width at 0.55 size plus 0.4 size. They run left to
right from x with a gap between; a key that would end past x + 6 step, unless it is the first on its
row, starts a new row one step down at x. When there was at least one such key, the rows advance
one step past the last. (read)

## 7
The box sits right of the keys: left at x + 3 step + gap, top at y, 2 step + size wide and tall, a
plate filled in the style's plate colour with corners rounded 0.18 size. With two or more points,
the extent is the largest absolute x or y of any point, but at least 40 for raw counts or 8 for
degrees (so a small move stays small); the scale is (half the box width minus 0.3 size) over the
extent; every point is placed relative to the newest point, which sits at the box's centre, and the
points are joined as one line, max(1.5, 0.08 size) wide, in the caption colour. A small square
(0.2 size on a side, rounded 0.1 size, accent colour) marks the centre always. A label at 0.4 size,
centred, its baseline 0.4 label above the box's bottom, in the caption colour, reads MOUSE for raw
counts and VIEW otherwise. (read)

## 8
A key is a rounded box (corners 0.18 size): lit, filled in the style's ink colour with its label in
the shadow colour; unlit, filled in the plate colour with its label in the caption colour. The label
uses the caption face at 0.55 size, centred across, its baseline at the key's top plus half of
(the key's height plus the face's ascent at that size). (read)

## 9
The height drawn, in pixels: the larger of the rows' bottom and the box's bottom, minus y. (read)
