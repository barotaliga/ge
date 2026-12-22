// A game's menus running (kits/gen3/menu_stage.hpp): opened and closed with their scripts, focus
// and hover, keys and clicks, fades and moves over time, lists, sliders, typing and key binding.
//
// ge:summary Tests menus running: scripts, focus, clicks, keys, fades, lists, typing, binding
// ge:keywords test menu-stage menustage onopen onclose modal fadeout transition star-names execkey
// ge:keywords listbox doubleclick slider edit-field bind-key outofboundsclick setfocus
// ge:skill gen3 ui testing
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "gen3/keys.hpp"
#include "gen3/menu_stage.hpp"
#include "gen3/text.hpp"

namespace {

namespace gn = ge::gen3;

bool near(float a, float b) { return std::fabs(a - b) < 1e-3F; }

// Every letter 10 wide and 10 tall at scale 1.
gn::MenuFonts fonts_of() {
  gn::MenuFonts f;
  for (gn::MenuGlyph& g : f.normal.glyphs) g.height = g.top = g.advance = g.w = g.h = 10;
  f.normal.scale = 1;
  f.big = f.small = f.normal;
  return f;
}

// A game round the menus of one text, writing down what they ask of it.
struct Game {
  gn::MenuFonts fonts = fonts_of();
  std::map<std::string, std::string, std::less<>> settings;
  std::string heard;  // everything asked, by spaces
  gn::MenuSet set;
  gn::MenuFrame frame;
  int32_t rows = 0;
  gn::MenuStage stage;

  explicit Game(const std::string& text, gn::MenuRules rules = {})
      : set(read(text)), stage(set, frame, host(), rules) {
    frame.fonts = &fonts;
    frame.globals = &set.globals;
    frame.setting = [this](std::string_view n) {
      const auto it = settings.find(n);
      return it == settings.end() ? std::string() : it->second;
    };
    frame.rows = [this](float) { return rows; };
  }
  static gn::MenuSet read(const std::string& text) {
    gn::MenuSet s;
    const auto open = [&](const std::string&, std::string& out) {
      out = "{ assetGlobalDef { fadeClamp 1 fadeCycle 1 fadeAmount .25 } " + text + " }";
      return true;
    };
    CHECK(gn::read_menu("m", open, gn::later_menu_words(open), s));
    return s;
  }
  void hear(const std::string& what) { heard += what + " "; }
  gn::MenuHost host() {
    gn::MenuHost h;
    h.set = [this](std::string_view n, const std::string& v) { settings[std::string(n)] = v; };
    h.command = [this](const std::string& c) { hear("exec:" + c); };
    h.play = [this](const std::string& s) { hear("play:" + s); };
    h.loop = [this](const std::string& t) { hear("loop:" + t); };
    h.word = [this](const std::string& w, gn::MenuArgs& a, gn::MenuSpot) {
      if (w != "uiScript") return false;
      std::string name;
      a.text(name);
      hear("game:" + name);
      return true;
    };
    h.chosen = [this](float, int32_t row) { hear("row:" + std::to_string(row)); };
    h.bind = [this](const std::string& c, int32_t k) { hear(c + "=" + std::to_string(k)); };
    h.none_left = [this] { hear("none"); };
    return h;
  }
  std::string take() {
    std::string out;
    out.swap(heard);
    return out;
  }
  gn::MenuItem& item(std::string_view name) {
    for (gn::Menu& m : set.menus)
      for (gn::MenuItem& i : m.items)
        if (gn::same_text(i.name, name)) return i;
    CHECK(false);
    return set.menus[0].items[0];
  }
  void press(int32_t key) {
    stage.key(key, true);
    stage.key(key, false);
  }
  void click(float x, float y) {
    stage.pointer(x, y);
    press(gn::kKeyyMouse1);
  }
  void type(std::string_view text) {
    for (const char c : text) stage.key(c | gn::kCharFlag, true);
  }
  void pass(int32_t ms) {
    frame.time_ms += ms;
    stage.advance();
  }
};

}  // namespace

TEST(menus_open_and_close) {
  Game g(R"(
    menuDef { name "one" fullscreen 1 onOpen { play "in" ; open "two" } onClose { play "out" }
              soundLoop "tune" }
    menuDef { name "two" rect 0 0 100 100 onOpen { exec "say hi" ; uiScript Start now ; odd 1 2 ;
              play "after" } onESC { close two } }
    menuDef { name "box" rect 0 0 100 100 onOpen { play "box" } })");
  CHECK(!g.stage.open("nothing"));
  CHECK(!g.stage.key(gn::kKeyyEnter, true));
  CHECK(g.stage.open("ONE"));
  CHECK(g.take() == "play:in exec:say hi game:Start play:after loop:tune ");
  CHECK(g.stage.showing() == 2);
  CHECK(g.stage.any_full_screen());
  CHECK(g.stage.focused()->name == "two");
  g.press(gn::kKeyyEscape);
  CHECK(g.stage.showing() == 1);
  CHECK(g.stage.focused() == nullptr);  // the first gave its focus away
  g.set.menus[2].modal = true;
  g.stage.open("one");
  g.take();
  g.stage.close("two");
  g.stage.open("two");
  g.take();
  g.stage.open("box");
  CHECK(g.stage.focused()->name == "box");
  g.stage.close("box");
  CHECK(g.stage.focused()->name == "two");
  CHECK(g.take() == "play:box exec:say hi game:Start play:after ");
  g.stage.close_all();
  CHECK(g.take() == "play:out ");
  CHECK(g.stage.showing() == 0);
}

static constexpr const char* kButtons = R"(
  menuDef { name "main" fullscreen 1 visible 1
    itemDef { name "label" type 0 decoration text "abc" rect 0 0 90 20 visible 1 }
    itemDef { name "first" group "all" type 1 text "ab" rect 100 100 50 20 visible 1
              mouseEnter { play "over1" } mouseExit { play "off1" } action { play "did1" } }
    itemDef { name "words" group "all" type 0 text "abcd" textscale 1 textalignx 5 textaligny 15
              rect 100 130 100 20 visible 1 mouseEnterText { play "on" } mouseExitText { play "no" }
              action { play "did2" } }
    itemDef { name "third" type 11 text "x" cvar "flag" rect 100 160 50 20 visible 1
              action { play "did3" } }
    itemDef { name "never" type 1 text "ab" rect 100 190 50 20 visible 1 cvarTest "flag"
              enableCvar { "2" } } execKey "q" { play "quick" } })";

TEST(focus_goes_by_pointer_and_keys) {
  Game g(kButtons);
  g.stage.open("main");
  g.stage.pointer(10, 10);
  CHECK(g.stage.focused_item(0) == -1);
  g.stage.pointer(110, 110);
  CHECK(g.stage.focused_item(0) == 1);
  g.press(gn::kKeyyMouse1);
  CHECK(g.take() == "play:over1 play:did1 ");
  // In the text's rectangle but off its words, then on them.
  g.stage.pointer(180, 140);
  CHECK(g.stage.focused_item(0) == 1);
  g.press(gn::kKeyyMouse1);  // the item in focus is no longer under the pointer
  CHECK(g.take() == "play:off1 ");
  g.click(120, 140);
  CHECK(g.stage.focused_item(0) == 2);
  CHECK(g.take() == "play:on play:did2 ");
  // By key to the setting's item, turned and turned back; the disabled one is passed over.
  g.press(gn::kKeyyDown);
  CHECK(g.stage.focused_item(0) == 3);
  g.press(gn::kKeyyEnter);
  CHECK(g.settings["flag"] == "1");
  g.press(169);  // the keypad's Enter
  CHECK(g.settings["flag"] == "0");
  CHECK(g.take() == "play:no play:did3 play:did3 ");
  g.press(gn::kKeyyTab);
  CHECK(g.stage.focused_item(0) == 1);
  g.press(gn::kKeyyUp);
  CHECK(g.stage.focused_item(0) == 3);
  g.take();
  g.press('q');
  CHECK(g.take() == "play:quick ");
  g.press(gn::kKeyyRight);
  CHECK(g.stage.focused_item(0) == 3);
}

TEST(rules_differ_by_game) {
  gn::MenuRules rules;
  rules.side_steps = rules.middle_enters = rules.star_names = true;
  Game g(kButtons, rules);
  g.stage.open("main");
  g.stage.pointer(600, 400);
  g.press(gn::kKeyyRight);
  CHECK(g.stage.focused_item(0) == 1);
  g.press(gn::kKeyyWheelUp);
  CHECK(g.stage.focused_item(0) == 3);
  g.take();
  g.press(gn::kKeyyMouse3);
  CHECK(g.settings["flag"] == "1");
  g.item("third").keeps_setting = true;
  g.press(gn::kKeyyMouse3);
  CHECK(g.settings["flag"] == "1");
  CHECK(g.take() == "play:did3 play:did3 ");
  g.stage.show_items(0, "fi*", false);
  CHECK(!g.item("first").visible);
  g.stage.show_items(0, "FI*", true);
  CHECK(!g.item("first").visible);
  g.stage.show_items(0, "ALL", true);
  CHECK(g.item("first").visible);
}

TEST(fades_and_moves_take_time) {
  Game g(R"(menuDef { name "m" fullscreen 1 visible 1
    itemDef { name "cover" group "g" style 1 background "black" backcolor 0 0 0 1
              rect 0 0 640 480 visible 1 }
    itemDef { name "plain" group "g" style 1 backcolor 1 0 0 1 rect 0 0 10 10 visible 1 }
    itemDef { name "slab" style 1 rect 0 0 10 10 }
    itemDef { name "moon" style 1 rect 100 100 20 20 visible 1 }
    onOpen { fadeout g ; transition slab 0 0 10 10 100 40 10 10 10 4 ;
             orbit moon 190 90 100 100 0 ; setitemcolor plain forecolor .5 0 0 1 } })");
  g.stage.open("m");
  CHECK(g.item("slab").visible);
  CHECK(g.item("plain").fore_set && near(g.item("plain").fore[0], 0.5F));
  g.pass(11);
  CHECK(near(g.item("cover").back[3], 0.75F));
  CHECK(near(g.item("slab").rect.x, 25) && near(g.item("slab").rect.y, 10));
  // The orbit keeps its distance from its centre.
  const gn::MenuRect moon = g.item("moon").rect;
  CHECK(moon.y > 90);
  CHECK(near(std::hypot(moon.x + 10 - 100, moon.y + 10 - 100), 100));
  for (int k = 0; k < 6; ++k) g.pass(11);
  CHECK(!g.item("cover").visible);
  CHECK(g.item("plain").visible);  // a plain fill with no text has nothing that fades
  CHECK(near(g.item("slab").rect.x, 100) && near(g.item("slab").rect.y, 40));
  g.stage.fade_items(0, "cover", true);
  for (int k = 0; k < 6; ++k) g.pass(11);
  CHECK(near(g.item("cover").back[3], 1));
}

TEST(lists_scroll_and_choose) {
  // Ten rows of 20 fit in 200; the bar is the last 16 across.
  Game g(R"(menuDef { name "m" fullscreen 1 visible 1
    itemDef { name "list" type 6 feeder 3 elementheight 20 elementwidth 80 rect 0 0 100 200 visible 1
              doubleClick { play "twice" } } })");
  g.rows = 30;
  g.stage.open("m");
  g.click(20, 50);
  CHECK(g.take() == "row:2 ");
  g.pass(100);
  g.click(20, 50);
  CHECK(g.take() == "play:twice ");
  g.press(gn::kKeyyDown);
  g.press(gn::kKeyyPageDown);
  CHECK(g.take() == "row:3 row:13 ");
  CHECK(g.stage.place(0, 0).first_row == 4);
  g.click(92, 5);
  CHECK(g.stage.place(0, 0).first_row == 3);
  g.press(gn::kKeyyEnd);
  CHECK(g.stage.place(0, 0).first_row == 21);
  g.press(gn::kKeyyHome);
  // Held on the arrow: once at once, then again after half a second.
  g.stage.pointer(92, 195);
  g.stage.key(gn::kKeyyMouse1, true);
  g.pass(400);
  CHECK(g.stage.place(0, 0).first_row == 1);
  g.pass(200);
  CHECK(g.stage.place(0, 0).first_row == 2);
  g.stage.key(gn::kKeyyMouse1, false);
  g.pass(1000);
  CHECK(g.stage.place(0, 0).first_row == 2);
  // The thumb dragged to the end.
  g.press(gn::kKeyyHome);
  g.stage.pointer(92, 25);
  g.stage.key(gn::kKeyyMouse1, true);
  g.stage.pointer(92, 190);
  g.pass(10);
  CHECK(g.stage.place(0, 0).first_row == 21);
  CHECK(g.stage.place(0, 0).thumb > 0);
  g.stage.key(gn::kKeyyMouse1, false);
  CHECK(g.stage.place(0, 0).thumb < 0);
  // Below the last row nothing is chosen.
  g.rows = 3;
  g.stage.choose(3, 0);
  g.take();
  g.click(20, 150);
  CHECK(g.take().empty());
  g.stage.scroll(3, true);
  CHECK(g.take() == "row:1 ");
}

TEST(values_change_under_the_pointer) {
  Game g(R"(menuDef { name "m" fullscreen 1 visible 1
    itemDef { name "slide" type 10 cvarFloat "vol" 0 0 2 rect 0 0 120 20 visible 1 }
    itemDef { name "pick" type 12 cvar "mode" cvarFloatList { "a" 1 "b" 2.5 } rect 0 30 90 20
              visible 1 }
    itemDef { name "key" type 13 cvar "+forward" rect 0 60 90 20 visible 1 } })");
  g.stage.open("m");
  g.click(48, 10);
  CHECK(g.settings["vol"] == "1.000000");
  g.stage.pointer(50, 10);
  g.stage.key(gn::kKeyyMouse1, true);
  g.stage.pointer(500, 300);
  g.pass(10);
  g.stage.key(gn::kKeyyMouse1, false);
  CHECK(g.settings["vol"] == "2.000000");
  g.settings["mode"] = "1";
  g.click(10, 40);
  CHECK(g.settings["mode"] == "2.500000");
  g.click(10, 40);
  CHECK(g.settings["mode"] == "1");
  g.click(10, 70);
  CHECK(g.stage.binding());
  g.press('`');
  CHECK(g.stage.binding());
  g.press('w');
  CHECK(!g.stage.binding());
  g.click(10, 70);
  g.press(gn::kKeyyBackspace);
  g.click(10, 70);
  g.press(gn::kKeyyEscape);
  CHECK(g.take() == "+forward=119 +forward=-1 ");
}

TEST(text_is_typed) {
  Game g(R"(menuDef { name "m" fullscreen 1 visible 1
    itemDef { name "name" type 4 cvar "name" maxChars 6 maxPaintChars 3 rect 0 0 90 20 visible 1
              accept { play "ok" } }
    itemDef { name "count" type 9 cvar "count" rect 0 30 90 20 visible 1 } })");
  g.settings["name"] = "abc";
  g.stage.open("m");
  g.click(10, 10);
  CHECK(g.stage.typing());
  g.type("XYzwvut");
  CHECK(g.settings["name"] == "XYzwvu");
  CHECK(g.stage.place(0, 0).first_letter == 3);
  g.press(gn::kKeyyHome);
  CHECK(g.stage.place(0, 0).first_letter == 0);
  g.press(gn::kKeyyDelete);
  g.press(gn::kKeyyInsert);
  g.type("-");
  CHECK(g.settings["name"] == "-Yzwvu");
  g.press(gn::kKeyyEnd);
  g.type("\b");
  CHECK(g.settings["name"] == "-Yzwv");
  g.press(gn::kKeyyTab);
  CHECK(g.stage.typing());
  g.type("4x2");
  CHECK(g.settings["count"] == "42");
  g.press(gn::kKeyyUp);
  g.press(gn::kKeyyEnter);
  CHECK(!g.stage.typing());
  CHECK(g.take() == "play:ok ");
}

TEST(a_click_outside) {
  const std::string text = R"(
    menuDef { name "back" rect 0 0 300 300 visible 1 onClose { play "backout" }
      itemDef { name "b" type 1 rect 10 10 50 20 visible 1 action { play "hit" } } }
    menuDef { name "front" rect 400 0 100 100 onClose { play "out" } })";
  Game g(text);
  g.stage.open("front");
  g.click(200, 200);  // nothing there
  CHECK(g.take().empty());
  g.click(20, 20);
  CHECK(g.take() == "play:out play:hit ");
  CHECK(!g.set.menus[1].visible);
  gn::MenuRules keeps;
  keeps.outside_keeps = true;
  Game k(text, keeps);
  k.stage.open("front");
  k.click(20, 20);
  CHECK(k.take() == "play:hit ");
  CHECK(k.set.menus[1].visible);
  CHECK(k.stage.focused()->name == "back");
  k.set.menus[0].closes_outside = k.set.menus[1].closes_outside = true;
  k.stage.close("front");
  k.take();
  k.click(600, 400);
  CHECK(k.take() == "play:backout none ");
}
