// The ask, its refusals and the film's arithmetic (film_clock.hpp).
//
// ge:summary Filming a recording: refusals, the timeline, picture times, samples, GIF delay
// ge:keywords replay film video timeline sample gif delay refusal
// ge:skill replay
// ge:test tests/replay_film_clock_test.cpp
#include "replay/film_clock.hpp"

#include <algorithm>
#include <cstdio>
#include <string_view>

namespace ge::replay {

namespace {

int64_t nearest(double x) { return static_cast<int64_t>(x < 0 ? x - 0.5 : x + 0.5); }

bool even_and_positive(int n) { return n > 0 && n % 2 == 0; }

}  // namespace

bool films_gif(const FilmOptions& o) {
  constexpr std::string_view kEnding = ".gif";
  const std::string& f = o.out.file;
  return o.gif || (f.size() >= kEnding.size() && f.ends_with(kEnding));
}

std::string film_refusal(const FilmOptions& o) {
  const FilmShape& s = o.shape;
  const bool shape_ok = even_and_positive(s.width) && even_and_positive(s.height) && s.rate > 0;
  const bool gif_ok = !films_gif(o) || o.gif_columns >= 16;
  if (shape_ok && gif_ok) return {};
  char line[160];
  if (shape_ok) {
    std::snprintf(line, sizeof line, "A GIF needs to be at least 16 pixels wide; %d was asked.",
                  o.gif_columns);
  } else {
    std::snprintf(line, sizeof line,
                  "A video needs an even width and height and a frame rate above zero; "
                  "%dx%d at %g frames a second was asked.",
                  s.width, s.height, s.rate);
  }
  return line;
}

double FilmTimeline::read(double own_s, bool level_start) {
  const double moved =
      level_start || !last_.has_value() ? 0.0 : std::clamp(own_s - *last_, 0.0, kLongestFilmStep);
  last_ = own_s;
  at_ += moved;
  ++reads_;
  return moved;
}

double picture_time(double from_s, int64_t k, double rate) {
  return from_s + static_cast<double>(k) / rate;
}

int64_t film_sample(double timeline_s, double from_s, int audio_rate) {
  return nearest((timeline_s - from_s) * audio_rate);
}

int gif_frame_hundredths(double rate) {
  return static_cast<int>(std::max<int64_t>(2, nearest(100.0 / rate)));
}

}  // namespace ge::replay
