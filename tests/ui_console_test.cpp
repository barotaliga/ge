// The drop-down console drawn: closed it draws only the notify lines; down, the panel covers the
// view's share of the screen in its colour with the edge under it, the input line
// holds the prompt, the hint and the cursor, and the suggestions hang under the edge.
//
// ge:summary Tests the console's draw list: notify, panel and gradient, input, hint, suggestions
// ge:keywords test ui console draw panel gradient notify suggestion hint cursor
// ge:skill ui console testing
#include <cmath>
#include <string>

#include "check.hpp"
#include "console/view.hpp"
#include "ui/console.hpp"
#include "ui/raster.hpp"

using namespace ge;

namespace {

ui::Image drawn(const console::ConsoleView& v, int w = 640, int h = 360, double t = 0) {
  ui::DrawList dl;
  dl.begin(w, h);
  ui::draw_console(dl, v, {}, nullptr, t);
  ui::Image img = ui::make_image(w, h, ui::hex(0x000000));
  ui::render(dl, img);
  return img;
}

int channel(const ui::Image& img, int x, int y, int c) {
  return img.rgba[(static_cast<size_t>(y) * img.width + x) * 4 + c];
}

bool has_text_run(const ui::DrawList& dl, const std::string& text) {
  for (const ui::Cmd& c : dl.cmds())
    if (c.kind == ui::CmdKind::text && c.text.text == text) return true;
  return false;
}

}  // namespace

TEST(closed_it_draws_only_the_notify_lines) {
  console::Console c;
  console::ConsoleView v(c);
  ui::DrawList dl;
  dl.begin(640, 360);
  ui::draw_console(dl, v);
  CHECK(dl.size() == 0);
  v.add(console::LineKind::chat, "Ada: hi");
  dl.begin(640, 360);
  ui::draw_console(dl, v);
  CHECK(dl.size() == 2 && has_text_run(dl, "Ada: hi"));
}

TEST(down_the_panel_covers_its_share_of_the_screen) {
  console::Console c;
  console::ConsoleView v(c);
  c.execute("con_bgalpha 1; con_height 0.5");
  v.toggle();
  v.frame(10);
  const ui::Image img = drawn(v);
  CHECK(channel(img, 320, 2, 2) > channel(img, 320, 2, 0));      // the panel's blue-grey at the top
  CHECK(channel(img, 320, 170, 2) > channel(img, 320, 170, 0));  // and at its foot
  CHECK(channel(img, 320, 300, 0) == 0 && channel(img, 320, 300, 2) == 0);  // the game below
}

TEST(the_input_line_holds_the_prompt_and_the_hint) {
  console::Console c;
  console::ConsoleView v(c);
  c.cvars().add({.name = "sv_deathmatch", .fallback = "0"});
  v.toggle();
  v.frame(10);
  v.type("/sv_dea");
  ui::DrawList dl;
  dl.begin(640, 360);
  ui::draw_console(dl, v);
  CHECK(has_text_run(dl, "] /sv_dea") && has_text_run(dl, "thmatch"));
  CHECK(has_text_run(dl, "sv_deathmatch") && has_text_run(dl, "= 0"));
  // The list hangs under the panel's edge.
  float list_top = 1e9f;
  for (const ui::Cmd& cmd : dl.cmds())
    if (cmd.kind == ui::CmdKind::text && cmd.text.text == "sv_deathmatch")
      list_top = cmd.text.baseline;
  CHECK(list_top > 180);
}

TEST(the_cursor_blinks) {
  console::Console c;
  console::ConsoleView v(c);
  v.toggle();
  v.frame(10);
  ui::DrawList on, off;
  on.begin(640, 360);
  off.begin(640, 360);
  ui::draw_console(on, v, {}, nullptr, 0.1);
  ui::draw_console(off, v, {}, nullptr, 0.6);
  CHECK(on.size() == off.size() + 1);
}

TEST(a_line_too_long_for_the_panel_wraps_at_its_spaces) {
  console::Console c;
  console::ConsoleView v(c);
  std::string longest;
  for (int i = 0; i < 40; ++i) longest += "word" + std::to_string(i) + " ";
  longest.pop_back();
  v.add(console::LineKind::output, longest);
  v.toggle();
  v.frame(10);
  ui::DrawList dl;
  dl.begin(640, 360);
  ui::draw_console(dl, v);
  // Its rows together hold the whole line, none wider than the screen, none cut inside a word.
  std::string joined;
  int rows = 0;
  for (const ui::Cmd& cmd : dl.cmds()) {
    if (cmd.kind != ui::CmdKind::text || cmd.text.text.rfind("word", 0) != 0) continue;
    CHECK(cmd.text.text.back() != ' ' && cmd.text.text.front() != ' ');
    joined += (joined.empty() ? "" : " ") + cmd.text.text;
    ++rows;
  }
  CHECK(rows > 1);
  CHECK(joined == longest);
  // Clicking the second row's start selects from where that row begins in the line.
  const auto spot = ui::console_spot(v, {}, 640, 360, 13, 360 * 0.5f - 200);
  CHECK(spot.has_value());
}

// `^` and a digit colour what follows it and are not drawn; the text before the first code keeps
// the line's own colour, and a `^` before anything but a digit is drawn as it is.
TEST(inline_colour_codes_colour_the_text_after_them) {
  console::Console c;
  console::ConsoleView v(c);
  v.add(console::LineKind::chat, "say ^1red^7 white ^x");
  ui::DrawList dl;
  dl.begin(640, 360);
  ui::draw_console(dl, v);
  CHECK(has_text_run(dl, "say ") && has_text_run(dl, "red") && has_text_run(dl, " white ^x"));
  CHECK(!has_text_run(dl, "say ^1red^7 white ^x"));
  for (const ui::Cmd& cmd : dl.cmds()) {
    if (cmd.kind != ui::CmdKind::text) continue;
    if (cmd.text.text == "red") CHECK(cmd.text.color.r == 1 && cmd.text.color.g == 0);
    if (cmd.text.text == " white ^x")
      CHECK(cmd.text.color.r == 1 && cmd.text.color.g == 1 && cmd.text.color.b == 1);
  }
}

// A code takes no width: a line with a code before every word wraps into as many rows as the same
// line without them, and a wrapped row keeps the colour its earlier rows set.
TEST(colour_codes_take_no_width_and_carry_onto_wrapped_rows) {
  const auto rows_of = [](const std::string& line, bool check_green) {
    console::Console c;
    console::ConsoleView v(c);
    v.add(console::LineKind::output, line);
    v.toggle();
    v.frame(10);
    ui::DrawList dl;
    dl.begin(640, 360);
    ui::draw_console(dl, v);
    int rows = 0;
    for (const ui::Cmd& cmd : dl.cmds()) {
      if (cmd.kind != ui::CmdKind::text || cmd.text.text.rfind("word", 0) != 0) continue;
      ++rows;
      if (check_green) CHECK(cmd.text.color.r == 0 && cmd.text.color.g == 1);
    }
    return rows;
  };
  std::string plain, coded = "^2";
  for (int i = 0; i < 40; ++i) {
    plain += "word" + std::to_string(i) + " ";
    coded += "word" + std::to_string(i) + " ";
  }
  plain.pop_back();
  coded.pop_back();
  const int want = rows_of(plain, false);
  CHECK(want > 1);
  CHECK(rows_of(coded, true) == want);
}

TEST(the_centre_print_is_the_notify_lines_letters_centred_with_no_band) {
  console::Console c;
  console::ConsoleView v(c);
  v.add(console::LineKind::output, "a notice");
  ui::DrawList notify;
  notify.begin(640, 360);
  ui::draw_console(notify, v);
  float notify_size = 0;
  for (const ui::Cmd& k : notify.cmds())
    if (k.kind == ui::CmdKind::text) notify_size = k.text.size;
  ui::DrawList dl;
  dl.begin(640, 360);
  ui::draw_console_centre(dl, v, {}, "Walk into the Slipgate\nto start");
  int runs = 0;
  for (const ui::Cmd& k : dl.cmds()) {
    CHECK(k.kind == ui::CmdKind::text);  // no band, no shadow: the letters alone
    if (k.kind != ui::CmdKind::text) continue;
    ++runs;
    CHECK(k.text.size == notify_size);
    CHECK(k.text.x == std::round(k.text.x));  // whole pixels: a pixel charset stays sharp
  }
  CHECK(runs == 2 && has_text_run(dl, "Walk into the Slipgate") && has_text_run(dl, "to start"));
  dl.begin(640, 360);
  ui::draw_console_centre(dl, v, {}, "");
  CHECK(dl.size() == 0);
}

TEST(sink_puts_what_was_drawn_last_under_the_rest) {
  ui::DrawList dl;
  dl.begin(64, 64);
  dl.rect({0, 0, 8, 8}, ui::hex(0xff0000));
  dl.rect({0, 0, 8, 8}, ui::hex(0x00ff00));
  const size_t from = dl.size();
  dl.rect({0, 0, 8, 8}, ui::hex(0x0000ff));
  dl.sink(from, 1);  // the blue between the red and the green
  CHECK(dl.size() == 3);
  const ui::Image img = [&] {
    ui::Image i = ui::make_image(64, 64, ui::hex(0x000000));
    ui::render(dl, i);
    return i;
  }();
  CHECK(channel(img, 4, 4, 1) > 200 && channel(img, 4, 4, 2) < 50);  // the green still on top
  dl.sink(2, 5);  // `at` past `from`: nothing moves
  CHECK(dl.size() == 3);
}

TEST(background_jobs_stand_at_the_top_right_while_the_console_is_down) {
  console::Console c;
  console::ConsoleView v(c);
  const std::vector<core::BusyRow> jobs = {{"Upscaling HUD", 0.42}, {"Reading demos", -1}};
  ui::ConsoleStyle style;
  style.busy = &jobs;
  ui::DrawList dl;
  dl.begin(1280, 720);
  ui::draw_console(dl, v, style);
  CHECK(!has_text_run(dl, "Upscaling HUD"));  // closed: nothing
  v.toggle();
  v.frame(10);
  dl.begin(1280, 720);
  ui::draw_console(dl, v, style);
  CHECK(has_text_run(dl, "Upscaling HUD") && has_text_run(dl, "42%"));
  CHECK(has_text_run(dl, "Reading demos") && !has_text_run(dl, "0%"));
  for (const ui::Cmd& k : dl.cmds())
    if (k.kind == ui::CmdKind::text && k.text.text == "Upscaling HUD")
      CHECK(k.text.x > 640 && k.text.baseline < 60);

  // More than fit are counted, and the list goes when the jobs do.
  const std::vector<core::BusyRow> many(7, {"Reading demos", 0.5});
  style.busy = &many;
  dl.begin(1280, 720);
  ui::draw_console(dl, v, style);
  CHECK(has_text_run(dl, "+3 more"));
  style.busy = nullptr;
  dl.begin(1280, 720);
  ui::draw_console(dl, v, style);
  const size_t none = dl.size();
  const core::Busy just_begun("Upscaling HUD");
  dl.begin(1280, 720);
  ui::draw_console(dl, v, style);
  CHECK(dl.size() == none);  // what may be over at once is not shown
}
