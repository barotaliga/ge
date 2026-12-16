// Quake II's page titles in the classic look (`ClassicPages::title`, classic_view.hpp): each page's
// banner (`m_banner_options`, 275 x 32) centred above the 320 x 200 screen at classic y -16, the
// 240 px screen's top; a page with no banner its title written on a banner of tag letters
// (q2_plate_letters.hpp), else in glyphs; the quit question none.
//
// ge:summary Quake II's page titles: banners above the classic screen, titles on tag letters
// ge:keywords q2-menu quake-ii banner page-title m_banner banner_title banner_of classic-look
// ge:skill ui
// ge:test tests/shooters_edge_menu_q2_test.cpp
#include <cmath>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shooters_edge/q2/menu/q2_menu_look.hpp"
#include "shooters_edge/q2/menu/q2_plate_letters.hpp"

namespace shooters_edge::menu {

namespace ui = ge::ui;

namespace {

constexpr float kScreenW = 320;  // classic px

// Quake II's banner over each page that has one.
constexpr std::pair<std::string_view, std::string_view> kBanners[] = {
    {"single", "m_banner_game"},           {"multi", "m_banner_multiplayer"},
    {"host", "m_banner_start_server"},     {"setup", "m_banner_plauer_setup"},
    {"options", "m_banner_options"},       {"video", "m_banner_video"},
    {"load", "m_banner_load_game"},        {"save", "m_banner_save_game"},
    {"controls", "m_banner_customize"},    {"servers", "m_banner_join_server"},
    {"addresses", "m_banner_addressbook"},
};

struct TagWord {
  std::string_view row, text;
};
// The same rows on Quake II's tags (q2_plate_letters.hpp), in its capitals as its own tags have
// them.
constexpr char kQ1Tag[] = {'Q', 'U', 'A', 'K', 'E'};
constexpr char kQ2Tag[] = {'Q', 'U', 'A', 'K', 'E', ' ', 'I', 'I'};
constexpr char kQ3Tag[] = {'Q', 'U', 'A', 'K', 'E', ' ', 'I', 'I', 'I'};
constexpr TagWord kTagWords[] = {{"demos", "DEMOS"},
                                 {"games", "SELECT GAME"},
                                 {"help", "HELP"},
                                 {"ranked", "RANKED GAME"},
                                 {"game-q1", std::string_view(kQ1Tag, std::size(kQ1Tag))},
                                 {"game-q2", std::string_view(kQ2Tag, std::size(kQ2Tag))},
                                 {"game-q3", std::string_view(kQ3Tag, std::size(kQ3Tag))}};

// Row `id`'s word on Quake II's tags, or empty.
std::string_view tag_word(const ClassicArt& art, std::string_view id) {
  if (art.letters.empty() || !art.of("q2")) return {};
  for (const TagWord& w : kTagWords)
    if (w.row == id && plate_layout(art, w.text, nullptr) > 0) return w.text;
  return {};
}

// `text` on a tag, its top left at (x, y), classic px; from the lit tags' letters when `lit` and
// they have them.
void set_tag(const ClassicPen& pen, std::string_view text, float x, float y, bool lit,
             Tone tone = Tone::full) {
  draw_pieces(pen, tag_pieces(pen.art, text, lit, nullptr, tone), x, y);
}

// The hook's row word: on a tag built from the plates' letters, else none.
bool tag_hook(const ClassicPen& pen, std::string_view id, float x, float y, bool lit, Tone tone) {
  const std::string_view text = tag_word(pen.art, id);
  if (text.empty()) return false;
  set_tag(pen, text, x, y, lit, tone);
  return true;
}

}  // namespace

// Tag or banner pieces (q2_plate_letters.hpp) from (x, y), classic px.
void draw_pieces(const ClassicPen& pen, const std::vector<TagPiece>& pieces, float x, float y) {
  const ClassicArt& art = pen.art;
  for (const TagPiece& p : pieces) {
    const float d = static_cast<float>(p.image->height) / art.height_of(*p.image);
    ui::Box b;
    if (p.shade != 1) b.fill = ui::solid({p.shade, p.shade, p.shade, 1});
    b.rect = pen.at(x + p.x, y, p.w, kPlateLine);
    b.image = p.image;
    b.uv = {p.from * d, 0, p.w * d, static_cast<float>(p.image->height)};
    b.nearest = art.density <= 1;
    b.feather = 0;
    pen.dl.box(b);
  }
}

std::string_view banner_of(std::string_view page) {
  for (const auto& [id, banner] : kBanners)
    if (id == page) return banner;
  return {};
}

bool banner_title(const ClassicPen& pen, std::string_view title, float y) {
  const ClassicArt& art = pen.art;
  if (!art.of("q2") || art.letters.empty()) return false;
  // The title in capitals, then each word's first letter a capital and the rest small.
  std::string caps, mixed;
  bool start = true;
  for (char c : title) {
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    if (c != ' ' && art.letters.count(c) == 0) continue;
    if (c == ' ' && (caps.empty() || caps.back() == ' ')) continue;
    caps += c;
    mixed += start || c == ' ' ? c : static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
    start = c == ' ';
  }
  while (!caps.empty() && caps.back() == ' ') {
    caps.pop_back();
    mixed.pop_back();
  }
  if (caps.empty()) return false;
  for (const std::string& text : {caps, mixed}) {
    float wide = 0;
    const std::vector<TagPiece> pieces = banner_pieces(art, text, &wide);
    if (wide <= 0 || wide > kScreenW) continue;
    draw_pieces(pen, pieces, std::floor((kScreenW - wide) / 2), y);
    return true;
  }
  return false;
}

void q2_classic_title(const ClassicPen& pen, const ClassicTitle& t) {
  const ClassicArt& art = pen.art;
  if (!art.of("q2")) {  // the pack's pictures are not Quake II's: the shell's titles
    classic_shell_title(pen, t);
    return;
  }
  constexpr float kTop = -16;
  if (t.list) {
    if (const ui::Image* own = art.find("list_" + std::string(t.page))) {
      pen.picture(own, std::floor((kScreenW - art.width_of(*own)) / 2), kTop);
      return;
    }
    if (const ui::Image* banner = art.find(banner_of(t.page))) {
      pen.picture(banner, std::floor((kScreenW - art.width_of(*banner)) / 2), kTop);
      return;
    }
    if (banner_title(pen, t.words, kTop)) return;
    pen.big_text(t.words, std::floor((kScreenW - 16 * static_cast<float>(t.words.size())) / 2),
                 kTop + 2);
    return;
  }
  if (t.page == "quit" || t.page == "newgame") return;  // the question in its box
  if (const ui::Image* banner = art.find(banner_of(t.page))) {
    pen.picture(banner, std::floor((kScreenW - art.width_of(*banner)) / 2), kTop);
    return;
  }
  if (t.words.empty() || banner_title(pen, t.words, kTop)) return;
  const std::string s = sentence(t.words);
  pen.text(s, std::floor((kScreenW - 8 * static_cast<float>(s.size())) / 2), 0, true);
}

bool q2_classic_word(const ClassicPen& pen, std::string_view id, float x, float y, bool lit,
                     Tone tone) {
  return tag_hook(pen, id, x, y, lit, tone);
}

float q2_classic_word_width(const ClassicArt& art, std::string_view id) {
  const std::string_view text = tag_word(art, id);
  return text.empty() ? 0 : plate_layout(art, text, nullptr);
}

}  // namespace shooters_edge::menu
