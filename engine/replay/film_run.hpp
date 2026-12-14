// A RECORDING FILMED (docs/replays.md § Filming a recording): any game's recording turned into a
// video with its sound, or an animated GIF, on the clock of film_clock.hpp.
//
// THE GAME HANDS OVER CALLS, never its world (`FilmHooks`): one that reads its next recorded frame
// and says whether a level started or the recording ended; one that loads a new level; one that
// draws a picture into the size asked; and, for the sound, one that keeps the level's lasting
// sounds going and one that starts a frame's sounds and voices into the engine's synth, counting
// them. Its camera choice (the hottest player, say) runs before each read, and its highlights are
// asked for once when the clip is a highlight's.
//
// THE RUN, in order:
//   1. The ask is checked (`film_refusal`); a video export opens, or a GIF's pictures are kept.
//   2. A highlight's clip: one frame is read with nothing heard, the game's highlights are asked
//      for, and the clip becomes that highlight's window (a number past the list is refused,
//      saying how many there are and whose).
//   3. Picture `k`: frames are read until the timeline reaches the picture's time (the end of the
//      recording stops the film without that picture; the clip's length stops it at the first
//      picture past it), then the game draws it with the lead the timeline holds over it
//      (`FilmPicture`), and it goes into the video or the GIF.
//   4. Each frame read for a video with sound: the lasting sounds first, then, from the clip's
//      start on, the synth rendered up to the frame's sample and the frame's sounds started there.
//   5. The end: the video closed, or the GIF encoded at its delay; the bytes to the file, or to
//      memory without one; `FilmReport` filled.
//
// ge:summary A recording filmed: frames read on the film's clock, pictures drawn, sound on its
// ge:summary sample, a highlight's clip, the GIF, the report
// ge:keywords replay film video export recording demo-video gif highlight clip sound synth report
// ge:keywords hooks draw read level lead
// ge:skill replay
// ge:test tests/replay_film_run_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "audio/synth.hpp"
#include "lab/raster.hpp"
#include "replay/film_clock.hpp"
#include "replay/highlights.hpp"

namespace ge::replay {

enum class FrameOutcome : uint8_t { frame, new_level, ended, failed };

struct FrameRead {
  FrameOutcome outcome{FrameOutcome::frame};
  double own_s{0};    // the frame's own clock
  std::string error;  // with `failed`
};

// What one picture is: its number, its place, and how far the frames read stand past it.
struct FilmPicture {
  int64_t index{0};
  double at_s{0};    // on the timeline
  double lead_s{0};  // the timeline past `at_s`: take it off every clock the drawing reads
  double step_s{0};  // one over the rate
  bool between{true};
  bool curve{true};
  double clip_from_s{0};  // effects that went off before it are not thrown at the first picture
};

struct FrameSounds {
  double step_s{0};  // how far this frame moved the timeline
  float effects_gain{0.5f};
  float voices_gain{1.5f};
};

struct SoundTally {
  int64_t started{0};
  int64_t not_found{0};  // sounds no pack had
  int64_t lasting{0};    // loops kept going
  int64_t voice_messages{0};
  int64_t voice_frames{0};
  int64_t voice_concealed{0};
  uint32_t slots_heard{0};  // a bit a player slot
};

struct FilmReport {
  std::string found_at, kind;  // the recording, as the game says
  int64_t pictures{0}, levels{0}, frames_read{0};
  double seconds{0};
  SoundTally sound;
  int64_t bytes{0};
  std::string container, codec;
  double clip_from_s{0}, clip_to_s{0};
  std::string highlight_words;
};

struct FilmHooks {
  std::function<FrameRead()> read;
  std::function<bool(const FilmPicture&, lab::Picture&, std::string&)> draw;
  std::function<bool(std::string&)> load_level;                 // optional
  std::function<void()> before_read;                            // optional: the camera's choice
  std::function<void(double step_s)> lasting;                   // optional
  std::function<void(const FrameSounds&, SoundTally&)> sounds;  // optional
  std::function<std::vector<Highlight>()> highlights;           // a highlight's clip needs it
  std::string highlights_whose{"everyone"};
  std::function<void(const FilmPicture&, const lab::Picture&)> took;  // optional: each picture
};

// `o` filmed through `hooks`; the sound renders on `synth` (none: no sound). False with the
// reason in `error`; `memory`, when given and `o` names no file, receives the bytes.
bool film_recording(const FilmOptions& o, const FilmHooks& hooks, audio::Synth* synth,
                    FilmReport& report, std::string& error, std::vector<uint8_t>* memory = nullptr);

}  // namespace ge::replay
