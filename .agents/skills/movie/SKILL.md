---
name: movie
description: "Use for engine/movie in gameengine2 and any film (machinima, a frag movie) made in a game: the .ges film file and its reader, the plan and the moment as a pure function of time, scenes cut from recorded demos with slow motion, cameras (follow, travel, orbit, dolly zoom, focal length, focus, aperture, handheld), a film's config files per film and scene, voices, sounds and music, subtitles and .srt, the movie_ console commands, the .gesz pack, saving as an .mp4 to upload or a lossless .mov for a video editor, the movie lab, title pages with figures, fonts and charsets, transitions (dissolve, wipe, flash), rolling credits, helping a player make a film from nothing to the video, ge movie guide, check, show and pack, and what a game hands in to play films; the M197 to M199 rows."
---

# Films made in the game

The guide, for makers and for a game that takes films in, is [`docs/movies.md`](../../../docs/movies.md).
**To MAKE a film** (with a player, or for a test), read
[`consumer-skills/movie/SKILL.md`](../../../consumer-skills/movie/SKILL.md): from an idea to the video, every word
of the file with an example. `tests/movie_guide_test.cpp` fails when a word is not in it. `ge movie guide` and a
game's CLI print it for a player's own agent.

This is how to change `engine/movie/` (`ge_movie`, `ge::movie`, no GPU, simulation code).

| File | What |
| --- | --- |
| `script` (`script_blocks`, `script_words`) | The `.ges` read; every bad line named at once |
| `stage` | What a game answers: figures, effects, ways, sounds, recordings |
| `footage` | A recording's players, and a scene's clock over it (`Stretch`) |
| `plan`, `tracks` | Every line put on the clock: tracks, shots, words, cues |
| `flights` | What is shot: bent, homing, thrown or out of a recording; the lively camera's swing |
| `faces`, `script_faces` | Smiles, looks, blinks, limbs bent: layers over time; the bending is `engine/face` and `engine/ragdoll/posture` (lab `face`) |
| `moment` | The film at one time, from the plan alone |
| `look` | Config files, sifted and lent for a while |
| `page` | Pages, titles in and out, transitions, at a time |
| `art` | The film's fonts and pictures, read once |
| `soundtrack`, `words` | Cues on the synth; the fade, bars and text over the picture, `.srt` |
| `film`, `pack`, `pack_list`, `deck` | Saved as a video; the `.gesz`; its `files.sha256`; the console commands |
| `shots` | Which times to look at; stills and the labelled sheet |
| `lens` | The field of view, turned for an upright picture; a shot of several kept whole |
| `motion`, `motion_controls` | A player's run as text (`.motion`) and as an actor's steps; made of a controls recording (`controls film`) |
| `acting` | Walks, jumps and such a run laid on the film's ground |
| `hits` | Deaths by a shot that never came near whoever died |
| `practice` | A made-up hall, a film and a recording, for the lab and the tests |

## Rules

- **A moment keeps nothing.** What a picture depends on is worked out from the plan and the time. A
  camera's move that builds on an earlier one asks for the pose at its own start.
- **A new direction** is a `Verb` (script.hpp), its words in `actor_verb`, `camera_verb` or
  `direction` with the refusal that lists it, its time in plan.cpp, its effect in moment.cpp, a line
  in docs/movies.md and an example in the guide, and a use in a practice film so the lab sees it.
- **No `<cmath>` transcendentals** in script, plan, moment and footage: `core::libm`.
- **A film is a stranger's file.** Nothing in it runs a command, names a file outside its folder or
  sets anything but the look.
- **A plan is not copied or moved**: its tracks point into its own script and stage.

## Look at it

`make lab LAB=movie` (`--film=cuts` the one from a recording, `--film=pages` title pages and transitions, `--file=` your own on the practice
stage): jumps, sliding feet, camera jolts, a storyboard. `--save=/tmp/x.mov --size=640x360@30` saves it
as `movie_save` would; `ffprobe` and `ffmpeg -v warning -i x.mov -f null -` read it back.

`movie_trace <film>` in a game (`Trace`, trace.hpp) says what looks wrong before anyone watches: run it
on a film before showing it, and after every change to moment.cpp. Its rows come from `moment_at` and
the game's `MovieHost::drawn`; a fault it cannot see yet is a new kind there, with a test that has it.

`movie_map <film>` (`FilmMap`, film_map.hpp; drawn by film_map_draw.cpp) is the same from above and from the
side: everyone's way, the camera's with its wedge, the times. Look at it before saving a film. The lab
draws it of its own film (`from-above`). The game lends its overview through `MovieHost::above`; the
lines come from `moment_at`, the recording's players and `drawn` (what goes off on its own: a rocket).

`movie_save` on Linux makes AV1 with Opus, which many phones do not open: before sending such a film to
a person, turn it into H.264 with AAC by the `ffmpeg` line in docs/movies.md § Saving it.

**Upright** (`Script::upright`, sizes from `capture/phone.hpp`) is the same film with the camera turned
on its side. After a change to cameras or words, draw a film's cuts both ways (`movie_sheet <film> cuts`
and with `upright`) and run `movie_trace` both ways. Text there is a share of the WIDTH.
