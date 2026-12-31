// A film's fonts and pictures read (art.hpp).
//
// ge:summary Fonts and pictures of a film read by their bytes; text run by run with a fallback
// ge:keywords movie art letters sheet_font fallback decode picture font
// ge:skill movie ui
// ge:test tests/movie_page_test.cpp
#include "movie/art.hpp"

#include <optional>
#include <utility>

#include "assets/image.hpp"
#include "assets/jpeg.hpp"
#include "assets/tga.hpp"
#include "ui/charset_font.hpp"

namespace ge::movie {
namespace {

std::optional<ui::Image> picture_of(const std::vector<uint8_t>& bytes) {
  std::optional<assets::Image> in;
  if (bytes.size() > 8 && bytes[0] == 0x89 && bytes[1] == 'P')
    in = assets::decode_png(bytes);
  else if (bytes.size() > 8 && bytes[0] == 0xff && bytes[1] == 0xd8)
    in = assets::decode_jpeg(bytes);
  else
    in = assets::decode_tga(bytes);
  if (!in || in->width <= 0 || in->height <= 0) return std::nullopt;
  ui::Image out;
  out.width = in->width;
  out.height = in->height;
  out.rgba = std::move(in->rgba);
  return out;
}

bool has(const ui::Font& font, uint32_t code) {
  // A sheet's cells past the letters are a game's own signs, not that code point.
  if (font.grid()) return code >= 32 && code < 127;
  return font.glyph_index(code) != 0;
}

}  // namespace

// `run(font, text)` for each stretch one font writes.
template <class Run>
void Letters::runs(std::string_view text, Run&& run) const {
  size_t from = 0;
  const ui::Font* with = font_;
  for (size_t i = 0; i < text.size();) {
    const size_t at = i;
    const uint32_t code = ui::next_codepoint(text, i);
    const ui::Font* now = has(*font_, code) ? font_ : &ui::ui_font();
    if (now != with && at > from) run(*with, text.substr(from, at - from)), from = at;
    with = now;
  }
  if (from < text.size()) run(*with, text.substr(from));
}

float Letters::advance(std::string_view text, float size) const {
  float all = 0;
  runs(text, [&](const ui::Font& f, std::string_view part) { all += f.advance(part, size); });
  return all;
}

void Letters::write(ui::DrawList& list, float x, float baseline, std::string_view text, float size,
                    const ui::Color& color) const {
  runs(text, [&](const ui::Font& f, std::string_view part) {
    list.text(f, size, x, baseline, part, color);
    x += f.advance(part, size);
  });
}

void Art::read_picture(const std::string& file, const ReadFile& read) {
  if (file.empty() || pictures_.contains(file)) return;
  std::vector<uint8_t> bytes;
  if (!read || !read(file, bytes)) {
    missing_.push_back("the picture " + file + " is not there");
    return;
  }
  if (auto p = picture_of(bytes))
    pictures_.emplace(file, std::move(*p));
  else
    missing_.push_back("the picture " + file + " does not read: it must be a .png, .jpg or .tga");
}

void Art::load(const Script& script, const ReadFile& read, const GameLetters& game) {
  faces_.clear();
  pictures_.clear();
  missing_.clear();
  titles_ = script.titles;
  subtitles_ = script.subtitles;
  for (const FontLine& line : script.fonts) {
    auto face = std::make_unique<Face>();
    ui::Image sheet;
    std::string why;
    bool ok = false;
    if (line.file == "game") {
      ok = game && game(sheet) && ui::sheet_font(sheet, face->font, &why);
      if (!ok) why = "this game has no letters of its own to lend";
    } else if (!read || !read(line.file, face->bytes)) {
      why = "the file " + line.file + " is not there";
    } else if (auto p = picture_of(face->bytes)) {
      ok = ui::sheet_font(*p, face->font, &why);
    } else {
      ok = face->font.load(face->bytes, &why);
    }
    if (ok)
      faces_.emplace(line.name, std::move(face));
    else
      missing_.push_back("the font " + line.name + " cannot be used: " + why);
  }
  for (const SceneLines& s : script.scenes) {
    if (s.page) read_picture(s.page->picture, read);
    const auto each = [&](const auto& self, const std::vector<Direction>& ds) -> void {
      for (const Direction& d : ds) {
        read_picture(d.block.picture, read);
        self(self, d.inside);
      }
    };
    each(each, s.directions);
  }
}

Letters Art::letters(const std::string& font) const {
  if (const auto f = faces_.find(font); f != faces_.end()) return Letters(&f->second->font);
  return Letters(ui::charset_font(font));
}

const ui::Image* Art::picture(const std::string& file) const {
  const auto p = pictures_.find(file);
  return p == pictures_.end() ? nullptr : &p->second;
}

}  // namespace ge::movie
