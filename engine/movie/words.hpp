// WHAT LIES OVER A FILM'S PICTURE (docs/movies.md): the fade, the bars above and below a wide
// picture, the subtitles and the titles, as 2D commands the game draws over its frame, and the
// same painted into a picture that is being saved. The subtitles as an .srt too, for a site or an
// editor that shows them itself.
//
// ge:summary A film's subtitles, titles, bars and fade drawn over a frame; the words as .srt
// ge:keywords movie subtitles titles letterbox bars fade draw overlay srt captions wrap outline
// ge:skill movie ui
// ge:test tests/movie_words_test.cpp
#pragma once

#include <string>

#include "lab/raster.hpp"
#include "movie/moment.hpp"
#include "ui/draw.hpp"

namespace ge::movie {

// Where the picture itself is in a window of `width` by `height`.
struct Frame {
  float x = 0, y = 0, w = 0, h = 0;
};
Frame frame_of(double picture, int width, int height);

// Over the frame, which `list` was begun for; `words` false leaves the subtitles out (a film
// saved for an editor, or for a site that is given the .srt).
void draw_over(const Moment& moment, ui::DrawList& list, bool words = true);
void draw_over(const Moment& moment, lab::Picture& picture, bool words = true);

// The words between two times of the film, timed from the first.
std::string srt_text(const Plan& plan, double from = 0, double to = 1e9);

}  // namespace ge::movie
