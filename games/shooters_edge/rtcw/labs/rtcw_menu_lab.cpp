// LAB `se-rtcw-menu`: RETURN TO CASTLE WOLFENSTEIN'S MENU PAGES IN ITS OWN LOOK
// (menu/rtcw_look.hpp, menu/rtcw_menu.hpp), one picture a page: the root with a row in focus, the
// strip ESCAPE opens in a level, a page of keys with its tabs, pages of settings, saves, and a page
// over a level.
//
// `--content` is the game's base folder (its .pk3 files): the letters and pictures are the packs',
// so it has no smoke run. `--t` is the moment drawn (the sliding bands and the flames).
//
// ge:summary Lab: Return to Castle Wolfenstein's menu pages drawn in the packs' own pictures
// ge:keywords lab se-rtcw-menu rtcw menu own-look root strip controls options saves
// ge:skill labs ui
// ge:test tests/rtcw_look_test.cpp
#include <cstddef>
#include <cstdlib>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "lab/lab.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/rtcw/labs/rtcw_lab_files.hpp"
#include "shooters_edge/rtcw/menu/rtcw_look.hpp"
#include "shooters_edge/rtcw/menu/rtcw_menu.hpp"
#include "ui/raster.hpp"

namespace {

namespace lab = ge::lab;
namespace menu = shooters_edge::menu;
namespace ui = ge::ui;

struct Scene {
  const char* id;
  const char* title;
  const char* look_for;
  std::vector<const char*> pages;  // opened in turn from the root
  const char* focus;
  bool in_level;
};

const Scene kScenes[] = {
    {"root",
     "THE MAIN MENU",
     "one line of words round the emblem, OPTIONS lit",
     {},
     "options",
     false},
    {"level", "ESCAPE IN A LEVEL", "a strip of words over the game", {"game"}, "load", true},
    {"controls",
     "CONTROLS: LOOK",
     "four tabs on the strip, a key a row",
     {"controls"},
     "c2",
     false},
    {"shoot", "CONTROLS: SHOOT", "the weapons' keys", {"controls_shoot"}, "c21", false},
    {"options", "OPTIONS", "sliders and switches past one line", {"options"}, "sensitivity", false},
    {"view",
     "VIEW OPTIONS",
     "the crosshair's and status bar's rows",
     {"view"},
     "cg_hudAlpha",
     false},
    {"load", "LOAD GAME", "the saves, the empty ones dim", {"load"}, "", false},
    {"options-level",
     "OPTIONS OVER A LEVEL",
     "the window on the game",
     {"game", "options"},
     "volume",
     true},
    {"leave", "EXIT", "two ways out and BACK", {"game", "leave"}, "disconnect", true},
};

void run(lab::Lab& l) {
  ge::classic::content::SearchPath files;
  std::string error;
  if (!shooters_edge::labs::rtcw_lab_files(l.arg("content"), false, files, error)) {
    l.fail("se-rtcw-menu: " + error, "next: pass --content=<the game's folder of .pk3 files>");
    return;
  }
  const auto find = [&files](std::string_view path, std::vector<uint8_t>& store) {
    return ge::classic::content::find_file(files, path, store);
  };
  const auto art = menu::load_rtcw_look(find);
  if (art == nullptr) {
    l.fail("se-rtcw-menu: the packs do not hold the menu's letters (fonts/fontImage_16.dat)",
           "next: pass --content=<the game's folder of .pk3 files>");
    return;
  }
  menu::OwnLookFrame frame;
  frame.width = std::atoi(l.arg("width").c_str());
  frame.height = std::atoi(l.arg("height").c_str());
  frame.t = std::atof(l.arg("t").c_str());
  for (const Scene& s : kScenes) {
    ui::Menu m = menu::build_menu(menu::rtcw_menu());
    for (const char* page : s.pages) m.open(page);
    ui::Page& top = *m.page(m.top().id);
    for (size_t i = 0; i < top.items.size(); ++i)
      if (top.items[i].id == s.focus) top.focus = static_cast<int>(i);
    frame.in_level = s.in_level;
    frame.level_page = m.top().id == "game";
    ui::DrawList list;
    list.begin(frame.width, frame.height);
    if (s.in_level)
      list.rect({0, 0, static_cast<float>(frame.width), static_cast<float>(frame.height)},
                {0.25f, 0.22f, 0.18f, 1});
    menu::rtcw_look().draw(art.get(), list, m, frame, nullptr);
    ui::Image out = ui::make_image(frame.width, frame.height, {0, 0, 0, 1});
    ui::render(list, out);
    lab::Picture shown;
    shown.width = out.width;
    shown.height = out.height;
    shown.rgba = std::move(out.rgba);
    l.shot({s.id,
            s.title,
            "The page in the packs' own letters and pictures.",
            s.look_for,
            {{"t", l.arg("t")}}},
           shown, lab::Det::measured);
  }
}

const lab::LabSpec kSpec{
    "se-rtcw-menu",
    lab::LabKind::picture,
    "game:shooters_edge",
    "Return to Castle Wolfenstein's menu in its own look (rtcw/menu/rtcw_look.hpp)",
    "ui",
    "Does every page of the menu read in the packs' own letters and pictures, each part where the "
    "game puts it?",
    {
        {"content", "", "the game's base folder of .pk3 files"},
        {"t", "0.5", "the moment drawn, seconds"},
        {"width", "640", "the picture's width, px"},
        {"height", "480", "the picture's height, px"},
    },
    "off",
    run,
};
GE_LAB(kSpec);

}  // namespace
