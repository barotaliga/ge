// The menu language's script words performed on a stage's menus.
//
// ge:summary The menu scripts' own words: show, hide, fades, colours, moves, open, close, settings
// ge:keywords menu-script menuargs setitemcolor setcvar conditionalopen playlooped transition
// ge:keywords orbit setfocus clearcvar star-names uiscript perform
// ge:skill gen3 ui
// ge:test tests/gen3_menu_stage_test.cpp
#include <algorithm>
#include <array>
#include <cmath>

#include "gen3/menu_stage.hpp"
#include "gen3/text.hpp"

namespace ge::gen3 {

namespace {

constexpr int32_t kDeepest = 64;  // scripts opening menus that open menus

// Whether an item's name or group is the one a script names.
bool is_named(const MenuItem& i, std::string_view name, bool stars) {
  if (stars) {
    if (const size_t star = name.find('*'); star != std::string_view::npos) {
      const std::string_view stem = name.substr(0, star);
      return i.name.starts_with(stem) || i.group.starts_with(stem);
    }
  }
  return same_text(i.name, name) || same_text(i.group, name);
}

// The colour of a box that a script calls `part`, or null.
MenuColour* colour_called(MenuBox& b, const std::string& part) {
  if (same_text(part, "backcolor")) return &b.back;
  if (same_text(part, "bordercolor")) return &b.border_colour;
  if (!same_text(part, "forecolor")) return nullptr;
  b.fore_set = true;
  return &b.fore;
}

}  // namespace

bool MenuArgs::text(std::string& out) {
  if (at_ >= script_.size() || script_[at_] == ";") return false;
  out = script_[at_++];
  return true;
}
bool MenuArgs::number(float& out) {
  std::string t;
  if (!text(t)) return false;
  out = read_float(t);
  return true;
}
bool MenuArgs::whole(int32_t& out) {
  float f = 0;
  if (!number(f)) return false;
  out = static_cast<int32_t>(f);
  return true;
}
bool MenuArgs::rect(MenuRect& out) {
  return number(out.x) && number(out.y) && number(out.w) && number(out.h);
}
bool MenuArgs::colour(MenuColour& out) {
  return std::all_of(out.begin(), out.end(), [this](float& part) { return number(part); });
}
bool MenuArgs::word(std::string& out) {
  while (at_ < script_.size() && script_[at_] == ";") ++at_;
  return text(out);
}
void MenuArgs::skip() {
  while (at_ < script_.size() && script_[at_] != ";") ++at_;
}

void MenuStage::run(const MenuScript& script, MenuSpot from) {
  if (script.empty() || depth_ >= kDeepest) return;
  ++depth_;
  MenuArgs args(script);
  for (std::string word; args.word(word);) {
    if (perform(word, args, from)) continue;
    if (!host_.word || !host_.word(word, args, from)) args.skip();
  }
  --depth_;
}

template <class Act>
void MenuStage::each_named(size_t menu, std::string_view name, const Act& act) {
  for (size_t i = 0; i < menus_[menu].items.size(); ++i)
    if (is_named(set_.menus[menu].items[i], name, rules_.star_names))
      act(MenuSpot{menu, static_cast<int32_t>(i)});
}

void MenuStage::show_items(size_t menu, std::string_view name, bool on) {
  each_named(menu, name, [&](MenuSpot s) { item_of(s).visible = on; });
}

void MenuStage::fade_items(size_t menu, std::string_view name, bool in) {
  each_named(menu, name, [&](MenuSpot s) {
    item_of(s).visible = true;
    run_of(s).fade = in ? 1 : -1;
  });
}

void MenuStage::glide(MenuSpot s, const MenuRect& from, const MenuRect& to, int32_t every_ms,
                      float share) {
  const float parts = share > 0 ? share : 1;
  Move& move = run_of(s).move;
  move = {true, false, to, {}, every_ms};
  move.step = {std::fabs(to.x - from.x) / parts, std::fabs(to.y - from.y) / parts,
               std::fabs(to.w - from.w) / parts, std::fabs(to.h - from.h) / parts};
  item_of(s).rect = from;
  item_of(s).visible = true;
}

// True when `word` is the language's own, its values read or not.
bool MenuStage::perform(const std::string& word, MenuArgs& args, MenuSpot from) {
  using Act = void (*)(MenuStage&, MenuArgs&, MenuSpot);
  struct Word {
    const char* word;
    Act act;
  };
  static constexpr std::array kWords{
      Word{"show",
           [](MenuStage& s, MenuArgs& a, MenuSpot at) {
             if (std::string n; a.text(n)) s.show_items(at.menu, n, true);
           }},
      Word{"hide",
           [](MenuStage& s, MenuArgs& a, MenuSpot at) {
             if (std::string n; a.text(n)) s.show_items(at.menu, n, false);
           }},
      Word{"fadein",
           [](MenuStage& s, MenuArgs& a, MenuSpot at) {
             if (std::string n; a.text(n)) s.fade_items(at.menu, n, true);
           }},
      Word{"fadeout",
           [](MenuStage& s, MenuArgs& a, MenuSpot at) {
             if (std::string n; a.text(n)) s.fade_items(at.menu, n, false);
           }},
      Word{"open",
           [](MenuStage& s, MenuArgs& a, MenuSpot) {
             if (std::string n; a.text(n)) s.open(n);
           }},
      Word{"close",
           [](MenuStage& s, MenuArgs& a, MenuSpot) {
             if (std::string n; a.text(n)) s.close(n);
           }},
      Word{"conditionalopen",
           [](MenuStage& s, MenuArgs& a, MenuSpot) {
             std::string setting, when_set, when_not;
             if (a.text(setting) && a.text(when_set) && a.text(when_not))
               s.open(read_float(s.value_of(setting)) != 0 ? when_set : when_not);
           }},
      Word{"setcvar",
           [](MenuStage& s, MenuArgs& a, MenuSpot) {
             std::string name, value;
             if (a.text(name) && a.text(value)) s.set_value(name, value);
           }},
      Word{"clearcvar",
           [](MenuStage& s, MenuArgs& a, MenuSpot) {
             if (std::string n; a.text(n)) s.set_value(n, "");
           }},
      Word{"exec",
           [](MenuStage& s, MenuArgs& a, MenuSpot) {
             if (std::string c; a.text(c) && s.host_.command) s.host_.command(c);
           }},
      Word{"play",
           [](MenuStage& s, MenuArgs& a, MenuSpot) {
             if (std::string n; a.text(n) && s.host_.play) s.host_.play(n);
           }},
      Word{"playlooped",
           [](MenuStage& s, MenuArgs& a, MenuSpot) {
             if (std::string n; a.text(n) && s.host_.loop) s.host_.loop(n);
           }},
      Word{"setcolor",
           [](MenuStage& s, MenuArgs& a, MenuSpot at) {
             std::string part;
             MenuColour c{};
             if (!a.text(part) || !a.colour(c) || at.item < 0) return;
             if (MenuColour* to = colour_called(s.item_of(at), part)) *to = c;
           }},
      Word{"setitemcolor",
           [](MenuStage& s, MenuArgs& a, MenuSpot at) {
             std::string name, part;
             MenuColour c{};
             if (!a.text(name) || !a.text(part) || !a.colour(c)) return;
             s.each_named(at.menu, name, [&](MenuSpot i) {
               if (MenuColour* to = colour_called(s.item_of(i), part)) *to = c;
             });
           }},
      Word{"setteamcolor",
           [](MenuStage& s, MenuArgs&, MenuSpot at) {
             if (at.item >= 0 && s.frame_.team_colour) s.item_of(at).back = s.frame_.team_colour();
           }},
      Word{"setbackground",
           [](MenuStage& s, MenuArgs& a, MenuSpot at) {
             if (std::string n; a.text(n) && at.item >= 0) s.item_of(at).background = n;
           }},
      Word{"setasset",
           [](MenuStage&, MenuArgs& a, MenuSpot) {
             std::string n;
             a.text(n);  // the language names it and gives it nothing to do
           }},
      Word{"setfocus",
           [](MenuStage& s, MenuArgs& a, MenuSpot at) {
             std::string n;
             if (!a.text(n)) return;
             const auto& items = s.set_.menus[at.menu].items;
             const auto it = std::find_if(items.begin(), items.end(),
                                          [&](const MenuItem& i) { return same_text(i.name, n); });
             if (it != items.end() && !it->decoration)
               s.focus({at.menu, static_cast<int32_t>(it - items.begin())});
           }},
      Word{"transition",
           [](MenuStage& s, MenuArgs& a, MenuSpot at) {
             std::string name;
             MenuRect start, end;
             int32_t every = 0;
             float share = 0;
             if (a.text(name) && a.rect(start) && a.rect(end) && a.whole(every) && a.number(share))
               s.each_named(at.menu, name,
                            [&](MenuSpot i) { s.glide(i, start, end, every, share); });
           }},
      Word{"orbit",
           [](MenuStage& s, MenuArgs& a, MenuSpot at) {
             std::string name;
             float x = 0, y = 0, cx = 0, cy = 0;
             int32_t every = 0;
             if (!a.text(name) || !a.number(x) || !a.number(y) || !a.number(cx) || !a.number(cy) ||
                 !a.whole(every))
               return;
             s.each_named(at.menu, name, [&](MenuSpot i) {
               s.run_of(i).move = {false, true, {cx, cy, 0, 0}, {}, every};
               s.item_of(i).rect.x = x;
               s.item_of(i).rect.y = y;
               s.item_of(i).visible = true;
             });
           }},
  };
  for (const Word& w : kWords) {
    if (!same_text(w.word, word)) continue;
    w.act(*this, args, from);
    return true;
  }
  return false;
}

}  // namespace ge::gen3
