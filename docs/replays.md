# Replays, recording and broadcasting

What the engine does with a run AFTER it has been played (watching it again, cutting a clip of
it, turning it into a video with its sound) and WHILE it is played for someone else (a stream to
a video service, spectators watching live, a friend seeing it on their chat app). The roadmap
rows are M23a–M23h (`docs/goals.md`); what is still open there is the
platforms' hardware encoders, the video services and Fall Line's own half; the rest is built.

## The one idea: a run is its inputs

The simulation is deterministic to the bit (G1): the same setup and the same inputs give the same
run on every machine. So a replay is NOT a recording of pixels or of positions. It is the input
log (`engine/play/inputs.hpp`: the game, the seed, the options, then runs of held inputs), which
is a few bytes a second, plus the moments worth marking. Everything else follows from that:

| What | What it is on this engine | Row |
| --- | --- | --- |
| A replay | The input log played back through the game's own `step`: any camera, any speed, seekable | M23a, M23b |
| An instant replay ("the last 30 s") | The keyframes the live run already keeps plus the log's tail: no video buffer in memory | M23a, M23b |
| A clip | The log plus an in and an out mark; it is cut by marking, never by copying the run | M23b |
| A ghost | The racing tape (`genres/racing/tape.hpp`), the record book's run beside the player (M10) | M10 |
| A demo (Shooter's Edge) | The native demo IS the replay file; the classic formats are read and written by the game (M18h) | M18h |
| A video | The replay rendered to frames and its sound rendered offline, encoded and muxed | M23d |
| A live stream to a video service | The live frames and the live mix, encoded and sent over RTMP | M23e |
| Spectating | The input log streamed over `engine/net` with a delay; each viewer steps the run itself | M23f |

A replay therefore costs little to keep: a ten-minute run at 120 Hz is a few kilobytes of held
keys, or a megabyte or two of text for hands that move every step (§ What a file weighs). What it
costs is CPU time to watch: a seek is a step-for-step replay from the nearest copy of the run.

## Keyframes and the seek (M23a)

A game's `Run` (`engine/play/game.hpp`) may `clone` itself: a deep copy that steps on exactly as
the original would. A clone is a KEYFRAME. The keeper (`engine/replay/keep.hpp`) takes one every
`every` seconds of the run's clock and thins them with age, so the moments most asked for (the
crash a few seconds ago) are never more than a couple of seconds from a copy and a long run's
bill stays a few dozen copies:

- every keyframe of the last `near` seconds;
- then one in `mid_every` seconds back to `mid`;
- then one in `far_every` seconds back to `window` (0: the whole run);
- the run's first step always (it is the setup, reopened for free).

The kept steps are fixed multiples of their spacing, so a keyframe dropped is never wanted again
and the thinning is the same on every machine.

A SEEK is the nearest keyframe at or before the mark, cloned (the keyframe itself is never stepped,
so it can be sought again), then stepped forward off the log to the mark. Seeking ahead goes
forward from where the run stands when that is nearer than any keyframe. The stepping is paid
out in a budget of steps a frame (`Player::advance`), so a long way back holds the picture for a
few frames instead of stalling one. The contract a lab holds: a run sought to step `s` has the
same digest and the same state as the run played straight to `s`.

THE TRANSPORT (`engine/replay/transport.hpp`) is a video player's, because that is what every
player already knows: play and pause (the end pauses, it never leaves), four speeds (a quarter,
a half, one and two), back and forward five seconds, a frame at a time while paused, and a seek
anywhere on the scrubber. It is pure state over the run's step count: the app hands it the
frame's seconds and reads back the step the picture should show; the player gets there.

## The replay file and the instant replay (M23b)

THE FILE (`engine/replay/file.hpp`, `*.ge-replay`) is the input log with what a player keeps beside
it, as text: a `ge-replay 1` line, the game's behaviour version, when it was recorded (the app's
text: the engine reads no clock), a clip's `in` and `out` when it is one, a `mark <step> <kind>
<weight>` line for every moment the game filed (a flight, a crash, a pass, the finish; the kind is
the game's word, the weight what a director ranks by), then `inputs` and the log itself. A clip is
cut by marking: the whole log stays, so a clip can be widened again.

THE VERSION is the game's (`GameSpec::version`), raised by a change that moves what a log plays to.
A replay recorded by another version is refused (`plays_on`) with a diagnostic that names both,
because a change of behaviour changes every digest (G1) and the file would play a different run; a
game that wants old replays to keep playing pins the old behaviour as a trait, the way the
generator pins a map's version. The engine's own version is not in the file: what the engine does
to a run is held bit for bit by the goldens, and a game's version moves with any engine change
that moves its digests.

THE INDEX (`engine/replay/index.hpp`) is a directory's replay files as list rows: the game and its
version, the seed, the length, how many marks and of which kinds, the clip and the date. A file
that does not read is a problem line naming it, never a silently missing row. It is what a menu's
replay browser lists (the menus are M22's).

THE INSTANT REPLAY (`engine/replay/live.hpp`): the live run is a `Live`, a play session that
keeps keyframes as it goes and the marks the game files (back-dated where the game only knows a
moment later: a flight at its take-off). "Watch the last ten seconds" hands a player the log so far
and the live keeper itself, moved, not copied; the player starts from the keeper's copy of the run
as opened (no map built again) and seeks back from the copy nearest the mark, which the keeper's
dense near band puts within `every_s` of it. The live run is set aside untouched, and `resume`
takes the keeper back with any copies the replay took. A live run that steps on while a replay is
out takes no copies until the keeper is home: a later seek costs more steps, never a wrong frame.

WHAT A FILE WEIGHS: the log is run-length text, so it is as small as the hands are still. Held keys
run for many steps a line; an analogue stick moved every step is a line a step, about 20 bytes, so
the bot's hands on Fall Line write 95 to 150 KB a minute (the `replay-file` lab's
`bytes-per-minute`). That is still nothing beside a video, and the racing tape
(`genres/racing/tape.hpp`) is the packed form where size matters (a ghost kept per record, a
stream to spectators, M23f).

## The director (M23c)

A live camera cannot cut to the lens beside a kicker BEFORE the jump; a replay's can, because the
run has already happened. The game files moments as they happen, back-dated (a flight's mark is at
its take-off, known only at the landing), and the director (`engine/replay/director.hpp`) ranks and
spaces them into a CUT: the shots, each a stretch of the run round one mark, with its lens and its
time rate (slow motion is fewer steps a frame and nothing else).

THE GAME'S HALF is a `ShotRule` a kind of mark: how far before the mark the shot opens (a flight
opens on the run-in, before the lip), how long it holds after, its rate, what the kind's weight is
scaled by beside the others, and the lens (a name only the game's renderer reads). Fall Line's
(`games/fall_line/sim/moments.hpp`): a flight from 2.5 s before its take-off to 3 s after at half
speed through the long lens beside the kicker, worth its air time and its landing's load; a
wipeout at half speed through the impact lens, planted just past the fall; a shoulder with a rival (a brush under 2 m/s is not one) from
the front; a missed gate; the finish from above.

THE ENGINE'S HALF is the choice, a pure function of the marks, the rules and the policy: the best
mark first, each shot kept at least `spacing_s` of run from every other, the reel held to
`most_s` of run and `most_shots`; a mark inside a shot already cut is COVERED, one refused is
DROPPED, one of a kind with no rule is UNRULED, and all three are listed so a lab says why a moment
is missing. THE REEL CLOCK (`reel_at`) plays the shots one after another, each at its rate, and
says for the reel's seconds which shot is up and which run step it shows; between shots the player
seeks. A reel is played off the live run's own keyframes (the instant replay's player), so a cut
seeks from a copy the race already took: seed 38's 27 s reel holds 2 frames at one cut, where a
fresh player, stepping the race again from its start, held 42 (the `replay-cut` lab).

THE FILM CAMERA draws a cut (M26d, `games/fall_line/camera/film.hpp`, `docs/camera.md` §
Directors): each shot's lens is planted once, off the player's path, where it sees most of the
shot's stretch, and every pose after that is a pure function of the shot and the run step
(`film_pose`, fractional between steps), so a video export draws any frame without stepping the
camera from the start (the `camera-director` lab).

## Highlights and the play bar (M23i)

A recorded run is long and most of it is ordinary; a player wants the moments. A HIGHLIGHT is one
of them: a time, a kind, a weight, whose moment it is and a line saying what happened. The engine
(`engine/replay/highlights.hpp`) does what every game would otherwise write again; the game says
what a moment is.

THE GAME'S HALF is its events and its rules. The events are whatever its scan of a run reads off
it, in a struct of its own (Shooter's Edge's: each kill, with the killer, the victim, the weapon,
the distance, the rocket's flight, whether the victim was in the air or gibbed, his health and
armour before and how quickly he lost them, whether it was a telefrag). A rule
(`HighlightRule<Event>`) reads the whole list and adds a highlight for each moment it finds, so a
rule over several events (two kills from one rocket, three in ten seconds) is as easy as one over
one. A `HighlightKind` a kind gives its label, its colour on the bar, its window (how long before
the moment and after it a clip or a jump takes) and the scale its weight is scored by.

THE ENGINE'S HALF (`finish_highlights`): a highlight of a kind with no row is refused and counted;
each is scored and windowed inside the run, from before its story began (§ Action replays); a subject's alone are kept when asked (the tracked
player's); one subject's highlights within `merge_s` of each other are ONE moment ("air kill +
streak"), its kinds best first and its score their sum; the best `most` are kept; the list is in
time order. `next_highlight` is the jump key (the next window's opening, or the last before);
`highlight_marks` hands the list to the director as marks, so a highlight reel is a cut like any
other.

THE PLAY BAR (`engine/ui/play_bar.hpp`) is a video player's seek bar over any timeline: the track,
the played part, the playhead, a marker in its kind's colour for each highlight, the window of the
one under the pointer shaded, a tooltip with its line and time, play and pause, the clock, the
speed and a title. It keeps no state but the pointer's drag (a press on the track drags the
playhead, the release seeks; a press on the button toggles), reads no clock and is drawn into a
draw list, so the CPU raster pictures it in a test. It sizes itself by the target's height and sits
above a HUD that keeps the bottom of the screen.

Shooter's Edge's demos are the first user (`docs/shooters-edge.md` § Watching a demo): the demo is
scanned once when it starts (`client/demos/demo_scan.hpp`: 41,820 frames of a real 621 s match in about
a second), its rules (`client/demos/demo_highlights.hpp`) find multi kills, long rockets, air kills and
air gibs, annihilated stacks, telefrags and streaks, and the window's bar seeks, pauses, changes
speed, skips and jumps between them. A highlight is cut into a clip by the demo's video export
(`-demovideo <demo> <file> --highlight=N`, or `--from` and `--to` on the bar's clock): the frames
before its window are read and not drawn, and a `.gif` file is an animated GIF off
`engine/lab/gif.hpp`, which needs no encoder. The `se-highlights` lab pictures every player's bar,
the watched player's view at each of his moments, and his first highlight cut as a GIF and a WebM.

## Action replays (M146)

The big moments of a match are shown again in slow motion, as television does: by themselves and by
hand, in a match watched live and in a recording. A match watched live is a recording that grows
(`docs/tv.md` § A recording that grows), so a watcher can also pause it, go back in it and return to
live. The engine does all of it that is the same in every game; a new game adds its facts and its
rules (`docs/porting/demos.md` § Action replays and autotrack).

- **The moments as they come** (`engine/replay/moment_feed.hpp`, `MomentFeed<Event>`): the game adds
  the events its scan reads off the newest bytes, and the rules it finds a finished recording's
  highlights with run over them again. A moment is handed out once, when its window has come whole
  and its kinds' `grow_s` have passed (a run of kills may still get its next one).
- **Where a moment starts** (`Highlight::since_s`, `beats`): its window opens `lead_s` before its
  STORY began, which the rule names: the shot that threw a victim into the air, the first kill of a
  run. Its beats are the instants worth slowing down for: each kill of the run. Bars, jumps and clips
  of a finished recording open there too.
- **One list of moments, two weights a kind** (`HighlightKind::replay`, `track`): what it is worth to
  see again, and what it is worth to have the camera on while it happens. A run of kills pulls the
  camera while it builds; an air gib is worth a replay even when the camera was on it. `track_pull`
  says whom the camera is wanted on and how much, and a recording's moments are known before they
  open, so the camera is there in time.
- **The replay** (`engine/replay/action_replay.hpp`, `plan_replay`): the window at the match's own
  pace, slowed to 0.35 round each beat, the stretch between beats more than 5 s apart cut, 12 s of
  watching at most (a longer one loses its start and keeps the moment itself).
- **The watcher** (`engine/replay/live_view.hpp`): at home, behind live, or in a replay. The keys, bar
  and words of a finished recording pause, skip, slow and hop. S skips the replay on, R shows the last
  moment again, a pause holds a replay and a jump ends it. In a live match B or the bar's button goes
  back to live, and so does a jump to the newest moment or catching up at more than the match's pace.
- **Joining in the middle, and falling behind** (the shooters' `demo_replays.hpp`, `kLostLiveS`). A
  viewer who joins is sent the level from its start, so what he missed is there to go back to; the
  picture goes to what is on now at once, and nothing from before he came replays by itself. A
  picture that fell 6 s behind (a page in the background) goes to live the same way.
- **Whom a live match of every player is seen through**: the hottest player, as autotrack picks him,
  until the watcher picks one; and again when that one leaves.

| | A live match (`live_step`) | A recording (`recording_step`) |
| --- | --- | --- |
| Meanwhile | the match goes on: what happens during a replay is not seen | the match waits, and goes on where it stopped |
| Starts | 2.5 s on screen since the last action, nothing newer received | the same, or 8 s after the moment when the match finds no quiet |
| Cut short | by a new moment worth as much, in time to see it live | never |
| Never of | a moment not yet on screen, or over a minute old | a moment not played through since the last jump |

In both a moment plays by itself once at most and 15 s after the last replay, the one worth most
first, and only with `demo_replays` on and the picture at the match's own pace. A streak watched
through the killer's own eyes (more than half of its kills) is not played again by itself: the
watcher has just seen it as it was. R still shows it, and an air gib plays all the same, since its
flight is over before one knows it was there.

THE GAME'S HALF: its events, rules and weights; a recording it can seek (a live one apart from the
scan at the newest bytes); the time of the last thing worth watching as it happens (`last_action_s`)
and when no replay may start (`hold`: a scoreboard, a menu, a benchmark, a film); then, each frame,
the plan done in order: the seek, its own pace or step (`home`) or `play_s` of the recording, the
camera on `follow`. It draws the tag (`draw_replay_tag`) and, live, the bar with its button
(`ui::play_bar_add_live`).

| Setting or word | What |
| --- | --- |
| `demo_replays` | 1: big moments replay by themselves; 0: only when asked for |
| `demo_replay_speed` | The pace at the moment itself, 0.35 |
| `demo_replay_length` | The longest a replay may run, 12 s; 0: no limit |
| `demo_replay` | The last moment again (R) |
| `demo_replay_skip` | Skips the replay on (S) |
| `demo_live` | Back to live (B) |

## Video with sound (M23d)

Two ways to a video, one pipeline:

- **Export** (the usual one): a replay rendered offline, frame by frame, at any size and frame rate,
  with its sound rendered offline in lockstep. The synth is deterministic and renders on demand
  (`engine/audio/synth.hpp`), so the sound is the run's sound sample for sample, with no drift and
  no dropped frames however slow the machine. This is `ge record` (`engine/play/record.hpp`) made a
  player's feature: the same frame clock, the renderer's own picture, plus the sound.
- **Live capture** (what the player saw, as it happened): the presented frame copied into a ring of
  readback buffers after the frame's own work and mapped a frame or two later
  (`engine/gpu/readback_ring.hpp`), never stalling the frame; the mix tapped where the synth hands
  it to the audio device. Both are stamped on the tap's clock, so the muxer interleaves them by
  time, not by arrival (M23d3, below).

The ENCODERS, in order of preference: the platform's hardware encoder (VideoToolbox on Apple,
Media Foundation on Windows, MediaCodec on Android, VA-API on Linux) for H.264, HEVC or AV1, and
a software fallback that runs anywhere, the primary environment included: AV1 (libaom, BSD) with
Opus (libopus, BSD, shared with voice chat, M17h). H.264, HEVC and AAC are only ever produced
through an operating system's own encoder, whose licence covers them; the engine ships no
patent-encumbered encoder. The CONTAINERS are the engine's own: fragmented MP4 (a crash leaves a
playable file up to the last fragment) and WebM, written in C++ in `engine/capture`, small and
held by golden tests. ffmpeg stays a lab tool only (`ge record`), never a player's dependency.

It lands in four rows:

| Row | What | Lab |
| --- | --- | --- |
| M23d1 | The export's core: the engine's Matroska muxer and reader, I420, the run's sound on the play contract, `record --format=mkv` with the sound in lockstep, uncompressed | `capture`, `capture-run` |
| M23d2 | The software encoders (AV1 by libaom, Opus by libopus) in WebM, `record --format=mkv --codec=av1` | `capture`, `capture-run` |
| M23d3 | The live capture: the readback ring and the mix tapped, stamped on the tap's clock, `fall_line --capture` | `gpu-capture-live` |
| M23d4 | The platform's hardware encoders (VideoToolbox first), `--codec=h264`, `hevc` and `auto` | `capture` (on the machine that has one) |
| M23d5 | The fragmented MP4 muxer, for the hardware encoders' H.264 and HEVC | `capture` |

Shooter's Edge saves its demos and moments of them from its menu and while they are watched
([`docs/shooters-edge.md`](shooters-edge.md) § A demo as a video): the export run by a second copy
of the game's program at the lowest priority, its progress read back by the window. An upright one
(1080x1920, for a phone) keeps the HUD and the words where no site lays its buttons (§ Upright there).

### The export's core (M23d1)

`engine/capture` is compiled into `ge_play` (the export is `record`'s), and holds:

- `ebml.hpp` and `matroska.hpp`: the MUXER. An EBML header, a Segment whose size is patched on
  close, a reserved Void the SeekHead is written into on close, the Info (a 1 ms timestamp scale,
  the duration patched on close), the Tracks (video 1, audio 2), Clusters of SimpleBlocks cut at a
  video keyframe after a second or 16 MB, and the Cues at the end. A file is written as it goes,
  so a crash leaves every whole cluster readable (the segment's size reads as unknown). The doc type
  is `webm` when every codec is one WebM allows, `matroska` otherwise.
- `mkv_read.hpp`: the READER the tests and the labs take a file apart with (tracks, every block's
  time, offset and size, the clusters, the cues, the seek head).
- `yuv.hpp`: RGBA to I420 and back, BT.709 at limited range in integer arithmetic, so a picture
  converts to the same bytes everywhere.
- `av_export.hpp`: THE A/V CLOCK. Picture k is at `k / fps` and shows the step `record`'s frame
  clock picks; a step's sound starts at sample `round((step - from) * rate / hz)`. The synth is
  rendered up to a step's sample before the run's sound hears that step (`Sound::step`), and each
  picture's sound (from its time to the next picture's) is muxed just before the next picture, so
  the file is interleaved by time. The sound runs exactly as long as the pictures:
  `frame_sample(frames)` samples a channel.
- `sync_fixture.hpp`: a game that flashes and clicks on the same steps, the proof of the clock.

THE RUN'S SOUND is on the play contract (`play/game.hpp`): a game registers a `SoundSpec`
(`GE_SOUND`) that opens its sound over a synth the export owns; `step` hears each step, `frame`
moves the beds. Fall Line's is `games/fall_line/sound/play_sound.hpp` (its route and mix).

By default the video is uncompressed I420 and the sound 32-bit float PCM in a `.mkv`: about 1.4 MB
a second at 320x180 and 30 fps, 41 MB a second at 720p. ffmpeg plays and converts it
(`ffmpeg -i run.mkv run.mp4`); `ge record --format=mkv` writes it with no ffmpeg at all. It plays
at `--speed=1` only, since a run's sound is its own pace.

### Compressed video (M23d2)

`ge record --format=mkv --codec=av1` writes the same export as AV1 and Opus in a `.webm`, with the
engine's own encoders and no ffmpeg; a browser, a phone and every desktop player play it.

- **Why AV1, not VP9.** Both are royalty-free and both are WebM codecs, but libvpx builds only with
  its own configure script and make (an msys shell on Windows), while libaom builds with CMake on
  every platform the engine ships on. AV1 is also the smaller file at the same quality.
- **The build** (`cmake/Codecs.cmake`, `GE_ENCODERS`): libaom 3.12.1 and libopus 1.5.2 are
  downloaded as their release archives, pinned by SHA-256, and built once at configure time into
  `GE_DEPS_DIR` (about a minute; CI caches it with Dawn and SDL). libaom is built realtime-only,
  8-bit, with its decoder (for the tests and the labs) and without its docs, examples, tests and
  tools; with no nasm on an x86 machine it is built as plain C (same bitstream, slower). Both link
  into `ge_play` privately, in this tree's build only: the published package and a game that
  pulls the engine in get `GE_ENCODERS=OFF`, where `--codec=av1` answers that the build has none.
- **The wrappers** (`capture/codecs.hpp`, the only code that includes either library): AV1 in
  libaom's realtime mode with no lookahead (speed 9, a constant quality `--crf`, 32 by default, a
  keyframe every 2 s so a cluster can start there), each packet without its temporal delimiter
  and the track's codec private the `av1C` record over the sequence header; Opus at 128 kb/s in
  20 ms packets stamped `n * 20 ms`, its encoder's delay written as the track's CodecDelay (a
  player drops those samples, so the sound still starts on its step) and an 80 ms SeekPreRoll.
- **Interleaved by time.** An Opus packet covers 20 ms whatever the frame rate, so the export
  holds an encoded picture until no packet still to come can start before it, and writes the two
  queues in time order (`AvExport::interleave`).
- **Proved** by `tests/capture_codecs_test.cpp` (AV1 decoded back above 30 dB, Opus above 20 dB
  once its pre-skip is dropped, the sync fixture's `.webm` with each click within 3 ms of its step
  and each flash within a frame) and the labs: `capture` repeats its sync check through the
  decoders and times the encoder at 720p and 1080p, `capture-run` exports the race both ways and
  measures every AV1 picture against the uncompressed one. Their AV1 numbers are measured, never
  digested, since an encoder's bytes depend on the machine.

An export to a name ending `.mp4` writes the same tracks in the engine's fragmented MP4 instead
(M23d5, below).

### The live capture (M23d3)

`fall_line --capture=run.webm` records the window and its sound while it is played: the same
file as an export (`.webm` or `.mp4` AV1 and Opus, `.mkv` uncompressed), with no frame of
the game waiting for it. Three threads meet in `engine/capture/live.hpp`, and none waits on another:

- **The audio device's thread taps the mix** (`Live::audio`, called by the device's pull right
  after the synth renders): the samples go into a lock-free ring of a few seconds, and the count
  of samples tapped IS THE CAPTURE'S CLOCK. Each tap also leaves an anchor (the samples before it
  and when it came) in a seqlock.
- **The game's thread stamps each presented frame on that clock** (`Live::stamp`: the anchor's
  samples carried forward by the wall clock since it, at most 100 ms, and never backwards; with no
  sound, the wall clock since the capture opened), then copies the frame back through the ring of
  readbacks (`gpu::ReadbackRing`: its own command buffer submitted after the frame's, the map
  started, the pixels handed back oldest first a frame or two later with their stamps), and hands
  each picture that has come back to the capture (`Live::picture`: a swap of buffers under a lock,
  so nothing is allocated once warm). A frame the ring has no free slot for, or that finds
  `queue` pictures already waiting for the worker, is DROPPED and counted, never waited for: a slow
  machine records fewer frames, not a slower game.
- **The capture's worker** converts each picture to I420 (cropped or padded to the file's size
  if the window was resized), encodes it, cuts the sound into 20 ms packets and writes both tracks
  in time order (`capture/interleave.hpp`, shared with the export): a sound packet goes in once a
  picture at or after it has been encoded, or once it is half a second older than the last frame
  stamped with no earlier picture still waiting; a picture once the sound has been cut past it.
  A picture handed to the encoder counts as still to come until its packet is out, since an
  encoder may hold one back.

The frame rate is variable: each picture keeps the time it was shown at, and `fps` is only the
track's nominal rate and AV1's keyframe spacing. If the worker stalls longer than the tap's ring
holds, the samples that did not fit are written as silence where the worker notices them, so the
sound keeps its length.

Proved by `tests/capture_live_test.cpp` (on a simulated clock: each flash within a frame of its
click at 60, 50 and 24 fps and every tapped sample in the file; a full queue drops and the hand-in
never waits; a resized window cropped or padded; a tap bigger than the ring kept as silence; a
`.webm` in time order), `tests/gpu_readback_ring_test.cpp` (frames back oldest first with their
stamps and colours, a full ring dropping instead of waiting, BGRA read back as RGBA), and the
`gpu-capture-live` lab, which runs it in real time: a frame loop at 60 fps for 30 s on the software
adapter with an audio thread pulling 10 ms every 10 ms took all 1800 frames, dropped none, spent at
most 0.9 ms of a frame on the capture (0.24 ms on average) and put every one of 24 flashes within
2 ms of its click; AV1 cost the worker 7.4 ms a 640x360 frame on average.

### The platform's encoders (M23d4)

`--codec=h264` or `--codec=hevc` (`ge record --format=mkv`, an `.mp4` by default) codes the
pictures with the encoder the operating system ships, and `--codec=auto` takes the platform's
H.264 where there is one and the engine's own AV1 where there is not: the hardware first, the
software behind it. `fall_line --capture=run.mp4` captures with `auto`, so on a Mac the window goes
through the media engine and a game's frame barely pays for it. `capture/video.hpp` names the
codec by its word for the export, the live capture and the labs, which never learn which library
codes; `capture/platform_video.hpp` is the platform's half, one file a platform:

- **VideoToolbox** (`capture/videotoolbox.cpp`, macOS and iOS, linked with the system's
  frameworks, nothing downloaded): a compression session asks for the hardware encoder and takes
  the system's software one without it (a virtual machine), and says which (`hardware()`, the
  lab's `encoder` column). H.264 High and HEVC Main, NV12 at BT.709 limited range (the export's
  I420, `capture/yuv.hpp`, copied into the session's pixel buffers), an average bitrate (0.1 bit a
  pixel a frame by default, 2.8 Mbit/s at 720p30), a keyframe every two seconds, and NO B-FRAMES:
  pictures come out in the order they go in, so neither container needs a composition offset and
  the interleave's floor holds. Each `encode` waits for its picture's packet.
- **The codec private** (`avcC` or `hvcC`) has to be in the file's header before the first
  packet exists, so `open` encodes one black picture on a session of the same settings and keeps
  that session's record; a later keyframe carrying another record is an error that says so. The
  packets are length-prefixed NAL units, which Matroska's V_MPEG4/ISO/AVC and V_MPEGH/ISO/HEVC and
  MP4's `avc1` and `hvc1` carry as they are. A `.webm` refuses them (WebM carries AV1 alone);
  `--container=mkv` puts them in a Matroska file.
- **Media Foundation** (`capture/media_foundation.cpp`, Windows; `mf_api.hpp` opens `mfplat.dll`
  when it runs, since Windows' N editions have none and a program linked to it would not start
  there): every transform of the machine that codes H.264 (or HEVC) from NV12 is tried in turn, a
  graphics card's first and Windows' own H.264 on the processor last, and the first that codes a
  black picture whole is taken. A card's transform is asynchronous: its events are read without
  blocking, so a driver that stops answering is an error after 5 seconds and never a hang, and one
  that holds a picture back until the next is waited for once and then gives its packets a call
  late. Keyframes are asked for by the pictures' clock as well as by count.
- **VA-API** (`capture/vaapi.cpp`, Linux; `va_api.hpp` opens the player's `libva` when it runs, its
  headers alone downloaded by `cmake/Vaapi.cmake`): each render node is tried, High, Main then
  Constrained Baseline, the full encoder then the low-power one, VBR, CBR then a constant
  quantiser, and the parameter sets and slice headers are the engine's own
  (`capture/h264_headers.hpp`) where the driver takes them. H.264 only; `hevc` says so. VA-API has
  no decoder here: ffmpeg reads its files back.
- **The way back.** A card with no driver, one that lists an encoder and fails its first picture,
  a machine with no card and a build without GE_ENCODERS all end alike: `h264` answers with what
  each encoder said and what to pass instead, and `auto` runs as AV1.
- **A new bitrate** may be set between pictures (`VideoEncoder::set_bitrate`), which a stream over
  a narrowing link needs; AV1 holds one too when it is opened with a `bitrate`.
- **A simulated graphics card** (`capture/va_sim.hpp`) stands behind the same table of VA-API
  functions on a machine with none: it holds the encoder to the interface's rules and codes real
  H.264 with every macroblock uncompressed, so ffmpeg, which shares nothing with it, must give
  back every picture bit for bit. Its options are the drivers a player may have (no High profile,
  low-power only, its own headers, no rate control, a second card, one that fails).
- **Later**: MediaCodec on Android, and HEVC on Linux.
- **Proved** by `tests/capture_vaapi_test.cpp` (Linux on the simulated card, every kind of driver
  decoded bit for bit, and the way back), `tests/capture_h264_test.cpp` (the headers and the
  records) and `tests/capture_platform_video_test.cpp` (macOS and Windows: pictures coded a packet
  each, the first a keyframe, decoded back by the platform's decoder close to what went in; the
  sync fixture recorded as an H.264 `.mp4`, every picture decoded, each click within 3 ms of its
  step and each flash within a frame; everywhere: the words, NV12 with padded strides, the
  fallback, the `.webm` refusal), and by the `capture` lab's platform table and `sync-platform`
  shot on a machine with an encoder (who coded, the same sync check, ffmpeg decoding the file, a
  720p frame's encode time, size and PSNR), measured, so every machine has one digest. CI's
  machines have no graphics card: they prove the system's software encoders, and a real card is
  still to be tried (docs/goals/M23d4.md).

### Fragmented MP4 (M23d5)

`fall_line --capture=run.mp4`, or an export to a name ending `.mp4` (`ge record --format=mkv
--codec=av1` with an `.mp4` file), writes the same AV1 and Opus in an MP4: the container the
platforms' H.264 and HEVC encoders need (WebM cannot carry them, M23d4) and the one some sites and
players take alone. The muxer is the engine's own (`capture/mp4.hpp`), and `capture/mux.hpp` picks
it or the Matroska one by the file's name (`.mp4` or `.m4v`), so the export, the live capture and
the interleave hand both the same packets in the same order.

- **The layout.** An `ftyp` (isom, with iso6 for the fragments and av01 when the pictures are
  AV1), a `moov` with every track and no sample in it, then FRAGMENTS: a `moof` (per track a
  `traf` with the decode time in `tfdt` and one `trun` of each sample's duration, size and sync
  flag, its data offset counted from the `moof`) and the `mdat` of its samples. A fragment is
  written whole when the next one starts, at a video keyframe once a second has passed (or 16 MB
  has been held), so A FILE CUT SHORT PLAYS TO ITS LAST WHOLE FRAGMENT: nothing after it is needed.
  At the close an `mfra` lists every fragment's start for a player's seek, and the `mehd`'s
  duration is patched; a file without them still plays.
- **The tracks.** The video counts milliseconds and the sound samples at 48 kHz. A sample lasts
  until the next one on its track, so each track's newest sample waits for the next before it goes
  into a fragment, and the last lasts as long as the one before it. The sample entries take their
  configuration from the same codec private as Matroska's: `av01` with `av1C`, `avc1` with `avcC`,
  `hvc1` with `hvcC`, and `Opus` with a `dOps` built from the OpusHead. Opus's pre-skip is the
  sound track's edit list, so a player drops the encoder's delay and the sound starts on its step.
  Uncompressed pictures and float PCM have no MP4 entry players read; they stay in `.mkv`, and the
  muxer says so.
- **Proved** by `tests/capture_mp4_test.cpp` (the boxes read back by the engine's reader,
  `capture/mp4_read.hpp`: every sample at its time with its bytes, duration and flag; fragments
  cut at keys by time and by size and each found by the `mfra`; the file cut at every seventh byte
  reading to its last whole fragment; the sync fixture as an `.mp4` decoded to every picture with
  each click within 3 ms of its step and each flash within a frame) and the `capture` lab, which
  repeats its sync check in an MP4 at every frame rate, has ffmpeg decode every picture, and cuts
  each file halfway through its last fragment: the engine's reader keeps every whole fragment and
  ffmpeg plays at least as far (at 24 fps over 30 s, 336 of 721 pictures read and 384 played from
  a file cut in half).

## Screenshots (M23k)

A screenshot is the frame the player sees, kept as a picture file. Both games bind it to F12
(Shooter's Edge's default bind `f12 screenshot`, Fall Line's `screenshot` action in its `app`
context) and both have the console's `screenshot`. The files go where the game keeps its other
files, in a `screenshots/` folder beside them: Shooter's Edge's `<game folder>/screenshots/` (the
game folder holds its recordings, `saves/` and `settings/`), Fall Line's per-user folder's
`screenshots/` (beside `runs/` and `bindings.txt`). A file is named by the local time it was
written, `<game>-YYYY-MM-DD-HHMMSS.<ext>`, `-2`, `-3` and on when one second has more, so a folder
lists in the order they were taken and none is written over another.

THE FORMAT is the player's, three archived cvars (`capture::add_screenshot_cvars`; Fall Line
registers them in its cvar table, Shooter's Edge with its screenshot key):

| Cvar | Values | Default | What |
| --- | --- | --- | --- |
| `scr_format` | `png`, `jpg`, `avif`, `heic` | `jpg` | the file's format; one this build or machine cannot write falls back (HEIC to AVIF to JPEG) and the console says so |
| `scr_quality` | 1..100 | 90 | the lossy formats' quality |

The writers are the engine's own (`capture/still.hpp`): PNG by `lab/png.hpp`'s packed writer;
JPEG by `capture/jpeg.hpp`, a baseline encoder on an integer DCT, so the same frame is the same
bytes on every platform; AVIF as one AV1 keyframe from the engine's libaom (realtime-only as built,
so a still is coded at its slowest realtime speed) and HEIC as one HEVC picture from the
platform's encoder (VideoToolbox today; the other platforms' encoders as M23d4 lands them), each
boxed as a HEIF still by `capture/heif.hpp` with its colour stated (BT.709, the sRGB transfer,
limited range). JPEG is the default because every viewer and every build has it; AVIF is the
smallest. On Fall Line's 1440p frame at quality 90 (the `screenshot` lab with `--file`):

| Format | Size | Of the PNG | PSNR |
| --- | --- | --- | --- |
| PNG | 3769 KB | 100% | exact |
| JPEG 4:4:4 | 383 KB | 10.2% | 44.9 dB |
| JPEG 4:2:0 | 291 KB | 7.7% | 42.0 dB |
| AVIF | 181 KB | 4.8% | 43.4 dB |
| HEIC | 262 KB | 7.0% | 43.9 dB |

`screenshot silent [name]` writes the picture and says nothing once it is written (a script, or a
key that takes many; a fault is still said). `levelshot` keeps the map's picture for the menus:
the next frame scaled to 512 wide, its shape kept, written as `levelshots/<map>.jpg` beside the
screenshots folder and over the map's last one, so each map has one, the newest
(`capture::add_levelshot_command`, given the game's map name).

THE FRAME IS NEVER HELD for it (`capture/screenshot.hpp`). The key asks for the next frame;
once that frame is drawn and before it is presented the window's one call a frame
(`render/screenshot_copy.hpp`'s `ScreenshotCopy::frame`) copies it into a ring of two readbacks
(`gpu/readback_ring.hpp`, the live capture's), and when the copy comes back a frame or two later
the pixels and the settings of that moment are handed to the writer, which copies them and
returns. A game's whole part is its wiring: the folder and the name, `add_screenshot_cvars` and
`add_screenshot_command` before the console runs the command line, a key bound to `screenshot`,
and that one call. The writer's own thread packs them and writes the file under a temporary name renamed
over, so a crash never leaves half a picture. Four pictures waiting is the most; a fifth is
refused and said so. The console names each file once it is written, with its format, quality and
size.

The `screenshot` lab measures every format on a smooth frame, a detailed one (fine grain over every
pixel, every packer's worst case) and, with `--file`, a frame a game wrote: the bytes, the PSNR and
SSIM after reading it back, the time, a sweep of `scr_quality`, and a picture of a part of each
frame at four times its size in every format.

### The gallery (M23l)

The screenshots a game took are looked through in the game, on a page of its menu. What every
game's page does alike is the engine's (`capture/gallery.hpp`, `ge::capture::Gallery`); the page's
look, its words and its keys are the game's, a hundred lines of layout over it.

- **The list.** Every still in the folder (png, jpg, avif, heic; a `.part` being written is not
  one) newest first by the time in its name, a count after the second ordered as a number, names
  holding no time last. An entry carries its name, format, bytes and the time it was taken; its
  pixel size once a load has read it, or why the file does not read.
- **The modes and the presses.** `grid` (pages of the cells the game's layout fits:
  `gallery_cells` gives as many columns of the screen's shape as fit a smallest cell),
  `viewer` (one picture at full size) and `confirm` (asked whether to delete). `input` takes the
  frame's edges (the arrows, accept, back, delete, the cell under the pointer and a click) and
  says what they did (`moved`, `opened`, `asked`, `deleted`, `leave` ...), so a game plays a sound
  or goes back a page. Delete always asks first; a delete keeps the selection where it was.
- **The loads.** A worker thread of the gallery's own reads and decodes the files
  (`decode_still`) the page shows, most wanted first: the viewer's picture, the page's
  thumbnails (shrunk to 320 px across), the viewer's neighbours, then the pages either side.
  `poll` once a frame takes in what came back and lets go of what is far from the selection, so
  memory stays at three pages and three pictures however many files there are. Each picture
  carries a `stamp` that moves when its pixels do: a game copies it into its texture only then,
  through `ui::Image::revision`, which the GPU's 2D pass reads to upload an image again.
- **The folder changing under it** (F12 pressed with the page up, a file deleted outside) is
  listed again by the next `poll`, the selection kept on its file.
- **Shown in the system's file manager.** The `reveal` press answers `reveal`, and
  `reveal_target` is the selected file (the folder when there is none). The game runs the
  console's `reveal <path>` (`platform/reveal.hpp`, registered by `add_reveal_command`), which
  starts this desktop's file manager on it with the file selected: `open -R` on macOS (Finder),
  `explorer /select,"<file>"` on Windows, and on Linux the freedesktop file manager's `ShowItems`
  over the session bus, or `xdg-open` on the folder when no file manager answers
  (`capture/reveal.hpp` names the steps; SDL's processes run them, so no other platform glue).
  It never runs from a line a server sent.

Shooter's Edge's page is OPTIONS ▸ SCREENSHOTS (`menu_screenshots` opens it from the console;
drawn by the engine's page below): the grid with the selected cell ringed and its facts
in the footer, ENTER for the viewer, LEFT and RIGHT through the pictures, DELETE or BACKSPACE (a
Mac's delete key) to delete after asking, O (or a click on the footer's SHOW IN FINDER,
EXPLORER on Windows, FILES on Linux) to show the picture selected in its folder, ESC back; an
empty folder offers O OPEN IN FINDER (`tests/capture_gallery_test.cpp`). Fall Line's pause card is where its page goes, the same gallery under it.

### The gallery's page (M106h1c)

`capture/gallery_page.hpp`'s `ScreenshotGallery` draws the gallery as a menu page in the engine's modern
look, so a game's menu opens it with no drawing of its own: one `draw(out, gallery, style)` a frame
over the whole frame, with the words, fonts and colours of the game's `ui::MenuStyle`. Sizes follow
the frame on a 720-px reference (`s` = the short side / 720; margins 48 `s`, 24 in portrait; text
never below three quarters). It shows SCREENSHOTS with the count (or the viewer's place) beside or
under it, the grid of thumbnails (cells off `gallery_cells`, the grid told to the gallery so pages
count right, the selected ringed in the bright accent), the viewer (the picture fitted, the
thumbnail stretched until it loads), the delete question in a box over either, and an empty
folder's words with the folder and an OPEN IN button. The footer has the keys, the SHOW IN button
(the file manager's name from `reveal.hpp`; a lab pins it with `desktop`) and the selected file's
facts. `hit_entry` and `hit_reveal` answer the pointer from the last frame; `problems` lists a
question too wide for its box. Each grid place and the large picture keep one image at a fixed
address, recopied only when the gallery's stamp moves.

## Pictures of a recording's matches (M167)

`secli demos pictures <name>|<folder>` (the window's program does the work: `se -demopictures`)
makes a picture of every match in a recording: the map's intermission view with the final scores on
the game's own board, as DEMOS shows it behind SPACE. A folder is done with its sub-folders.

- **The files.** `duel.mvd` gives `duel.mvd.jpg` beside it, a recording of several matches
  `night.geds-1.jpg`, `night.geds-2.jpg`. `--out=<dir>` puts them in another folder, the sub-folders
  kept. `--format=jpeg|png`, `--size=<w>x<h>` (1280x1024 unless given). A picture that is there is
  left alone, so a run over a growing folder makes only the new ones; `--again` makes them all.
- **Whose scores.** The recording's metadata tells the matches (§ What a recording says about
  itself), so one that stops before the end has the scores as they stood then, and one with no match
  in it is named and passed over.
- **Several games in one folder** each need their install (`fs_basedir_q2=<dir>`, or as set in the
  game). A map the game's files lack leaves the scores on black, and a line says so.

**Inside the recording (M201).** `--embed` puts the pictures into each `.ged` and `.geds` instead
(`client/demos/demo_own_pictures.hpp`, the format: `docs/ged/README.md` § 9): the final scores and up to
three of the match's best moments, through the eyes of whoever's they were, each 480 x 270. A moment
is drawn at the instant its victim is in view with no wall between (`demo_moment_sight.hpp`); one
whose victim never is, or on a map the game's files lack, has no picture. They are
drawn from the finished recording, with no HUD, chat or words over a moment. A recording that has
pictures keeps them unless `--again`; its day stays. DEMOS and the hub show them, and a click on a
moment starts there. With `demo_pictures 1` (as shipped; 0 is off) a game recorded in the window gets them
when its recording ends, made by the program beside the game at the lowest priority. Recordings in the
games' own formats have no place for pictures.

## Broadcasting to a video service (M23e)

A player's match goes out live as they play it: the live capture's encoded packets (§ The live
capture) sent to a service such as Twitch or YouTube, with or without a file kept beside it. The
engine's half is `engine/broadcast` (`ge::broadcast`), a module of its own because it needs both the
capture and the network. **It is only ever tried against the lab's own ingest**; nothing in the
tree connects to a service unless a player starts a stream with a key of theirs.

| Piece | What it is |
| --- | --- |
| `stream_key.hpp` | The key as a type that cannot be printed, the ingest's address read apart from it, the table of services |
| `key_store.hpp` | The system's own password store: the keychain, Credential Manager, the desktop's keyring by libsecret |
| `flv.hpp`, `amf0.hpp`, `rtmp_chunks.hpp`, `rtmp.hpp` | The wire: a client that is bytes in and bytes out, no socket |
| `bitrate.hpp` | The bitrate from the send queue's age |
| `link.hpp`, `stream.hpp` | TCP with TLS, and the stream over it: the queue, the drops, the reconnects |
| `live_stream.hpp` | The capture's sink (`capture/packet_sink.hpp`) and the thread the stream runs on |
| `broadcast_cfg.hpp` | The `stream_` settings every game shares, and the capture they make |
| `ingest.hpp`, `ingest_server.hpp`, `trial.hpp` | The lab's ingest, alone, behind a loopback socket, and behind a pretend line |

**What is sent.** RTMP over TLS (RTMPS), which every service takes: H.264 with AAC in the tags FLV
has always had, and by Enhanced RTMP (a codec's four letters in the tag) HEVC, AV1 and Opus where
the server takes them. A server that answers with a list of codecs and leaves ours out is not
sent one. A keyframe comes every two seconds, the bitrate is constant, both as the services ask.
AAC, like H.264, is only ever made by the operating system (`capture/platform_audio.hpp`:
AudioToolbox, Media Foundation). **Linux has no such encoder**, so a stream there carries Opus: it
reaches a server that takes that by Enhanced RTMP, and Twitch and YouTube, whose RTMP takes AAC
alone, are refused with that reason before anything is opened. HLS ingest and WHIP (WebRTC
ingest, RFC 9725, under a second of delay) are later rows: WHIP needs ICE, DTLS and SRTP, a stack
too big to build before a service a player uses asks for it.

**A slow line.** The packets wait in one queue the stream owns, and go to the link a few
milliseconds' worth at a time, the socket's own buffer held to a quarter of a second. So the age of
the queue's front is the truth about the line. Past half a second the pictures' bitrate steps to
85 % of what the line really carried in the last second; when the queue has been empty for five
it climbs by 8, then 16, then 30 % a step, and a step that fails makes the next wait longer. A
narrowed line therefore makes the pictures plainer, never fewer. Only a queue eight seconds old
(the line all but stopped) is cut to its last keyframe. With a 6 Mbit/s stream and the line cut from
20 to 2.5 Mbit/s for a while, every picture arrives, 1.6 s late at worst; without the control the
same stream falls the whole eight seconds behind and drops hundreds (lab `stream`).

**A lost connection** is made again after 1, 2, 4, 8, then every 15 s for two minutes, starting from
the newest keyframe. A refusal at the first try is final, since the key or the settings are wrong.

**The game never waits.** The capture's worker leaves a packet under a lock; the name's lookup,
the socket, TLS and the retries are on the stream's own thread. A stream that fails leaves the
capture and its file running.

THE STREAM KEY is the player's secret. It is typed into the game's settings, kept in the
operating system's keychain, never written to a log, a capture, a config file, a crash report or
a diagnostic (diagnostics print `rtmps://…/<key hidden>`), and never in the tree. In code:

- `StreamKey` has no conversion to text and wipes its bytes; `secret()` is called by the RTMP client
  and the key stores alone.
- Everything a server says passes `redact` before anyone reads it: a refusal repeats the stream's
  name, which is the key.
- There is no `stream_key` setting and no command that takes one, since a setting is echoed and
  saved. A key pasted with the address into `stream_server` is taken out of the setting at once
  and handed to the game to keep, and an address that cannot be read is not kept at all. (The console's
  own history holds whatever a player types there, so the key's place is the menu's form.)
- `rtmp://` without TLS is refused except to this machine, and a server whose certificate the
  system does not trust is sent nothing.
- The lab looks for its key in every metric, table, note, failure and file it wrote, and fails on
  finding it.

**What a game does**: `add_stream_cvars` at startup; a form for the key that shows dots and saves it
by `system_key_store(game)->save(stream_key_name(settings), key)`; to start, `stream_plan(settings,
key, plan, error)`, a `LiveStream` of `plan.stream`, and a live capture of `plan.live` with `sink`
set (and `file`, to keep a copy, or `keep = false`); a light on the screen from `status()`; to stop,
`live.close` then `stream.close`.

**Still needs a person:** a private test stream to each service with a real key (Twitch takes
`?bandwidthtest=true` after the key, which shows it to nobody), and an hour of it on a real
connection.

## Export to a game's own demos (M23m)

A replay file holds a whole match, every player's side of it; a game's own demo format holds one
player's eye of one level. `replay export` is the cut between the two, the same command for every
game (`engine/replay/export.hpp`, the toolkit's `replay` group):

```
<game>_cli replay export <file.ged|file.geds> [--player=<name|id>] [--as=<extension>] [--out=<dir>] [--list]
```

- **The cut.** A series' entries in play order; inside a replay file, each level the game finds
  (normally one a file; a recording kept across a map change holds several); in a level, every
  player whose eye the file holds, or the one `--player` names (a name in any case, or the
  player's number). One demo a level a player.
- **The names.** `<stem>[-<entry>][-<level>]-<map>-<player>.<extension>`: the entry's place in a
  series and the level's place in a file of several, two digits each; the map and the player in
  lower-case letters, digits and `_`; a player with no name is `player<id>`; a second file of the
  same name takes `-2`.
- **The game's half** is a `DemoFormat`: whether a file is its own (asked of the bytes, tried in
  order), the formats it can be written as (the default first; `--as` picks another), its levels,
  a level's players, and one view written. The engine never reads a track's contents and the game
  never names a file. A level is passed by its place, since some games' clocks restart at each.
- **What a format lacks.** A writer says what it approximated, a line a thing; the command passes
  each on as a note beside its file. An entry, a level or a view that fails alone is left out
  with a warning and the rest still exports; a player in no level, or a file no linked game
  takes, is an error that names the players or the game.
- **Who runs it.** A game's CLI hands the command its writers (`Spec::demo_formats`, offered as
  `demo-export`). `ge` links no game, so `ge replay export` says to run the game's CLI.

## Merging views (M23n)

Old matches survive as one demo a player a level, each on its own clock, started when its player
pressed record. `replay merge` makes one file of them that plays as one match with the eyes that
exist (`engine/replay/sync.hpp`, `merge.hpp`, the toolkit's `replay` group):

```
<game>_cli replay merge <series.geds> <demo> <demo>... [--title=<text>] [--trim]
```

- **The game's half** is a `ViewReader`: a demo read into a replay file, the level it shows, and
  a `ViewTimeline`, which is all the sync sees: the server's time where packets carry it, events
  every view sees at one moment (each a key the game makes equal across views: the match's start,
  a frag line, an item coming back), and players' paths (the view's own and those it saw, each with the grain of its
  coordinates; a hole of more than a second is a break). A recording kept across a map change
  gives a view a level.
- **The sync, in order of trust.** *The server's clock*: the offset is the median of server time
  less the view's own, exact. *Shared events* (`sync_events.hpp`): the keys each of two views
  shows once (an item that returns every thirty seconds fits many offsets and says nothing) are
  followed through the match as a chain whose offset moves by at most 6 parts in a hundred of the
  time, since a recording's own clock can run unevenly: a real one lost 33 s over 21 minutes, up to
  4 parts in a hundred at a time, so no one offset held more than a quarter of its events.
  *Players seen twice*: the view's own player's path is slid against the same
  player as another view saw him, ten seconds at a time, to the millisecond; a fit counts only
  when the paths lie within 16 units at one offset and clearly apart a quarter of a second either
  side, so a player standing still proves nothing. Fits early and late in a match give the drift
  between two clocks as a line through them; where the evidence lies more than 100 ms off that line
  the view gets `bends`, its offset every few seconds, and `to_timeline` and `to_local` go by
  them.
- **The same match, or another on that map.** Two matches share their countdown and every minute
  call, which line up perfectly, so a count of agreeing events joins them. What decides is the
  share: of the moments (seconds with an event) both views had to see in the stretch they cover, at
  least half agree. Over 44 real recordings of ten matches on two maps the share was 0.87 and more
  within a match and 0.17 at most across two. Views with a server's clock are held to the same, since
  two servers' clocks say nothing of each other. A view of another match stays unplaced and says so.
- **The timeline** is the server's clock when any view carries it, else the first view's own
  time (the next one's when no other view is of the first's match). Views are placed one at a time against those already placed; a view nothing ties to the
  rest stays in the file, unplaced, and the command says why.
- **Confidence a span.** Each placed view lists the stretches of the timeline where its sync is
  confirmed: 1 round clock samples, 0.6 to 0.9 for five seconds each side of an agreeing event
  (more events, more sure), 0.5 to 1 over a fitted stretch of path (nearer paths, more sure).
  A viewer switches eye only where both views' confidence passes a floor (`can_switch`);
  elsewhere that eye is out of reach. Gaps stay gaps.
- **The file** is a series of kind `views`: every entry a view's replay file, unchanged, grouped
  by level; the sync is lines of the series' meta (`level.<l>`, `view.<n>`, `sync.<n>`, `bend.<n>`), read
  back by `read_views`. It lives in the meta and not in a track so a split still gives back the
  very files that went in.
- **Watching it.** A game's window plays the views of such a series as one match, and joins the
  demos themselves the same way without writing a file (`playdemo <demo> <demo> ...`): the first
  plays at once while the others are read on a thread, jump goes to the next player whose demo
  was running at that moment, and the match goes on in another's where one ends. The play bar runs
  on the match's clock.
- **Only the common part** (`--trim`): each level keeps the stretch every placed view covers, and
  the row says how many seconds each view lost at either end (`cut_start_ms`, `cut_end_ms` in the
  JSON). An unplaced view is kept whole, since nothing says what it shares; two views that share
  nothing are refused by name. The game cuts its own file (`ViewReader::cut`): most recordings are
  packed as their own bytes (`format` `bytes`), whose blocks mean nothing cut in the middle, so its
  keyframes start only the packing over. A game whose tracks can be drawn from any keyframe hands in
  `trim_stream` (`trim.hpp`), which starts at the last keyframe before the stretch, and moves the
  date it began and what the file says of its matches. With no `cut`, `--trim` is refused and the
  merge without it still works.

## A recording's inputs (M84)

A replay file may hold what every player pressed, on its `commands` track (`docs/tv.md` § Players'
input; `engine/replay/commands.hpp`). `replay inputs` reads it, the same command at every front
door, since the header says how the track is read and no game's code is needed:

```
<game>_cli replay inputs <file.ged|file.geds> [--player=<slot>] [--out=<file.tsv>]
```

- **The table.** A line a player a recording (a series' entries one after another): its commands,
  their rate, how far the view turned, the share of its commands each button was held, by the
  names the header gives the bits, and its shots by weapon, by the names the header gives them.
- **Every command as a line.** `--out` writes tab-separated text another program reads: the entry,
  the time (ms), the player, the command's length (ms), the buttons (a number, a bit each), pitch,
  yaw, roll, forward, right, up, the choice made, the pointer's counts right and down, the weapon
  in hand and the weapon fired (0: none). Floats
  are written with nine digits, so they read back to the bits the game ran.
- **A recording without the track** (an older one, another format packed, a server with
  `sv_demo_inputs 0`) is named with the reason; the command fails only when no entry has it.
- **A client recording packed** (`secli demos pack` of a QuakeWorld `.qwd`) gets the track too: the
  commands its player sent, `commands` `client`, read off the recording itself
  (`games/shooters_edge/client/demos/demo_commands.hpp`), so the thousands of old client recordings are
  input a program reads.
- **Your own recording keeps your hands.** A QuakeWorld recording made in the window on someone
  else's server is packed at `stop` into `<name>.ged` beside it: the recorder's commands on the
  track, each with the pointer's raw counts right and down while it ran (a server never sees the
  pointer, so only the recorder's own file has them; `remote_write_inputs` in
  `games/shooters_edge/net/match_record.hpp`).
- **The keys over a demo** (`demo_keys 1` in the window): the watched player's move keys, jump,
  fire and the other buttons held, lit command by command, and the pointer's path over the last
  half second (the raw counts in a player's own recording, the view's turn in a server's)
  (§ The keys overlay). A recording without input says so once.
- **Run again through the move.** A trainer that wants the moves, not only the keys, runs a
  player's commands off the track through the game's own move from a keyframe. A Quake III Arena
  server's keyframes hold every player's whole state (place, speed, timers), so the commands, run
  in the track's order with the others' bodies in the way, land the player where each later frame
  has him, to the bit; a frame where the rules moved him (a hit's push, a teleporter, a death, a
  fresh start) is where his state is taken off the recording again
  (`games/shooters_edge/games/q3/net/q3_command_replay.hpp`, held by the `se-inputs` lab). Quake's,
  QuakeWorld's and Quake II's recordings keep a player's place but not his speed, so there a run
  starts where his speed is known: a fresh start.

### The keys overlay (M106h4a)

The keys over a recording are the engine's (`engine/replay/keys_trail.hpp` reads, `engine/hud/keys_overlay.hpp`
draws), so any game whose recordings keep commands shows them with no drawing of its own.

- **Where the commands come from.** `find_input` reads the replay file's `commands` track; a game may
  hand `InputSources` a reader for its own client recordings and an unpacker for a packed one inside
  a replay file. Either way the commands are put in time order (a stable sort) and two facts are
  noted: whether anyone moved down (a DUCK key) and which buttons anyone pressed (only those get a key),
  and where each player's commands stand, so a frame drawn late in a long match costs what an early one does.
  Nothing found: no overlay, and the game's own sentence for the player (`no_keys`), said once.
- **What is lit.** `held_at` takes the watched player's commands at a time (whole ms): the newest at or
  before it is the one shown, the others reach back `kTrailMs` (half a second) from it, oldest first.
  `keys_picture` turns them into a `KeysPicture`: W A S D off the move, JUMP and FIRE by the names the
  track's layout gives the bits, every other named button pressed in the recording in bit order, DUCK last.
- **The pointer's path.** Raw pointer counts when any command in the trail has them (a player's own
  recording), summed from the origin; otherwise the view's turn, the short way round, a step per command.
- **The picture.** `draw_keys` lays the keys out on a grid of `size` (gap 0.12 size), the extra keys in
  rows at most six steps wide, and the path in a square to the right, scaled so a small move stays small,
  its newest point at the centre, labelled MOUSE or VIEW. It returns the height drawn.

## What a recording says about itself (M165)

One JSON format for the demos of every game, `docs/demo-metadata/` (the standard), and one module that
reads and writes it, which every program here uses:

- **`replay/metadata.hpp`**: the standard's objects as structs. An empty optional is unknown. Each
  struct's members are named once, for the writer and the reader; what this version does not know is
  kept and written again.
- **`replay/metadata_index.hpp`**: a game's half is a `DemoReader`: its endings, whether a file is its
  own, and the file read into a `Demo`. `read_demo` takes the packing off and picks the reader;
  `index_folder` reads a folder with all below it, several files at once, and keeps what has not
  changed since the index before (size and time, and the same readers' version).
- **`replay/metadata_own.hpp`**: what a `.ged` says of itself (M184): the whole JSON, packed, as the
  final meta's word `metadata`. `own_of_file` reads it off the file's end, `write_own` puts it into any
  `.ged` (and closes one that broke off), `cut_to` makes it right for a trimmed one. The bytes:
  [`ged/README.md`](ged/README.md).
- **`replay/pictures.hpp`**: small pictures inside a `.ged` (M201), the final meta's word `pictures`:
  `make_picture` makes a drawn frame small (about 480x270 in its own shape) and encodes it,
  `put_pictures` writes them into any `.ged`, `pictures_of_file` reads them off its end. DEMOS and the
  hub show them by themselves (`replay/picture_shelf.hpp` reads the picked recording's on a thread).
  The bytes and the limits: [`ged/README.md`](ged/README.md) § 9.
- **`replay/metadata_block.hpp`**: the standard's metadata block (its § 10.1) at the end of a demo of any
  other format: found, read, written and taken out without knowing the format. Every reader here finds
  one first and hands the game's own reader what stands before it. Nothing writes one into a game's
  own demos yet (the standard, § 10.3, says where it goes in each).
- **`replay/metadata_stream.hpp`**: a `.ged` by its generic words, whichever game made it, or by its
  own description when it has one.
- **`replay/metadata_facts.hpp`**: the demo list's `RecordingFacts` from a `Demo`, so a game needs no
  second reader for DEMOS. The hub's row of a recording is read the same way.

A server's recording holds every match that ended while it ran (M166): `record_frame` takes each match
report with its place in the recording, the game adds its statistics (`ServerGame::demo_match`), and
`record_finish` writes the whole under `metadata` in the final meta. The header's `start` dates it.

```
<game>_cli replay metadata <demo>... [--write] [--embed]
<game>_cli replay index <folder> [--out=<file.json>] [--summary] [--again]
<game>_cli replay find <folder|demos.json> [<word>...]
```

`replay find` takes the DEMOS page's words (`map:dm3`, `score:>50`, `2004-03`, `-bots`) and lists the demos
they are found in. It reads only the end of a `.ged`, not the recording. `--embed` writes the
description into the demo itself: a `.ged`, or a game's own demo where its reader has an `embed`
(`metadata::DemoReader`). The file is written whole beside the old one, takes its place and keeps its time.

A demo series (`.geds`) is listed entry by entry, `night.geds!/2-dm2.ged`. Each time a match ends, a server's
recording also writes what it can tell so far into its track `metadata` (`kRecordMetadataTrack`), so a
recording that breaks off still lists the matches that had ended. The recorder fills in who was on the
server and when, the mode and the winner; a game gives `plain_name` and what only it knows
(`demo_match`).

The standard's version is the first thing in every one of these files. `tests/golden/demo_metadata/`
keeps a sidecar, an index and a `.ged` of every version released, and `replay_metadata_own_test` reads
them all: raising `kVersion` means adding a folder there, never changing one.

`--write` keeps `<demo>.json` beside the demo. The index takes such a file in place of the demo when
its `sha256` is the demo's, so that a person's corrections stay; a `.ged` that describes itself is believed over it. A `demos.json` that is no index is
never written over. `ge` reads `.ged` files; a game's CLI reads its own formats too, once it lists
its readers (`Spec::demo_readers`).

## A recording's name (M91)

Every recording a game or a server keeps is named by a template the player sets, its {words}
filled from the match (`engine/replay/demo_name.hpp`, `fill_demo_name`): `demo_name_pov` for a
recording of one player's view, `demo_name_multiview` for one of every player (a server's, a
broadcast's). Their defaults (`demo_name_defaults.hpp`, which a settings struct includes with no
more than `<string_view>`) put the date first so a folder sorts by it, then who played, the map and
the mode:

| Template | Example |
| --- | --- |
| `{date}_{versus}_{map}_{mode}_pov-{player}` | `2026-11-15_clan9_vs_deathrow_e1m2_4on4_pov-nikodemus` |
| `{date}_{versus}_{map}_{mode}_multiview` | `2026-11-15_clan9_vs_deathrow_e1m2_4on4_multiview` |
| (the same, a duel) | `2026-11-15_me_vs_you_dm4_duel_pov-me` |
| (the same, a free-for-all) | `2026-11-15_ffa_dm4_pov-me` |

- **The words.** `{date}` (YYYY-MM-DD), `{time}` (HH-MM-SS), `{year}` `{month}` `{day}` `{hour}`
  `{minute}` `{second}`, in the recorder's local time; `{map}`, `{game}` (the game's folder),
  `{mode}`, `{server}` (its name); `{player}` (the recording's player), `{pov}` (`pov-<player>`, or
  `multiview`); `{team}` (the player's side), `{enemy}` (the first other side), `{teams}` (every
  side joined by `_vs_`), `{versus}`: the teams, the player's first (`clan9_vs_deathrow`, three or
  more all of them); two players without teams by name (`me_vs_you`); three or more `ffa`; one
  `solo`.
- **The mode** is the game's own word when it says one (duel, tdm, ctf), else read off the sides:
  `4on4` for two teams of four, `1on1` for two players, `ffa`, `solo`; nothing when nothing tells.
  A word `{versus}` already says (ffa, solo) is not said again, so `{mode}` drops out there.
- **Empty words fold away**: the `_`s round them fold into one, and none is left at either end. A
  part in `[square brackets]` is left out whole when any word in it is empty
  (`{map}[_on_{server}]`). An unknown `{word}` stays as written.
- **A safe file name.** Every value becomes letters, digits, `-` and `.` (anything else one `_`:
  a player's coloured letters, spaces, slashes), the template's own text loses only what some file
  system refuses, and the whole name is capped at 120 characters.
- **Never over another file.** `free_demo_name` takes the first of the name, `_2`, `_3`... free
  for every extension the recording may take (a server's match `.ged` and the series it may join,
  `.geds`). A server's `sv_demo_prefix` and `sv_demo_suffix` still go round the name.
- **Who names what.** The dedicated server names each `sv_autorecord` match by
  `demo_name_multiview` at its start, the sides and mode off its status record
  (`engine/server/autorecord.hpp`, `match_record_stem`); a series takes its first match's name. A
  game's own recorders (a client's record command, a match recorded by itself, a server's
  recordings of each player's view) fill the same templates from what they know.
- **Shooter's Edge's own recorders** (M91b). `easyrecord` with no name and each match recorded on
  its own (`match_auto_record`, on a server joined or a match hosted) fill `demo_name_pov` from the
  match: the teams with `teamplay` on (else each player a side), the match's kind as the mode word
  (duel, 2on2, 3on3, 4on4, tdm, ffa, solo, coop); a taken name becomes `_2`, `_3`...

### The roster over a recording (M106h4b)

A recording of every player can show a line a player over the picture, shaped by a pattern the
viewer writes, and the viewer can pick whom to watch by a piece of a name
(`engine/replay/roster_layout.hpp`). The game keeps what each field prints, its settings' names and
its default pattern; the engine reads the pattern, lays out the lines and finds the seat.

- **The pattern.** `%` opens a field: an optional `-` (pad on the right), an optional width, then a
  letter (`read_pattern`). Every other character is printed as written. A field the pattern's end
  cuts short ends the line; an unknown letter drops its field. A value is padded to its width and
  never cut.
- **The lines.** `roster_lines` gives a line for each named, playing seat in seat order, with an
  optional heading line first in the same columns (`heading_word`), drawn in the warning colour.
  It gives none at all for one player's own recording or at the intermission.
- **Watching by name.** `plain_name` turns a shown name into plain text: high bits off, colour codes
  left out, separators turned into underscores, small letters, ends trimmed. `seat_by_text` picks
  the playing seat whose plain name holds the text earliest; on a tie the lower seat wins.

### The viewer's face (M106h4c)

What a person watching a recording drives is the same in every game
(`engine/replay/viewer_face.hpp`, `viewer_step.hpp`, `viewer_words.hpp`). The game keeps its
recording format, how it seeks and plays a step, its highlight scan, and the words a player reads.

- **Settings and asks.** The speed, the two skip lengths, when the bar shows, the followed slot,
  the smoothing, quiet jumps and how often a copy is kept for going back; the paused flag. A key,
  the bar or a typed word leaves an ask for the next step: a time, a skip, highlight hops, the
  end, or a share of the length.
- **Keys.** Space or K pauses; Right/L and Left/J skip; Up and Down step the speed along 0.25, 0.5,
  1, 2, 4 and 8 (a typed speed steps to the nearest rung); Page Down/N and Page Up/P hop highlights;
  Home and End go to the start and the last second. Any of them keeps the bar up three seconds.
- **The bar.** It shows always, never, or for three seconds after the pointer moves or a key
  (and while paused). On it, a press on the button pauses and the end of a drag seeks; a press
  held from before the bar showed is not new.
- **One step** (`plan_step`): a share (once a scan knows the length), the end (two seconds short;
  not when that is too near), a skip from the seek already asked or the playhead, the hops one at
  a time, then the seek held half a second inside the recording. The game is told what to say
  (`StepNote`), whether to stop at an intermission on the way, and whether to print what it passes.
  A seek an intermission cut short pauses there (`pause_after_seek`).
- **Words.** `demo_speed`, `demo_track`, `demo_pause`, `demo_seek` and `demo_jump` (a time as
  seconds, minutes:seconds or hours:minutes:seconds; a sign makes a jump a skip), `demo_jump_end`,
  `demo_skip`, `demo_next`, `demo_prev` and `demo_highlights`. There are five settings bound to the
  face. The bar's title, the overlay clock and its place, and the highlight list's lines are
  helpers beside them.

## The recordings library (M149)

A player's recordings lie in a few folders and count in the thousands, and a file's name says little.
`RecordingLibrary` (`engine/replay/library.hpp`) knows what is in them. A game gives it a reader of its
own recordings (path in, `RecordingFacts` out: map, players, teams, scores, when, how long); the rest
is any game's.

- **Beside the game.** The walk and the reading are side work at the lowest priority
  (`engine/core/side_work.hpp`), four files at once, since a reader may unpack a whole match. The menu
  asks `rows()` every frame and gets the same unchanging list until there is a longer one. During a
  match `pause(true)` begins no file.
- **Listed first, read after.** The walk puts every file in the list by name; then they are read,
  newest first. A file written within the last five seconds waits: it may still be growing.
- **Known by size and time.** The index (`<game>.recordings`) keeps what was read. It is replaced
  whole, now and then during a long scan and at its end. Damaged, or from another reader version, it
  is no index and everything is read again. A folder that does not open now keeps its recordings in
  the index, unlisted. A game whose reader also looks at a file beside the recording (`duel.rec.json`,
  a folder's list) gives `set_beside`: a number for what lies there, kept in the index, and a
  recording whose number changed is read again.
- **Another game's files.** Games may share an ending or a folder. The reader answers false with
  `ReadState::elsewhere`, and the file is known, not opened again, and in no list, search or count.
  In a folder that has shown one, a file not read yet is listed only once it is known to be this
  game's.
- **The search** (`library_search.hpp`) takes a player's words: each must be found, a part is enough,
  capitals and accents do not matter; `map:`, `player:`, `team:`, `date:`, `score:` and others look in
  one place, `-` leaves out. `9 vs dr` (or `v`) asks for the two against each other
  (`library_versus.hpp`) and puts the surest first (`RecordingHit::how`): whole names on two sides,
  then a file's name that says so (`9vsdr`, `dr-vs-9`), then the same with more grown on to it
  (`nikn9vsdr-1`), then a folder that does, then parts of names, of four letters or more. A date is read in the ways people write it, whole or in part, the day
  first (`2022`, `05/2022`, `14 may 2022`, `2021..2023`; `library_dates.hpp`), and is one more way to
  match: `2022` also finds a team of that name. All words are written out in plain letters when a recording is read, all
  in one run of text, and a word is looked for by its rarest letter. The orders are worked out with the
  list, so nothing is sorted while a player types.
- **The player's marks** (`library_marks.hpp`): favourite, tags, a note, how far it was watched and
  when. One file for all games in the preferences folder, a JSON object a line, never in the
  recordings themselves. A mark is its recording's by file name, whatever folder or packing, and by map
  and start where two share a name. The search finds tags and notes, `is:favourite`, `is:new`,
  `is:started` and `is:watched`, and two orders go by them. `demo_favourite`, `demo_tag` and `demo_note`
  change them from the console; a menu sets `watched_ms` and `seen_s` when it plays one.
- **What belongs together** (`library_groups.hpp`), worked out with the list (`rows.groups`). Copies
  are one match recorded more than once: map, mode, scores and players the same, started within ten
  minutes; or the same map and players at the same time (both say when, and they lie over one another
  for a minute or most of the shorter), since a player's own recording begins late or stops early.
  Names alone join nothing, and one pair of eyes at two times is two matches. The best is first
  (everybody's view before one player's, then the larger file). A series
  is matches in a row between the same two teams or duellists, no more than 45 minutes from one's end
  to the next's start, with the maps each side won. Only a start the recording itself tells counts.
- **The player's own matches** (`library_record.hpp`). `MyMatches` holds the names a player goes by; a
  game sets them and hands it to the search, which then finds `is:mine` (or just `mine`), `is:won`,
  `is:lost` and `is:drawn`. `my_record` counts them: won, lost, drawn, frags and deaths in all, by map
  and by opponent, a match with copies once.
- **Settings.** `demo_folders`, `demo_folder_add`, `demo_folder_remove`, `demo_find` and `demo_index`
  (`library_settings.hpp`). The game's own folders are always searched and never written there.

Measured (`labs recordings`, -O2, the container's four cores, 10,000 recordings, 4 MB of words): the
index read in 13 ms, the list made in 16 ms on the library's thread, a search about 1 ms a word.

## Recordings on the net (M149i)

`NetRecordings` (`engine/replay/net_recordings.hpp`) lists the recordings of the sites a player added
and fetches the one he asks for. `demo_sources` holds the sites, `;` between them. A word in front
says what an address is:

| Address | What it is | Its list |
| --- | --- | --- |
| `hub:HOST` or `hub:HOST:PORT` | a hub (`docs/hub.md`), and the relays it knows | `/v1/demos`, page after page |
| `relay:HOST:PORT` | a TV server's own recordings | `/demo_filenames`, or `/demo_filenames.txt` |
| `archive:ITEM` or `archive:ITEM/FOLDER` | an item of the Internet Archive | its metadata |
| `github:OWNER/REPOSITORY`, then `@VERSION`, then `/FOLDER` | a repository | its tree |

A game may have words of its own (`SiteReading::own`) for sites with too many recordings to list: such a
site is asked for what the player looks for (`AskedSiteKind::find`, `NetRecordings::look_for`).

An address with no word is a hub's; a page's address at one of the two known sites is understood. A
hub is asked over https first; one with a port that answers as no hub is tried as a relay.

- **Asked when looked at.** No site is asked before `open`, and none more than once in ten minutes.
  A request carries nothing of the player's. A game may hand in a proxy.
- **Asked a question.** A site of a game's own kind is sent the search as it stands, once it has stood
  still for a second, and the same words not again for ten minutes. Its answer takes the place of the one
  before. Headers its requests need go to that address alone, and into no line, file or error.
- **Known sites** (`SiteReading::known`) are offered while an address is typed, UP and DOWN going through
  them; none is asked before the player adds it. `set_sites` puts others in the setting's place for now.
- **Archives.** At an item or in a repository an archive is looked into where it lies, by asking for
  its directory alone (`vfs::list_zip_in`), and one recording is taken out of it by its own bytes. A
  game hands in the kinds of its own (`ArchiveKind`). Past 64 archives at one site the small ones are
  not looked into.
- **An archive at an item that is no zip** (a `.tar`, or a zip of 4 GB and more) is listed by the
  page archive.org makes for it, `download/<item>/<archive>/`, and what is in it fetched by itself
  from below that address. A zip in it cannot be looked into first: it is a row under its own name,
  and becomes the folder `<zip's name>/` with each of its recordings (`files_of`).
- **Lists are kept** in the folder `NetRecordingsSetup::cache`, since such a page takes the site up to
  a minute: an item's and a repository's for a day, a hub's and a relay's for ten minutes.
  `ask_again` passes over them.
- **A fetch** is one at a time, beside the game, and goes on while the page is closed. The file is
  `.part` until its size, the digest the site gives and its packing are right.
- **Where it goes.** `net-demos/<site>/<folder>/<file>`, in letters every system takes. A hub's file is
  named by its match: `<server>/<date> <time> <mode> <map>`, in UTC. The game puts `net-demos` among
  the library's own folders, so the file is one of the player's from then on and its row on the net
  is gone while it is there.

`tests/replay_recording_site_test.cpp` holds the addresses, lists and names;
`tests/replay_recordings_page_net_test.cpp` and `tests/replay_net_archive_test.cpp` and `tests/replay_net_asked_test.cpp` fetch from a
server of their own. No test asks a site.

## Timedemo (M85)

`timedemo 1` set when a recording starts plays it as fast as frames can be drawn: each drawn frame
shows the recording's next frame, not the wall clock's share of it, so every machine draws the same
frames and the time they took is the measurement. The first frame after loading starts the clock and
is not counted; at the end the console says "<frames> frames, <seconds> seconds: <fps> fps"
(`engine/replay/timedemo.hpp`: `TimeDemo`, `timedemo_line`, `add_timedemo_cvar`). A game steps its
own playback by a recorded frame while `TimeDemo::active()`.

## Drawing between frames (M106h4d)

A recording holds the world a few times a second; the picture is drawn many more times than that.
`engine/replay` places the moving parts of the newest frame at the picture's own time, the same way
for every game, and the game keeps only what its frames hold and how its own scene is drawn.

- **The frames held** (`blend_frames.hpp`): `BlendFrame` is one frame as a game reads it (the time,
  the level, the followed body, the view, the players, the things, and a pointer to the game's own
  scene). `FrameRing` keeps the frame before, the older, the newer and one peeked ahead, and says
  which pairs meet: the same level, time moving forward, no cut between, and a span of at most a
  quarter second (`kLongestSpan`).
- **The same body** (`carries_player`, `carries_thing`): a player is drawn between two frames only
  when both have it, it moved under 150 units, and it neither got up from a corpse nor burst into
  gibs; a thing when both have it with the same model and it moved under 200 units.
- **The clocks**: `EvenTime` evens a client recording's coarse stamps into a steady time and
  starts again after a stall or a jump. `settle_player_offsets` gives each player an own time offset
  of at most 16 ms from its speed and its move, so a player whose packets came late or early is
  not drawn jerking.
- **Strides** (`ThingStrides`): a body that moves in steps, such as a monster walking, glides
  across the whole gap between two of its steps instead of a single frame span.
- **The curve** (`blend_curve.hpp`): angles take the short way round (`turn_between`); with the
  curve on, values ride a cubic through the frames either side, its slope at each frame held to
  three times the slower side and zero where the move stops or turns back (`knot_pace`).
- **The picture** (`blend_picture.hpp`): `picture_at` copies the newest frame and places its
  players, things, view and the game's scene at the picture's time, by `BlendSettings` (the curve,
  strides, one player's own recording) and two hooks for the game's own scene. It never writes the
  frames it reads, and `BlendCounts` says how far it went and what it had to snap.

Each game's recordings switch onto it next.

## Spectating by inputs (M23f)

The deterministic engine has a far cheaper broadcast than video: stream the INPUTS. A player's
game (or a dedicated server) sends the input log as it grows to a relay over `engine/net`, with a
delay so a spectator cannot help a team; spectators step the run themselves and watch it from any
camera, at a few bytes a second per player. A late joiner takes a snapshot (the replication of
M17f) and the inputs after it; relays fan out to more relays for a large audience. For Shooter's
Edge this is the native multi-view demo stream; Quake's demo formats are read and
written by that game (M18h). A test: every spectator's digest equals the player's at the same
step, through every preset of the simulated network.

## Filming a recording (M106h4e)

Any game's recording becomes a video with its sound, or an animated GIF, by one run in
`engine/replay` (`film_clock.hpp`, `film_run.hpp`). The game hands it calls, never its world: read
the next recorded frame (and say whether a level started or the recording ended), load a level,
draw one picture at the size asked, keep the level's lasting sounds going, and start a frame's
sounds and voices on the engine's synth. Its camera choice runs before each read and its highlights
are asked for when the clip is a highlight's.

- **The ask** (`FilmOptions`): the file (its ending picks .mp4, .webm, .mkv or .gif; none keeps the
  bytes in memory), the container and codec, the size (1280 by 720) and rate (30), the clip (a
  start and a length, or a highlight's number from 1), a GIF and its width (480), and the looks
  (sound, drawing between frames, the curve). An odd or empty size, no rate or a GIF under 16
  pixels wide is refused before anything is read, naming what was asked.
- **The timeline** (`FilmTimeline`): the recording's own time as video time. It only grows; each
  frame read adds its own step, a quarter second at most, and nothing at a level's first frame, so
  a stall or a new level costs the film at most a quarter second.
- **The pictures**: picture `k` is at the clip's start plus `k` over the rate. Frames are read
  until the timeline reaches it; the end of the recording stops the film without it, and the
  clip's length stops it at the first picture past. The game draws it with the lead the timeline
  holds over it (`FilmPicture::lead_s`), to take off every clock the drawing reads.
- **The sound**: for a video with sound, each frame read keeps the lasting sounds going, then, from
  the clip's start on, the synth renders up to the frame's sample (`film_sample`) and the frame's
  sounds start there, so sound and picture agree within a frame however slowly the film runs. The
  level's sounds play under the voices (0.5 and 1.5 by default).
- **A highlight's clip**: one frame is read with nothing heard, the game's highlights are asked
  for, and the clip becomes that highlight's window; a number past the list is refused, saying how
  many there are and whose.
- **A GIF**: no sound; each picture shrunk to the GIF's width and kept, then encoded at a delay of
  at least two hundredths a picture. A clip with no pictures is refused with the recording's length.
- **The report** (`FilmReport`): pictures, seconds, levels, frames read, the sounds started and
  missing, the voices, the bytes, the container and codec, and the clip's start, end and words.

Each game's demo video moves onto it next.

## Discord (M23g)

Discord shows what a friend is playing (Rich Presence) and lets them ask to join or watch. The
engine reaches the Discord client over its local IPC (a named pipe on Windows, a Unix socket in
the temporary directory elsewhere: a handshake, then JSON frames with a length header), which needs
no SDK: the activity (what, where, since when, the party's size), and the join and spectate
secrets, which open a session lobby (M17d) or a spectator stream (M23f). It is a backend of
`engine/services` (M20, built with those rows), beside the store's, so a game sets its presence once and every service
that shows one shows it. Discord's Social SDK (friends, lobbies, voice through Discord) is
proprietary, downloaded under Discord's terms and never committed; it is a later row only if a
game needs more than presence. The game's Discord application id is an identifier read from the
environment or the game's own settings, never hard-coded in the engine.

## Labs

| Lab | Question | Row |
| --- | --- | --- |
| `replay` | Does a seek land on the same run as playing straight there, and what do the keyframes cost (bytes, a clone's time, the worst seek's steps)? | M23a |
| `replay-file` | Does a replay file round-trip, refuse another version, and does a clip play its marks? | M23b |
| `replay-cut` | Which moments did the director cut to, when, at what rate, and is each shot spaced from the last? | M23c |
| `capture` | Does a replay export decode to its frames and its sound, is the sound in sync to a frame (a click and a flash on the same step), uncompressed and as AV1 and Opus in a WebM and an MP4, does an MP4 cut short play to its last whole fragment, and what does each encoder cost a frame? | M23d |
| `capture-run` | Does Fall Line's race export with its own sound, every picture and every sample of it in the file, and is the sound never silence? How much smaller is it as AV1 and Opus, and how close to the uncompressed pictures? | M23d1, M23d2 |
| `gpu-capture-live` | Does the live capture take every frame and its sound in real time, in sync, with no frame waiting on it? | M23d3 |
| `screenshot` | How small is a screenshot in each format at a quality, how much does it lose, and how long does it take to pack? | M23k |
| `stream` | Does a stream to the lab's own ingest carry every picture through a narrowed line and recover, come back after a cut, stop at a refusal, and is the key in none of its output? | M23e |
| `replay-sync` | How near the truth does the sync place each kind of recording of a made match (server clock, shared events, players seen twice, a fast clock, a late start), and how much of the match is confirmed for a switch of eye? | M23n |
| `replay-commands` | Do the commands every player ran come back from a recording bit for bit, from the start and from any block alone, and what does a minute of them cost by the number of players? | M84a |
| `recordings` | How long do the list, its index on disk and a search take among many recordings, and does each search find what it should? | M149a |
| `spectate` | Do spectators through a relay over every network preset step to the player's digest, how late, and at how many bytes a second? | M23f |
| `se-highlights` | Which moments of a demo are worth watching again, does the finder find each one, and does the play bar show them where they happened? | M23i |
| `discord` | Against a stand-in Discord client in the lab: the handshake, the activity set and cleared, a join request answered? | M23g |

Every one runs headless on the GPU-less Linux container: the export renders on the software
adapter, the software encoder is always there, the ingest and the Discord client are stand-ins the
lab starts itself.
