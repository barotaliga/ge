// The letter kit drawn (letter_kit.hpp): glyph boxes, laid-out letters, pieces, faded copies,
// the game's word hooks.
//
// ge:summary The letter kit drawn: glyph boxes, letters, pieces, faded copies, word hooks
// ge:keywords letter-kit glyph-sheet letter-set word-pieces faded word-hooks
// ge:skill ui
// ge:test tests/ui_letter_kit_test.cpp
#include "ui/letter_kit.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace ge::ui {

namespace {
// One image window drawn into a canvas rectangle: no feather, nearest at the pack's density.
Box picture_box(const MenuCanvas& c, Rect place, const Image* img, Rect window, float density) {
  Box b;
  b.rect = c.to_window(place);
  b.image = img;
  b.uv = window;
  b.nearest = density <= 1;
  b.feather = 0;
  return b;
}

}  // namespace

Rect MenuCanvas::to_window(Rect r) const {
  return {origin.x + r.x * scale, origin.y + r.y * scale, r.w * scale, r.h * scale};
}

Box SheetWriter::cell_box(Rect place, uint8_t code) const {
  const charset::SheetCell cell = charset::sheet_cell(code, sheet_.density);
  return picture_box(canvas_, place, sheet_.image, {cell.x, cell.y, cell.side, cell.side},
                     sheet_.density);
}

void SheetWriter::glyph(Vec2 at, uint8_t code, float opacity) const {
  if (sheet_.image == nullptr || charset::leaves_no_mark(code)) return;
  Box b = cell_box({at.x, at.y, sheet_.advance, charset::kCellUnits}, code);
  b.opacity = opacity;
  out_.box(b);
}

void SheetWriter::line(Vec2 at, std::string_view text, bool second, float opacity) const {
  for (size_t n = 0; n < text.size(); ++n) {
    const auto code = static_cast<uint8_t>(text[n]);
    const float x = at.x + sheet_.advance * static_cast<float>(n);
    glyph({x, at.y}, second ? charset::second_set(code) : code, opacity);
  }
}

void SheetWriter::big(Vec2 at, std::string_view text) const {
  constexpr float kSide = 2 * charset::kCellUnits;
  if (sheet_.image == nullptr) return;
  float x = at.x;
  for (const char ch : text) {
    if (ch != ' ')
      out_.box(cell_box({x, at.y, kSide, kSide}, charset::second_set(static_cast<uint8_t>(ch))));
    x += kSide;
  }
}

const Image* LetterSet::picture(char c) const {
  const auto it = pictures.find(c);
  return it == pictures.end() || it->second.empty() ? nullptr : &it->second;
}

std::optional<float> LetterSet::width_of(char c) const {
  const Image* p = picture(c);
  if (p == nullptr) return std::nullopt;
  return static_cast<float>(p->width) / density;
}

float LetterSet::height_of(char c) const {
  const Image* p = picture(c);
  return p == nullptr ? 0.0f : static_cast<float>(p->height) / density;
}

charset::WordSpan lay_out(const LetterSet& set, std::string_view word, const charset::GapRule& gap,
                          bool want_edges) {
  return charset::walk_letters(word, [&set](char ch) { return set.width_of(ch); }, gap, want_edges);
}

const LetterSet& set_for_look(const LetterSet& plain, const LetterSet* focused, bool focus,
                              char key) {
  const bool use_focused = focus && focused != nullptr && focused->picture(key) != nullptr;
  return use_focused ? *focused : plain;
}

void add_strip(std::vector<WordPiece>& pieces, const Image& strip, float density, float from_x,
               float to_x, float shade) {
  const float step = static_cast<float>(strip.width) / density;
  if (step <= 0) return;
  for (int copy = 0;; ++copy) {
    const float x = from_x + step * static_cast<float>(copy);
    if (x >= to_x) break;
    pieces.push_back({.picture = &strip,
                      .density = density,
                      .x = x,
                      .from = 0,
                      .width = std::min(step, to_x - x),
                      .shade = shade});
  }
}

void add_letters(std::vector<WordPiece>& pieces, const LetterSet& set, std::string_view word,
                 std::span<const float> edges, float shade) {
  const size_t count = std::min(word.size(), edges.size());
  for (size_t n = 0; n < count; ++n) {
    const std::optional<float> w = set.width_of(word[n]);
    if (word[n] == ' ' || !w) continue;
    pieces.push_back({.picture = set.picture(word[n]),
                      .density = set.density,
                      .x = edges[n],
                      .from = 0,
                      .width = *w,
                      .shade = shade});
  }
}

void draw_pieces(DrawList& out, const MenuCanvas& c, Vec2 at, std::span<const WordPiece> pieces) {
  for (const WordPiece& piece : pieces) {
    if (piece.picture == nullptr) continue;
    const float tall = static_cast<float>(piece.picture->height);
    const Rect place{at.x + piece.x, at.y, piece.width, tall / piece.density};
    const Rect window{piece.from * piece.density, 0, piece.width * piece.density, tall};
    Box b = picture_box(c, place, piece.picture, window, piece.density);
    b.fill = solid({piece.shade, piece.shade, piece.shade, 1});
    out.box(b);
  }
}

const LetterSet& FadedSets::of(const LetterSet& set, charset::ColourLevel level) {
  if (level == charset::ColourLevel::full || set.pictures.empty()) return set;
  const uint8_t* first = set.pictures.begin()->second.rgba.data();
  const auto same = [&](const Faded& k) { return k.source == &set && k.level == level; };
  auto it = std::find_if(copies_.begin(), copies_.end(), same);
  if (it == copies_.end()) {
    Faded fresh;
    fresh.source = &set;
    fresh.level = level;
    it = copies_.insert(copies_.end(), std::move(fresh));
  }
  if (it->first_pixels == first && it->count == set.pictures.size()) return it->copy;
  it->copy = set;
  for (auto& [ch, img] : it->copy.pictures) {
    charset::reduce_colour(img.rgba, level);
    img.serial = next_ui_serial();
  }
  it->first_pixels = first;
  it->count = set.pictures.size();
  return it->copy;
}

void draw_row_word(const WordHooks* hooks, const SheetWriter& fallback, DrawList& out,
                   const MenuCanvas& c, std::string_view row, std::string_view text, Vec2 at,
                   bool focused, charset::ColourLevel level) {
  if (hooks != nullptr && hooks->draw && hooks->draw(out, c, row, at, focused, level)) return;
  fallback.big(at, text);
}

float row_word_width(const WordHooks* hooks, std::string_view row) {
  return hooks != nullptr && hooks->width ? hooks->width(row) : 0.0f;
}

}  // namespace ge::ui
