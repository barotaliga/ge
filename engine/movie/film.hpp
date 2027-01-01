// A FILM SAVED AS A VIDEO (docs/movies.md § Saving it): every picture drawn at its own moment and
// every sound rendered up to it, so none is dropped however slowly the machine draws, and the same
// film gives the same pictures. Two kinds:
//
//   upload   one .mp4 a video site takes as it is: H.264 (AV1 where the machine has no H.264
//            encoder), a key picture every half second, 384 kbit/s stereo, the words in the picture
//   editor   a lossless .mov (capture/editor_mov.hpp): every pixel kept, voices, effects and music
//            a track each, the words left out and written beside it as an .srt; on a Mac also
//            as ProRes, far smaller (`prores`, `prores422`, `prores4444`)
//
// The game draws; the pieces around it are here. One picture a `next`, so a window lives on.
//
// ge:summary A film saved picture by picture: an .mp4 to upload, or a lossless .mov and .srt
// ge:keywords movie film save export upload youtube mp4 lossless mov editor stems srt save-film
// ge:keywords 4k60 fixed-rate offline
// ge:skill movie replay
// ge:test tests/movie_film_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "audio/synth.hpp"
#include "capture/av_export.hpp"
#include "capture/editor_mov.hpp"
#include "movie/moment.hpp"
#include "movie/soundtrack.hpp"
#include "movie/words.hpp"

namespace ge::movie {

enum class FilmKind : uint8_t { upload, editor };

struct FilmOptions {
  FilmKind kind = FilmKind::upload;
  std::string file;  // "" in memory
  int width = 1920, height = 1080;
  double fps = 60;
  bool upright() const { return height > width; }
  std::optional<capture::ProRes> prores;  // for an editor; unset: lossless
  double from = 0, to = -1;               // of the film; negative: its end
  std::optional<bool> words;              // in the picture; unset: as the kind has it
  std::string codec = "auto";             // of an upload (capture/video.hpp)
};

// "upload", "editor" (lossless), "prores" (422 HQ), "prores422", "prores4444"; false when it is
// none.
bool read_film_kind(std::string_view word, FilmOptions& o);
// "upright" (for a phone: 1080x1920@60), "upright30", "rough", "720p", "1080p60", "4k60",
// "2560x1440@30" into the size and the rate; false when it is none.
bool read_film_size(std::string_view word, FilmOptions& o);

struct FilmHooks {
  // The world as it is at the moment, at the picture's size. The moments come in their order; a
  // cut to an earlier time of a recording is in `Moment::source`.
  std::function<bool(const Moment&, lab::Picture&, std::string& error)> draw;
  // The game's own sounds between two times of the film (a recording's shots, an effect's bang)
  // played on `effects`. May be empty.
  std::function<void(const Moment&, double from, double to, audio::Synth& effects)> sounds;
  ReadFile read;
  Art::GameLetters letters;  // the game's own, for `font <name> game`. May be empty.
};

// The moment drawn with what lies over it.
bool draw_moment(const Moment& m, const FilmHooks& hooks, const Over& over, lab::Picture& picture,
                 std::string& error);

// What a scene that dissolves or wipes in at `t` comes in over: the last picture before it, drawn
// anew for a still or a film begun in the middle of it. Empty when nothing comes in then.
bool drawn_before(const Plan& plan, double t, const FilmHooks& hooks, const Over& over, int width,
                  int height, ui::Image& held, std::string& error);

class SaveFilm {
 public:
  // `plan` outlives it. Refused when the disk has no room for the film.
  bool open(const Plan& plan, FilmOptions o, FilmHooks hooks, std::string& error);
  // The next picture and its sound; false when something failed.
  bool next(std::string& error);
  bool finished() const { return frame_ >= frames_; }
  // Closed: the file is whole. A film stopped early is one that ends there.
  bool close(std::string& error);

  int64_t frame() const { return frame_; }
  int64_t frames() const { return frames_; }
  double seconds() const { return static_cast<double>(frames_) / opt_.fps; }
  // What a film of this length takes on the disk, about.
  int64_t expected_bytes() const;
  const std::vector<std::string>& missing() const { return missing_; }
  const std::vector<uint8_t>& memory() const;
  // The words' file beside the video; "" when it has none.
  const std::string& words_file() const { return srt_; }
  // Whether any phone, site or player opens it: H.264 and AAC, which only the system can make.
  bool plays_anywhere() const { return upload_ && upload_->plays_anywhere(); }

 private:
  Stems stems();
  capture::EditorMovOptions editor_options() const;

  const Plan* plan_ = nullptr;
  FilmOptions opt_;
  FilmHooks hooks_;
  // The synths read the track's recordings, so they go first.
  std::unique_ptr<Soundtrack> track_;
  std::vector<std::unique_ptr<audio::Synth>> synths_;  // one, or a stem each
  std::unique_ptr<capture::AvExport> upload_;
  std::unique_ptr<capture::EditorMov> editor_;
  Art art_;
  std::vector<std::string> missing_;
  lab::Picture picture_;
  ui::Image held_;  // the picture before, while a scene comes in over it
  std::vector<float> samples_;
  std::string srt_;
  int64_t frame_ = 0, frames_ = 0;
};

}  // namespace ge::movie
