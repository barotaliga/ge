// A joined server's name, greeting and level title: read and drawn (join_greeting.hpp).
//
// ge:summary A joined server's name, greeting and level title on every game's loading page
// ge:keywords join-greeting motd hostname loading-page greeting_told draw_greeting_page
// ge:skill ui net
// ge:test tests/shooters_edge_join_greeting_test.cpp
#include "shooters_edge/client/join/join_greeting.hpp"

#include <algorithm>

#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/classic/protocol/info.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/listen/host_local.hpp"
#include "ui/font.hpp"

namespace shooters_edge::client {

namespace {

namespace ui = ge::ui;

std::string plain(std::string_view text) {
  std::string out;
  // A line at a time: the breaks are the greeting's own.
  while (!text.empty()) {
    const size_t end = text.find('\n');
    if (!out.empty()) out += '\n';
    out += ge::classic::plain_text(text.substr(0, end));
    if (end == std::string_view::npos) break;
    text.remove_prefix(end + 1);
  }
  const size_t from = out.find_first_not_of(" \n"), to = out.find_last_not_of(" \n");
  return from == std::string::npos ? std::string() : out.substr(from, to - from + 1);
}

}  // namespace

JoinGreeting greeting_told(InfoPairs info, std::string_view level, std::string_view asked,
                           std::string_view motd) {
  const auto value = [&](std::string_view key) -> std::string_view {
    for (const auto& [k, v] : info)
      if (k == key) return v;
    return {};
  };
  JoinGreeting out;
  out.server = plain(value("hostname"));
  if (out.server.empty()) out.server = plain(value("sv_hostname"));
  if (out.server.empty()) out.server = plain(asked);
  out.greeting = plain(motd.empty() ? value("motd") : motd);
  out.level = plain(level);
  return out;
}

JoinGreeting greeting_of(const std::string& info, std::string_view level, std::string_view asked,
                         std::string_view motd) {
  std::vector<std::pair<std::string, std::string>> pairs;
  ge::classic::protocol::info_pairs(info, pairs);
  return greeting_told(pairs, level, asked, motd);
}

JoinGreeting joined_greeting(const DemoState& s, const std::string& asked) {
  JoinGreeting out = greeting_told(s.serverinfo, s.title, asked);
  if (local_is(local_server(), asked)) out.server.clear();
  return out;
}

std::vector<std::string> greeting_lines(const JoinGreeting& told, size_t columns, size_t rows) {
  std::vector<std::string> out;
  std::string_view left = told.greeting;
  while (!left.empty() && out.size() < rows) {
    const size_t line = std::min(left.find('\n'), left.size());
    size_t take = line, skip = line < left.size() ? line + 1 : line;
    if (line > columns) {  // at its last space that fits, else through the word
      const size_t space = left.substr(0, columns + 1).rfind(' ');
      take = space == std::string_view::npos || space == 0 ? columns : space;
      skip = take < left.size() && left[take] == ' ' ? take + 1 : take;
    }
    out.emplace_back(left.substr(0, take));
    left.remove_prefix(skip);
  }
  return out;
}

bool draw_greeting_page(ui::DrawList& dl, const JoinGreeting& told, int width, int height) {
  if (told.server.empty() && told.level.empty() && told.greeting.empty()) return false;
  constexpr ui::Color kInk = ui::hex(0xf2ece0), kDim = ui::hex(0xf2ece0, 0.7f);
  constexpr ui::Color kLevel = ui::hex(0xffc35a), kScrim = ui::hex(0x050608, 0.72f);
  const float w = static_cast<float>(width), h = static_cast<float>(height), s = h / 720.0f;
  dl.rect({0, 0, w, h}, kScrim);
  const ui::Font& bold = ui::ui_font(ui::Weight::semibold);
  const ui::Font& body = ui::ui_font(ui::Weight::medium);
  float y = h * 0.34f;
  const auto row = [&](const ui::Font& font, float size, const std::string& text, ui::Color ink) {
    if (text.empty()) return;
    // A name too long for the window is drawn smaller, never cut.
    const float wide = font.advance(text, size * s), most = w * 0.9f;
    const float px = wide > most ? size * s * most / wide : size * s;
    dl.text(font, px, w / 2, y, text, ink, ui::Align::center);
    y += 1.5f * size * s;
  };
  row(bold, 40, told.server, kInk);
  row(bold, 24, told.level, kLevel);
  y += 14 * s;
  for (const std::string& line : greeting_lines(told)) row(body, 20, line, kDim);
  return true;
}

}  // namespace shooters_edge::client
