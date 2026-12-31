// A FILM'S OWN FONTS AND FLAT PICTURES, read once: the TrueType files, the sheets of 16 x 16
// letters a classic game's console is written with (a player's own, or the game's), and the
// pictures its pages and titles show. A letter a font lacks (a sheet has no accents) is written in
// the engine's font at the same size, so any language can be written in any font.
//
// ge:summary A film's fonts and page pictures loaded: TrueType, letter sheets, png jpg tga
// ge:keywords movie font charset conchars letter-sheet truetype title picture logo art missing
// ge:skill movie ui
// ge:test tests/movie_page_test.cpp
#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "movie/script.hpp"
#include "movie/soundtrack.hpp"
#include "ui/draw.hpp"
#include "ui/font.hpp"
#include "ui/image.hpp"

namespace ge::movie {

// A font with the engine's own behind it.
class Letters {
 public:
  explicit Letters(const ui::Font* font = nullptr) : font_(font ? font : &ui::ui_font()) {}
  float advance(std::string_view text, float size) const;
  void write(ui::DrawList& list, float x, float baseline, std::string_view text, float size,
             const ui::Color& color) const;

 private:
  template <class Run>
  void runs(std::string_view text, Run&& run) const;
  const ui::Font* font_;
};

class Art {
 public:
  // The game's own letters as a picture of 16 x 16 cells; false when it has none.
  using GameLetters = std::function<bool(ui::Image&)>;

  void load(const Script& script, const ReadFile& read, const GameLetters& game);
  // A player's words for every file that is not there or does not read.
  const std::vector<std::string>& missing() const { return missing_; }

  Letters letters(const std::string& font) const;           // "": the engine's
  const ui::Image* picture(const std::string& file) const;  // null: missing
  const TextStyle& titles() const { return titles_; }
  const TextStyle& subtitles() const { return subtitles_; }

 private:
  struct Face {
    std::vector<uint8_t> bytes;  // a TrueType font reads from them
    ui::Font font;
  };
  void read_picture(const std::string& file, const ReadFile& read);

  std::map<std::string, std::unique_ptr<Face>> faces_;
  std::map<std::string, ui::Image> pictures_;
  std::vector<std::string> missing_;
  TextStyle titles_, subtitles_;
};

}  // namespace ge::movie
