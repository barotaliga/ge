// A classic game's glyph sheet as a caption's type (glyph_caption.hpp).
//
// ge:summary Caption lines drawn in a classic glyph sheet or the charset; plain text; PNG sheets
// ge:keywords caption glyph-sheet conchars charset plain_text draw_caption draw_centre gold
// ge:skill classic ui
// ge:test tests/shooters_edge_demo_caption_test.cpp
#include "shooters_edge/classic/glyph_caption.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <optional>
#include <vector>

#include "assets/image.hpp"
#include "hud/face.hpp"

namespace ge::classic {

int caption_size(int height) {
  return 8 * std::max(1, static_cast<int>(std::lround(static_cast<double>(height) / 360.0)));
}

bool caption_glyphs_from_png(const std::filesystem::path& path, ge::ui::Image* out) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return false;
  const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)),
                                   std::istreambuf_iterator<char>());
  const std::optional<ge::assets::Image> img = ge::assets::decode_png(bytes);
  if (!img || img->width < 16 || img->width % 16 != 0 || img->height < 16 || img->height % 16 != 0)
    return false;
  out->width = img->width;
  out->height = img->height;
  out->rgba = img->rgba;
  return true;
}

namespace {

// One byte of the font as plain ASCII, added to `out`; a control byte with no likeness adds none.
void add_plain(std::string& out, char raw) {
  const auto c = static_cast<unsigned char>(static_cast<unsigned char>(raw) & 0x7f);
  if (c >= 32 && c < 127)
    out += static_cast<char>(c);
  else if (c >= 18 && c <= 27)  // the gold figures
    out += static_cast<char>('0' + (c - 18));
  else if (c == 16)
    out += '[';
  else if (c == 17)
    out += ']';
  else if (c >= 29 && c <= 31)
    out += '-';
  else if (c == 5 || c == 14 || c == 15 || c == 28)
    out += '.';
}

}  // namespace

std::string plain_text(std::string_view text) {
  std::string out;
  out.reserve(text.size());
  for (size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '^' && i + 1 < text.size()) {  // a colour mark (two carets: one shown)
      if (text[++i] == '^') out += '^';
      continue;
    }
    add_plain(out, text[i]);
  }
  return out;
}

std::string plain_log(std::string_view text) {
  std::string out;
  out.reserve(text.size());
  for (const char raw : text) {
    if (raw == '\n' || raw == '\t')
      out += raw;
    else
      add_plain(out, raw);
  }
  return out;
}

namespace {

// One line at (x, baseline) in the sheet (its own bytes; `gold` sets the second half) or the
// charset (plain ASCII, tinted). Returns its advance.
void draw_line(ge::ui::DrawList& dl, const ge::ui::Image& glyphs, float px, float x, float baseline,
               const CaptionLine& l, ge::ui::Align align) {
  const ge::ui::Color shadow = ge::ui::hex(0x000000, 0.75f);
  const float drop = std::max(1.0f, px / 8);
  if (!glyphs.empty()) {
    std::string text = l.text;
    if (l.gold)
      for (char& c : text)
        if (c != ' ') c = static_cast<char>(static_cast<unsigned char>(c) | 0x80);
    ge::hud::draw_shadowed(dl, ge::hud::Face::glyph_sheet(glyphs), px, x, baseline, text,
                           ge::ui::hex(0xffffff), shadow, drop, align);
    return;
  }
  // The charset's cell is twice as tall as wide: a line of `px` reads as the sheet's 8 x 8 does
  // at about 1.4 times the height. Its gold is a tint, and the sheet's own gold bytes are too.
  bool gold = l.gold;
  for (const char c : l.text) gold = gold || (static_cast<unsigned char>(c) & 0x80) != 0;
  ge::hud::draw_shadowed(dl, ge::hud::Face::bitmap(ge::charset::FontId::rounded),
                         std::round(px * 1.4f), x, baseline, plain_text(l.text),
                         gold ? ge::ui::hex(0xf2c060) : ge::ui::hex(0xf4f4f4), shadow, drop, align);
}

// A line's step down the picture in either type.
float line_step(const ge::ui::Image& glyphs, float px) {
  return glyphs.empty() ? std::round(px * 1.4f * 1.1f) : std::round(px * 1.25f);
}

}  // namespace

float caption_bottom(const ge::ui::Image& glyphs, int height, size_t lines, size_t notices) {
  if (lines + notices == 0) return 0;
  const auto px = static_cast<float>(caption_size(height));
  const float step = line_step(glyphs, px), margin = px;
  float baseline = margin + (glyphs.empty() ? std::round(px * 1.4f) : px);
  baseline += step * static_cast<float>(lines + notices) + (lines > 0 ? step / 2 : 0);
  return baseline - step + px / 2;  // the last line's baseline and its descent
}

void draw_caption(ge::ui::DrawList& dl, const ge::ui::Image& glyphs, int width, int height,
                  std::span<const CaptionLine> lines, std::span<const CaptionLine> notices) {
  (void)width;
  const auto px = static_cast<float>(caption_size(height));
  const float step = line_step(glyphs, px), margin = px;
  float baseline = margin + (glyphs.empty() ? std::round(px * 1.4f) : px);
  for (const CaptionLine& l : lines) {
    draw_line(dl, glyphs, px, margin, baseline, l, ge::ui::Align::left);
    baseline += step;
  }
  if (!lines.empty()) baseline += step / 2;
  for (const CaptionLine& l : notices) {
    draw_line(dl, glyphs, px, margin, baseline, l, ge::ui::Align::left);
    baseline += step;
  }
}

void draw_centre(ge::ui::DrawList& dl, const ge::ui::Image& glyphs, int width, int height,
                 std::string_view text) {
  std::vector<std::string> rows;
  size_t from = 0;
  while (from <= text.size()) {
    size_t to = text.find('\n', from);
    if (to == std::string_view::npos) to = text.size();
    rows.emplace_back(text.substr(from, to - from));
    from = to + 1;
  }
  while (!rows.empty() && plain_text(rows.back()).empty()) rows.pop_back();
  if (rows.empty()) return;
  const auto px = static_cast<float>(caption_size(height));
  const float step = line_step(glyphs, px);
  float baseline =
      std::round(static_cast<float>(height) * 0.35f - step * static_cast<float>(rows.size()) / 2) +
      px;
  for (const std::string& r : rows) {
    draw_line(dl, glyphs, px, static_cast<float>(width) / 2, baseline, {r, false},
              ge::ui::Align::center);
    baseline += step;
  }
}

}  // namespace ge::classic
