// engine/ui/menu_settings.hpp: rows lit and dimmed by what the console knows, values read and
// written per kind and route, bit rows, mode lists, key rows, typed rows, action lines with {id},
// tab rows and reset.
//
// ge:summary Tests menu rows bound to the console: lighting, reading, writing, lines, tabs, reset
// ge:keywords test ui menu settings rows cvar console bit tab reset expand_line bound_pair_words
// ge:skill ui testing
#include "ui/menu_settings.hpp"

#include <map>
#include <set>
#include <string>
#include <vector>

#include "check.hpp"

using namespace ge::ui;

namespace {

// A console of plain maps: the lines run are kept, and `name value` lines set the client map.
struct FakeConsole : SettingsConsole {
  std::map<std::string, std::string> client, server, defaults;
  std::set<std::string> commands;
  std::map<std::string, std::vector<std::string>> binds;
  bool open = false;
  bool has_default_keys = false;
  std::vector<std::string> lines;

  std::optional<std::string> client_value(std::string_view n) const override {
    auto it = client.find(std::string(n));
    return it == client.end() ? std::nullopt : std::optional(it->second);
  }
  bool client_knows(std::string_view n) const override {
    return client.count(std::string(n)) || commands.count(std::string(n));
  }
  std::optional<std::string> server_value(std::string_view n) const override {
    auto it = server.find(std::string(n));
    return it == server.end() ? std::nullopt : std::optional(it->second);
  }
  bool game_open() const override { return open; }
  std::vector<std::string> keys_bound(std::string_view c) const override {
    auto it = binds.find(std::string(c));
    return it == binds.end() ? std::vector<std::string>{} : it->second;
  }
  void run(std::string_view line) override {
    lines.emplace_back(line);
    std::string s(line);
    const bool sv = s.starts_with("sv ");
    if (sv) s = s.substr(3);
    const size_t sp = s.find(' ');
    if (sp == std::string::npos) return;
    std::string name = s.substr(0, sp), value = s.substr(sp + 1);
    if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
      value = value.substr(1, value.size() - 2);
    auto& to = sv ? server : client;
    if (to.count(name)) to[name] = value;
  }
  void restore_default(std::string_view n) override {
    lines.push_back("default " + std::string(n));
    client[std::string(n)] = defaults[std::string(n)];
  }
  std::map<std::string, std::string> held;
  std::string why_held(std::string_view n) const override {
    auto it = held.find(std::string(n));
    return it == held.end() ? std::string() : it->second;
  }
  bool changed(std::string_view n) const override {
    auto now = client.find(std::string(n)), first = defaults.find(std::string(n));
    return now != client.end() && first != defaults.end() && now->second != first->second;
  }
  bool restore_default_keys() override {
    if (has_default_keys) lines.push_back("defaultkeys");
    return has_default_keys;
  }
};

SettingRow setting(std::string page, std::string id, ItemKind kind,
                   SettingRoute route = SettingRoute::client) {
  SettingRow r;
  r.page = std::move(page);
  r.id = std::move(id);
  r.text = r.id;
  r.kind = kind;
  r.route = route;
  r.needs = r.id;
  return r;
}

const Item& item(Menu& m, std::string_view page, std::string_view id) {
  return *m.page(page)->find(id);
}

std::vector<MenuEvent> changed(std::string page, std::string id) {
  return {{EventKind::changed, std::move(page), std::move(id)}};
}

std::vector<MenuEvent> activated(std::string page, std::string id) {
  return {{EventKind::activated, std::move(page), std::move(id)}};
}

}  // namespace

TEST(rows_light_by_what_the_console_knows) {
  FakeConsole c;
  Menu m;
  m.add_page("opts");
  SettingRow unbuilt = setting("opts", "a", ItemKind::toggle);
  unbuilt.built = false;
  c.client["a"] = "1";
  SettingRow game = setting("opts", "b", ItemKind::toggle);
  game.needs.clear();
  game.needs_game = true;
  SettingRow later = setting("opts", "c", ItemKind::toggle);
  SettingRow label = setting("opts", "head", ItemKind::label, SettingRoute::none);
  label.needs = "missing";
  SettingRow server_only = setting("opts", "sv_x", ItemKind::toggle, SettingRoute::server);
  c.server["sv_x"] = "1";
  SettingsMenu s(m, c, {unbuilt, game, later, label, server_only});
  s.refresh();
  CHECK(item(m, "opts", "a").disabled);
  CHECK(item(m, "opts", "b").disabled);
  CHECK(item(m, "opts", "c").disabled);
  CHECK(!item(m, "opts", "head").disabled);
  CHECK(!item(m, "opts", "sv_x").disabled);
  c.open = true;
  c.client["c"] = "0";  // registered later: lights by itself
  s.refresh();
  CHECK(!item(m, "opts", "b").disabled);
  CHECK(!item(m, "opts", "c").disabled);
}

TEST(back_rows_in_a_look_without_them) {
  FakeConsole c;
  Menu m;
  m.add_page("opts");
  SettingRow opts = setting("opts", "back", ItemKind::back, SettingRoute::none);
  opts.needs.clear();
  SettingRow quit = opts;
  quit.page = "quit";
  SettingsMenu s(m, c, {opts, quit});
  s.back_rows = false;
  s.keep_back_on = {"quit"};
  s.refresh();
  CHECK(item(m, "opts", "back").disabled);
  CHECK(!item(m, "quit", "back").disabled);
  s.back_rows = true;
  s.refresh();
  CHECK(!item(m, "opts", "back").disabled);
}

TEST(toggles_read_and_write) {
  FakeConsole c;
  Menu m;
  m.add_page("opts");
  SettingRow inv = setting("opts", "inv", ItemKind::toggle);
  inv.inverted = true;
  c.client = {{"t", "2"}, {"inv", "1"}, {"word", "yes"}};
  SettingsMenu s(
      m, c,
      {setting("opts", "t", ItemKind::toggle), inv, setting("opts", "word", ItemKind::toggle)});
  s.refresh();
  CHECK(item(m, "opts", "t").on);
  CHECK(!item(m, "opts", "inv").on);
  CHECK(!item(m, "opts", "word").on);  // not a number: off
  m.page("opts")->find("t")->on = false;
  s.handle(changed("opts", "t"));
  m.page("opts")->find("inv")->on = true;
  s.handle(changed("opts", "inv"));
  CHECK(c.lines == (std::vector<std::string>{"t 0", "inv 0"}));
}

TEST(choices_match_by_number_or_by_words_ignoring_case) {
  FakeConsole c;
  Menu m;
  m.add_page("opts");
  SettingRow num = setting("opts", "n", ItemKind::choice);
  num.choices = {{"LOW", "0"}, {"HIGH", "1.0"}};
  SettingRow word = setting("opts", "w", ItemKind::choice);
  word.choices = {{"SOFT", "soft"}, {"GL", "gl"}};
  c.client = {{"n", "1"}, {"w", "GL"}};
  SettingsMenu s(m, c, {num, word});
  s.refresh();
  CHECK(item(m, "opts", "n").choice == 1);
  CHECK(item(m, "opts", "w").choice == 1);
  c.client["w"] = "other";  // no match: the pick stays
  s.refresh();
  CHECK(item(m, "opts", "w").choice == 1);
  m.page("opts")->find("w")->choice = 0;
  s.handle(changed("opts", "w"));
  CHECK(c.lines.back() == "w soft");
}

TEST(sliders_clamp_and_reverse) {
  FakeConsole c;
  Menu m;
  m.add_page("opts");
  SettingRow plain = setting("opts", "vol", ItemKind::slider);
  plain.slider.low = 0, plain.slider.high = 1;
  SettingRow rev = setting("opts", "gamma", ItemKind::slider);
  rev.slider = {0.5, 1.3, 0.1, "", true};
  c.client = {{"vol", "3"}, {"gamma", "1.1"}};
  SettingsMenu s(m, c, {plain, rev});
  s.refresh();
  CHECK(item(m, "opts", "vol").value == 1);
  CHECK(item(m, "opts", "gamma").value == 25);  // (1.3 - 1.1) / 0.8 = 25 %
  c.client["vol"] = "loud";                     // not a number: the slider stays
  s.refresh();
  CHECK(item(m, "opts", "vol").value == 1);
  m.page("opts")->find("gamma")->value = 50;
  s.handle(changed("opts", "gamma"));
  CHECK(c.lines.back() == "gamma 0.9");
  m.page("opts")->find("vol")->value = 0.5;
  s.handle(changed("opts", "vol"));
  CHECK(c.lines.back() == "vol 0.5");
}

TEST(bit_rows_fold_into_their_number) {
  FakeConsole c;
  Menu m;
  m.add_page("opts");
  SettingRow t = setting("opts", "row_t", ItemKind::toggle, SettingRoute::server);
  t.needs = "flags";
  t.bit = 2;
  SettingRow ch = setting("opts", "row_c", ItemKind::choice, SettingRoute::server);
  ch.needs = "flags";
  ch.bit = 4;
  ch.choices = {{"A", "0"}, {"B", "1"}, {"C", "2"}, {"D", "3"}};  // two bits
  c.server = {{"flags", "36"}};  // 0b100100: bit 2 set, bits 4..5 = 2
  SettingsMenu s(m, c, {t, ch});
  s.refresh();
  CHECK(item(m, "opts", "row_t").on);
  CHECK(item(m, "opts", "row_c").choice == 2);
  m.page("opts")->find("row_t")->on = false;
  s.handle(changed("opts", "row_t"));
  CHECK(c.lines.back() == "sv flags 32");
  m.page("opts")->find("row_c")->choice = 3;
  s.handle(changed("opts", "row_c"));
  CHECK(c.lines.back() == "sv flags 48");
  CHECK(item(m, "opts", "row_c").choice == 3);  // read again after the server write
}

TEST(mode_lists_hold_a_position) {
  FakeConsole c;
  Menu m;
  m.add_page("video");
  SettingRow r = setting("video", "vid_mode", ItemKind::choice);
  r.modes_from = "vid_modes";
  r.choices = {{"WINDOWED", "0"}};
  c.client = {{"vid_mode", "2"}, {"vid_modes", "640x480  800x600 1024x768"}};
  SettingsMenu s(m, c, {r});
  s.refresh();
  const Item& it = item(m, "video", "vid_mode");
  CHECK(it.choices == (std::vector<std::string>{"WINDOWED", "640x480", "800x600", "1024x768"}));
  CHECK(it.choice == 2);
  c.client["vid_mode"] = "9";
  s.refresh();
  CHECK(item(m, "video", "vid_mode").choice == 0);
  m.page("video")->find("vid_mode")->choice = 3;
  s.handle(changed("video", "vid_mode"));
  CHECK(c.lines.back() == "vid_mode 3");
}

TEST(key_rows_show_keys_and_ask_for_a_bind) {
  FakeConsole c;
  Menu m;
  m.add_page("keys");
  SettingRow r = setting("keys", "attack", ItemKind::choice, SettingRoute::none);
  r.needs.clear();
  r.keys_of = "+attack";
  SettingRow gone = r;
  gone.id = "zoom";
  gone.keys_of = "+zoom now";
  c.commands = {"+attack"};
  SettingsMenu s(m, c, {r, gone});
  s.refresh();
  CHECK(item(m, "keys", "attack").choices[0] == "???");
  CHECK(item(m, "keys", "zoom").disabled);
  c.binds["+attack"] = {"MOUSE1", "CTRL", "F"};
  s.refresh();
  CHECK(item(m, "keys", "attack").choices[0] == "MOUSE1 or CTRL");
  CHECK(bound_pair_words({"K"}) == "K");
  const SettingsOutcome o = s.handle(changed("keys", "attack"));
  CHECK(o.rebind == "+attack");
  CHECK(c.lines.empty());
}

TEST(routes_and_the_hosting_page) {
  FakeConsole c;
  Menu m;
  m.add_page("host");
  SettingRow sv = setting("host", "timelimit", ItemKind::slider, SettingRoute::server);
  sv.slider.low = 0, sv.slider.high = 60, sv.slider.step = 5;
  SettingRow h = setting("host", "maxplayers", ItemKind::slider, SettingRoute::hosting);
  h.slider.low = 2, h.slider.high = 16, h.slider.step = 1;
  SettingRow none = setting("host", "label", ItemKind::slider, SettingRoute::none);
  SettingRow sv_elsewhere = setting("other", "fraglimit", ItemKind::slider, SettingRoute::server);
  sv_elsewhere.slider.high = 100, sv_elsewhere.slider.step = 10;
  c.client = {{"maxplayers", "8"}, {"label", "1"}};
  c.server = {{"timelimit", "10"}, {"fraglimit", "0"}};
  SettingsMenu s(m, c, {sv, h, none, sv_elsewhere});
  s.hosting_page = "host";
  s.refresh();
  m.page("host")->find("timelimit")->value = 20;
  s.handle(changed("host", "timelimit"));
  s.handle(changed("host", "maxplayers"));
  s.handle(changed("host", "label"));
  CHECK(c.lines.empty());  // waits for START
  m.page("other")->find("fraglimit")->value = 30;
  s.handle(changed("other", "fraglimit"));
  CHECK(c.lines == (std::vector<std::string>{"sv fraglimit 30"}));
  s.start();
  CHECK(c.lines ==
        (std::vector<std::string>{"sv fraglimit 30", "sv timelimit 20", "maxplayers 8"}));
}

TEST(an_empty_value_is_two_quotes) {
  FakeConsole c;
  Menu m;
  m.add_page("opts");
  SettingRow r = setting("opts", "skin", ItemKind::choice);
  r.choices = {{"NONE", ""}, {"RED", "red"}};
  c.client = {{"skin", "red"}};
  SettingsMenu s(m, c, {r});
  s.refresh();
  m.page("opts")->find("skin")->choice = 0;
  s.handle(changed("opts", "skin"));
  CHECK(c.lines.back() == "skin \"\"");
}

TEST(typed_rows_read_on_open_and_write_on_enter_or_leaving) {
  FakeConsole c;
  Menu m;
  m.add_page("root");
  SettingRow name = setting("player", "name_row", ItemKind::text);
  name.needs = "name";
  c.client = {{"name", "Ranger"}};
  SettingsMenu s(m, c, {name});
  s.refresh();
  CHECK(item(m, "player", "name_row").entry == "Ranger");  // its page is not on top
  std::vector<MenuEvent> ev;
  m.open("player", &ev);
  s.handle(ev);
  m.page("player")->find("name_row")->entry = "Big \"Q\"";
  c.client["name"] = "Ranger";
  s.refresh();  // on top: typing is not overwritten
  CHECK(item(m, "player", "name_row").entry == "Big \"Q\"");
  s.handle(activated("player", "name_row"));
  CHECK(c.lines.back() == "name \"Big Q\"");
  // Unchanged words are not written again on leaving.
  m.page("player")->find("name_row")->entry = c.client["name"];
  ev.clear();
  m.close(&ev);
  s.handle(ev);
  CHECK(c.lines.size() == 1);
}

TEST(console_fields_and_the_label_column) {
  struct Case {
    const char *words, *value;
    bool secret;
    int column;
    const char* shown;
  };
  // 18 - 6 - 2 = 10 places for "Server": a longer value ends in "..".
  const Case cases[] = {{"Name", "Ranger", false, 0, "Name  Ranger"},
                        {"Password", "hunter2", true, 0, "Password  SET"},
                        {"Password", "", true, 0, "Password  "},
                        {"Server", "a very long server name", false, 18, "Server  a very l.."},
                        {"Server", "short", false, 18, "Server  short"},
                        {"A long words row", "x", false, 18, "A long words row  "}};
  for (const Case& k : cases) CHECK(field_text(k.words, k.value, k.secret, k.column) == k.shown);
}

TEST(action_lines_take_words_from_their_page) {
  FakeConsole c;
  Menu m;
  m.add_page("join");
  SettingRow addr = setting("join", "addr", ItemKind::text, SettingRoute::none);
  addr.needs.clear();
  SettingRow map = setting("join", "map", ItemKind::choice, SettingRoute::none);
  map.needs.clear();
  SettingRow go = setting("join", "go", ItemKind::action, SettingRoute::none);
  go.needs.clear();
  go.line = "connect {addr}; map {map}";
  SettingsMenu s(m, c, {addr, map, go});
  Page& p = *m.page("join");
  p.find("map")->choices = {"DM 1", "DM2"};
  p.find("addr")->entry = "host 1;rm \"x\"";
  CHECK(s.expand_line("join", go.line) == std::optional<std::string>("connect host1rmx; map DM1"));
  CHECK(!s.expand_line("join", "kick {nobody}"));
  p.find("map")->choice = 5;
  CHECK(!s.expand_line("join", go.line));
  p.find("map")->choice = 1;
  p.find("map")->disabled = true;
  CHECK(!s.expand_line("join", go.line));
  p.find("map")->disabled = false;
  p.find("addr")->entry = " ;";
  CHECK(!s.expand_line("join", go.line));
  CHECK(s.handle(activated("join", "go")).refill_page.empty());  // not run: the page stays
  CHECK(c.lines.empty());
  p.find("addr")->entry = "10.0.0.1";
  CHECK(s.handle(activated("join", "go")).refill_page == "join");
  CHECK(c.lines.back() == "connect 10.0.0.1; map DM2");
}

TEST(a_choice_with_fixed_values_lends_its_value) {
  FakeConsole c;
  Menu m;
  m.add_page("p");
  SettingRow sk = setting("p", "skill", ItemKind::choice, SettingRoute::none);
  sk.needs.clear();
  sk.choices = {{"EASY", "0"}, {"HARD", "2"}};
  SettingsMenu s(m, c, {sk});
  m.page("p")->find("skill")->choice = 1;
  CHECK(s.expand_line("p", "skill {skill}") == std::optional<std::string>("skill 2"));
}

TEST(questions_and_closing_actions) {
  FakeConsole c;
  Menu m;
  m.add_page("root");
  SettingRow yes = setting("ask", "yes", ItemKind::action, SettingRoute::none);
  yes.needs.clear();
  yes.line = "quit";
  yes.after = AfterLine::close_page;
  SettingRow go = setting("root", "go", ItemKind::action, SettingRoute::none);
  go.needs.clear();
  go.line = "map start";
  go.after = AfterLine::close_menu;
  SettingsMenu s(m, c, {go, yes});
  m.open("ask");
  s.handle(activated("ask", "yes"));
  CHECK(m.top().id == "root");
  CHECK(s.handle(activated("root", "go")).close_menu);
  CHECK(c.lines == (std::vector<std::string>{"quit", "map start"}));
}

TEST(tab_rows_swap_the_page_on_top) {
  FakeConsole c;
  Menu m;
  m.add_page("root");
  auto tab = [](std::string page, const std::string& target) {
    SettingRow r = setting(std::move(page), "tab:" + target, ItemKind::action, SettingRoute::none);
    r.needs.clear();
    return r;
  };
  SettingsMenu s(m, c,
                 {tab("a", "a"), tab("a", "b"), tab("b", "a"), tab("b", "b"), tab("a", "nope")});
  m.open("a");
  s.handle(activated("a", "tab:b"));
  CHECK(m.top().id == "b");
  CHECK(m.stack().size() == 2);
  CHECK(m.focused()->id == "tab:b");
  s.handle(activated("b", "tab:b"));  // already there
  CHECK(m.top().id == "b");
  m.close();
  CHECK(m.top().id == "root");  // back leaves the whole set
  m.open("a");
  s.handle(activated("a", "tab:nope"));
  CHECK(m.top().id == "a");
}

TEST(reset_restores_keys_then_client_settings_then_reads) {
  FakeConsole c;
  Menu m;
  m.add_page("opts");
  SettingRow bit = setting("opts", "row_b", ItemKind::toggle);
  bit.needs = "flags";
  bit.bit = 0;
  SettingRow sv = setting("opts", "sv_y", ItemKind::toggle, SettingRoute::server);
  c.client = {{"t", "0"}, {"flags", "0"}};
  c.server = {{"sv_y", "0"}};
  c.defaults = {{"t", "1"}, {"flags", "1"}};
  c.has_default_keys = true;
  SettingsMenu s(m, c, {setting("opts", "t", ItemKind::toggle), bit, sv});
  s.refresh();
  CHECK(!item(m, "opts", "t").on);
  s.reset();
  CHECK(c.lines == (std::vector<std::string>{"defaultkeys", "default t", "default flags"}));
  CHECK(item(m, "opts", "t").on && item(m, "opts", "row_b").on);
}

TEST(a_focus_on_a_dimmed_row_is_cleared) {
  FakeConsole c;
  Menu m;
  m.add_page("opts");
  c.client = {{"a", "1"}, {"b", "1"}};
  SettingsMenu s(m, c,
                 {setting("opts", "a", ItemKind::toggle), setting("opts", "b", ItemKind::toggle)});
  s.refresh();
  m.page("opts")->focus = 1;
  c.client.erase("b");
  s.refresh();
  CHECK(m.page("opts")->focus == -1);
}

TEST(a_held_row_says_why_and_a_changed_one_is_marked) {
  FakeConsole c;
  Menu m;
  c.client = {{"bloom", "1"}, {"fov", "110"}};
  c.defaults = {{"bloom", "1"}, {"fov", "90"}};
  SettingRow fov = setting("video", "fov", ItemKind::slider);
  fov.slider = {60, 130, 1, ""};
  fov.advanced = true;
  fov.words = "view angle";
  SettingsMenu s(m, c, {setting("video", "bloom", ItemKind::toggle), fov});
  s.refresh();
  CHECK(!item(m, "video", "bloom").disabled && !item(m, "video", "bloom").changed);
  CHECK(item(m, "video", "fov").advanced && item(m, "video", "fov").changed);
  CHECK(item(m, "video", "fov").words == "view angle fov");
  c.held["bloom"] = "Classic";
  s.refresh();
  CHECK(item(m, "video", "bloom").disabled && item_value(item(m, "video", "bloom")) == "Classic");
  c.held.clear();
  s.refresh();
  CHECK(item(m, "video", "bloom").why.empty() && item_value(item(m, "video", "bloom")) == "ON");
}

TEST(one_page_is_reset_alone) {
  FakeConsole c;
  Menu m;
  c.client = {{"a", "0"}, {"b", "0"}};
  c.defaults = {{"a", "1"}, {"b", "1"}};
  c.has_default_keys = true;
  SettingsMenu s(m, c,
                 {setting("one", "a", ItemKind::toggle), setting("two", "b", ItemKind::toggle)});
  s.reset_page("one");
  CHECK(c.lines == (std::vector<std::string>{"default a"}));
  CHECK(item(m, "one", "a").on && !item(m, "two", "b").on);
}
