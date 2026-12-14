# replay-between-frames: answers

## 1
Five frames' moving parts are held: the one before the older, the older ("from"), the newer ("to"),
and, when the game has read one ahead from a copy of its reader, the one after ("next"). Each holds
its time, the level count, the watched player, whether the match is at its intermission, a bit a
player whose view the server set in it, the eye, the view angles, the watched player's velocity
(and whether read), the field of view, a game's view toggle, the things and the players, each
player's velocity (a bit a player read), each player's own clock (answer 8) and the game's extra
scene. A new frame shifts them: before takes the old from, from the old to, the new one is to; the
frame read ahead is forgotten. From and to may be drawn between only when the new frame is not a cut
(a seek), the recording has read more than one frame, both are on the same level, and to's time is
after from's. Whether before and from may be drawn between is what that test said one frame
earlier. The frame read ahead may be drawn towards when the level is loaded, it is on to's level,
and it is after to by more than zero and at most a quarter second. A frame's time is the game's
playback clock when given, else the recording's own. Reading never writes the game's own state: the
picture is a copy of the newest frame with its moving parts replaced. (read)

## 2
1 (the newer frame as read) when the two may not be drawn between, or they are not more than zero
and at most a quarter second apart; else (time minus from's time) over the span, clamped to 0..1.
(read)

## 3
Take the difference b minus a; take whole turns off it (subtract 360 while it is 360 or more, add
360 while it is -360 or less); then if it is 180 or more subtract 360, else if it is -180 or less add
360. The result is a plus the fraction times that difference. So two angles exactly half a turn
apart go the other way round from a's side. The turn from a to b is that difference at fraction 1.
Angles are drawn per axis this way. (read)

## 4
A player is drawn between when he is in both frames, has moved no more than 150 units (compared as
squared distances), is not a corpse in the older and alive in the newer (a respawn), and is not
gibbed in the newer unless he was already a corpse or gibbed in the older. Otherwise he is drawn as
the newer frame has him. His place is drawn between; his angles too, unless the server set his view
in the newer frame (then the newer angles stand). Everything else about him is the newer frame's.
(read)

## 5
Any other thing is drawn between when it is in both frames, has the same model, and has moved no
more than 200 units. Place and angles are drawn between; everything else is the newer frame's.
(read)

## 6
A straight line between frames changes speed at every frame. With the curve setting on and the two
frames at least 0.02 s apart, the move runs on a cubic through the two places whose pace at each
end matches the frames either side. The frame before is used when before and from may be drawn
between and they are more than zero and at most a quarter second apart; then the span ratio "before"
is this span over the earlier span. The frame after is used when it may be drawn towards; its ratio
"after" is the later span over this span. Each ratio is 1 when unused. For each player or thing,
the frame before is dropped when the same rule (answer 4 or 5) would not draw between it and from,
and the frame after when the rule would not draw between to and it; with neither left, it is the
straight line. Per number (each axis of place; each angle, with moves measured as turns the short
way): came = from minus before; move = to minus from; goes = next minus to.
The knot at a frame from "came", "goes" and a ratio k: p = came times k; if p times goes is zero or
less (a stop, a start, a turn back) the pace is 0; else the mean (k times p plus goes) over (k + 1),
its size held to at most 3 times the smaller of |p| and |goes|, with goes's sign.
Leaving pace = the knot of (came, move, ratio before) when there is a frame before, else move.
Arriving pace = the knot of (move, goes, ratio after) divided by ratio after when there is a frame
after, else move. The value at fraction f is the older value plus leave times (f^3 - 2f^2 + f) plus
move times (3f^2 - 2f^3) plus arrive times (f^3 - f^2). Single-precision floats throughout. (read)

## 7
A client's own recording stamps each frame on a coarse clock, so frames read unevenly apart. The
steady clock holds a time (none yet at first), the last stamp, and a pace (unknown at first).
Given a new stamp: remember it; for the first frame, or a stamp not after the last (a seek back),
the time is the stamp. Else, if the pace is unknown it becomes the stamp's gap, at most 0.05 s. The
due time is the time plus the pace; the error is the stamp minus the due time; an error beyond 0.05
s either way (a stall, a jump) makes the time the stamp. Else the pace grows by 0.02 times the error
(never below 0.001 s) and the time becomes the due time plus 0.1 times the error, but at least a
millionth of a second after the last time. Peeking (the frame read ahead) works on a copy, leaving
the clock where it stands. (read)

## 8
Where the recording keeps each player's velocity (a client's recording), a player's place has its
own time: he moved for as many of his own commands as reached the server, not for the frame's span.
At each new frame (when it may be drawn between, curve on) and for the frame read ahead: span = the
two frames' time difference; nothing (all zero) unless it is more than zero and at most a quarter
second. Per player with velocity read in both frames and drawn between by answer 4: vx, vy = the
mean of the two frames' velocities, level only; if their squared speed is at least 50 squared,
moved = (dx times vx plus dy times vy) over the squared speed, clamped to 0..3 span, with dx, dy the
level move; lead = the older frame's own clock plus (moved minus span); else lead = the older
frame's own clock. The newer frame's own clock is lead times 0.85, held to -0.016..0.016 s.
Drawing: with the curve on and his velocity read in from and to and drawn between them, his own
time at a frame is the frame's time plus his own clock. If the picture's time is before from's own
time and before/from may be drawn between and he moved between before and from (both read, the
rule passes, span above zero and at most a quarter second), the pair is before and from; if after
to's own time and the frame ahead may be drawn towards and he moved between to and next likewise,
the pair is to and next; in both cases with no frames round them. Otherwise from and to with the
frames round them as in answer 6. The fraction is (time minus the first's own time) over the own
times' span, clamped 0..1 (1 when the span is not above zero). His place, and his angles unless his
view was set, come from that. Without an own clock he is drawn by answers 4 and 6. (read)

## 9
A thing other than a player (in a one-player recording the players are things 1 to the player
count, so things start after them; elsewhere from 1) that stood still through the frame before and
then moves is drawn over the time since its last move, not across one short frame span (a walking
monster stepping ten times a second in a recording of 72 frames a second). This needs the stride
setting on and the two frames drawable between. At each new frame, per thing: if strides are off,
the frames are not drawable between, it is a player slot, it is missing from either frame, its model
changed, or it moved more than 200 units, its stride is cleared and its last move time is the new
frame's time. Else, if it did not move (same place and all three angles), nothing changes. If it
moved and its last move was before the older frame's time: its stride starts at the older frame's
time from where it was drawn at that time (by its stride then, if any, else its older place), its
length becomes the gap since the last move when that gap is 0.02..0.15 s, else it keeps the last
length (0.1 s at first); it is stepping. If it moved more recently, it is not stepping. Either way
its last move time becomes the new frame's time. Drawing: g = (time minus the stride's start) over
its length; at g of 1 or more it is not drawn by the stride; else place and angles go from the
stride's start values toward the newer frame's by max(g, 0), straight. A stride is drawn even when
the two frames are not drawn between by fraction (answer 2 gives 1), as long as they are drawable
between. A thing on its stride skips answer 5. (read)

## 10
Nothing of the view is drawn between at the intermission (in the frame or the older one), when the
watched player changed, or when the game's view toggle flipped (that also keeps the newer field of
view). Otherwise the field of view is drawn straight when both are above zero. The eye: in a
one-player recording it is the watched thing's drawn place plus the view height, and counts as moved
when that thing passes answer 5; in others it is the watched player's drawn place plus the view
height, moved when he passes answer 4; when no listed player is the view (a game whose extra scene
holds the figures), the eye itself is drawn on the curve when the two eyes are no more than 150
apart, and counts as moved. The view's own curve uses the frame before (or after) only if neither is
at the intermission, the watched player and the toggle are the same, the server did not set the
watched player's view in the later of the two, and the eyes are within 150. When moved and the
server did not set the watched player's view in the newer frame, the angles go on that curve. When
moved and both frames read the velocity, the velocity is drawn straight (the bob and roll ride it).
(read)

## 11
Each picture records the fraction and counts the players and things drawn at the newer frame by a
rule (not drawn between). The game's extra scene: when the fraction is below 1 and both frames have
one, the game's hook draws it between them by the fraction, given the frames round them (when the
curve uses them) and the span ratios, into a scene kept and reused; when the fraction is 1, the two
are drawable between, the picture's time is past the newer frame, and the game has a hook for that,
the hook carries the newer scene on by the time past it. Animation frames, fixed things, stats, the
HUD, sounds and effects are not drawn between. (read)
