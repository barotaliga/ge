// The menu files' reader (kits/gen3/menu_file.hpp): the blocks and words read into the model, a
// game's own words, the order the fades are taken in, and what a fault costs.
//
// ge:summary Tests the menu language's reader: blocks, words, lists, a game's own words, faults
// ge:keywords test menu-file menudef itemdef assetglobaldef loadmenu textfile execkey origin
// ge:keywords read_menu read_menu_list later_menu_words find_menu
// ge:skill gen3 ui testing
#include <map>
#include <string>

#include "check.hpp"
#include "gen3/menu_file.hpp"

namespace {

namespace gn = ge::gen3;

using Files = std::map<std::string, std::string>;

gn::ScriptOpen open_in(const Files& files) {
  return [&files](const std::string& path, std::string& text) {
    const auto it = files.find(path);
    if (it == files.end()) return false;
    text = it->second;
    return true;
  };
}

const Files kFiles{
    {"ui/hud.txt", "{ loadMenu { \"ui/a.menu\" \"ui/b.menu\" } // both\n}"},
    {"ui/defs.h", "#define SHADOWED 6\n#define CORNER 10 20\n#define ON 1\n"},
    {"ui/a.menu", R"(#include "ui/defs.h"
{
  assetGlobalDef {
    bigFont "fonts/big" 24
    fadeClamp 1.0 fadeCycle 1 fadeAmount 0.1
    shadowColor 0.1 0.1 0.1 0.25
    somethingElse
  }
  menuDef {
    name "Status" visible ON rect 40 438 172 32 border 1
    onEsc { close status ; open "main" }
    execKey "a" { play "sound/a.wav" }
    itemDef {
      name "health"  GROUP grpA
      rect 5 -2 32 32
      origin CORNER
      textstyle SHADOWED
      ownerdraw 4
      ownerdrawflag 1 ownerdrawFlag 4
      addColorRange 10 999 .63 .47 .25 1
      addColorRangeRel 0 0.1 1 0 0 1
      textscale $evalfloat(0.25 * 2)
      cvarTest "mapname" showCvar { "one" ; "two" }
      columns 2 0 10 5 20 30 8
      cvarFloatList { "Low" 0 "High" -1 }
    }
    itemDef { text "" textfile "text/page.txt" textfont 4 action { hide "page*" ; } }
  }
})"},
    {"ui/b.menu",
     "{ assetGlobalDef { fadeClamp 0.5 } menuDef { name late fullscreen 1 rect 1 2 3 4 } }"},
    {"text/page.txt", "Dear reader,\nit works."},
};

}  // namespace

TEST(a_list_s_menu_files_read_into_menus_and_items) {
  const auto open = open_in(kFiles);
  gn::MenuSet set;
  CHECK(gn::read_menu_list("ui/hud.txt", open, gn::later_menu_words(open), set));
  CHECK(set.faults.empty());
  CHECK(set.menus.size() == size_t{2});
  CHECK(set.globals.big_font.name == "fonts/big" && set.globals.big_font.points == 24);

  const gn::Menu* m = gn::find_menu(set, "STATUS");
  CHECK(m && m->visible && m->border == gn::kMenuBorderFull && m->rect.x == 40);
  CHECK(m->on_escape == (gn::MenuScript{"close", "status", ";", "open", "main"}));
  CHECK(m->keys.size() == 1 && m->keys[0].key == 'a' && m->keys[0].script.size() == 2);
  const gn::MenuItem& i = m->items[0];
  CHECK(i.name == "health" && i.group == "grpA");
  CHECK(i.rect.x == 15 && i.rect.y == 18 && i.rect.w == 32);  // moved by a two-number define
  CHECK(i.type == gn::kMenuOwner && i.owner == 4 && i.owner_flags == 5);
  CHECK(i.text_style == gn::kMenuShadowMore && i.text_scale == 0.5F);
  CHECK(i.ranges.size() == 2 && !i.ranges[0].share && i.ranges[1].share);
  CHECK(i.test == gn::MenuTest::show && i.test_values == (gn::MenuScript{"one", "two"}));
  CHECK(i.columns.size() == 2 && i.columns[1].width == 30);
  CHECK(i.choices.size() == 2 && i.choices[1].shown == "High" && i.choices[1].number == -1);
  CHECK(m->items[1].text == "Dear reader,\nit works." && m->items[1].font == 4);
}

TEST(a_menu_takes_the_fades_set_when_it_is_read) {
  const auto open = open_in(kFiles);
  gn::MenuSet set;
  gn::read_menu_list("ui/hud.txt", open, gn::later_menu_words(open), set);
  CHECK(set.menus[0].fade_clamp == 1.0F);
  CHECK(set.menus[1].fade_clamp == 0.5F);
  CHECK(set.menus[1].fade_cycle == 1);   // the later block left it
  CHECK(set.menus[1].rect.w == 640.0F);  // a full screen whatever its rectangle says
}

TEST(a_game_s_own_words_set_what_it_likes_or_are_kept) {
  const Files files{{"m", "{ menuDef { modal itemDef { tilt 3 left noToggle } } }"}};
  gn::MenuWords words;
  words.menu = {{"modal", "", nullptr}};
  words.item = {{"tilt", "fs", nullptr},
                {"notoggle", "", [](gn::MenuItem& i, const gn::MenuValues&) { i.special = 9; }}};
  gn::MenuSet set;
  CHECK(gn::read_menu("m", open_in(files), words, set));
  CHECK(set.menus[0].more.size() == 1 && set.menus[0].more[0].word == "modal");
  const gn::MenuItem& i = set.menus[0].items[0];
  CHECK(i.more.size() == 1 && i.more[0].numbers[0] == 3 && i.more[0].texts[0] == "left");
  CHECK(i.special == 9.0F);
}

TEST(a_fault_names_its_line_and_costs_the_menu_only_when_a_value_does_not_read) {
  const Files files{
      {"word", "{ menuDef {\n name a\n wobble\n itemDef { rect 1 2 3 4 } } menuDef { name b } }"},
      {"value", "{ menuDef { name a } menuDef { name b\n itemDef { rect 1 2 x 4 } } }"}};
  gn::MenuSet set;
  CHECK(gn::read_menu("word", open_in(files), {}, set));
  CHECK(set.menus.size() == size_t{2});
  CHECK(set.faults.size() == 1 && set.faults[0].find("wobble") != std::string::npos);
  CHECK(set.faults[0].find('3') != std::string::npos);
  gn::MenuSet cut;
  CHECK(!gn::read_menu("value", open_in(files), {}, cut));
  CHECK(cut.menus.size() == size_t{1});
  CHECK(cut.faults.size() == 1 && cut.faults[0].find("'rect'") != std::string::npos);
  CHECK(!gn::read_menu("missing", open_in(files), {}, cut));
}
