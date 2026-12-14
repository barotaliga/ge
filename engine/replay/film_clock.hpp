// THE CLOCK A RECORDING IS FILMED ON (docs/replays.md § Filming a recording): what a game asks of
// a video of its recording, checked before anything is read, and the arithmetic of the film.
//
//   - `FilmOptions` groups the ask: where the bytes go and how they are coded, the picture's
//     shape and rate, the clip (a start and a length, or a highlight's number), a GIF instead of
//     a video, and the looks (drawing between frames, the curve, the sound).
//   - `film_refusal` names what cannot be filmed (an odd or empty size, no rate, a GIF too narrow);
//     `films_gif` says whether the ask is a GIF, by its flag or by the file's ending.
//   - `FilmTimeline` is the recording's own time as video time: it only grows, each frame read
//     adds its own time's step (a quarter second at most, nothing at a level's first frame), so a
//     stall or a new level costs the film at most a quarter second.
//   - Picture `k` is at the clip's start plus `k` over the rate; a sound read with a frame lands on
//     the sample its timeline place falls on (`film_sample`), so sound and picture agree within a
//     frame whatever the machine's speed.
//
// ge:summary Filming a recording: the ask and its refusals, the timeline, picture times, samples
// ge:keywords replay film video export clock timeline picture-time sample gif clip refusal rate
// ge:keywords quarter-second level-start lead
// ge:skill replay
// ge:test tests/replay_film_clock_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace ge::replay {

struct FilmOutput {
  std::string file;           // its ending picks the kind (.gif, .mkv, .mp4, .webm); "" for memory
  std::string container;      // "" by the file's ending
  std::string codec{"auto"};  // "" uncompressed in Matroska
  int quality{30};            // AV1's number, lower is better and larger
};

struct FilmShape {
  int width{1280};
  int height{720};
  double rate{30};  // pictures a second
};

struct FilmClip {
  int highlight{0};  // from 1; 0 takes `from_s` and `most_s`
  double from_s{0};  // on the recording's timeline
  double most_s{0};  // 0 to the end
};

struct FilmLooks {
  bool sound{true};
  bool between{true};  // drawn between the recorded frames
  bool curve{true};    // and on the curve through them
};

struct FilmOptions {
  FilmOutput out;
  FilmShape shape;
  FilmClip clip;
  bool gif{false};
  int gif_columns{480};
  FilmLooks looks;
  // Loudness on the synth: what the level makes, held below what people say.
  float effects_gain{0.5f};
  float voices_gain{1.5f};
};

// What stops `o` from being filmed, as a line for the person who asked; "" when nothing does.
std::string film_refusal(const FilmOptions& o);
// Whether `o` asks for an animated GIF: its flag, or a file ending in ".gif".
bool films_gif(const FilmOptions& o);

class FilmTimeline {
 public:
  // One recorded frame read with its own clock at `own_s`; `level_start` for a level's first
  // frame, whose clock starts over. Returns how far the timeline moved.
  double read(double own_s, bool level_start);
  double at() const { return at_; }
  int64_t reads() const { return reads_; }

 private:
  double at_{0};
  std::optional<double> last_;
  int64_t reads_{0};
};

inline constexpr double kLongestFilmStep = 0.25;

// Where picture `k` falls: `from_s` plus `k` over `rate`.
double picture_time(double from_s, int64_t k, double rate);
// The sample (at `audio_rate`) a sound read at `timeline_s` starts on in a clip from `from_s`.
int64_t film_sample(double timeline_s, double from_s, int audio_rate);
// An animated GIF's delay a picture, in hundredths of a second, never below 2.
int gif_frame_hundredths(double rate);

}  // namespace ge::replay
