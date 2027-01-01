// engine/ui's menus: the focus walks the stops and wraps, presses do what each item kind does,
// pages open and close as a stack, the pointer hovers and clicks, and the view lays a page out
// inside the screen at every reference viewport with nothing to flag.
//
// ge:summary Tests menus: focus, presses, adjustments, the page stack, the pointer, the layout
// ge:keywords test ui menu focus page stack toggle choice slider pointer layout problems viewport
// ge:skill ui testing
#include <algorithm>
#include <string>
#include <vector>

#include "check.hpp"
#include "ui/menu_view.hpp"

using namespace ge::ui;

namespace {

Menu demo() {
  Menu m;
  Page& root = m.add_page("root");
  root.items = {{.id = "play", .text = "PLAY", .prominent = true},
                {.id = "options", .text = "OPTIONS", .opens = "options"},
                {.id = "soon", .text = "ONLINE", .disabled = true},
                {.id = "quit", .text = "QUIT"}};
  Page& opt = m.add_page("options", "OPTIONS");
  opt.items = {{.id = "head", .text = "SOUND", .kind = ItemKind::label},
               {.id = "sound", .text = "SOUND", .kind = ItemKind::toggle, .on = true},
               {.id = "volume",
                .text = "VOLUME",
                .kind = ItemKind::slider,
                .value = 0.8,
                .min = 0,
                .max = 1,
                .step = 0.1},
               {.id = "camera",
                .text = "CAMERA",
                .kind = ItemKind::choice,
                .choices = {"CHASE", "HELMET", "TIPS"}},
               {.id = "back", .text = "BACK", .kind = ItemKind::back}};
  return m;
}

MenuInput press(bool MenuInput::*k) {
  MenuInput in;
  in.*k = true;
  return in;
}

}  // namespace

TEST(focus_starts_on_the_first_stop_and_skips_disabled_items) {
  Menu m = demo();
  m.input({});
  CHECK(m.focused()->id == "play");
  m.input(press(&MenuInput::down));
  m.input(press(&MenuInput::down));
  CHECK(m.focused()->id == "quit");  // ONLINE is disabled
  m.input(press(&MenuInput::down));
  CHECK(m.focused()->id == "play");  // wraps
  m.input(press(&MenuInput::up));
  CHECK(m.focused()->id == "quit");
}

TEST(an_action_reports_itself_and_opens_its_page) {
  Menu m = demo();
  m.input({});
  auto ev = m.input(press(&MenuInput::accept));
  CHECK(ev.size() == 1 && ev[0].kind == EventKind::activated && ev[0].item == "play");
  m.focus("options");
  ev = m.input(press(&MenuInput::accept));
  CHECK(ev.size() == 2 && ev[1].kind == EventKind::opened && ev[1].page == "options");
  CHECK(m.top().id == "options" && m.stack().size() == 2);
  CHECK(m.focused()->id == "sound");  // the label is not a stop
}

TEST(items_adjust_by_kind) {
  Menu m = demo();
  m.open("options");
  m.input({});
  auto ev = m.input(press(&MenuInput::accept));
  CHECK(!m.top().find("sound")->on && ev[0].kind == EventKind::changed);
  m.focus("volume");
  m.input(press(&MenuInput::right));
  m.input(press(&MenuInput::right));
  m.input(press(&MenuInput::right));
  CHECK(m.top().find("volume")->value == 1.0);  // clamped at max
  ev = m.input(press(&MenuInput::right));
  CHECK(ev.empty());  // no change, no event
  m.input(press(&MenuInput::left));
  CHECK(item_value(*m.top().find("volume")) == "0.9");
  m.focus("camera");
  m.input(press(&MenuInput::left));
  CHECK(item_value(*m.top().find("camera")) == "TIPS");  // wraps backwards
}

TEST(a_slider_says_a_word_for_one_value) {
  Item it{.id = "outline",
          .text = "OUTLINE",
          .kind = ItemKind::slider,
          .value = 30,
          .min = 0,
          .max = 100,
          .step = 10,
          .unit = "%"};
  it.word = "OFF";
  CHECK(item_value(it) == "30%");
  it.value = 0;
  CHECK(item_value(it) == "OFF");
  it.value = 10;
  CHECK(item_value(it) == "10%");
  // Another value than 0, reached by steps whose sum is not exactly it.
  it.step = 0.1, it.value = 0.7 + 0.1 + 0.1 + 0.1, it.word_at = 1, it.word = "FULL";
  CHECK(it.value != 1.0);
  CHECK(item_value(it) == "FULL");
  it.value = 0.9;
  CHECK(item_value(it) == "0.9%");
  it.word.clear(), it.value = 1;  // no word: the number, as ever
  CHECK(item_value(it) == "1.0%");
}

TEST(back_closes_pages_and_reports_at_the_root) {
  Menu m = demo();
  m.open("options");
  auto ev = m.input(press(&MenuInput::back));
  CHECK(ev.size() == 1 && ev[0].kind == EventKind::closed && m.at_root());
  ev = m.input(press(&MenuInput::back));
  CHECK(ev.size() == 1 && ev[0].kind == EventKind::back_at_root);
  m.open("options");
  m.focus("back");
  m.input(press(&MenuInput::accept));
  CHECK(m.at_root());
}

TEST(the_pointer_hovers_and_clicks_what_is_under_it) {
  Menu m = demo();
  MenuStyle st;
  const MenuLayout L = layout_menu(m, 1280, 720, st);
  const Rect q = L.items[3];
  MenuInput in;
  in.pointer_moved = true;
  in.pointer_x = q.x + 5, in.pointer_y = q.y + 5;
  m.input(in, L.items);
  CHECK(m.focused()->id == "quit");
  // Over the disabled item: the focus stays.
  in.pointer_y = L.items[2].y + 5;
  m.input(in, L.items);
  CHECK(m.focused()->id == "quit");
  in.pointer_y = q.y + 5;
  in.click = true;
  auto ev = m.input(in, L.items);
  CHECK(ev.size() == 1 && ev[0].item == "quit");
}

TEST(every_page_reads_at_every_reference_viewport) {
  const int sizes[][2] = {{1280, 720}, {390, 844}, {844, 390}, {1920, 1080}, {2732, 2048}};
  MenuStyle st;
  st.logo = "FALL LINE";
  for (const auto& wh : sizes) {
    for (const char* page : {"root", "options"}) {
      Menu m = demo();
      if (std::string(page) != "root") m.open(page);
      const MenuLayout L = layout_menu(m, wh[0], wh[1], st);
      const auto problems = layout_problems(m, L, st);
      for (const auto& p : problems)
        CHECK_MSG(false, std::to_string(wh[0]) + "x" + std::to_string(wh[1]) + ": " + p);
      CHECK(L.portrait == (wh[1] > wh[0]));
      CHECK(L.items.size() == m.top().items.size());
    }
  }
}

TEST(a_page_too_long_for_the_screen_is_scaled_to_fit) {
  Menu m;
  Page& p = m.add_page("long", "MANY");
  for (int i = 0; i < 14; i++) p.items.push_back({.id = "i" + std::to_string(i), .text = "ITEM"});
  MenuStyle st;
  const MenuLayout L = layout_menu(m, 844, 390, st);
  CHECK(L.scale < 0.72f);
  CHECK(layout_problems(m, L, st).empty());
}

// A page of 21 rows (a game's OPTIONS) at 1280x720 closes its slabs up before it shrinks them,
// so its words stay readable, and the hint and the small print in the corners keep the screen's
// size however far the column shrank.
TEST(a_long_page_closes_up_before_it_shrinks) {
  Menu m;
  Page& p = m.add_page("long", "OPTIONS");
  for (int i = 0; i < 21; i++)
    p.items.push_back({.id = "i" + std::to_string(i), .text = "ITEM", .hint = "What it does."});
  MenuStyle st;
  st.help = "ENTER SELECT   ESC BACK";
  const MenuLayout L = layout_menu(m, 1280, 720, st);
  CHECK(L.squeeze < 1);
  CHECK_MSG(L.scale >= 0.5f, std::to_string(L.scale));  // the style's heights alone: about 0.4
  CHECK(L.print_scale == 1);
  CHECK(layout_problems(m, L, st).empty());
  CHECK(L.items.back().bottom() < L.hint.y && L.hint.bottom() <= L.help.y);
  for (size_t i = 1; i < L.items.size(); i++) CHECK(L.items[i].y >= L.items[i - 1].bottom());
  // A short page keeps the style's heights.
  Menu shortm;
  shortm.add_page("few", "FEW").items = {{.id = "a", .text = "A"}, {.id = "b", .text = "B"}};
  const MenuLayout S = layout_menu(shortm, 1280, 720, st);
  CHECK(S.squeeze == 1 && S.scale == 1 && S.items[0].h == st.item_height);
}

// A page no readable size fits (27 rows) keeps the smallest one and scrolls: the focus is always
// in sight, a row out of sight has an empty box, an arrow stands at each end that has more, and
// the title and the hint never move.
TEST(a_page_no_readable_size_fits_scrolls_to_its_focus) {
  const int sizes[][2] = {{1280, 720}, {390, 844}, {844, 390}, {2560, 1440}};
  for (const auto& wh : sizes) {
    Menu m;
    Page& p = m.add_page("long", "OPTIONS");
    p.items.push_back({.id = "h", .text = "PICTURE", .kind = ItemKind::label});
    for (int i = 0; i < 45; i++)
      p.items.push_back({.id = "i" + std::to_string(i), .text = "ITEM", .hint = "What it does."});
    const MenuStyle st;
    m.input({});
    const MenuLayout first = layout_menu(m, wh[0], wh[1], st);
    CHECK_MSG(first.scale * st.item_size >= 17.9f, std::to_string(first.scale));
    CHECK(first.more_above.h == 0 && first.more_below.h > 0);
    CHECK(first.items[0].h > 0);  // the heading over the first stop
    MenuLayout L = first;
    for (int n = 0; n < 45; n++) {  // down the page and round to its top again
      L = layout_menu(m, wh[0], wh[1], st);
      CHECK(L.items.size() == p.items.size());
      for (const std::string& what : layout_problems(m, L, st)) CHECK_MSG(false, what);
      CHECK(L.items[static_cast<size_t>(p.focus)].h > 0);
      CHECK(L.title.y == first.title.y && L.hint.y == first.hint.y);
      for (const Rect r : L.items) CHECK(r.bottom() + L.more_below.h <= L.hint.y);
      CHECK(L.hint.bottom() <= L.help.y);
      CHECK((L.more_above.h > 0) == (L.items.front().h == 0));
      CHECK((L.more_below.h > 0) == (L.items.back().h == 0));
      m.input(press(&MenuInput::down), L.items);
    }
    CHECK(p.focus == 1 && layout_menu(m, wh[0], wh[1], st).items[0].h > 0);
  }
}

// Twenty rows still fit a desktop screen at a size that reads, so they all stay in sight; one
// more and the page scrolls, its words larger than they were at twenty.
TEST(twenty_rows_fit_and_one_more_scrolls_with_larger_words) {
  const MenuStyle st;
  const auto lay = [&st](int rows) {
    Menu m;
    m.add_page("root");  // the logo over a root page is taller than a page's title
    Page& p = m.add_page("long", "OPTIONS");
    for (int i = 0; i < rows; i++) p.items.push_back({.id = std::to_string(i), .text = "ITEM"});
    m.open("long");
    return layout_menu(m, 1280, 720, st);
  };
  const MenuLayout fits = lay(20), scrolls = lay(21);
  CHECK(fits.items.back().h > 0 && fits.more_below.h == 0);
  CHECK(scrolls.items.back().h == 0 && scrolls.more_below.h > 0);
  CHECK(scrolls.scale > fits.scale);
}

// The stretch in sight stands still while the focus moves inside it, up as well as down.
TEST(a_long_page_stands_still_until_the_focus_leaves_it) {
  Menu m;
  Page& p = m.add_page("long", "OPTIONS");
  for (int i = 0; i < 40; i++) p.items.push_back({.id = std::to_string(i), .text = "ITEM"});
  const MenuStyle st;
  const auto from = [&] {
    const MenuLayout L = layout_menu(m, 1280, 720, st);
    size_t i = 0;
    while (L.items[i].h == 0) i++;
    return i;
  };
  const auto go = [&](bool MenuInput::*key) {
    m.input(press(key), layout_menu(m, 1280, 720, st).items);
  };
  m.focus("30");
  const size_t stood = from();
  CHECK(stood > 0);
  go(&MenuInput::up);
  go(&MenuInput::up);
  CHECK(m.focused()->id == "28" && from() == stood);
  while (m.focused()->id != std::to_string(stood)) go(&MenuInput::up);
  CHECK(from() == stood);
  go(&MenuInput::up);
  CHECK(from() == stood - 1);
}

// The pointer crosses a long page without moving it; a click on an arrow brings the next stretch.
TEST(a_click_on_a_long_pages_arrow_turns_it) {
  Menu m;
  Page& p = m.add_page("long", "OPTIONS");
  for (int i = 0; i < 40; i++) p.items.push_back({.id = std::to_string(i), .text = "ITEM"});
  const MenuStyle st;
  m.input({});
  const MenuLayout L = layout_menu(m, 1280, 720, st);
  const auto last = static_cast<size_t>(
      std::ranges::find_if(L.items, [](Rect r) { return r.h == 0; }) - L.items.begin() - 1);
  MenuInput in;
  in.pointer_moved = true;
  in.pointer_x = L.items[last].x + 5, in.pointer_y = L.items[last].y + 5;
  m.input(in, L.items);
  CHECK(p.focus == static_cast<int>(last));
  CHECK(layout_menu(m, 1280, 720, st).items[0].h > 0);
  in.click = true;
  in.pointer_y = L.more_below.y + L.more_below.h / 2;
  CHECK(m.input(in, L.items).empty());  // nothing pressed
  const MenuLayout next = layout_menu(m, 1280, 720, st);
  CHECK(next.items[last].h == 0 && next.items[last + 1].h > 0);
  in.pointer_y = next.more_above.y + next.more_above.h / 2;
  m.input(in, next.items);
  CHECK(layout_menu(m, 1280, 720, st).items[0].h > 0);
}

TEST(layout_problems_name_text_too_wide_for_its_slab) {
  Menu m;
  m.add_page("root").items = {
      {.id = "long", .text = "A VERY LONG BUTTON LABEL THAT GOES ON AND ON"}};
  MenuStyle st;
  const auto problems = layout_problems(m, layout_menu(m, 1280, 720, st), st);
  CHECK(problems.size() == 1 && problems[0].find("'long'") != std::string::npos);
}

TEST(the_highlight_glides_to_the_focus_and_draws) {
  Menu m = demo();
  MenuStyle st;
  const MenuLayout L = layout_menu(m, 1280, 720, st);
  MenuView v;
  m.input({});
  v.settle(m, L);
  m.input(press(&MenuInput::down));
  v.frame(m, L, 1.0 / 60);
  DrawList dl;
  dl.begin(1280, 720);
  v.draw(dl, m, L, st);
  CHECK(dl.size() > 8);
  for (int i = 0; i < 60; i++) v.frame(m, L, 1.0 / 60);
  CHECK(v.page_in() == 1);
}

TEST(a_frame_makes_one_cue_the_strongest) {
  Menu m = demo();
  m.input({});
  CHECK(menu_cue({}, false) == MenuCue::none);
  CHECK(menu_cue({}, true) == MenuCue::move);
  const auto opened = m.input(press(&MenuInput::accept));  // PLAY: activated, maybe a page
  CHECK(menu_cue(opened, true) == MenuCue::enter);
  CHECK(menu_cue({{EventKind::changed, "p", "i"}}, true) == MenuCue::change);
  CHECK(menu_cue({{EventKind::activated, "p", "i"}, {EventKind::closed, "p", {}}}, false) ==
        MenuCue::back);
  CHECK(menu_cue({{EventKind::back_at_root, "root", {}}}, false) == MenuCue::back);
}

TEST(a_recipe_presses_keys_by_name_and_reads_the_page) {
  Menu m = demo();
  m.input({});  // the focus on its first stop
  MenuInput in;
  CHECK(menu_key("down", in) && in.down);
  CHECK(!menu_key("sideways", in));
  MenuInput letter;
  CHECK(menu_key("y", letter) && letter.letter == 'y');
  CHECK(menu_key("3", letter) && letter.letter == '3' && !menu_key("0", letter));
  MenuInput go;
  CHECK(menu_key("enter", go));
  m.input(in);  // PLAY -> OPTIONS
  m.input(go);  // OPTIONS opened
  const std::string page = describe_page(m);
  CHECK(page.starts_with("page options \"OPTIONS\""));
  CHECK(page.find("\n> sound \"SOUND\" = ON") != std::string::npos);
  CHECK(page.find("\n  volume \"VOLUME\" = 0.8") != std::string::npos);
  CHECK(page.find("camera \"CAMERA\" = CHASE") != std::string::npos);
}

// A slow frame can hold several presses of BACKSPACE: each takes a whole character.
TEST(every_backspace_of_a_frame_takes_a_letter) {
  Menu m;
  Page& p = m.add_page("join");
  p.items = {{.id = "name", .text = "NAME", .kind = ItemKind::text}};
  CHECK(m.focus("name"));
  m.input(MenuInput{.typed = "ab\xc3\xa9x"});
  std::vector<MenuEvent> ev = m.input(MenuInput{.erase = 2});  // the x and the two-byte letter
  CHECK(m.focused()->entry == "ab");
  CHECK(ev.size() == 1 && ev[0].kind == EventKind::changed && ev[0].item == "name");
  m.input(MenuInput{.typed = "c", .erase = 1});  // the letters go before the typed text comes
  CHECK(m.focused()->entry == "ac");
  m.input(MenuInput{.erase = 5});  // more than there is empties it
  CHECK(m.focused()->entry.empty());
  CHECK(m.input(MenuInput{.erase = 5}).empty());  // nothing left to take: no change told
  MenuInput in;
  CHECK(menu_key("backspace", in) && menu_key("backspace", in) && in.erase == 2);
}

TEST(a_text_row_takes_typed_words_and_backspace) {
  Menu m;
  Page& p = m.add_page("join");
  p.items = {{.id = "address", .text = "ADDRESS", .kind = ItemKind::text},
             {.id = "back", .text = "BACK", .kind = ItemKind::back}};
  CHECK(m.focus("address") && m.wants_text());
  std::vector<MenuEvent> ev = m.input(MenuInput{.typed = "10.0.0.2:2750"});
  CHECK(ev.size() == 1 && ev[0].kind == EventKind::changed && ev[0].item == "address");
  CHECK(item_value(*m.focused()) == "10.0.0.2:2750");
  ev = m.input(MenuInput{.typed = "0\x01\n"});  // control codes left out
  CHECK(item_value(*m.focused()) == "10.0.0.2:27500");
  m.input(MenuInput{.erase = true});
  m.input(MenuInput{.typed = "\xc3\xa9"});  // one two-byte character, then taken off whole
  CHECK(m.focused()->entry == "10.0.0.2:2750\xc3\xa9");
  m.input(MenuInput{.erase = true});
  CHECK(m.focused()->entry == "10.0.0.2:2750");
  ev = m.input(MenuInput{.accept = true});
  CHECK(ev.size() == 1 && ev[0].kind == EventKind::activated);
  p.items[0].most = 4;
  p.items[0].entry.clear();
  m.input(MenuInput{.typed = "abcdef"});
  CHECK(m.focused()->entry == "abcd");
  MenuInput in;
  CHECK(menu_key("backspace", in) && in.erase == 1);
  m.move_focus(1);
  CHECK(!m.wants_text());
  CHECK(describe_page(m).find("address \"ADDRESS\" = abcd") != std::string::npos);
}
