// Quake II's page titles in the classic look (`ClassicPages::title`, classic_view.hpp): each page's
// banner (`m_banner_options`, 275 x 32) centred above the 320 x 200 screen at classic y -16, the
// 240 px screen's top; a page with no banner its title written on a banner of tag letters
// (plate_letters.hpp), else in glyphs; the quit question none.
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

}  // namespace

std::string_view banner_of(std::string_view page) {
  for (const auto& [id, banner] : kBanners)
    if (id == page) return banner;
  return {};
}

bool banner_title(const ClassicPen& pen, std::string_view title, float y) {
  const ClassicArt& art = pen.art;
  if (!art.plates() || art.letters.empty()) return false;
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
  if (!art.plates()) {  // the pack's pictures are not Quake II's: the shell's titles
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

}  // namespace shooters_edge::menu
