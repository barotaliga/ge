// STILLS OF A FILM (docs/movies.md § Looking at it): which times to look at, and the pictures of
// them, alone or as one sheet with the scene, the time and the camera under each. So a scene is
// judged and changed without watching it through.
//
// ge:summary Stills and contact sheets of a film: the times worth a look, drawn and labelled
// ge:keywords movie stills contact-sheet storyboard shots times-of scene label preview iterate
// ge:skill movie
// ge:test tests/movie_shots_test.cpp
#pragma once

#include <string>
#include <vector>

#include "movie/film.hpp"

namespace ge::movie {

// Where the scene plays: from its mark to the next one's. -1: the whole film.
struct Span {
  double from_s = 0, to_s = 0;
};
Span span_of(const Plan& plan, int scene);
int scene_at(const Plan& plan, double t);
// By name in any case, or by number from 1; -1: none.
// A span with more than six shots in it as pieces of at most five, in order, each with the numbers
// of its first and last shot in the film; nothing when it has fewer.
struct ShotsSpan {
  Span span;
  int first = 0, last = 0;  // from 1
};
std::vector<ShotsSpan> by_shots(const Plan& plan, Span span);
int scene_named(const Plan& plan, const std::string& word);

struct Look {
  enum class At : uint8_t { evenly, cuts } at = At::evenly;
  int count = 12;  // evenly
};
inline constexpr size_t kMostStills = 96;

// `cuts`: as every shot begins and as every move of its camera is done, and as the span ends.
std::vector<double> times_of(const Plan& plan, Span span, const Look& look);

// "2 The lift  0:12.40" and "low, 85 mm".
std::string where_text(const Plan& plan, double t);
std::string camera_text(const Plan& plan, const Moment& m);

// The film at `t` as a finished picture, words and bars and all.
bool still(const Plan& plan, double t, const FilmHooks& hooks, const Art* art, int width,
           int height, lab::Picture& out, std::string& error);

// Many small ones on one picture, taken one at a time so a window lives on.
class Sheet {
 public:
  // `art`: the film's fonts and pictures, which outlive it.
  Sheet(const Plan& plan, const Art* art, std::vector<double> times, int columns = 4,
        int width = 480);
  bool finished() const { return next_ >= times_.size(); }
  double time() const { return times_[next_]; }
  size_t size() const { return times_.size(); }
  bool next(const FilmHooks& hooks, std::string& error);
  const lab::Picture& picture() const { return sheet_; }

 private:
  const Plan& plan_;
  const Art* art_;
  std::vector<double> times_;
  int columns_, width_, height_;
  size_t next_ = 0;
  lab::Picture sheet_;
};

}  // namespace ge::movie
