// The words of titles, credits, pictures, pages and transitions (script_words.hpp).
//
// ge:summary Titles, credits, pages and transitions read from a .ges line: colours, fonts, ways
// ge:keywords movie ges title credits page transition dissolve wipe colour font slide fade read
// ge:skill movie
// ge:test tests/movie_page_test.cpp
#include <algorithm>
#include <charconv>
#include <cstddef>
#include <iterator>
#include <utility>

#include "movie/script_words.hpp"

extern const unsigned char kMovieGuide[];
extern const std::size_t kMovieGuide_size;

namespace ge::movie {
namespace {

struct Named {
  const char* name;
  uint32_t rgb;
};
constexpr Named kColours[] = {{"white", 0xffffff}, {"black", 0x000000},  {"grey", 0x808080},
                              {"gray", 0x808080},  {"red", 0xd42a1e},    {"orange", 0xf0821e},
                              {"gold", 0xe8b64c},  {"yellow", 0xffe14a}, {"green", 0x3fae49},
                              {"cyan", 0x4fd2e6},  {"blue", 0x2f6fde},   {"purple", 0x8a4fd0},
                              {"pink", 0xf08ab4},  {"brown", 0x7a5230}};

Tint tint_of(uint32_t rgb) {
  const auto part = [&](int shift) { return static_cast<float>(rgb >> shift & 255) / 255; };
  return {part(16), part(8), part(0)};
}

bool six_digits(const std::string& word, uint32_t& rgb) {
  const char* end = word.data() + word.size();
  return word.size() == 6 && std::from_chars(word.data(), end, rgb, 16).ptr == end;
}

const Named* colour_named(const std::string& word) {
  for (const Named& n : kColours)
    if (word == n.name) return &n;
  return nullptr;
}

bool colour_next(const Words& w) {
  uint32_t rgb = 0;
  return !w.done() && (colour_named(w.w[w.i]) || six_digits(w.w[w.i], rgb));
}

// `fading 0.5`, `sliding left`, `growing`, `typing`, `at once`
struct WayWords {
  const char* first;
  const char* second;  // empty: the first says it all
  Way way;
};
constexpr WayWords kWays[] = {{"fading", "", Way::fading},
                              {"sliding", "left", Way::sliding_left},
                              {"sliding", "right", Way::sliding_right},
                              {"sliding", "up", Way::sliding_up},
                              {"sliding", "down", Way::sliding_down},
                              {"growing", "", Way::growing},
                              {"typing", "", Way::typing},
                              {"at", "once", Way::at_once}};

void read_way(Words& w, Way& way, double& seconds) {
  const auto* said = std::ranges::find_if(kWays, [&](const WayWords& k) {
    return *k.second ? w.take2(k.first, k.second) : w.take(k.first);
  });
  if (said == std::end(kWays))
    return w.refuse(w.found() +
                    " where fading, sliding left, sliding right, sliding up, sliding down, "
                    "growing, typing or at once may");
  way = said->way;
  if (w.number_next()) seconds = w.positive("how long");
}

}  // namespace

std::string film_guide() {
  std::string text(reinterpret_cast<const char*>(kMovieGuide), kMovieGuide_size);
  std::erase(text, '\r');  // a checkout on Windows
  return text;
}

Words read_words(std::string_view line) {
  Words w;
  w.w = input::text::split_words(line);
  // The splitter drops the quotes: which words had them is found by walking the line as it does.
  for (size_t i = 0; w.in_quotes.size() < w.w.size();) {
    if (line[i] == ' ' || line[i] == '\t' || line[i] == '\r') {
      i++;
      continue;
    }
    const bool quoted = line[i] == '"';
    w.in_quotes.push_back(quoted);
    i = std::min(quoted ? line.find('"', i + 1) : line.find_first_of(" \t\r", i), line.size());
    if (quoted) i++;
  }
  return w;
}

Tint read_tint(Words& w) {
  uint32_t rgb = 0;
  if (!w.done() && six_digits(w.w[w.i], rgb)) {
    w.i++;
    return tint_of(rgb);
  }
  if (const Named* n = colour_named(w.peek())) {
    w.i++;
    return tint_of(n->rgb);
  }
  std::string all;
  for (const Named& n : kColours) all += std::string(" ") + n.name;
  w.refuse(w.found() + " where a colour may: six digits as ffcc00, or one of" + all);
  return {};
}

bool style_word(Words& w, TextStyle& style) {
  if (w.take("font"))
    style.font = w.word("a font");
  else if (w.take("colour") || w.take("color"))
    style.tint = read_tint(w);
  else if (w.take("size"))
    style.size = w.positive("size, a share of the picture's height");
  else
    return false;
  return true;
}

bool block_word(Words& w, BlockLine& b) {
  if (style_word(w, b.style)) return true;
  if (w.peek() == "at" && w.i + 1 < w.w.size() && w.w[w.i + 1] != "speed") {
    w.take("at");
    b.x = w.num("how far across (0 to 1)");
    b.y = w.num("how far down (0 to 1)");
  } else if (w.take("aligned")) {
    if (w.take("left"))
      b.align = Align::left;
    else if (w.take("right"))
      b.align = Align::right;
    else if (!w.take("middle"))
      w.refuse(w.found() + " where left, right or middle may");
  } else if (w.take("comes")) {
    read_way(w, b.comes, b.in_s);
  } else if (w.take("goes")) {
    read_way(w, b.goes, b.out_s);
  } else {
    return false;
  }
  return true;
}

Transition read_transition(Words& w) {
  static constexpr std::pair<const char*, Turn> kTurns[] = {{"dissolve", Turn::dissolve},
                                                            {"black", Turn::black},
                                                            {"white", Turn::white},
                                                            {"flash", Turn::flash},
                                                            {"melt", Turn::melt}};
  Transition t{Turn::cut, 1};
  for (const auto& [name, turn] : kTurns)
    if (t.turn == Turn::cut && w.take(name)) t.turn = turn;
  if (t.turn == Turn::flash) t.seconds = 0.4;
  if (w.take("wipe")) {
    t.turn = w.take("left")    ? Turn::wipe_left
             : w.take("right") ? Turn::wipe_right
             : w.take("up")    ? Turn::wipe_up
             : w.take("down")  ? Turn::wipe_down
                               : Turn::cut;
    if (t.turn == Turn::cut) w.refuse("wipe left, right, up or down?");
  }
  if (t.turn == Turn::cut)
    w.refuse(w.found() + " where dissolve, black, white, flash, melt or wipe may");
  if (w.number_next()) t.seconds = w.positive("how long");
  return t;
}

void read_page_over(Words& w, PageLine& page) {
  if (!colour_next(w) && w.take("picture"))
    page.picture = w.word("a picture's file");
  else
    page.tint = read_tint(w);  // which says what may stand here
}

}  // namespace ge::movie
