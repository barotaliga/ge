# replay-export-clock: answers

## 1
The output file (its kind by its ending: .mp4, .webm, .mkv, or .gif) or, with no file, a buffer in
memory; an optional container override; the picture size (default 1280 by 720); frames a second
(default 30); the video codec (automatic by default; empty means uncompressed in Matroska) and a
quality number for AV1 (default 30); the most seconds (0 the whole recording); a clip start on the
timeline (default 0) or a highlight number (from 1; it overrides the start and length); GIF output
(also chosen by the file ending) and the GIF's width (default 480); sound on or off; drawing between
frames on or off and the curve on or off (both on by default). Checked first: width and height above
zero and even, frames a second above zero; the run refuses otherwise, naming the size and rate asked
(the rate printed in the shortest general form). A GIF needs a width of 16 or more; the run refuses
otherwise, naming the width asked. (read)

## 2
The timeline starts at 0 and only grows. Each recorded frame read moves it by that frame's own time
minus the last frame's own time, clamped to 0..0.25 s; the first frame of each level (whose own
clock starts over) moves it by 0. So a level change or a long stall in the recording becomes at most
a quarter second of video. The step reads one frame: an error stops the run; the end marks the
recording as ended; a new level counts a level and lets the game load it. Each frame read is
counted. (read)

## 3
Picture k (from 0) is at the clip's start plus k over the rate. With a length above 0, the run stops
at the first picture at or after start plus length. Before each picture, recorded frames are read
while the recording has not ended and the timeline is below the picture's time (a game's camera
choice, such as following the hottest player, is applied before each read). When the recording has
ended, the run stops without drawing that picture. (read)

## 4
The timeline stands at or past the picture's time after the reads, by (timeline minus picture time).
With drawing between frames on, the picture is the state drawn between the last two frames at the
last frame's own time minus that lead (so in a level, the recording's own clock runs behind the
newest frame by the same amount); with it off, the last frame as read. Other clocks the game's
drawing needs (its view's own times) take the same lead off. Each picture is given a frame number k
and a step of one over the rate. (read)

## 5
By default the clip starts at the given start (never below 0) for the given length (0 to the end).
With a highlight number: until the highlight is known nothing is heard (the start is taken as
infinitely far); one recorded frame is read; then the recording is scanned for the tracked player's
highlights (everyone's in a one-player recording); a number past the list's size refuses the run,
saying how many highlights there are and for whom; else the clip starts at that highlight's window
start and lasts to its window end, and its words go in the report. The report keeps the clip's start
and, at the end, start plus the seconds drawn. Effects that went off before the clip's start are not
thrown at its first picture. (read)

## 6
Sound is rendered only for a video (not a GIF) with sound on. For every frame read, the game first
updates the level's lasting sounds; then, once the timeline is at or past the clip's start, the
export is told to render sound up to the sample round((timeline minus clip start) times the audio
rate), then the frame's sounds are started (with the listener and the frame's step in seconds) and
its voices played. So a sound plays on the sample its frame's time falls on, within one frame of the
picture that shows it, whatever the machine's speed; frames before the clip start nothing. The
game's sounds play at a volume under the voices (by default 0.5 and 1.5). The synth renders on one
thread. (read)

## 7
For a GIF no video export is opened and there is no sound: each picture is shrunk to the GIF's width
(height in proportion) and kept; at the end, an empty list refuses the run (saying the clip's start
has no pictures and how long the recording is, and to pick a start inside it); else the frames are
encoded as one animated GIF with a delay a frame of max(2, round(100 over the rate)) hundredths of a
second, and written to the file, or to the memory buffer when there is no file. The report says the
container and codec are both "gif". (read)

## 8
The report: where the recording was found and its kind; pictures, seconds (pictures over the rate),
levels, recorded frames read; sounds started, sounds no pack had, lasting loops; voice messages,
voice frames, concealed voice frames and a bit per slot heard; the file's bytes; the container and
codec the export used; the clip's start and end and its highlight's words. A caller may get each
picture as it goes in (its index, its time on the timeline, the picture) and the drawn-between state
before each picture. Any step, load, draw or write error stops the run with its reason; a video
export that cannot open or close refuses too; with no file and a buffer given, the buffer receives
the video's bytes. (read)
