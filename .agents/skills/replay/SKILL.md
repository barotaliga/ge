---
name: replay
description: "Use for engine/replay in gameengine2 and anything that watches a run again: a game's Run::clone (the keyframe), the keeper and its thinning policy, the replay player's seek in a step budget, the transport (play, pause, speeds, skip, frame step), the replay file with its marks, clip and game version, the replay index, the live recorder and the instant replay, the director and its highlight reel, highlights found by a game's rules and the play bar's markers (engine/replay/highlights, engine/ui/play_bar); later spectating by inputs and the video export (docs/replays.md, rows M23a-M23i)."
---

# Replays

`engine/replay/` (`ge_replay`, namespace `ge::replay`) watches a run again from any moment. The
design is `docs/replays.md`; the rows are M23a–M23h in `docs/goals.md`. The one idea: a run is
its setup and its inputs (the input log, `engine/play/inputs.hpp`), so a replay is that log
stepped again through the game's own `Run`, never a recording of positions or pixels.

| File | What |
| --- | --- |
| `replay/keep.hpp/.cpp` | The keyframes: `Run::clone`s taken every `every_s`, thinned by age band on fixed multiples; the nearest copy at or before a step |
| `replay/player.hpp/.cpp` | The player: the log opened from its setup and stepped off its keyframes to any step, in a budget of steps a frame |
| `replay/transport.hpp/.cpp` | The transport: play, pause (the end pauses), four speeds, skip, frame step, seek; pure state over the step count |
| `replay/file.hpp/.cpp` | The replay file (`*.ge-replay`): the input log with marks, a clip, the game's version, the date; its text, `plays_on`, save and load |
| `replay/index.hpp/.cpp` | The index: a directory's replay files as list rows for a menu's browser, a broken file a problem line |
| `replay/library.hpp`, `library_rows`, `library_search`, `library_dates`, `library_marks`, `library_index`, `library_groups`, `library_record`, `library_settings` | The recordings library a demo menu lists and searches: a player's folders walked and read beside the game by the game's own reader, the immutable list, the search words and dates, the player's marks (favourites, tags, notes, how far watched), the index on disk, `demo_folders` and `demo_find` (docs/replays.md § The recordings library) |
| `replay/net_recordings.hpp`, `recording_site` | Recordings on the net: the sites a player added (`demo_sources`: hub, relay, archive, github), their lists, one fetched and checked beside the game (docs/replays.md § Recordings on the net) |
| `replay/director.hpp/.cpp` | The director: marks ranked and spaced into a cut of shots by the game's `ShotRule`s; the reel's clock over the shots at their rates |
| `replay/highlights.hpp/.cpp` | Highlights: a game's rules (`HighlightRule<Event>`) over its own events, finished by the engine (scored, windowed, one subject's, merged, best of, time order); the jump to the next; the director's marks |
| `replay/moment_feed.hpp/.cpp` | A live match's highlights: the game's rules run again as events come, each moment handed out once it is settled |
| `replay/action_replay.hpp/.cpp` | An action replay: a moment as parts, slow round its beats, far beats' gap cut; the head that plays them |
| `replay/live_view.hpp/.cpp`, `live_view_face.cpp` | Action replays over a live match (`live_step`: pause, rewind, back to live) and a recording (`recording_step`: it waits); the next automatic replay; keys, words, the tag |
| `ui/play_bar.hpp/.cpp` | The play bar: a seek bar with highlight markers, playhead, tooltip, clock, speed; the pointer's drag and release; drawn into a draw list |
| `replay/live.hpp/.cpp` | The live run: a session that keeps keyframes and marks; the instant replay lent the live keeper and handed back |
| `capture/ebml.hpp/.cpp`, `capture/matroska.hpp/.cpp` | The muxer: EBML elements; a Matroska / WebM file of a video and an audio track, clusters cut at keyframes, the seek head, cues and duration patched on close |
| `capture/mkv_read.hpp/.cpp` | The reader the tests and labs take a file apart with: tracks, blocks, clusters, cues, seek head |
| `capture/yuv.hpp/.cpp` | RGBA to I420 and back, BT.709 limited range in integers |
| `capture/av_export.hpp/.cpp` | The A/V clock: pictures on the frame clock, the synth rendered to each step's sample before the run's sound hears it, the file interleaved by time |
| `capture/sync_fixture.hpp/.cpp` | A game that flashes and clicks on the same steps, with its sound |
| `capture/codecs.hpp/.cpp` | The AV1 (libaom) and Opus (libopus) encoders and decoders as packets, the `av1C` record; stubs when `GE_ENCODERS` is off (`cmake/Codecs.cmake`) |
| `capture/interleave.hpp/.cpp` | The encoded pictures and sound held and written in time order; a picture fed to the encoder is still to come until its packet is out |
| `capture/live.hpp/.cpp` | The live capture: the mix tapped into a lock-free ring whose sample count is the clock, frames stamped on it, pictures handed in by a swap, a worker that encodes and writes |
| `gpu/readback_ring.hpp/.cpp` | The live capture's ring of readbacks: a frame copied back with no stall, oldest first, a capture with every slot in flight dropped |
| `capture/platform_audio.hpp/.cpp`, `capture/packet_sink.hpp` | AAC by the system's own encoder (none on Linux); where the live capture's packets also go |
| `broadcast/` (`docs/replays.md` § Broadcasting) | A live capture sent to a video service: `stream_key` and `key_store` (the secret), `rtmp`, `flv` (the wire), `bitrate`, `stream`, `live_stream` (the queue, the drops, the reconnects, the thread), `broadcast_cfg` (the settings), `ingest`, `ingest_server`, `trial` (the lab's own service) |
| `play/game.hpp`'s `Sound`, `SoundSpec`, `GE_SOUND` | The run's sound on the play contract; Fall Line's is `games/fall_line/sound/play_sound.hpp` |

`tests/replay_walker.hpp` is the toy game the replay tests share (a walker on its own seeded
stream, its log and the straight digest).

**Read [`references/traps.md`](references/traps.md) first**, its section on your subject: writing, converting and watching recordings, TV.
Each line there cost someone a round.

## Rules

- **A seek lands on the straight run.** A run sought to step `s` has the digest and the state of
  the run played straight to `s`. Any change to the keeper, the player or a game's `clone` runs
  `make lab LAB=replay` before and after: `mismatches` must stay 0
  (`tests/replay_player_test.cpp` on a toy game, `tests/fall_line_play_test.cpp` on Fall Line).
- **A game's clone copies everything a step reads or writes**, its streams' positions, its
  pilot's hands and its digest included, and shares only what no step writes (the map, the runs'
  lines). A part the clone misses shows up as a mismatch at the first seek that starts from a
  keyframe. The clone's trace is off (`Run::trace(nullptr)`).
- **A keyframe is never stepped.** The player clones the keyframe it starts from, so the same
  keyframe serves the next seek.
- **The kept set is a rule, not a history.** `keeps(k, step, newest)` decides it from the policy
  and the newest step alone; spacings are whole multiples of the band before them
  (`policy_problem` says which is not), so a copy dropped is never wanted again.
- **The transport reads no clock.** The app hands `tick` the frame's seconds; a test hands it
  numbers. A seek's stepping is paid out with `Player::advance(budget)`, never in one frame.
- **What a keyframe costs is measured, not guessed**: the `replay` lab's `clone-bytes` (the
  counting allocator), `clone-ms` and `worst-seek-steps`. A game whose clone grows past a few
  hundred kilobytes shares more of what its steps never write.
- **The instant replay lends the keeper, never copies it.** `Live::watch` moves the live
  keeper into a `Player` (which starts from its copy at step 0, so no run is opened again) and
  `resume` moves it back; the live run is never stepped by the replay. The `replay-file` lab
  checks every step of every instant replay and the live run's digest after it.
- **A change that moves what a log plays to raises `GameSpec::version`.** The file carries it and
  `plays_on` refuses another, naming both; the `replay-file` lab's `refused` holds the wording.
- **The director is the engine's, the moments are the game's.** `plan_cut` knows no kind: a
  game hands it marks and a `ShotRule` a kind (lead, hold, rate, scale, lens). Fall Line's are in
  `games/fall_line/sim/moments.hpp`; a change there or in `plan_cut` runs `make lab
  LAB=replay-cut` before and after: every flight cut and opening before its lip, no spacing fault,
  `mismatches` 0. A reel is played off the live keeper (`Live::watch`), never a fresh player that
  would step the whole race again at its first cut.
- **A run's sound lands on its step's sample.** A step's sound starts at
  `round((step - from) * rate / hz)`: the export renders the synth up to that sample before
  `Sound::step` hears the step, and each picture's sound is muxed before the next picture. Any
  change to `av_export`, `record`'s mkv path or a game's `Sound` runs `make lab LAB=capture`
  before and after: `late`, `early` and `unshown` 0, `sound-off-ms` under 0.1; Fall Line's runs
  `make lab LAB=capture-run` too (the sound never silence, every picture and sample in the file).
- **Highlights are the engine's, moments are the game's.** `finish_highlights` knows no kind: a game
  hands it its rules' findings and a `HighlightKind` a kind. Shooter's Edge's are
  `games/shooters_edge/client/demos/demo_highlights.hpp`; a change there or in the scan runs `make lab
  LAB=se-highlights` before and after (every scripted moment found: `highlights.<kind>` counts), and
  once with `--file=<a real recording>` to see what it finds in a real match. The play bar keeps no
  clock: the app hands it the playhead and acts on what `play_bar_pointer` answers.
- **The live capture never makes a frame wait.** The game's thread only stamps, requests a copy
  and swaps buffers (`Live::stamp`, `ReadbackRing::capture`/`poll`, `Live::picture`); the audio
  thread only copies into a lock-free ring; everything slow is the worker's. A frame that finds
  no free slot or a full queue is DROPPED and counted, never queued without bound. The clock is
  the tap's sample count, so the sync is the device's, not the wall clock's. A change to
  `live.cpp`, `interleave.cpp` or `readback_ring.cpp` runs `tests/capture_live_test.cpp`,
  `tests/gpu_readback_ring_test.cpp` and `make lab LAB=gpu-capture-live` before and after
  (`frames.in-file` equal to the frames handed in, `sync.worst-lag` under a frame,
  `capture-call.max` far under a frame).
- **The stream key is shown nowhere, and nothing here connects to a real service.** Text from a
  server passes `redact`; no setting or command takes a key; tests and labs stream to
  `broadcast::IngestServer` on loopback only. A change under `broadcast/` runs `ctest -R broadcast_`
  and `make lab LAB=stream`, which fails if any of its output holds the key.
- **The muxer's bytes are pinned.** `tests/capture_matroska_test.cpp` pins one small file's hash;
  a deliberate change of the layout rewrites it and says why in the PR. The file must still read
  when cut at a cluster's end (a crash), and ffmpeg must decode what the labs write.
- **A compressed export is interleaved by time and its numbers are measured.** With `--codec=av1`
  an Opus packet covers 20 ms whatever the frame rate, so `AvExport::interleave` holds a picture
  until no packet still to come can start before it; the encoder's delay is the track's
  CodecDelay, so the decoded sound still starts on its step (within 3 ms: Opus smears a click).
  An encoder's bytes depend on the machine and its threads, so every AV1 number in a lab is
  `measured` and a lab adds the same shot ids with or without the encoders (the digest must not
  depend on `GE_ENCODERS`). The libraries are included by `codecs.cpp` alone; a new codec is a
  wrapper there, built by `cmake/Codecs.cmake` with a pinned archive.
- **The export is offline and steady.** It renders the synth on demand, never through the audio
  device, so the file's sound is the run's whatever the machine's speed; it plays at `--speed=1`
  only.

## Rules learned

Promoted from the lessons (`skill-reflection`): each held once in a real change, now always true.

- A game's clone is checked by seeking off it, not by comparing copies. (engine/replay/player.cpp, games/fall_line/sim/play.cpp, games/fall_line/labs/replay_lab.cpp)
- The instant replay lends the live keeper and starts from its first copy. (engine/replay/live.cpp, engine/replay/player.cpp, games/fall_line/labs/replay_file_lab.cpp)
- A reel played off a fresh player steps the whole race again at its first cut. (games/fall_line/labs/replay_cut_lab.cpp, engine/replay/live.hpp, engine/replay/director.hpp)
- A click's onset is its first non-silent sample, not its first loud one. (tests/capture_av_export_test.cpp, engine/lab/labs/capture_lab.cpp, engine/capture/sync_fixture.hpp)
- An export's time is the game's CPU view, not the muxer or the sound. (engine/play/record.cpp, games/fall_line/sim/play.cpp, games/fall_line/kits/mountain/picture/map_picture.cpp)
- Pick the codec whose library builds with CMake everywhere. (cmake/Codecs.cmake, engine/capture/codecs.cpp)
- A picture fed to an encoder is still to come until its packet comes out. (engine/capture/interleave.cpp, engine/capture/live.cpp)
- A real-time lab's timing checks hold on a starved machine, or they flake. (engine/lab/labs/gpu_capture_live_lab.cpp)
- A file cut short keeps its whole fragments; a player plays further, and a cut at half proves nothing on a short file. (engine/capture/mp4.cpp, engine/capture/mp4_read.cpp, engine/lab/labs/capture_lab.cpp)
- A timing test bounds the typical call, never the slowest one. (tests/capture_live_test.cpp)
- The screenshot gallery and its page are the engine's; a game opens it with its menu's style. (engine/capture/gallery.hpp, engine/capture/gallery_page.hpp)
- An encoder that names its parameter sets only with a packet is probed at open. (engine/capture/videotoolbox.cpp, engine/capture/video.hpp)
- A keyframe's cost is the models learning again, so make them learn fast. (engine/replay/codec.cpp, games/shooters_edge/client/demos/demo_v2.cpp)
- A player's view off a recording is checked against the live game's bytes at every frame. (engine/server/playback.cpp, engine/server/sample.cpp, tests/server_record_test.cpp, engine/lab/labs/server_record_lab.cpp)
- A stream that already has a late viewer's catch-up has its keyframe for free. (games/shooters_edge/games/q1/net/qw_game_tv.cpp, games/shooters_edge/games/q1/net/qw_mv_state.hpp, engine/server/record.cpp)
- The tree's libaom is realtime only, so a still is a realtime keyframe. (cmake/Codecs.cmake, engine/capture/codecs.cpp, engine/capture/still.cpp)
- A new game's demo reader sets the state's module and keeps its own state in the demo's box. (games/shooters_edge/client/demos/demo.hpp, games/shooters_edge/client/demos/demo.cpp, games/shooters_edge/CMakeLists.txt)
- Speed a demo up through its speed, never by scaling the frame's wall time. (games/shooters_edge/client/demos/demo_playback.hpp)
- Text that repeats the state is predicted from the state, not from the text. (games/shooters_edge/client/demos/demo_v2.cpp)
- A recording's description of itself is `put_own` and `own_of_file`; a new `kVersion` of the metadata standard adds a folder to `tests/golden/demo_metadata/` and changes none. (engine/replay/metadata_own.hpp, tests/replay_metadata_own_test.cpp)
- The demo metadata standard (`docs/demo-metadata/`) is anyone's: it names nothing of this repository (a test holds it). What is true of `.ged` alone goes in `docs/ged/README.md`. An example in the standard is read by a test as it stands: that is how a member our writer added against the text was found.
- These files also build for the browser, where `long` is 32 bits and precheck does not look: cast an `int64_t` handed to a stream or a size, and check a new file with `.cache/deps/emsdk/upstream/emscripten/em++ -fsyntax-only -Wconversion -Wno-sign-conversion -Werror` where that compiler is there. (engine/replay/metadata_own.cpp)
