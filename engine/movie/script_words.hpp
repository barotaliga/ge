// One line of a film's file as words taken off its front (script.cpp), and the words for what lies
// flat on the picture: titles, credits, pictures, their fonts and colours, how they come and go,
// what a page is over, how a scene follows the one before (script_blocks.cpp).
//
// ge:summary The .ges reader's line of words, and its words for titles, pages and transitions
// ge:keywords movie script ges words parser title credits page transition colour font
// ge:skill movie
// ge:test tests/movie_page_test.cpp
#pragma once

#include <cmath>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "input/text.hpp"
#include "movie/script.hpp"

namespace ge::movie {

using input::text::number;

// One line's words, taken off the front. The first thing wrong with it is kept; the rest of the
// line is then left alone.
struct Words {
  std::vector<std::string> w;
  size_t i = 0;
  std::string wrong;
  std::vector<bool> in_quotes;  // each word

  bool done() const { return i >= w.size(); }
  std::string peek() const { return done() ? std::string() : w[i]; }
  void refuse(std::string why) {
    if (wrong.empty()) wrong = std::move(why);
    i = w.size();
  }
  std::string found() const { return done() ? "the line ends" : "\"" + w[i] + "\" stands"; }
  bool take(std::string_view word) {
    if (done() || w[i] != word) return false;
    i++;
    return true;
  }
  bool take2(std::string_view a, std::string_view b) {
    if (i + 1 >= w.size() || w[i] != a || w[i + 1] != b) return false;
    i += 2;
    return true;
  }
  bool quoted() const { return !done() && in_quotes[i]; }
  bool number_next() const { return !done() && number(w[i]).has_value(); }
  double num(const char* what) {
    const auto v = done() ? std::nullopt : number(w[i]);
    if (!v || !std::isfinite(*v)) {
      refuse(std::string(what) + " must be a number; " + found() + " there");
      return 0;
    }
    i++;
    return *v;
  }
  double positive(const char* what) {
    const size_t at = i;
    const double v = num(what);
    if (wrong.empty() && !(v > 0)) {
      i = at;
      refuse(std::string(what) + " must be over 0");
    }
    return v;
  }
  double time(const char* what) {
    const double t = done() ? -1 : read_time(w[i]);
    if (t < 0) {
      refuse(std::string(what) + " must be a time in seconds, or as 1:02.5; " + found() + " there");
      return 0;
    }
    i++;
    return t;
  }
  std::string word(const char* what) {
    if (done()) {
      refuse(std::string(what) + " is missing at the end of the line");
      return {};
    }
    return w[i++];
  }
  Place place(const char* what) {
    Place p;
    p.given = true;
    if (number_next()) {
      p.at.x = num("x");
      p.at.y = num("y");
      p.at.z = num("z");
    } else {
      p.name = word(what);
    }
    return p;
  }
  // `rook`, `rook and knox`, `1 2 3`
  std::vector<Place> places(const char* what) {
    std::vector<Place> out{place(what)};
    while (take("and")) out.push_back(place(what));
    return out;
  }
};

Words read_words(std::string_view line);

// "ffcc00", or a colour's name.
Tint read_tint(Words& w);
// `font <name>`, `colour <colour>`, `size <share of the picture's height>`.
bool style_word(Words& w, TextStyle& style);
// Those, `at <x> <y>`, `aligned left`, `comes sliding left 0.5`, `goes fading`.
bool block_word(Words& w, BlockLine& block);
// After `with`: `dissolve 1`, `wipe left`, `black`.
Transition read_transition(Words& w);
void read_page_over(Words& w, PageLine& page);

}  // namespace ge::movie
