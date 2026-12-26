// CUSTOMIZE CONTROLS' moves and binding them (controls_page.hpp).
//
// ge:summary CUSTOMIZE CONTROLS: the moves, the keys bound to each, binding and clearing a move
// ge:keywords customize-controls bind_control unbind_control bound_keys keys_text
// ge:skill ui console input
// ge:test tests/shooters_edge_menu_test.cpp
#include "shooters_edge/menu/controls_page.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "console/binds.hpp"
#include "console/cvar.hpp"

namespace shooters_edge::menu {

namespace {

// CUSTOMIZE CONTROLS' moves, in the classic page's order.
constexpr Control kControls[] = {
    {"+attack", "ATTACK"},         {"+forward", "MOVE FORWARD"},    {"+back", "MOVE BACK"},
    {"+moveleft", "STEP LEFT"},    {"+moveright", "STEP RIGHT"},    {"+jump", "JUMP"},
    {"+speed", "WALK / RUN"},      {"+strafe", "SIDESTEP"},         {"+left", "TURN LEFT"},
    {"+right", "TURN RIGHT"},      {"weapnext", "NEXT WEAPON"},     {"weapprev", "PREV WEAPON"},
    {"+movedown", "SWIM DOWN"},    {"+moveup", "SWIM UP"},          {"messagemode", "CHAT"},
    {"messagemode2", "TEAM CHAT"}, {"messagemode3", "CHAT NEARBY"}, {"+voice", "TALK TO ALL"},
    {"+hook", "GRAPPLE"},          {"+voice_team", "TALK TO TEAM"}, {"+voice_near", "TALK NEARBY"},
    {"+lookup", "LOOK UP"},        {"+lookdown", "LOOK DOWN"},      {"centerview", "CENTER VIEW"},
    {"+mlook", "MOUSE LOOK"},      {"+klook", "KEYBOARD LOOK"},
};

// A move's older spelling: a key bound to it is the move's key all the same, so a config that
// steps the weapons by Quake's impulses shows its keys on the weapon rows.
constexpr std::pair<std::string_view, std::string_view> kOlderSpellings[] = {
    {"weapnext", "impulse 10"},
    {"weapprev", "impulse 12"},
};

}  // namespace

std::span<const Control> controls() { return kControls; }

const Control* control_of(std::string_view id, std::span<const Control> list) {
  if (id.size() < 2 || id[0] != 'c') return nullptr;
  size_t i = 0;
  for (char c : id.substr(1)) {
    if (c < '0' || c > '9') return nullptr;
    i = i * 10 + static_cast<size_t>(c - '0');
  }
  return i < list.size() ? &list[i] : nullptr;
}

namespace {

// The keys bound to any of `spellings` (lower case), in the binds' order.
std::vector<std::string> keys_of(const ge::console::Binds& binds,
                                 std::span<const std::string> spellings) {
  std::vector<std::string> out;
  for (const auto& [key, cmd] : binds.table(ge::console::BindMode::game))
    if (std::find(spellings.begin(), spellings.end(), ge::console::lower(cmd)) != spellings.end())
      out.push_back(key);
  return out;
}

// `command` and its older spelling, lower case.
std::vector<std::string> spellings_of(std::string_view command) {
  std::vector<std::string> out = {ge::console::lower(command)};
  for (const auto& [now, was] : kOlderSpellings)
    if (out[0] == now) out.emplace_back(was);
  return out;
}

}  // namespace

std::vector<std::string> bound_keys(const ge::console::Binds& binds, std::string_view command) {
  return keys_of(binds, spellings_of(command));
}

std::vector<std::string> bound_keys(const ge::console::Console& con, std::string_view command) {
  std::vector<std::string> spellings = spellings_of(command);
  for (const auto& [name, target] : con.command_synonyms())
    if (ge::console::lower(target) == spellings[0]) spellings.push_back(ge::console::lower(name));
  return keys_of(con.binds(), spellings);
}

std::string keys_text(const std::vector<std::string>& keys) {
  if (keys.empty()) return "---";
  const auto shown = [](const std::string& k) {
    if (k == "mwheelup") return std::string("WHEEL UP");
    if (k == "mwheeldown") return std::string("WHEEL DN");
    std::string out;
    for (char c : k) out += c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
    return out;
  };
  // As many as fit the classic value column's glyphs; the first always.
  std::string out = shown(keys[0]);
  for (size_t i = 1; i < keys.size(); i++) {
    const std::string next = out + ", " + shown(keys[i]);
    if (next.size() > kKeysChars) break;
    out = next;
  }
  return out;
}

bool bind_control(ge::console::Console& con, std::string_view command, std::string_view key) {
  std::string k;
  if (!ge::console::normalize_key(key, k)) return false;
  const std::vector<std::string> had = bound_keys(con, command);
  if (had.size() >= 2)
    for (const std::string& old : had) con.binds().remove(ge::console::BindMode::game, old);
  con.binds().set(ge::console::BindMode::game, k, command);
  return true;
}

void unbind_control(ge::console::Console& con, std::string_view command) {
  for (const std::string& k : bound_keys(con, command))
    con.binds().remove(ge::console::BindMode::game, k);
}

std::string controls_tab_page(std::string_view tab, bool first) {
  if (first || tab.empty()) return "controls";
  std::string id = "controls_";
  for (const char c : tab) id += c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
  return id;
}

std::vector<std::string_view> controls_tabs(std::span<const Control> list) {
  std::vector<std::string_view> tabs;
  for (const Control& c : list)
    if (std::find(tabs.begin(), tabs.end(), c.tab) == tabs.end()) tabs.push_back(c.tab);
  if (tabs.empty()) tabs.emplace_back();
  return tabs;
}

bool is_controls_page(std::string_view page) {
  return page == "controls" || page.starts_with("controls_");
}

}  // namespace shooters_edge::menu
