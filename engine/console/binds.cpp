// Binds, defined: the key-name table, modifier normalisation and the tables.
//
// ge:summary The bind tables' definitions and the key-name table
// ge:keywords bind key-name normalize_key known_key mode_name parse_mode
// ge:skill console
// ge:test tests/console_binds_test.cpp
#include "console/binds.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

#include "console/cvar.hpp"

namespace ge::console {

namespace {

constexpr std::string_view kNamed[] = {
    "space",    "enter",      "tab",       "escape",   "backspace", "up",       "down",
    "left",     "right",      "shift",     "ctrl",     "alt",       "ins",      "del",
    "home",     "end",        "pgup",      "pgdn",     "pause",     "capslock", "kp_enter",
    "kp_plus",  "kp_minus",   "kp_star",   "kp_slash", "kp_del",    "mwheelup", "mwheeldown",
    "pad_a",    "pad_b",      "pad_x",     "pad_y",    "pad_lb",    "pad_rb",   "pad_lt",
    "pad_rt",   "pad_back",   "pad_start", "pad_ls",   "pad_rs",    "pad_up",   "pad_down",
    "pad_left", "pad_right",  "semicolon", "[",        "]",         ",",        ".",
    "/",        "\\",         "'",         "-",        "=",         "`",        "nonus",
    "command",  "kp_numlock", "kp_equals",
};

bool numbered(std::string_view key, std::string_view prefix, int lo, int hi) {
  if (key.size() <= prefix.size() || key.substr(0, prefix.size()) != prefix) return false;
  const std::string_view digits = key.substr(prefix.size());
  if (digits.size() > 1 && digits[0] == '0') return false;
  int n = 0;
  for (char c : digits) {
    if (c < '0' || c > '9') return false;
    n = n * 10 + (c - '0');
    if (n > hi) return false;
  }
  return n >= lo;
}

constexpr std::string_view kModifiers[] = {"ctrl", "alt", "shift"};

// usage_key's table: HID usage 4 to 99 (the keyboard's main block, the F keys, the editing block,
// the arrows and the keypad); "" where no bind names the key.
constexpr std::string_view kUsageNames[] = {
    "a",        "b",        "c",         "d",
    "e",        "f",        "g",         "h",  // 4
    "i",        "j",        "k",         "l",
    "m",        "n",        "o",         "p",  // 12
    "q",        "r",        "s",         "t",
    "u",        "v",        "w",         "x",  // 20
    "y",        "z",        "1",         "2",
    "3",        "4",        "5",         "6",  // 28
    "7",        "8",        "9",         "0",
    "enter",    "escape",   "backspace", "tab",  // 36
    "space",    "-",        "=",         "[",
    "]",        "\\",       "",          "semicolon",  // 44
    "'",        "`",        ",",         ".",
    "/",        "capslock", "f1",        "f2",  // 52
    "f3",       "f4",       "f5",        "f6",
    "f7",       "f8",       "f9",        "f10",  // 60
    "f11",      "f12",      "",          "",
    "pause",    "ins",      "home",      "pgup",  // 68
    "del",      "end",      "pgdn",      "right",
    "left",     "down",     "up",        "kp_numlock",  // 76
    "kp_slash", "kp_star",  "kp_minus",  "kp_plus",
    "kp_enter", "kp_1",     "kp_2",      "kp_3",  // 84
    "kp_4",     "kp_5",     "kp_6",      "kp_7",
    "kp_8",     "kp_9",     "kp_0",      "kp_del",  // 92
};
constexpr uint16_t kFirstUsage = 4;

}  // namespace

std::string_view usage_key(uint16_t usage) {
  if (usage >= kFirstUsage && static_cast<size_t>(usage - kFirstUsage) < std::size(kUsageNames))
    return kUsageNames[usage - kFirstUsage];
  switch (usage) {
    case 100:  // the ISO key beside the left shift; on a Mac whose ISO keyboard is not
               // recognised as one, the key under Escape (§ on a Nordic layout)
      return "nonus";
    case 103:  // a Mac keyboard's keypad =
      return "kp_equals";
    case 224:
    case 228:
      return "ctrl";
    case 225:
    case 229:
      return "shift";
    case 226:
    case 230:
      return "alt";
    case 227:  // the left and right GUI keys: a Mac's Command, a PC's Windows key
    case 231:
      return "command";
    default:
      return {};
  }
}

std::string_view mode_name(BindMode m) {
  switch (m) {
    case BindMode::game:
      return "game";
    case BindMode::console:
      return "console";
    case BindMode::menu:
      return "menu";
    case BindMode::demo:
      return "demo";
  }
  return "game";
}

bool parse_mode(std::string_view name, BindMode& out) {
  for (int i = 0; i < kBindModes; ++i) {
    if (mode_name(static_cast<BindMode>(i)) == name) {
      out = static_cast<BindMode>(i);
      return true;
    }
  }
  return false;
}

bool known_key(std::string_view key) {
  if (key.size() == 1 && ((key[0] >= 'a' && key[0] <= 'z') || (key[0] >= '0' && key[0] <= '9')))
    return true;
  if (std::find(std::begin(kNamed), std::end(kNamed), key) != std::end(kNamed)) return true;
  return numbered(key, "f", 1, 12) || numbered(key, "mouse", 1, 8) || numbered(key, "kp_", 0, 9);
}

namespace {

// Older spellings players' configs use, each the key the table names: the arrows written out,
// the left and right modifiers (one key here, so a bind of either is a bind of both) and the
// keypad by its arrows and editing keys.
constexpr std::pair<std::string_view, std::string_view> kOldNames[] = {
    {"uparrow", "up"},         {"downarrow", "down"},
    {"leftarrow", "left"},     {"rightarrow", "right"},
    {"lctrl", "ctrl"},         {"rctrl", "ctrl"},
    {"lalt", "alt"},           {"ralt", "alt"},
    {"lshift", "shift"},       {"rshift", "shift"},
    {"kp_ins", "kp_0"},        {"kp_end", "kp_1"},
    {"kp_downarrow", "kp_2"},  {"kp_pgdn", "kp_3"},
    {"kp_leftarrow", "kp_4"},  {"kp_rightarrow", "kp_6"},
    {"kp_home", "kp_7"},       {"kp_uparrow", "kp_8"},
    {"kp_pgup", "kp_9"},       {"kp_multiply", "kp_star"},
    {"kp_divide", "kp_slash"}, {"~", "`"},
    {"backquote", "`"},        {"tilde", "`"},
    {"esc", "escape"},         {"return", "enter"},
    {"pgdown", "pgdn"},        {"insert", "ins"},
    {"delete", "del"},         {"control", "ctrl"},
};

// A character typed with shift held, and the key it is typed on (the US layout, as the classic
// configs that bind these assume): a bind of one is a bind of shift and that key.
constexpr std::pair<char, std::string_view> kShifted[] = {
    {'+', "="}, {'_', "-"}, {'{', "["}, {'}', "]"}, {'|', "\\"}, {':', "semicolon"}, {'"', "'"},
    {'<', ","}, {'>', "."}, {'?', "/"}, {'!', "1"}, {'@', "2"},  {'#', "3"},         {'$', "4"},
    {'%', "5"}, {'^', "6"}, {'&', "7"}, {'*', "8"}, {'(', "9"},  {')', "0"},
};

GameKeyNames g_game_names = nullptr;

std::string new_name(const std::string& key) {
  if (key == ";") return "semicolon";  // a config can name it only in quotes
  for (const auto& [old, now] : kOldNames)
    if (key == old) return std::string(now);
  if (g_game_names != nullptr) {
    if (std::string ours = g_game_names(key); !ours.empty()) return ours;
  }
  return key;
}

}  // namespace

void set_game_key_names(GameKeyNames names) { g_game_names = names; }

bool normalize_key(std::string_view name, std::string& out) {
  out.clear();
  const std::string s = lower(name);
  // The key is the last part; a `+` alone or at the end is the key "+".
  std::vector<std::string> parts;
  size_t start = 0;
  while (true) {
    const size_t p = s.find('+', start);
    if (p == std::string::npos || p == s.size() - 1) {
      parts.push_back(s.substr(start));
      break;
    }
    parts.push_back(s.substr(start, p - start));
    start = p + 1;
  }
  for (std::string& part : parts) part = new_name(part);
  // A shifted character (`+`, `_`, `?`: classic games' own configs bind them) is shift and its key.
  if (parts.back().size() == 1) {
    for (const auto& [typed, on] : kShifted) {
      if (parts.back()[0] != typed) continue;
      parts.back() = std::string(on);
      parts.insert(parts.end() - 1, "shift");
      break;
    }
  }
  const std::string& key = parts.back();
  if (!known_key(key)) return false;
  bool mods[3] = {false, false, false};
  for (size_t i = 0; i + 1 < parts.size(); ++i) {
    bool found = false;
    for (int m = 0; m < 3; ++m) {
      if (parts[i] == kModifiers[m]) {
        mods[m] = true;
        found = true;
      }
    }
    if (!found) return false;
  }
  for (int m = 0; m < 3; ++m)
    if (mods[m]) out += std::string(kModifiers[m]) + "+";
  out += key;
  return true;
}

const std::string& Binds::get(BindMode mode, std::string_view key) const {
  static const std::string kNone;
  const auto& t = tables_[static_cast<size_t>(mode)];
  const auto it = t.find(std::string(key));
  return it == t.end() ? kNone : it->second;
}

void Binds::set(BindMode mode, const std::string& key, std::string_view command) {
  tables_[static_cast<size_t>(mode)][key] = std::string(command);
}

bool Binds::remove(BindMode mode, const std::string& key) {
  return tables_[static_cast<size_t>(mode)].erase(key) > 0;
}

void Binds::clear() {
  for (auto& t : tables_) t.clear();
}

void Binds::unbind_all() {
  for (size_t m = 0; m < tables_.size(); ++m) {
    if (static_cast<BindMode>(m) == BindMode::console) continue;
    std::erase_if(tables_[m], [](const auto& kv) { return kv.second != "toggleconsole"; });
  }
}

std::vector<BindChange> Binds::changes() const {
  std::vector<BindChange> out;
  for (size_t m = 0; m < tables_.size(); ++m) {
    const BindMode mode = static_cast<BindMode>(m);
    for (const auto& [key, cmd] : tables_[m]) {
      const auto d = defaults_[m].find(key);
      if (d == defaults_[m].end() || d->second != cmd) out.push_back({mode, key, cmd});
    }
    for (const auto& [key, cmd] : defaults_[m])
      if (tables_[m].count(key) == 0) out.push_back({mode, key, ""});
  }
  return out;
}

void Binds::apply(const std::vector<BindChange>& changes) {
  for (const BindChange& c : changes) {
    if (c.command.empty())
      remove(c.mode, c.key);
    else
      set(c.mode, c.key, c.command);
  }
}

bool Binds::restore_defaults() {
  bool any = false;
  for (const auto& t : defaults_) any = any || !t.empty();
  if (any) tables_ = defaults_;
  return any;
}

}  // namespace ge::console
