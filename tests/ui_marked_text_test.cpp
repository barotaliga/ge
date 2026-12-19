// engine/ui/marked_text: text with colour codes drawn as runs, each in its code's colour (the
// text's own where none is set), measured and fitted by its shown letters alone; and the
// console's lines and the HUD's draw strings drawn through it.
//
// ge:summary Tests colour-coded text drawn as runs: inks, widths, fits, the console's lines
// ge:keywords test marked-text colour-codes runs draw_marked marked_advance marked_fit
// ge:skill ui testing
#include <string>

#include "check.hpp"
#include "console/view.hpp"
#include "ui/console.hpp"
#include "ui/font.hpp"
#include "ui/marked_text.hpp"

using namespace ge;

namespace {

const ui::Cmd* run_of(const ui::DrawList& dl, const std::string& text) {
  for (const ui::Cmd& c : dl.cmds())
    if (c.kind == ui::CmdKind::text && c.text.text == text) return &c;
  return nullptr;
}

}  // namespace

TEST(each_run_is_drawn_in_its_codes_colour_and_reset_gives_the_own_ink_back) {
  const ui::Font& f = ui::ui_font(ui::Weight::medium);
  ui::DrawList dl;
  dl.begin(320, 80);
  const ui::Color own{0.5f, 0.5f, 0.5f, 0.75f};
  ui::draw_marked(dl, f, 16, 0, 20, "a&cf00b&rc", own, {});
  const ui::Cmd* a = run_of(dl, "a");
  const ui::Cmd* b = run_of(dl, "b");
  const ui::Cmd* c = run_of(dl, "c");
  CHECK(a != nullptr && b != nullptr && c != nullptr);
  if (a == nullptr || b == nullptr || c == nullptr) return;
  CHECK(a->text.color.r == own.r && c->text.color.r == own.r);
  CHECK(b->text.color.r == 1.0f && b->text.color.g == 0.0f && b->text.color.a == own.a);
  CHECK(b->text.x > a->text.x && c->text.x > b->text.x);
}

TEST(width_and_fit_count_only_the_letters_shown) {
  const ui::Font& f = ui::ui_font(ui::Weight::medium);
  const console::CodeRules rules;
  CHECK(ui::marked_advance(f, 16, "&c0f0ab&r", rules) == f.advance("ab", 16));
  const float one = f.advance("a", 16);
  // A code the width ends on is taken whole.
  CHECK(ui::marked_fit(f, 16, "a&c0f0b", one + 0.1f, rules) == 6);
  CHECK(ui::marked_fit(f, 16, "a&c0f0b", 100, rules) == 7);
  // Codes not read are letters.
  CHECK(ui::marked_advance(f, 16, "&r", console::code_rules(0)) == f.advance("&r", 16));
}

TEST(the_console_draws_a_lines_colour_codes_and_con_colorcodes_0_shows_them) {
  console::Console c;
  console::ConsoleView v(c);
  v.add(console::LineKind::chat, "&c00fblue");
  ui::DrawList dl;
  dl.begin(640, 360);
  ui::draw_console(dl, v);
  const ui::Cmd* blue = run_of(dl, "blue");
  CHECK(blue != nullptr && blue->text.color.b == 1.0f && blue->text.color.r == 0.0f);
  c.execute("con_colorcodes 0");
  dl.begin(640, 360);
  ui::draw_console(dl, v);
  CHECK(run_of(dl, "&c00fblue") != nullptr);
}
