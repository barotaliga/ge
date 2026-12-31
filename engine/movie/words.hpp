// WHAT LIES OVER A FILM'S PICTURE (docs/movies.md): a page's colour or picture, the fade, a scene
// coming in over the last one, the bars above and below a wide picture, the subtitles, the titles
// and the credits, as 2D commands the game draws over its frame, and the same painted into a
// picture that is being saved. The subtitles as an .srt too, for a site or an editor that shows
// them itself.
//
// ge:summary A film's subtitles, titles, bars and fade drawn over a frame; the words as .srt
// ge:keywords movie subtitles titles credits letterbox bars fade draw overlay srt captions wrap
// ge:keywords outline
// ge:skill movie ui
// ge:test tests/movie_words_test.cpp
#pragma once

#include <string>

#include "lab/raster.hpp"
#include "movie/art.hpp"
#include "movie/moment.hpp"
#include "ui/draw.hpp"

namespace ge::movie {

// Where the picture itself is in a window of `width` by `height`.
struct Frame {
  float x = 0, y = 0, w = 0, h = 0;
};
Frame frame_of(double picture, int width, int height);

struct Over {
  bool words = true;         // false: no subtitles (an editor's film, or a site given the .srt)
  const Art* art = nullptr;  // the film's fonts and pictures; null: the engine's font
  const ui::Image* held = nullptr;  // the whole picture last shown, for a dissolve or a wipe
};
// Over the frame, which `list` was begun for. A page with nobody on it is filled here.
void draw_over(const Moment& moment, ui::DrawList& list, const Over& over = {});
void draw_over(const Moment& moment, lab::Picture& picture, const Over& over = {});

// The words between two times of the film, timed from the first.
std::string srt_text(const Plan& plan, double from = 0, double to = 1e9);

}  // namespace ge::movie
