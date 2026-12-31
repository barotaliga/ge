// The fade, the bars and the words over a film's picture (words.hpp).
//
// ge:summary Subtitles wrapped and outlined at the picture's foot, titles in its middle, .srt
// ge:keywords movie subtitles draw_over srt_text wrap title bars fade
// ge:skill movie ui
// ge:test tests/movie_words_test.cpp
#include "movie/words.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string_view>
#include <utility>
#include <vector>

#include "ui/font.hpp"
#include "ui/raster.hpp"

namespace ge::movie {
namespace {

// Rows no wider than `width`, broken at spaces; two of nearly one length rather than a long one
// and a word.
std::vector<std::string> rows_of(const ui::Font& font, const std::string& text, float size,
                                 float width) {
  const auto fill = [&](float most) {
    std::vector<std::string> rows(1);
    for (size_t i = 0; i < text.size();) {
      const size_t end = std::min(text.find(' ', i), text.size());
      const std::string word = text.substr(i, end - i);
      std::string longer = rows.back().empty() ? word : rows.back() + " " + word;
      if (!rows.back().empty() && font.advance(longer, size) > most)
        rows.push_back(word);
      else
        rows.back() = std::move(longer);
      i = end + 1;
    }
    return rows;
  };
  std::vector<std::string> rows = fill(width);
  if (rows.size() != 2) return rows;
  const float half = font.advance(text, size) / 2;
  for (int i = 0; half + float(i) * size < width; i++)
    if (std::vector<std::string> even = fill(half + float(i) * size); even.size() == 2) return even;
  return rows;
}

std::string stamp(double t) {
  const long ms = std::lround(t * 1000);
  char out[40];
  std::snprintf(out, sizeof out, "%02ld:%02ld:%02ld,%03ld", ms / 3600000, ms / 60000 % 60,
                ms / 1000 % 60, ms % 1000);
  return out;
}

}  // namespace

Frame frame_of(double picture, int width, int height) {
  Frame f{0, 0, static_cast<float>(width), static_cast<float>(height)};
  if (picture <= 0 || width <= 0 || height <= 0) return f;
  if (picture > double(width) / height)
    f.h = std::round(f.w / static_cast<float>(picture));
  else
    f.w = std::round(f.h * static_cast<float>(picture));
  f.x = std::round((static_cast<float>(width) - f.w) / 2);
  f.y = std::round((static_cast<float>(height) - f.h) / 2);
  return f;
}

void draw_over(const Moment& moment, ui::DrawList& list, bool words) {
  const auto w = static_cast<float>(list.width()), h = static_cast<float>(list.height());
  const Frame f = frame_of(moment.picture, list.width(), list.height());
  if (moment.fade > 0) list.rect({0, 0, w, h}, {0, 0, 0, static_cast<float>(moment.fade)});
  const ui::Color black{0, 0, 0, 1};
  if (f.y > 0) list.rect({0, 0, w, f.y}, black), list.rect({0, f.y + f.h, w, h - f.y - f.h}, black);
  if (f.x > 0) list.rect({0, 0, f.x, h}, black), list.rect({f.x + f.w, 0, w - f.x - f.w, h}, black);
  if (!words) return;
  const ui::Font& font = ui::ui_font();
  const auto row = [&](const std::string& text, float size, float baseline) {
    const float edge = std::max(1.0f, size / 18), x = f.x + f.w / 2;
    for (const auto& [dx, dy] : {std::pair{-1, -1}, {1, -1}, {-1, 1}, {1, 1}, {0, 2}})
      list.text(font, size, x + edge * float(dx), baseline + edge * float(dy), text,
                {0, 0, 0, 0.7f}, ui::Align::center);
    list.text(font, size, x, baseline, text, {1, 1, 0.96f, 1}, ui::Align::center);
  };
  float foot = f.y + f.h * 0.94f;
  // The newest lowest, each on its own rows.
  for (size_t i = moment.words.size(); i-- > 0;) {
    const Subtitle& s = *moment.words[i];
    const float size = f.h * (s.title ? 0.11f : 0.058f);
    const std::vector<std::string> rows = rows_of(font, s.text, size, f.w * 0.86f);
    const auto n = static_cast<float>(rows.size());
    float baseline =
        s.title ? f.y + f.h / 2 - (n - 1) * size / 2 + size * 0.3f : foot - (n - 1) * size;
    if (!s.title) foot = baseline - size * 1.15f;
    for (const std::string& r : rows) row(r, size, baseline), baseline += size;
  }
}

void draw_over(const Moment& moment, lab::Picture& picture, bool words) {
  ui::DrawList list;
  list.begin(picture.width, picture.height);
  draw_over(moment, list, words);
  if (list.size() == 0) return;
  ui::Image image;
  image.width = picture.width;
  image.height = picture.height;
  image.rgba = std::move(picture.rgba);
  ui::render(list, image);
  picture.rgba = std::move(image.rgba);
}

std::string srt_text(const Plan& plan, double from, double to) {
  std::string out;
  int n = 0;
  for (const Subtitle& s : plan.subtitles) {
    if (s.title || s.to_s <= from || s.from_s >= to) continue;
    out += std::to_string(++n) + "\n" + stamp(std::max(s.from_s, from) - from) + " --> " +
           stamp(std::min(s.to_s, to) - from) + "\n" + s.text + "\n\n";
  }
  return out;
}

}  // namespace ge::movie
