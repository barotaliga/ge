// A menu laid out (kits/gen3/menu_draw.hpp) and its fonts (kits/gen3/menu_font.hpp): the font
// file read, text measured and placed, wrapping, what shows, boxes and the game's own items.
//
// ge:summary Tests a menu laid out: fonts, alignment, wrapping, what shows, borders, colour ranges
// ge:keywords test menu-draw menu-font draw_menu menu_letters autowrapped colour-range showcvar
// ge:keywords ownerdraw listbox yesno alignment
// ge:skill gen3 ui testing
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "check.hpp"
#include "gen3/menu_draw.hpp"

namespace {

namespace gn = ge::gen3;
using Kind = gn::MenuPieceKind;

bool near(float a, float b) { return std::fabs(a - b) < 1e-4F; }

// A font of 48 points (scale 1): every letter 10 wide and 12 tall, its box 8 x 12 hung 9 above
// the baseline, but for a tall 'T' of 20.
std::vector<uint8_t> font_file() {
  std::vector<uint8_t> b(256 * 80 + 4 + 64, 0);
  const auto put = [&](size_t at, uint32_t v) {
    for (size_t k = 0; k < 4; ++k) b[at + k] = static_cast<uint8_t>(v >> (8 * k));
  };
  for (size_t c = 0; c < 256; ++c) {
    const size_t at = c * 80;
    put(at, c == 'T' ? 20 : 12);
    put(at + 4, 9);
    put(at + 16, 10);
    put(at + 20, 8);
    put(at + 24, 12);
    put(at + 36, std::bit_cast<uint32_t>(0.5F));
    std::memcpy(&b[at + 48], "fonts/sheet.tga", 15);
  }
  put(size_t{256} * 80, std::bit_cast<uint32_t>(1.0F));
  return b;
}

struct Stage {
  gn::MenuFonts fonts;
  std::map<std::string, std::string, std::less<>> settings;
  gn::MenuGlobals globals;
  gn::MenuFrame frame;
  gn::Menu menu;

  Stage() {
    gn::read_menu_font(font_file(), fonts.normal);
    fonts.big = fonts.small = fonts.normal;
    globals.gradient = "bar";
    frame.fonts = &fonts;
    frame.globals = &globals;
    frame.time_ms = 200;  // a blink's resting half
    frame.setting = [this](std::string_view n) {
      const auto it = settings.find(n);
      return it == settings.end() ? std::string() : it->second;
    };
    menu.visible = true;
    menu.rect = {100, 50, 200, 100};
  }
  gn::MenuItem& add() {
    gn::MenuItem& i = menu.items.emplace_back();
    i.visible = true;
    i.text_scale = 1;
    i.rect = {10, 20, 65, 40};
    return i;
  }
  std::vector<gn::MenuPiece> draw() const {
    std::vector<gn::MenuPiece> out;
    gn::draw_menu(menu, frame, {}, out);
    return out;
  }
};

void say(gn::MenuItem& i, const char* text) {
  i.text = text;
  i.has_text = true;
}

}  // namespace

TEST(a_font_measures_and_lays_out_text) {
  gn::MenuFontSheet sheet;
  CHECK(!gn::read_menu_font(std::vector<uint8_t>(100), sheet));
  gn::MenuFonts fonts;
  CHECK(gn::read_menu_font(font_file(), fonts.normal));
  CHECK(fonts.width("a^1bc", 0.3F) == 9);  // three letters: the colour mark takes no room
  CHECK(fonts.height("aTb", 0.3F) == 6);
  CHECK(fonts.width("abc", 0.5F) == 0);      // the big font was never read
  CHECK(fonts.width("abc", 0.5F, 1) == 15);  // the normal one by its number
  std::vector<gn::MenuLetter> letters;
  gn::menu_letters(fonts, {"a^1b", 10, 40, 0.3F, 0, gn::kMenuShadow, 0, {1, 1, 1, 0.5F}}, letters);
  CHECK(letters.size() == size_t{4});
  CHECK(letters[0].rect.x == 11 && letters[0].colour == (gn::MenuColour{0, 0, 0, 0.5F}));
  CHECK(near(letters[1].rect.y, 40 - 0.3F * 9));
  CHECK(letters[3].colour == (gn::MenuColour{1, 0, 0, 0.5F}));
  CHECK(near(letters[3].rect.x, 13));
  CHECK(letters[3].picture == "fonts/sheet.tga");
}

TEST(text_stands_by_its_alignment) {
  Stage s;
  gn::MenuItem& i = s.add();
  say(i, "abcd");
  i.text_x = 32;
  i.text_y = 15;
  CHECK(s.draw()[0].text.x == 142.0F);
  CHECK(s.draw()[0].text.y == 85.0F);
  i.text_align = gn::kMenuCentre;
  CHECK(s.draw()[0].text.x == 122.0F);
  i.text_align = gn::kMenuRight;
  CHECK(s.draw()[0].text.x == 102.0F);
}

TEST(a_wrapped_text_ends_its_lines_at_the_last_break_that_fits) {
  Stage s;
  gn::MenuItem& i = s.add();  // 65 wide: six letters
  i.auto_wrapped = true;
  say(i, "ab cd ef\n\nabcdefghij k");
  const auto p = s.draw();
  CHECK(p.size() == size_t{4});
  CHECK(p[0].text.text == "ab cd" && p[1].text.text == "ef");
  CHECK(p[1].text.y - p[0].text.y == 17.0F);
  CHECK(p[2].text.text == "abcdefghij");      // a word longer than the box runs on
  CHECK(p[2].text.y - p[1].text.y == 34.0F);  // past the empty line
  CHECK(p[3].text.text == "k");
}

TEST(an_item_shows_by_its_setting_and_its_flags) {
  Stage s;
  gn::MenuItem& i = s.add();
  say(i, "x");
  i.test_setting = "mapname";
  i.test_values = {"One", "two"};
  i.test = gn::MenuTest::show;
  CHECK(s.draw().empty());
  s.settings["mapname"] = "one";
  CHECK(s.draw().size() == size_t{1});
  i.test = gn::MenuTest::hide;
  CHECK(s.draw().empty());
  i.test = gn::MenuTest::disable;
  s.menu.disabled_colour = {0.5F, 0.5F, 0.5F, 1};
  CHECK(s.draw()[0].colour == s.menu.disabled_colour);
  i.visible = false;
  i.owner_flags = 4;
  int32_t held = 4;
  s.frame.holds = [&](int32_t flags) { return (flags & held) != 0; };
  CHECK(s.draw().size() == size_t{1});
  held = 0;
  CHECK(s.draw().empty());
}

TEST(a_box_is_filled_inside_its_border) {
  Stage s;
  s.menu.fill = gn::kMenuFillColour;
  s.menu.back = {0, 0, 1, 1};
  s.menu.border = gn::kMenuBorderFull;
  s.menu.border_size = 2;
  auto p = s.draw();
  CHECK(p.size() == size_t{5});
  CHECK(p[0].rect.x == 102 && p[0].rect.w == 197 && p[0].colour == s.menu.back);
  CHECK(p[2].rect.y == 148 && p[2].rect.h == 2);
  say(s.add(), "x");
  CHECK(s.draw()[5].text.x == 112.0F);  // the items stand past the menu's border
  s.menu.border = gn::kMenuBorderGradient;
  p = s.draw();
  CHECK(p[1].kind == Kind::picture && p[1].picture == "bar" && p[2].rect.y == 149);
}

TEST(the_game_s_own_item_takes_the_colour_of_its_value) {
  Stage s;
  gn::MenuItem& i = s.add();
  i.type = gn::kMenuOwner;
  i.owner = 6;
  i.ranges = {{0, 0.25F, {1, 0, 0, 1}, true}, {0, 1, {0, 1, 0, 0.5F}, true}};
  float now = 0.2F;
  s.frame.value = [&](int32_t owner, bool share) { return owner == 6 && share ? now : -1.0F; };
  s.frame.owner_alpha = 0.5F;
  CHECK(s.draw()[0].kind == Kind::owner && s.draw()[0].item->owner == 6);
  CHECK(s.draw()[0].colour == (gn::MenuColour{1, 0, 0, 0.5F}));
  now = 0.8F;
  CHECK(s.draw()[0].colour == (gn::MenuColour{0, 1, 0, 0.25F}));
  now = 2;
  CHECK(s.draw()[0].colour == (gn::MenuColour{1, 1, 1, 0.5F}));
  say(i, "hp");
  const auto p = s.draw();
  CHECK(p[0].kind == Kind::text && p[1].rect.x == 110 + 20 + 8);
}

TEST(a_setting_s_item_shows_its_value_beside_its_text) {
  Stage s;
  gn::MenuItem& i = s.add();
  say(i, "blood");
  i.type = gn::kMenuYesNo;
  i.setting = "cg_blood";
  s.settings["cg_blood"] = "1";
  auto p = s.draw();
  CHECK(p[1].text.text == "Yes" && p[1].text.x == 110 + 50 + 8);
  i.type = gn::kMenuChoice;
  i.choices = {{"Low", "", 0}, {"High", "", 1}};
  CHECK(s.draw()[1].text.text == "High");
  i.type = gn::kMenuSlider;
  i.least = 0;
  i.most = 2;
  p = s.draw();
  CHECK(p[2].rect.x == 168.0F + 48 - 6);  // the thumb half way along
}

TEST(a_list_shows_the_whole_rows_that_fit) {
  Stage s;
  gn::MenuItem& i = s.add();
  i.type = gn::kMenuList;
  i.rect = {0, 0, 100, 62};
  i.element_h = 20;
  i.outline = {1, 1, 0, 0.3F};
  s.frame.rows = [](float) { return 9; };
  s.frame.cell = [](float, int32_t row, int32_t) {
    return gn::MenuCell{"row " + std::to_string(row), {}};
  };
  std::vector<gn::MenuPlace> places(1);
  places[0].first_row = 2;
  places[0].chosen_row = 3;
  std::vector<gn::MenuPiece> p;
  gn::draw_menu(s.menu, s.frame, {-1, false, false, false, places}, p);
  std::vector<std::string> rows;
  size_t bars = 0;
  for (const gn::MenuPiece& x : p) {
    if (x.kind == Kind::text) rows.push_back(x.text.text);
    if (x.kind == Kind::fill) ++bars;
  }
  CHECK(rows == (std::vector<std::string>{"row 2", "row 3", "row 4"}));
  CHECK(bars == size_t{1});
}
