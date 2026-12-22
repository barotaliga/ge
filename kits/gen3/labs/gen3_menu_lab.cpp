// LAB `gen3-menu`: a game's menu files read through the kit and laid out as the game shows them,
// on the CPU: every menu of a list, or the ones named, each a picture of the 640 x 480 field with
// the packs' own fonts and pictures.
//
// `--content` is a `.pk3` or a directory of them (a later pack's file over an earlier one's) and
// `--list` the list file whose menus are read; `--menu` names the menus drawn, each a picture of
// its own (none: every visible menu of the list in one picture, as a HUD is drawn). `--set` gives
// settings (`mapname=escape1,ui_page=2`) and `--show` and `--hide` the items or groups as a
// script's own `show` and `hide` would. An item the game draws itself is a thin box with its
// number. `--keys` runs the menus instead (menu_stage.hpp): steps by `;`, each on what is open:
// `open <menu>`, `at <x> <y>`, `click`, `key <name>`, `type <text>`, `do <word> <values>` (a
// script's word on the menu in focus), `wait <ms>` and `shot <name>`, a picture of the screen as it
// then is; one more is taken at the end. `--wide`, `--high` and `--stretch` are the screen's shape.
// With no content, a small menu built in here. The packs stay on the player's own disk.
//
// ge:summary Lab: a gen3 game's HUD and menus read from its files and drawn on the CPU
// ge:keywords lab gen3 menu-file hud notebook menudef draw_menu fonts ownerdraw packs picture
// ge:skill gen3 labs ui
// ge:test tests/gen3_menu_draw_test.cpp
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "assets/tga.hpp"
#include "brush/jpeg.hpp"
#include "brush/material.hpp"
#include "gen3/keys.hpp"
#include "gen3/menu_draw.hpp"
#include "gen3/menu_show.hpp"
#include "gen3/menu_stage.hpp"
#include "gen3/text.hpp"
#include "lab/lab.hpp"
#include "ui/font.hpp"
#include "ui/raster.hpp"
#include "vfs/zip.hpp"

namespace {

namespace br = ge::brush;
namespace gn = ge::gen3;
namespace lab = ge::lab;
namespace ui = ge::ui;
namespace fs = std::filesystem;

std::string lower(std::string s) {
  for (char& c : s) c = char(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
  return s;
}

std::vector<std::string> split(const std::string& s, char at) {
  std::vector<std::string> out;
  for (size_t from = 0; from < s.size();) {
    const size_t end = std::min(s.find(at, from), s.size());
    if (end > from) out.push_back(s.substr(from, end - from));
    from = end + 1;
  }
  return out;
}

// The packs' files by lower-case path, unpacked as they are asked for.
class Packs {
 public:
  bool add(const fs::path& path, std::string& why) {
    std::ifstream in(path, std::ios::binary);
    auto pack = std::make_unique<Pack>();
    pack->bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    if (!in || !ge::vfs::read_zip(pack->bytes, &pack->zip, &why)) return false;
    for (size_t i = 0; i < pack->zip.entries.size(); ++i)
      files_[lower(pack->zip.entries[i].name)] = {pack.get(), i};
    packs_.push_back(std::move(pack));
    return true;
  }
  std::vector<uint8_t> read(const std::string& path) const {
    std::vector<uint8_t> out;
    std::string why;
    const auto it = files_.find(lower(path));
    if (it == files_.end() ||
        !ge::vfs::zip_unpack(it->second.pack->bytes, it->second.pack->zip.entries[it->second.at],
                             &out, &why))
      out.clear();
    return out;
  }
  std::vector<br::ScriptFile> material_scripts() const {
    std::vector<br::ScriptFile> out;
    for (const auto& [name, file] : files_) {
      if (name.rfind("scripts/", 0) != 0 || !name.ends_with(".shader")) continue;
      const std::vector<uint8_t> b = read(name);
      out.push_back({name, std::string(b.begin(), b.end())});
    }
    return out;
  }

 private:
  struct Pack {
    std::vector<uint8_t> bytes;
    ge::vfs::Zip zip;
  };
  struct File {
    const Pack* pack = nullptr;
    size_t at = 0;
  };
  std::vector<std::unique_ptr<Pack>> packs_;
  std::map<std::string, File> files_;
};

// The packs' picture file by a name with any ending or none.
std::optional<ui::Image> open_picture(const Packs& packs, const std::string& path) {
  std::string stem = path;
  if (const size_t dot = stem.rfind('.'); dot != std::string::npos && dot + 4 == stem.size())
    stem.resize(dot);
  for (const char* ending : {".tga", ".jpg"}) {
    const std::vector<uint8_t> bytes = packs.read(stem + ending);
    if (bytes.empty()) continue;
    auto read =
        std::string(ending) == ".jpg" ? br::decode_jpeg(bytes) : ge::assets::decode_tga(bytes);
    if (!read) continue;
    ui::Image out;
    out.width = read->width;
    out.height = read->height;
    out.rgba = std::move(read->rgba);
    return out;
  }
  return std::nullopt;
}

// What the game would draw itself: a thin box with the item's number, or the model's name.
void show_owner(ui::DrawList& list, const gn::MenuPiece& p, const gn::FieldFit& fit) {
  ui::Box b;
  b.rect = fit(gn::field_rect(p.rect));
  b.fill = ui::solid({p.colour[0], p.colour[1], p.colour[2], 0.15F});
  b.border = 2;
  b.border_color = {p.colour[0], p.colour[1], p.colour[2], 0.9F};
  list.box(b);
  const std::string mark =
      p.kind == gn::MenuPieceKind::owner && p.item ? std::to_string(p.item->owner) : p.picture;
  list.text(ui::ui_font(), 22, b.rect.x + 6, b.rect.y + 22, mark, {1, 1, 1, 1});
}

constexpr const char* kBuiltIn = R"({
  assetGlobalDef { fadeClamp 1 }
  menuDef {
    name "panel" visible 1 rect 120 90 400 300 style 1 backcolor .1 .12 .16 1
    border 1 bordersize 2 bordercolor .8 .6 .2 1
    itemDef { name "bar" rect 20 20 356 24 style 1 backcolor .3 .3 .35 1 visible 1 }
    itemDef { name "health" rect 20 60 80 40 ownerdraw 4 visible 1 forecolor .2 .9 .3 1
              addColorRange 0 25 1 .2 .1 1 }
    itemDef { name "late" rect 120 60 80 40 style 1 backcolor .2 .3 .9 1 visible 1
              cvarTest "mapname" showCvar { "two" } }
    itemDef { name "early" rect 220 60 80 40 style 1 backcolor .9 .5 .1 1 visible 1
              cvarTest "mapname" showCvar { "one" } }
  }
})";

struct Loaded {
  Packs packs;
  gn::MenuSet set;
  gn::MenuFonts fonts;
};

bool load(lab::Lab& l, Loaded& to) {
  const std::string content = l.arg("content");
  std::string list = l.arg("list");
  const auto open = [&to, &content](const std::string& path, std::string& text) {
    if (content.empty() && path == "built-in") {
      text = kBuiltIn;
      return true;
    }
    const std::vector<uint8_t> b = to.packs.read(path);
    text.assign(b.begin(), b.end());
    return !b.empty();
  };
  bool read = false;
  if (content.empty()) {
    read = gn::read_menu("built-in", open, gn::later_menu_words(open), to.set);
  } else {
    std::vector<fs::path> packs;
    std::error_code ec;
    if (fs::is_directory(content, ec)) {
      for (const auto& e : fs::directory_iterator(content, ec))
        if (lower(e.path().extension().string()) == ".pk3") packs.push_back(e.path());
      std::sort(packs.begin(), packs.end());
    } else {
      packs.emplace_back(content);
    }
    for (const fs::path& p : packs) {
      std::string why;
      if (to.packs.add(p, why)) continue;
      l.fail("gen3-menu: " + p.string() + " does not read as a zip: " + why,
             "next: check the pack is whole");
      return false;
    }
    read = gn::read_menu_list(list, open, gn::later_menu_words(open), to.set);
  }
  for (const std::string& f : to.set.faults) l.note("fault: " + f);
  if (!read) l.note("a menu file did not read whole: its menus after the fault are missing");
  if (to.set.menus.empty()) {
    l.fail("gen3-menu: no menu read from " + (content.empty() ? "the built-in text" : list),
           "next: name a list the packs hold with --list (ui/hud.txt, ui/menus.txt)");
    return false;
  }
  gn::open_menu_fonts(to.set.globals, open, to.fonts);
  return true;
}

using Settings = std::map<std::string, std::string>;
using Shoot = std::function<void(const std::string& id, const std::vector<gn::MenuPiece>&)>;

// The menus run by `steps`, a frame every 16 ms.
void walk(lab::Lab& l, Loaded& game, gn::MenuFrame& frame, Settings& settings, const Shoot& shoot,
          const std::string& steps) {
  int asked = 0, scripts = 0;
  gn::MenuHost host;
  host.set = [&](std::string_view name, const std::string& v) {
    settings[lower(std::string(name))] = v;
    l.note("sets " + std::string(name) + " to " + v);
  };
  host.command = [&](const std::string& c) { l.note("runs " + c); };
  host.play = [&](const std::string& s) { l.note("plays " + s); };
  host.loop = [&](const std::string& t) { l.note("loops " + t); };
  host.word = [&](const std::string& word, gn::MenuArgs& args, gn::MenuSpot) {
    std::string said = word;
    for (std::string t; args.text(t);) said += " " + t;
    l.note("asks the game: " + said);
    ++asked;
    return true;
  };
  gn::MenuRules rules;
  rules.star_names = rules.side_steps = rules.middle_enters = rules.outside_keeps = true;
  gn::MenuStage stage(game.set, frame, host, rules);
  stage.close_all();  // as a game does once its files are read
  const auto pass = [&](int ms) {
    for (int left = ms; left > 0; left -= 16) {
      frame.time_ms += 16;
      stage.advance();
    }
  };
  const auto picture = [&](const std::string& id) {
    std::vector<gn::MenuPiece> pieces;
    stage.draw(pieces);
    shoot(id, pieces);
  };
  for (const std::string& step : split(steps, ';')) {
    const size_t from = std::min(step.find_first_not_of(' '), step.size());
    const size_t gap = std::min(step.find(' ', from), step.size());
    const std::string word = step.substr(from, gap - from);
    const std::string rest = gap < step.size() ? step.substr(gap + 1) : std::string();
    const std::vector<std::string> parts = split(rest, ' ');
    ++scripts;
    if (word == "open") {
      if (!stage.open(rest)) l.note("no menu is called " + rest);
    } else if (word == "at" && parts.size() == 2) {
      stage.pointer(gn::read_float(parts[0]), gn::read_float(parts[1]));
    } else if (word == "click") {
      stage.key(gn::kKeyyMouse1, true);
      stage.key(gn::kKeyyMouse1, false);
    } else if (word == "key" && gn::key_number(rest) >= 0) {
      stage.key(gn::key_number(rest), true);
      stage.key(gn::key_number(rest), false);
    } else if (word == "type") {
      for (const char c : rest) stage.key(c | gn::kCharFlag, true);
    } else if (word == "do") {
      for (size_t m = 0; m < game.set.menus.size(); ++m)
        if (&game.set.menus[m] == stage.focused()) stage.run(parts, {m, -1});
    } else if (word == "wait") {
      pass(int(gn::read_float(rest)));
    } else if (word == "shot") {
      picture(rest);
    } else {
      l.fail("gen3-menu: --keys has no step \"" + step + "\"",
             "next: use open <menu>, at <x> <y>, click, key <name>, type <text>, do <word> "
             "<values>, wait <ms>, shot "
             "<name>");
      return;
    }
    pass(16);
  }
  l.metric("steps", scripts, "steps");
  l.metric("asked-of-the-game", asked, "words");
  l.metric("menus-open", stage.showing(), "menus");
  picture("end");
}

void run(lab::Lab& l) {
  Loaded game;
  if (!load(l, game)) return;
  Settings settings;
  for (const std::string& pair : split(l.arg("set"), ',')) {
    const size_t eq = pair.find('=');
    if (eq != std::string::npos) settings[lower(pair.substr(0, eq))] = pair.substr(eq + 1);
  }
  // `show` and `hide` as a script's own words would.
  const auto turn = [&](const std::string& names, bool on) {
    for (const std::string& s : split(names, ','))
      for (gn::Menu& m : game.set.menus)
        for (gn::MenuItem& i : m.items)
          if (gn::same_text(i.name, s) || gn::same_text(i.group, s)) i.visible = on;
  };
  turn(l.arg("show"), true);
  turn(l.arg("hide"), false);

  gn::MenuFrame frame;
  frame.fonts = &game.fonts;
  frame.globals = &game.set.globals;
  frame.time_ms = 200;
  frame.returns_are_spaces = true;
  frame.setting = [&](std::string_view name) {
    const auto it = settings.find(lower(std::string(name)));
    return it == settings.end() ? std::string() : it->second;
  };
  frame.holds = [](int32_t) { return true; };
  frame.value = [](int32_t, bool share) { return share ? 0.5F : 50.0F; };

  const std::vector<br::ScriptFile> scripts = game.packs.material_scripts();
  const br::MaterialBook book = br::read_materials(scripts);
  gn::PictureBook art;
  art.open = [&](const std::string& name) { return open_picture(game.packs, name); };
  art.materials = &book;
  art.white_gain = 1;  // the light a game draws with is its window's
  const int wide = std::clamp(int(gn::read_float(l.arg("wide"))), 64, 4096);
  const int high = std::clamp(int(gn::read_float(l.arg("high"))), 64, 4096);
  const gn::ScreenField field{float(wide), float(high), l.arg("stretch") != "1", false};
  const auto missing = [&] {
    return double(std::count_if(art.pictures.begin(), art.pictures.end(),
                                [](const auto& p) { return p.second.image.empty(); }));
  };
  size_t items = 0;
  for (const gn::Menu& m : game.set.menus) items += m.items.size();
  l.metric("menus", double(game.set.menus.size()), "menus");
  l.metric("items", double(items), "items");
  l.metric("faults", double(game.set.faults.size()), "faults");

  const Shoot shoot = [&](const std::string& id, const std::vector<gn::MenuPiece>& pieces) {
    ui::DrawList list;
    list.begin(wide, high);
    art.seconds = frame.time_ms / 1000.0;
    gn::draw_menu_pieces(
        list, art, game.fonts, pieces, field, gn::FieldSide::middle,
        [&](const gn::MenuPiece& p, const gn::FieldFit& fit) { show_owner(list, p, fit); });
    ui::Image img = ui::make_image(wide, high, {0.16F, 0.17F, 0.18F, 1});
    ui::render(list, img);
    lab::Picture out;
    out.width = img.width;
    out.height = img.height;
    out.rgba = std::move(img.rgba);
    l.metric("pieces-" + id, double(pieces.size()), "pieces");
    l.shot({id,
            "MENU " + id,
            "The menu as its file lays it out on the 640 x 480 field over the screen; what the "
            "game draws itself is a thin box with its number.",
            "texts inside their boxes, each picture in its place, nothing off the field",
            {{"list", l.arg("content").empty() ? "built in" : l.arg("list")}}},
           std::move(out));
  };
  if (!l.arg("keys").empty()) {
    walk(l, game, frame, settings, shoot, l.arg("keys"));
    l.metric("pictures-missing", missing(), "pictures");
    return;
  }
  const std::vector<std::string> named = split(l.arg("menu"), ',');
  if (named.empty()) {
    std::vector<gn::MenuPiece> pieces;
    gn::draw_menus(game.set, frame, pieces);
    shoot("all", pieces);
  }
  for (const std::string& name : named) {
    const gn::Menu* m = gn::find_menu(game.set, name);
    if (!m) {
      std::string all;
      for (const gn::Menu& x : game.set.menus) all += (all.empty() ? "" : ", ") + x.name;
      l.fail("gen3-menu: no menu is called " + name, "next: --menu takes one of " + all);
      continue;
    }
    std::vector<gn::MenuPiece> pieces;
    gn::draw_menu(*m, frame, {}, pieces, true);
    shoot(lower(name), pieces);
  }
  l.metric("pictures-missing", missing(), "pictures");
}

const lab::LabSpec kSpec{
    "gen3-menu",
    lab::LabKind::picture,
    "plugin:gen3",
    "kits/gen3/menu_draw",
    "gen3",
    "Do a game's own menu files read whole and lay out as the game shows them?",
    {{"content", "", "a .pk3 or a directory of them (none: a small menu built in)"},
     {"list", "ui/hud.txt", "the list file whose menus are read"},
     {"menu", "", "the menus drawn, each its own picture (none: every visible one in one)"},
     {"set", "mapname=one", "settings, name=value, by commas"},
     {"show", "", "items or groups shown as a script would, by commas"},
     {"hide", "", "items or groups hidden, by commas (a menu's own black cover at its start)"},
     {"wide", "1280", "the screen's width in pixels"},
     {"high", "960", "the screen's height"},
     {"stretch", "0", "1: the field stretched over the screen, not kept in shape"},
     {"keys", "", "the menus run by these steps, by `;` (open main;wait 500;at 90 200;click)"}},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
