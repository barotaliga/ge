// Quake III Arena's main page with the reason the last game was left.
//
// ge:summary Quake III Arena's main page with the reason a game was left: the lines, the key
// ge:keywords q3 error-box com_errormessage reason wrap main-page
// ge:skill ui
// ge:test tests/shooters_edge_q3_credits_test.cpp
#include "shooters_edge/games/q3/menu/q3_error_box.hpp"

namespace shooters_edge::menu {

namespace ui = ge::ui;

namespace {

constexpr float kWidest = 600, kTop = 192, kStep = 20, kMiddle = 320, kShadow = 2;
constexpr float kSmall = 0.75f;  // the capitals at three quarters' size

}  // namespace

std::vector<std::string> q3_error_lines(const Q3Letters& letters, float size,
                                        std::string_view text) {
  std::vector<std::string> out;
  std::string line;
  size_t at = 0;
  while (at < text.size()) {
    size_t end = text.find(' ', at + 1);
    if (end == std::string_view::npos) end = text.size();
    const std::string_view word = text.substr(at, end - at);  // with the space before it
    std::string tried = line + std::string(word);
    if (!line.empty() && letters.width(tried) * size > kWidest) {
      out.push_back(std::move(line));
      line = std::string(word.substr(word.starts_with(' ') ? 1 : 0));
    } else {
      line = std::move(tried);
    }
    at = end;
  }
  if (!line.empty()) out.push_back(std::move(line));
  return out;
}

void q3_error_draw(const Q3MenuArt& look, std::string_view text, ui::DrawList& list,
                   const OwnLookFrame& frame) {
  // The root as the look draws it, its one row an empty gap: the emblem, the banner, the line of
  // rights at the foot.
  ui::Menu root;
  root.add_page("main").items.push_back(ui::Item{.kind = ui::ItemKind::label});
  draw_q3(list, root, look, layout_q3(root, look, frame), frame);
  if (!look.words.ready()) return;
  const Q3Pen pen{list, q3_screen(frame)};
  const float size = static_cast<float>(kQ3WordHeight) * kSmall / look.words.height;
  float top = kTop;
  for (const std::string& line : q3_error_lines(look.words, size, text)) {
    const float left = kMiddle - look.words.width(line) * size / 2;
    pen.words(look.words, line, left + kShadow, top + kShadow, size, ui::hex(0x000000));
    pen.words(look.words, line, left, top, size, ui::hex(0xffffff));
    top += kStep;
  }
}

std::string q3_error_kept(const ge::console::Console& console) {
  const ge::console::Cvar* v = console.cvars().find("com_errorMessage");
  return v != nullptr ? v->value : std::string();
}

bool q3_error_step(ge::console::Console* console, const ui::MenuInput& in) {
  const bool key =
      in.up || in.down || in.left || in.right || in.accept || in.back || in.click || in.letter != 0;
  if (!key) return true;
  if (console != nullptr) {
    if (console->cvars().find("com_errorMessage") != nullptr)
      console->cvars().set("com_errorMessage", "", ge::console::Source::local);
    console->insert("menu_main\n");
  }
  return false;
}

}  // namespace shooters_edge::menu
