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

#include "capture/phone.hpp"
#include "ui/font.hpp"
#include "ui/melt.hpp"
#include "ui/raster.hpp"

namespace ge::movie {
namespace {

// Rows no wider than `width`, broken at spaces; two of nearly one length rather than a long one
// and a word.
std::vector<std::string> rows_of(const Letters& font, const std::string& text, float size,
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

namespace {

constexpr auto kClearWide = static_cast<float>(1 - 2 * capture::kCovered.side);

ui::Color color_of(const Tint& t, double alpha) {
  return {t.r, t.g, t.b, static_cast<float>(alpha)};
}

// The first `share` of a row's letters, whole ones.
std::string typed(const std::string& text, double share) {
  if (share >= 1) return text;
  size_t n = 0, i = 0;
  while (i < text.size()) ui::next_codepoint(text, i), n++;
  auto left = static_cast<size_t>(share * static_cast<double>(n));
  for (i = 0; i < text.size() && left > 0; left--) ui::next_codepoint(text, i);
  return text.substr(0, i);
}

// A film's melt: 160 strips, set off within half a second of each other, falling faster and faster.
ui::Melt film_melt() {
  ui::Melt m;
  m.waits = ui::uneven_waits(160, 160, 16);
  m.falls = {1, 2, 3, 4, 5, 6, 7, 8};
  return m;
}

struct Painter {
  ui::DrawList& list;
  Frame f;
  const Over& over;
  // For a phone: sizes are shares of its width (what was the height, the camera being turned), and
  // all stays clear of what the sites lay over the picture (capture/phone.hpp).
  bool up = f.h > f.w;
  float unit = up ? f.w : f.h;

  // `x` the row's left edge.
  void row(const Letters& font, float x, float baseline, const std::string& text, float size,
           const Tint& tint, double alpha) const {
    const float edge = std::max(1.0f, size / 18);
    const auto dark = static_cast<float>(0.7 * alpha);
    for (const auto& [dx, dy] : {std::pair{-1, -1}, {1, -1}, {-1, 1}, {1, 1}, {0, 2}})
      font.write(list, x + edge * float(dx), baseline + edge * float(dy), text, size,
                 {0, 0, 0, dark});
    font.write(list, x, baseline, text, size, color_of(tint, alpha));
  }

  Letters letters(const TextStyle& own, const TextStyle& film) const {
    return over.art ? over.art->letters(own.font.empty() ? film.font : own.font) : Letters();
  }

  void picture(const Flat& flat, float x, float y) const {
    const ui::Image* image = over.art ? over.art->picture(flat.block->what->picture) : nullptr;
    if (!image) return;
    const double size = flat.block->what->style.size > 0 ? flat.block->what->style.size : 0.5;
    float h = unit * static_cast<float>(size * flat.scale);
    float w = h * static_cast<float>(image->width) / static_cast<float>(image->height);
    if (const float most = f.w * kClearWide; up && w > most) h *= most / w, w = most;
    const Align align = flat.block->what->align;
    ui::Box box;
    box.rect = {align == Align::left    ? x
                : align == Align::right ? x - w
                                        : x - w / 2,
                y - h / 2, w, h};
    box.image = image;
    box.uv = {0, 0, static_cast<float>(image->width), static_cast<float>(image->height)};
    box.opacity = static_cast<float>(flat.alpha);
    list.box(box);
  }

  // What a title's size is taken by so that its longest row fits an upright picture: down to 0.6,
  // past which it is broken into rows, and then as far as its longest word needs.
  float fitting(const BlockLine& b, const Letters& font, float size) const {
    const float most = f.w * kClearWide;
    float row = 0, word = 0;
    for (const TextRow& r : b.rows) {
      for (const std::string* text : {&r.text, &r.right}) {
        row = std::max(row, font.advance(*text, size));
        for (size_t i = 0; i < text->size();) {
          const size_t end = std::min(text->find(' ', i), text->size());
          word = std::max(word, font.advance(text->substr(i, end - i), size));
          i = end + 1;
        }
      }
    }
    const float whole = row > most ? std::max(0.6f, most / row) : 1;
    return word * whole > most ? most / word : whole;
  }

  void flat(const Flat& flat) const {
    const BlockLine& b = *flat.block->what;
    const float x = f.x + f.w * static_cast<float>(b.x + flat.dx);
    float y = f.y + f.h * static_cast<float>((up ? capture::clear_y(b.y) : b.y) +
                                             (b.rolls ? 0 : flat.dy));
    if (!b.picture.empty()) return picture(flat, x, y);
    const TextStyle film = over.art ? over.art->titles() : TextStyle{};
    const Letters font = letters(b.style, film);
    const Tint tint = b.style.tint.value_or(film.tint.value_or(Tint{1, 1, 0.96f}));
    const double share = b.style.size > 0 ? b.style.size
                         : b.rolls        ? 0.055
                         : film.size > 0  ? film.size
                                          : 0.11;
    const float whole = unit * static_cast<float>(share);
    const float size = whole * static_cast<float>(flat.scale) * (up ? fitting(b, font, whole) : 1);
    const float gap = size * 0.4f, line = b.rolls ? size * 1.35f : size;
    struct Set {
      std::string left, right;
      double shown = 1;
    };
    std::vector<Set> rows;
    const auto blank = [&] { return !rows.empty() && rows.back().left.empty(); };
    const float room = f.w * (up ? kClearWide * static_cast<float>(flat.scale) + 0.01f : 0.9f);
    for (const TextRow& r : b.rows) {
      if (up && !r.right.empty()) {  // no room for two columns: one under the other
        for (std::string& part : rows_of(font, r.text, size, room))
          rows.push_back({std::move(part), "", 0.75});
        for (std::string& part : rows_of(font, r.right, size, room))
          rows.push_back({std::move(part), ""});
        rows.push_back({});
        continue;
      }
      if (!r.right.empty()) {
        rows.push_back({r.text, r.right});
        continue;
      }
      if (up && r.text.empty() && blank()) continue;
      for (std::string& part : rows_of(font, r.text, size, room))
        rows.push_back({std::move(part), ""});
    }
    const float tall = line * static_cast<float>(rows.size());
    if (b.rolls)
      y = f.y + f.h + size - (f.h + size + tall) * static_cast<float>(flat.dy);
    else
      y -= tall / 2;
    float baseline = y + line / 2 + size * 0.3f;
    for (const Set& r : rows) {
      if (baseline > f.y - size && baseline < f.y + f.h + size * 2) {
        const float w = font.advance(r.left, size);
        const std::string left = typed(r.left, flat.letters);
        if (!r.right.empty()) {
          row(font, x - gap - w, baseline, left, size, tint, flat.alpha * 0.75);
          row(font, x + gap, baseline, typed(r.right, flat.letters), size, tint, flat.alpha);
        } else {
          row(font,
              b.align == Align::left    ? x
              : b.align == Align::right ? x - w
                                        : x - w / 2,
              baseline, left, size, tint, flat.alpha * r.shown);
        }
      }
      baseline += line;
    }
  }

  // The picture last shown, what is left of it.
  void held(const Joined& j, float w, float h) const {
    if (j.turn < Turn::dissolve || !over.held || over.held->empty()) return;
    if (j.turn == Turn::melt) {
      const ui::Melt melt = film_melt();
      ui::draw_melt(list, *over.held, melt, j.share * ui::melt_ticks(melt), {0, 0, w, h});
      return;
    }
    ui::Box box;
    box.rect = {0, 0, w, h};
    box.image = over.held;
    box.uv = {0, 0, static_cast<float>(over.held->width), static_cast<float>(over.held->height)};
    const auto s = static_cast<float>(j.share);
    ui::Rect left{0, 0, w, h};
    switch (j.turn) {
      case Turn::dissolve:
        box.opacity = 1 - s;
        break;
      case Turn::wipe_left:  // the edge runs to the left
        left = {0, 0, w * (1 - s), h};
        break;
      case Turn::wipe_right:
        left = {w * s, 0, w * (1 - s), h};
        break;
      case Turn::wipe_up:
        left = {0, 0, w, h * (1 - s)};
        break;
      case Turn::wipe_down:
        left = {0, h * s, w, h * (1 - s)};
        break;
      default:
        break;
    }
    box.feather = 0;
    list.push_clip(left);
    list.box(box);
    list.pop_clip();
  }

  void subtitles(const std::vector<const Subtitle*>& words) const {
    const TextStyle film = over.art ? over.art->subtitles() : TextStyle{};
    const Letters font = letters({}, film);
    const float size = unit * static_cast<float>(film.size > 0 ? film.size : 0.058);
    float foot = f.y + f.h * (up ? static_cast<float>(1 - capture::kCovered.foot) : 0.94f);
    const float room = f.w * (up ? static_cast<float>(1 - 2 * capture::kCovered.buttons) : 0.86f);
    // The newest lowest, each on its own rows.
    for (size_t i = words.size(); i-- > 0;) {
      const std::vector<std::string> rows = rows_of(font, words[i]->text, size, room);
      float baseline = foot - static_cast<float>(rows.size() - 1) * size;
      foot = baseline - size * 1.15f;
      for (const std::string& r : rows) {
        row(font, f.x + (f.w - font.advance(r, size)) / 2, baseline, r, size,
            film.tint.value_or(Tint{1, 1, 0.96f}), 1);
        baseline += size;
      }
    }
  }
};

}  // namespace

void draw_over(const Moment& moment, ui::DrawList& list, const Over& over) {
  const auto w = static_cast<float>(list.width()), h = static_cast<float>(list.height());
  const Frame f = frame_of(moment.picture, list.width(), list.height());
  const Painter p{list, f, over};
  if (moment.page && moment.actors.empty()) {
    list.rect({0, 0, w, h}, color_of(moment.page->over->tint, 1));
    const std::string& file = moment.page->over->picture;
    if (const ui::Image* image = over.art && !file.empty() ? over.art->picture(file) : nullptr) {
      ui::Box box;
      box.rect = {f.x, f.y, f.w, f.h};
      box.image = image;
      box.uv = ui::fit_uv(*image, f.w, f.h, ui::Fit::cover);
      list.box(box);
    }
  }
  const auto flats = [&] {
    list.push_clip({f.x, f.y, f.w, f.h});
    for (const Flat& flat : moment.flats) p.flat(flat);
    list.pop_clip();
  };
  // Over black a title is read; a scene that goes through white or black takes its words along.
  const bool turning = moment.join.turn == Turn::black || moment.white > 0;
  if (turning) flats();
  if (moment.fade > 0) list.rect({0, 0, w, h}, {0, 0, 0, static_cast<float>(moment.fade)});
  if (moment.white > 0) list.rect({0, 0, w, h}, {1, 1, 1, static_cast<float>(moment.white)});
  if (!turning) flats();
  p.held(moment.join, w, h);
  const ui::Color black{0, 0, 0, 1};
  if (f.y > 0) list.rect({0, 0, w, f.y}, black), list.rect({0, f.y + f.h, w, h - f.y - f.h}, black);
  if (f.x > 0) list.rect({0, 0, f.x, h}, black), list.rect({f.x + f.w, 0, w - f.x - f.w, h}, black);
  if (over.words) p.subtitles(moment.words);
}

void draw_over(const Moment& moment, lab::Picture& picture, const Over& over) {
  ui::DrawList list;
  list.begin(picture.width, picture.height);
  draw_over(moment, list, over);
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
    if (s.to_s <= from || s.from_s >= to) continue;
    out += std::to_string(++n) + "\n" + stamp(std::max(s.from_s, from) - from) + " --> " +
           stamp(std::min(s.to_s, to) - from) + "\n" + s.text + "\n\n";
  }
  return out;
}

}  // namespace ge::movie
