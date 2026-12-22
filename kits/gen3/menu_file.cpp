// The menu language read: one walk over a block of words, each word a row of a table saying what
// follows it and what it sets, for the shared words and a game's own alike.
//
// ge:summary The menu files' word tables and the one walk that reads a block by them
// ge:keywords menu-file menudef itemdef word-table read_menu later_menu_words textfile textfont
// ge:keywords addcolorrangerel execkey menu_list find_menu
// ge:skill gen3 ui
// ge:test tests/gen3_menu_file_test.cpp
#include "gen3/menu_file.hpp"

#include <algorithm>
#include <type_traits>
#include <utility>

#include "gen3/text.hpp"
#include "gen3/words.hpp"

namespace ge::gen3 {

namespace {

using V = MenuValues;

MenuColour colour_at(const V& v, size_t i) {
  return {v.numbers[i], v.numbers[i + 1], v.numbers[i + 2], v.numbers[i + 3]};
}
MenuRect rect_at(const V& v) { return {v.numbers[0], v.numbers[1], v.numbers[2], v.numbers[3]}; }
int32_t whole(const V& v, size_t i = 0) { return static_cast<int32_t>(v.numbers[i]); }

// What sets one member from the first value of its kind.
template <class T, class Owner>
auto number(T Owner::*member) {
  return [member](auto& to, const V& v) { to.*member = static_cast<T>(v.numbers[0]); };
}
template <class Owner>
auto text(std::string Owner::*member) {
  return [member](auto& to, const V& v) { to.*member = v.texts[0]; };
}
template <class Owner>
auto script(MenuScript Owner::*member) {
  return [member](auto& to, const V& v) { to.*member = v.script; };
}
template <class Owner>
auto colour(MenuColour Owner::*member) {
  return [member](auto& to, const V& v) { to.*member = colour_at(v, 0); };
}
template <class Owner>
auto flag(bool Owner::*member) {
  return [member](auto& to, const V&) { to.*member = true; };
}
template <class Owner>
auto font(MenuFont Owner::*member) {
  return [member](auto& to, const V& v) { to.*member = {v.texts[0], whole(v)}; };
}

// The words a menu and an item share.
template <class Block>
std::vector<MenuWord<Block>> box_words() {
  return {
      {"name", "s", text(&MenuBox::name)},
      {"rect", "r", [](Block& b, const V& v) { b.rect = rect_at(v); }},
      {"style", "f", number(&MenuBox::fill)},
      {"border", "f", number(&MenuBox::border)},
      {"bordersize", "f", number(&MenuBox::border_size)},
      {"visible", "f", [](Block& b, const V& v) { b.visible = b.visible || whole(v) != 0; }},
      {"backcolor", "c", colour(&MenuBox::back)},
      {"forecolor", "c",
       [](Block& b, const V& v) {
         b.fore = colour_at(v, 0);
         b.fore_set = true;
       }},
      {"bordercolor", "c", colour(&MenuBox::border_colour)},
      {"outlinecolor", "c", colour(&MenuBox::outline)},
      {"background", "s", text(&MenuBox::background)},
      {"cinematic", "s", text(&MenuBox::film)},
      {"ownerdrawflag", "f", [](Block& b, const V& v) { b.owner_flags |= whole(v); }},
  };
}

std::vector<MenuWord<MenuItem>> item_words() {
  using I = MenuItem;
  auto words = box_words<I>();
  const auto values = [](MenuTest test) {
    return [test](I& i, const V& v) {
      i.test = test;
      i.test_values.clear();
      for (const std::string& w : v.script)
        if (w != ";") i.test_values.push_back(w);
    };
  };
  const auto choices = [](bool as_text) {
    return [as_text](I& i, const V& v) {
      i.choices.clear();
      i.choices_are_text = as_text;
      for (size_t k = 0; k < v.texts.size() / (as_text ? 2 : 1); ++k) {
        MenuChoice& c = i.choices.emplace_back();
        c.shown = v.texts[as_text ? k * 2 : k];
        if (as_text)
          c.text = v.texts[k * 2 + 1];
        else
          c.number = v.numbers[k];
      }
    };
  };
  std::vector<MenuWord<I>> own = {
      {"group", "s", text(&I::group)},
      {"text", "s",
       [](I& i, const V& v) {
         i.text = v.texts[0];
         i.has_text = true;
       }},
      {"type", "f", number(&I::type)},
      {"ownerdraw", "f",
       [](I& i, const V& v) {
         i.owner = whole(v);
         i.type = kMenuOwner;
       }},
      {"align", "f", number(&I::align)},
      {"textalign", "f", number(&I::text_align)},
      {"textalignx", "f", number(&I::text_x)},
      {"textaligny", "f", number(&I::text_y)},
      {"textscale", "f", number(&I::text_scale)},
      {"textstyle", "f", number(&I::text_style)},
      {"wrapped", "", flag(&I::wrapped)},
      {"autowrapped", "", flag(&I::auto_wrapped)},
      {"decoration", "", flag(&I::decoration)},
      {"special", "f", number(&I::special)},
      {"feeder", "f", number(&I::special)},
      {"cvar", "s",
       [](I& i, const V& v) {
         i.setting = v.texts[0];
         i.least = i.most = i.initial = -1;
       }},
      {"cvarfloat", "sfff",
       [](I& i, const V& v) {
         i.setting = v.texts[0];
         i.initial = v.numbers[0];
         i.least = v.numbers[1];
         i.most = v.numbers[2];
       }},
      {"cvarstrlist", "p", choices(true)},
      {"cvarfloatlist", "n", choices(false)},
      {"cvartest", "s", text(&I::test_setting)},
      {"enablecvar", "{", values(MenuTest::enable)},
      {"disablecvar", "{", values(MenuTest::disable)},
      {"showcvar", "{", values(MenuTest::show)},
      {"hidecvar", "{", values(MenuTest::hide)},
      {"addcolorrange", "ffc",
       [](I& i, const V& v) {
         i.ranges.push_back({v.numbers[0], v.numbers[1], colour_at(v, 2), false});
       }},
      {"maxchars", "f", number(&I::most_letters)},
      {"maxpaintchars", "f", number(&I::most_shown)},
      {"horizontalscroll", "", flag(&I::sideways)},
      {"notselectable", "", flag(&I::not_selectable)},
      {"elementwidth", "f", number(&I::element_w)},
      {"elementheight", "f", number(&I::element_h)},
      {"elementtype", "f", [](I& i, const V& v) { i.pictures = whole(v) == 1; }},
      {"columns", "t",
       [](I& i, const V& v) {
         i.columns.clear();
         for (size_t k = 0; k + 2 < v.numbers.size(); k += 3)
           i.columns.push_back({whole(v, k), whole(v, k + 1), whole(v, k + 2)});
       }},
      {"asset_model", "s", text(&I::model)},
      {"asset_shader", "s", text(&I::picture)},
      {"model_origin", "fff",
       [](I& i, const V& v) { i.model_origin = {v.numbers[0], v.numbers[1], v.numbers[2]}; }},
      {"model_fovx", "f", number(&I::model_fov_x)},
      {"model_fovy", "f", number(&I::model_fov_y)},
      {"model_rotation", "f", number(&I::model_turn)},
      {"model_angle", "f", number(&I::model_angle)},
      {"focussound", "s", text(&I::focus_sound)},
      {"action", "{", script(&I::action)},
      {"doubleclick", "{", script(&I::double_click)},
      {"onfocus", "{", script(&I::on_focus)},
      {"leavefocus", "{", script(&I::leave_focus)},
      {"mouseenter", "{", script(&I::mouse_enter)},
      {"mouseexit", "{", script(&I::mouse_exit)},
      {"mouseentertext", "{", script(&I::mouse_enter_text)},
      {"mouseexittext", "{", script(&I::mouse_exit_text)},
  };
  words.insert(words.end(), own.begin(), own.end());
  return words;
}

std::vector<MenuWord<Menu>> menu_words() {
  auto words = box_words<Menu>();
  std::vector<MenuWord<Menu>> own = {
      {"font", "s", text(&Menu::font)},
      {"fullscreen", "f", number(&Menu::full_screen)},
      {"ownerdraw", "f", number(&Menu::owner)},
      {"onopen", "{", script(&Menu::on_open)},
      {"onclose", "{", script(&Menu::on_close)},
      {"onesc", "{", script(&Menu::on_escape)},
      {"focuscolor", "c", colour(&Menu::focus_colour)},
      {"disablecolor", "c", colour(&Menu::disabled_colour)},
      {"outofboundsclick", "", flag(&Menu::closes_outside)},
      {"popup", "", flag(&Menu::popup)},
      {"soundloop", "s", text(&Menu::sound_loop)},
      {"fadeclamp", "f", number(&Menu::fade_clamp)},
      {"fadecycle", "f", number(&Menu::fade_cycle)},
      {"fadeamount", "f", number(&Menu::fade_amount)},
  };
  words.insert(words.end(), own.begin(), own.end());
  return words;
}

std::vector<MenuWord<MenuGlobals>> global_words() {
  using G = MenuGlobals;
  return {
      {"font", "sf", font(&G::font)},
      {"smallfont", "sf", font(&G::small_font)},
      {"bigfont", "sf", font(&G::big_font)},
      {"gradientbar", "s", text(&G::gradient)},
      {"cursor", "s", text(&G::cursor)},
      {"menuentersound", "s", text(&G::enter_sound)},
      {"menuexitsound", "s", text(&G::exit_sound)},
      {"menubuzzsound", "s", text(&G::buzz_sound)},
      {"itemfocussound", "s", text(&G::focus_sound)},
      {"fadeclamp", "f", number(&G::fade_clamp)},
      {"fadecycle", "f", number(&G::fade_cycle)},
      {"fadeamount", "f", number(&G::fade_amount)},
      {"shadowx", "f", number(&G::shadow_x)},
      {"shadowy", "f", number(&G::shadow_y)},
      {"shadowcolor", "c", colour(&G::shadow_colour)},
  };
}

bool closes(const ScriptToken& t) { return t.kind == ScriptKind::mark && t.text == "}"; }

bool read_number(ScriptReader& in, V& v) {
  ScriptToken t;
  if (!in.signed_number(t)) return false;
  v.numbers.push_back(static_cast<float>(t.value));
  return true;
}

// A braced run of words: every one of them for a script, names each with its number for `n`,
// commas and semicolons between them for `p` and `n`.
bool read_braced(ScriptReader& in, char kind, V& v) {
  if (!in.expect("{")) return false;
  ScriptToken t;
  while (in.next(t)) {
    if (closes(t)) return true;
    if (kind == '{') {
      v.script.push_back(t.text);
      continue;
    }
    if (t.kind == ScriptKind::mark && (t.text == "," || t.text == ";")) continue;
    v.texts.push_back(t.text);
    if (kind == 'n' && !read_number(in, v)) return false;
  }
  return false;
}

bool read_values(ScriptReader& in, std::string_view takes, V& v) {
  for (const char kind : takes) {
    ScriptToken t;
    int32_t numbers = 0;
    if (kind == 'f') {
      numbers = 1;
    } else if (kind == 'c' || kind == 'r') {
      numbers = 4;
    } else if (kind == 't') {
      if (!in.signed_number(t)) return false;
      numbers = static_cast<int32_t>(std::clamp(t.value, 0.0, 256.0)) * 3;
    } else if (kind == 's') {
      if (!in.next(t)) return false;
      v.texts.push_back(t.text);
    } else if (!read_braced(in, kind, v)) {
      return false;
    }
    for (; numbers > 0; --numbers)
      if (!read_number(in, v)) return false;
  }
  return true;
}

struct Reader {
  ScriptReader in;
  const MenuWords& words;
  MenuSet& set;

  void fault(const std::string& why) { set.faults.push_back(in.where() + ": " + why); }

  template <class Block>
  static const MenuWord<Block>* find(const std::vector<MenuWord<Block>>& list,
                                     const std::string& word) {
    const auto it = std::find_if(list.begin(), list.end(),
                                 [&](const auto& w) { return same_text(w.word, word); });
    return it == list.end() ? nullptr : &*it;
  }

  // A block's words up to its closing brace: false on a value that did not read. `inner` takes a
  // word that opens a block inside this one: 1 taken, 0 not its word, -1 it did not read.
  template <class Block, class Inner>
  bool block(Block& to, const std::vector<MenuWord<Block>>& game,
             const std::vector<MenuWord<Block>>& kit, const char* what, const Inner& inner) {
    ScriptToken t;
    if (!in.expect("{")) {
      fault(std::string("no '{' opens ") + what + "; next: brace its words");
      return false;
    }
    while (in.next(t)) {
      if (closes(t)) return true;
      const int took = inner(t.text);
      if (took < 0) return false;
      if (took > 0) continue;
      const MenuWord<Block>* w = find(game, t.text);
      if (!w) w = find(kit, t.text);
      if (!w) {
        if constexpr (!std::is_same_v<Block, MenuGlobals>)
          fault("'" + t.text + "' is no word of " + what +
                "; next: check its spelling, or give it " + "as one of the game's words");
        continue;
      }
      V v;
      if (!read_values(in, w->takes, v)) {
        fault("what follows '" + t.text + "' in " + what + " does not read (" +
              (in.fault().empty() ? "a number was expected" : in.fault()) +
              "); next: give it what the word takes");
        return false;
      }
      if (w->set)
        w->set(to, v);
      else
        to.more.push_back({w->word, std::move(v.numbers), std::move(v.texts)});
    }
    fault(std::string("the file ends inside ") + what + "; next: close its brace");
    return false;
  }

  bool menu() {
    static const auto kMenu = menu_words();
    static const auto kItem = item_words();
    Menu m;
    m.fade_clamp = set.globals.fade_clamp;
    m.fade_amount = set.globals.fade_amount;
    m.fade_cycle = set.globals.fade_cycle;
    const auto none = [](const std::string&) { return 0; };
    const auto item = [&](const std::string& word) {
      if (!same_text(word, "itemDef")) return 0;
      MenuItem i;
      if (!block(i, words.item, kItem, "an item", none)) return -1;
      m.items.push_back(std::move(i));
      return 1;
    };
    if (!block(m, words.menu, kMenu, "a menu", item)) return false;
    if (m.full_screen) m.rect = {0, 0, 640, 480};
    set.menus.push_back(std::move(m));
    return true;
  }

  bool file() {
    static const auto kGlobals = global_words();
    const auto none = [](const std::string&) { return 0; };
    ScriptToken t;
    while (in.next(t)) {
      if (closes(t)) return true;
      if (same_text(t.text, "assetGlobalDef")) {
        if (!block(set.globals, words.globals, kGlobals, "the global block", none)) return false;
      } else if (same_text(t.text, "menuDef") && !menu()) {
        return false;
      }
    }
    if (!in.fault().empty()) set.faults.push_back(in.fault());
    return in.fault().empty();
  }
};

}  // namespace

MenuWords later_menu_words(ScriptOpen open) {
  MenuWords w;
  w.globals = {{"handwritingfont", "sf", font(&MenuGlobals::handwriting)}};
  w.menu = {
      {"execkey", "s{",
       [](Menu& m, const V& v) {
         const std::string& key = v.texts[0];
         m.keys.push_back({key.empty() ? 0 : static_cast<uint8_t>(key[0]), v.script});
       }},
      {"execkeyint", "f{", [](Menu& m, const V& v) { m.keys.push_back({whole(v), v.script}); }},
  };
  w.item = {
      {"textfile", "s",
       [open = std::move(open)](MenuItem& i, const V& v) {
         i.has_text = open && open(v.texts[0], i.text);
         if (!i.has_text) i.text.clear();
       }},
      {"textfont", "f", number(&MenuItem::font)},
      {"origin", "ff",
       [](MenuItem& i, const V& v) {
         i.rect.x += v.numbers[0];
         i.rect.y += v.numbers[1];
       }},
      {"addcolorrangerel", "ffc",
       [](MenuItem& i, const V& v) {
         i.ranges.push_back({v.numbers[0], v.numbers[1], colour_at(v, 2), true});
       }},
      {"accept", "{", script(&MenuItem::accept)},
      {"model_animplay", "ffff",
       [](MenuItem& i, const V& v) {
         i.model_first = whole(v, 0);
         i.model_frames = whole(v, 1);
         i.model_rate = v.numbers[3];
       }},
  };
  return w;
}

bool read_menu(const std::string& path, const ScriptOpen& open, const MenuWords& words,
               MenuSet& into) {
  Reader r{ScriptReader(open), words, into};
  if (!r.in.start(path)) {
    into.faults.push_back("the menu file " + path +
                          " cannot be opened; next: check the name in the list that loads it");
    return false;
  }
  return r.file();
}

bool menu_list(const std::string& path, const ScriptOpen& open, std::vector<std::string>& files) {
  std::string body;
  if (!open || !open(path, body)) return false;
  WordReader in(body);
  std::string w;
  bool naming = false;  // inside loadMenu's braces
  while (in.next(w) && !w.empty()) {
    if (naming) {
      if (w == "}")
        naming = false;
      else
        files.push_back(w);
    } else if (w == "}") {
      break;
    } else if (same_text(w, "loadMenu")) {
      naming = in.next(w) && w == "{";
      if (!naming) break;
    }
  }
  return true;
}

bool read_menu_list(const std::string& path, const ScriptOpen& open, const MenuWords& words,
                    MenuSet& into) {
  std::vector<std::string> files;
  if (!menu_list(path, open, files)) {
    into.faults.push_back("the menu list " + path +
                          " cannot be opened; next: check the setting that names it");
    return false;
  }
  bool all = true;
  for (const std::string& f : files) all = read_menu(f, open, words, into) && all;
  return all;
}

Menu* find_menu(MenuSet& set, std::string_view name) {
  const auto it = std::find_if(set.menus.begin(), set.menus.end(),
                               [&](const Menu& m) { return same_text(m.name, name); });
  return it == set.menus.end() ? nullptr : &*it;
}

}  // namespace ge::gen3
