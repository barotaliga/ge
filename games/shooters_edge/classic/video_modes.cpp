// A classic game's video mode by number onto the window's settings (video_modes.hpp).
//
// ge:summary A classic game's video mode by number: the size, the full-screen pick, the list
// ge:keywords video-mode r_mode modelist vid_geometry vid_fullscreen custom-size refresh
// ge:skill classic console
// ge:test tests/classic_video_modes_test.cpp
#include "shooters_edge/classic/video_modes.hpp"

#include <charconv>
#include <cstdio>
#include <memory>

namespace ge::classic {

namespace {

namespace con = ge::console;

// A whole number at the start of `s`, the rest after it; false when none.
bool leading_int(std::string_view& s, int& out) {
  const auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), out);
  if (ec != std::errc() || end == s.data()) return false;
  s.remove_prefix(static_cast<size_t>(end - s.data()));
  return true;
}

// One word of vid_modelist: its size and rate (0: none given); false for `desktop` or a word that
// does not read.
bool read_mode_word(std::string_view word, int& w, int& h, int& hz) {
  hz = 0;
  if (!leading_int(word, w) || word.empty() || word.front() != 'x') return false;
  word.remove_prefix(1);
  if (!leading_int(word, h)) return false;
  while (!word.empty()) {
    const char mark = word.front();
    word.remove_prefix(1);
    int n = 0;
    if (!leading_int(word, n)) return false;
    if (mark == '@')
      hz = n;
    else if (mark != ':')
      return false;
  }
  return true;
}

// While the settings are registered, or a game's start configs run, no change moves the window.
int quiet = 0;

// The window's settings (engine/platform/window_cvars.hpp), which no game loaded in it changes.
constexpr std::string_view kWindowSettings[] = {
    "vid_modelist", "vid_fullscreen",  "vid_fullscreen_last", "vid_display",   "vid_geometry",
    "vid_noborder", "vid_alwaysontop", "vid_noresize",        "vid_resolution"};

void apply(con::Console& c, const ClassicModeSettings& s) {
  if (quiet > 0) return;
  con::Cvars& v = c.cvars();
  const con::Cvar* mode = v.find(s.mode);
  const con::Cvar* cw = v.find(s.custom_width);
  const con::Cvar* ch = v.find(s.custom_height);
  if (mode == nullptr || cw == nullptr || ch == nullptr) return;
  int w = 0, h = 0;
  if (!classic_mode_size(s.table, mode->integer(), cw->integer(), ch->integer(), w, h)) return;
  const con::Cvar* full = v.find("vid_fullscreen");
  if (full != nullptr && full->integer() > 0) {
    const con::Cvar* list = v.find("vid_modelist");
    const con::Cvar* rate = v.find(s.refresh);
    const int pick = classic_modelist_pick(list != nullptr ? list->value : std::string_view(), w, h,
                                           rate != nullptr ? rate->integer() : 0);
    const con::Cvar* size = v.find("vid_resolution");
    if (size != nullptr) {
      std::string asked;
      if (pick <= 0) {
        asked = std::to_string(w) + "x" + std::to_string(h);
        if (rate != nullptr && rate->integer() > 0) asked += "@" + rate->value;
      }
      if (asked != size->value) v.set("vid_resolution", asked, con::Source::local);
    }
    const int to = pick > 0 ? pick : size != nullptr ? 1 : full->integer();
    if (to != full->integer()) v.set("vid_fullscreen", std::to_string(to), con::Source::local);
    return;
  }
  if (const con::Cvar* geometry = v.find("vid_geometry"); geometry != nullptr) {
    const std::string sized = classic_geometry_with_size(geometry->value, w, h);
    if (sized != geometry->value) v.set("vid_geometry", sized, con::Source::local);
  }
}

}  // namespace

bool classic_mode_size(std::span<const ClassicMode> table, int mode, int custom_w, int custom_h,
                       int& width, int& height) {
  if (mode == -1) {
    if (custom_w < 1 || custom_h < 1) return false;
    width = custom_w, height = custom_h;
    return true;
  }
  if (mode < 0 || static_cast<size_t>(mode) >= table.size()) return false;
  width = table[static_cast<size_t>(mode)].width, height = table[static_cast<size_t>(mode)].height;
  return true;
}

int classic_modelist_pick(std::string_view modelist, int width, int height, int hz) {
  int n = 0, by_size = 0;
  size_t at = 0;
  while (at < modelist.size()) {
    while (at < modelist.size() && modelist[at] == ' ') ++at;
    if (at >= modelist.size()) break;
    size_t end = modelist.find(' ', at);
    if (end == std::string_view::npos) end = modelist.size();
    const std::string_view word = modelist.substr(at, end - at);
    at = end;
    ++n;
    int w = 0, h = 0, rate = 0;
    if (!read_mode_word(word, w, h, rate) || w != width || h != height) continue;
    if (hz <= 0 || rate == hz) return n;
    if (by_size == 0) by_size = n;
  }
  return by_size;  // the size, at another rate than asked: the display has no mode at that rate
}

std::string classic_geometry_with_size(std::string_view geometry, int width, int height) {
  const size_t place = geometry.find('+');
  std::string out = std::to_string(width) + "x" + std::to_string(height);
  if (place != std::string_view::npos) out += geometry.substr(place);
  return out;
}

ClassicModeQuiet::ClassicModeQuiet() { ++quiet; }

ClassicModeQuiet::~ClassicModeQuiet() { --quiet; }

ClassicWindowHeld::ClassicWindowHeld(con::Console& c) : c_(c) {
  for (const std::string_view name : kWindowSettings)
    if (const con::Cvar* v = c.cvars().find(name)) was_.emplace_back(name, v->value);
}

ClassicWindowHeld::~ClassicWindowHeld() {
  for (const auto& [name, value] : was_)
    if (const con::Cvar* v = c_.cvars().find(name); v != nullptr && v->value != value)
      c_.cvars().set(name, value, con::Source::local);
}

void add_classic_mode_settings(con::Console& c, const ClassicModeSettings& s) {
  con::Cvars& v = c.cvars();
  // Registering stores each value again (a game loaded again revives its settings, a value a
  // config set first is kept), and that store calls the last load's callbacks: none resizes.
  const ClassicModeQuiet registering;
  const auto max_mode = static_cast<double>(s.table.empty() ? 0 : s.table.size() - 1);
  v.add({.name = std::string(s.mode),
         .fallback = std::to_string(s.fallback_mode),
         .flags = con::kArchive,
         .help = "The window's size, by its number in the game's list of modes.",
         .kind = con::CvarKind::integer,
         .min = -1,
         .max = max_mode,
         .values = "-1: " + std::string(s.custom_width) + " by " + std::string(s.custom_height) +
                   "; 0..N: that mode of " + std::string(s.list) + " (" +
                   std::to_string(s.fallback_mode) + " the default)",
         .related = std::string(s.custom_width) + " " + std::string(s.list) + " vid_geometry"});
  const auto side = [&](std::string_view name, int fallback, std::string_view what) {
    v.add({.name = std::string(name),
           .fallback = std::to_string(fallback),
           .flags = con::kArchive,
           .help = "The window's " + std::string(what) + " in pixels when " + std::string(s.mode) +
                   " is -1.",
           .kind = con::CvarKind::integer,
           .min = 1,
           .max = 16384,
           .values = "pixels (" + std::to_string(fallback) + " the default)",
           .related = std::string(s.mode)});
  };
  side(s.custom_width, s.fallback_width, "width");
  side(s.custom_height, s.fallback_height, "height");
  v.add({.name = std::string(s.refresh),
         .fallback = "0",
         .help = "The full screen's refresh rate.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 1000,
         .values = "0: the display's mode of that size at any rate (the default); N: the one at N "
                   "Hz, where the display has one",
         .related = std::string(s.mode) + " vid_fullscreen"});
  // Each change resizes; the settings are copied into the callbacks, the table outlives the game.
  const auto settings = std::make_shared<ClassicModeSettings>(s);
  for (const std::string_view name : {s.mode, s.custom_width, s.custom_height, s.refresh})
    v.on_change(name, [&c, settings](const con::Cvar&) { apply(c, *settings); });
  c.add_command(s.list, std::string(s.list) + ": Lists the game's video modes by number.",
                [settings](con::Console& con, const con::Args&) {
                  for (size_t i = 0; i < settings->table.size(); ++i) {
                    const ClassicMode& m = settings->table[i];
                    char line[64];
                    std::snprintf(line, sizeof line, "Mode %2zu: %dx%d", i, m.width, m.height);
                    std::string text = line;
                    if (!m.note.empty()) text += " (" + std::string(m.note) + ")";
                    con.print(text);
                  }
                });
}

}  // namespace ge::classic
