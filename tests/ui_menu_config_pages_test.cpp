// engine/ui/menu_config_pages.hpp: the configs listed and ordered, the load page's rows, exec on a
// pick, the typed name cleaned and written, and the rows greyed while a level runs.
//
// ge:summary Tests the config pages: listing, load rows, exec, writeconfig, the guard
// ge:keywords test ui menu config cfg load save exec writeconfig cfg_choices cfg_typed_name
// ge:skill ui testing
#include "ui/menu_config_pages.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "check.hpp"

using namespace ge::ui;

namespace {

struct Lines : SettingsConsole {
  std::vector<std::string> ran;
  std::optional<std::string> client_value(std::string_view) const override { return {}; }
  bool client_knows(std::string_view) const override { return true; }
  std::optional<std::string> server_value(std::string_view) const override { return {}; }
  bool game_open() const override { return false; }
  std::vector<std::string> keys_bound(std::string_view) const override { return {}; }
  void run(std::string_view line) override { ran.emplace_back(line); }
  void restore_default(std::string_view) override {}
  bool restore_default_keys() override { return false; }
};

Item make(std::string id, ItemKind kind, std::string text = {}, std::string opens = {}) {
  Item it;
  it.id = std::move(id);
  it.kind = kind;
  it.text = std::move(text);
  it.opens = std::move(opens);
  return it;
}

// A root page opening both pages, the load page's label and back row, the save page's rows.
struct Seed {
  const char* page;
  const char* id;
  ItemKind kind;
  const char* text;
  const char* opens;
};
constexpr Seed kSeeds[] = {
    {"root", "load", ItemKind::action, "LOAD", "load"},
    {"root", "save", ItemKind::action, "SAVE", "save"},
    {"load", "none", ItemKind::label, "No Files Found.", ""},
    {"load", "back", ItemKind::back, "BACK", ""},
    {"save", "name", ItemKind::text, "Enter filename:", ""},
    {"save", "do", ItemKind::action, "SAVE", ""},
    {"save", "back", ItemKind::back, "BACK", ""},
};

void build(Menu& m) {
  for (const Seed& s : kSeeds) {
    Page* p = m.page(s.page);
    if (p == nullptr) p = &m.add_page(s.page);
    p->items.insert(p->items.end(), make(s.id, s.kind, s.text, s.opens));
  }
}

std::vector<std::string> ids(const Page& p) {
  std::vector<std::string> out(p.items.size());
  std::transform(p.items.begin(), p.items.end(), out.begin(), [](const Item& it) { return it.id; });
  return out;
}

}  // namespace

TEST(configs_are_listed_in_name_order_once) {
  const auto files = cfg_choices({{"b.cfg", "Autoexec.CFG", ".cfg", "notes.txt"}, {"A.cfg"}},
                                 {"a.cfg", "maps/x.cfg", "z.cfg", "AUTOEXEC.cfg"});
  CHECK(files == (std::vector<std::string>{"A.cfg", "Autoexec.CFG", "b.cfg", "z.cfg"}));
}

TEST(a_typed_name_is_cleaned) {
  CHECK(cfg_typed_name("my keys;\"\t\n.CFG") == "mykeys");
  CHECK(cfg_typed_name("x.cfg") == "x");
  CHECK(cfg_typed_name(".cfg") == ".cfg");  // nothing left before the ending
  CHECK(cfg_typed_name(" ; ").empty());
}

TEST(the_load_page_lists_files_before_its_own_rows) {
  Menu m;
  build(m);
  Lines c;
  ConfigPages pages(m, c, "load", "save", "none", "name", "do");
  pages.fill({"a.cfg", "b.cfg"});
  const Page& p = *m.page("load");
  CHECK(ids(p) == (std::vector<std::string>{"cfg:a.cfg", "cfg:b.cfg", "back"}));
  CHECK(p.items[0].text == "a.cfg");
  CHECK(p.items[0].hint == "Run the settings and keys in this file.");
  pages.fill({});
  CHECK(ids(*m.page("load")) == (std::vector<std::string>{"none", "back"}));
}

TEST(a_focus_past_the_rows_is_cleared) {
  Menu m;
  build(m);
  Lines c;
  ConfigPages pages(m, c, "load", "save", "none", "name", "do");
  pages.fill({"a.cfg", "b.cfg", "c.cfg"});
  m.page("load")->focus = 3;
  pages.fill({"a.cfg"});
  CHECK(m.page("load")->focus == -1);
  m.page("load")->focus = 0;
  pages.fill({});  // the label is not a stop
  CHECK(m.page("load")->focus == -1);
}

TEST(picking_a_file_runs_it_and_goes_back) {
  Menu m;
  build(m);
  Lines c;
  ConfigPages pages(m, c, "load", "save", "none", "name", "do");
  m.open("load");
  pages.fill({"keys.cfg"});
  CHECK(pages.handle({{EventKind::activated, "load", "cfg:keys.cfg"}}));
  CHECK(c.ran == (std::vector<std::string>{"exec keys.cfg"}));
  CHECK(m.top().id == "root");
}

TEST(saving_writes_the_cleaned_name) {
  Menu m;
  build(m);
  Lines c;
  ConfigPages pages(m, c, "load", "save", "none", "name", "do");
  m.open("save");
  m.page("save")->find("name")->entry = " ; ";
  CHECK(pages.handle({{EventKind::activated, "save", "do"}}));
  CHECK(c.ran.empty());
  CHECK(m.top().id == "save");  // nothing to write: the page stays
  m.page("save")->find("name")->entry = "duel set.cfg";
  pages.handle({{EventKind::activated, "save", "name"}});
  CHECK(c.ran == (std::vector<std::string>{"writeconfig duelset"}));
  CHECK(m.top().id == "root");
}

TEST(the_pages_are_shut_while_a_level_runs) {
  Menu m;
  build(m);
  Lines c;
  ConfigPages pages(m, c, "load", "save", "none", "name", "do");
  pages.guard(true);
  CHECK(m.page("root")->find("load")->disabled && m.page("root")->find("save")->disabled);
  m.page("root")->find("load")->disabled = false;
  m.page("root")->find("save")->disabled = false;
  pages.guard(false);
  CHECK(!m.page("root")->find("load")->disabled);
}
