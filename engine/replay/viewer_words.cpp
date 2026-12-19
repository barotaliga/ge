// The viewer's words (viewer_words.hpp): one table of words walked by one loop, the settings, the
// marks listed, the bar's title and the overlay clock.
//
// ge:summary The viewer's console words as one table, its settings, the marks listed, title, clock
// ge:keywords replay viewer words console marks-listed bar_title overlay_clock word-table
// ge:skill replay console
// ge:test tests/replay_viewer_words_test.cpp
#include "replay/viewer_words.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

#include "console/cvar.hpp"
#include "ui/play_bar.hpp"

namespace ge::replay {

namespace {

using Con = console::Console;
using Args = console::Args;

// The fastest a typed speed may be.
constexpr double kTopSpeed = 20;

std::optional<double> number_of(std::string_view text) {
  // strtod, not from_chars: Apple's library has no from_chars for doubles.
  // A leading space or plus sign is refused, as from_chars refuses it.
  if (text.empty() || text[0] == ' ' || text[0] == '\t' || text[0] == '+') return std::nullopt;
  const std::string copy(text);
  char* end = nullptr;
  const double value = std::strtod(copy.c_str(), &end);
  if (end != copy.c_str() + copy.size()) return std::nullopt;
  return value;
}

std::string shown(double value) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%g", value);
  return buf;
}

// A jump's time: an optional sign, then a time with at most one colon.
bool read_jump(ViewerFace& face, std::string_view arg) {
  int sign = 0;
  if (!arg.empty() && (arg.front() == '+' || arg.front() == '-')) {
    sign = arg.front() == '+' ? 1 : -1;
    arg.remove_prefix(1);
  }
  if (std::ranges::count(arg, ':') > 1) return false;
  const std::optional<double> t = read_clock_text(arg);
  if (!t) return false;
  if (sign == 0) {
    face.asks.seek_s = *t;
  } else {
    face.asks.skip_s += sign * *t;
  }
  return true;
}

// Each word's work: what it reads from its argument and what it asks of the face.
using Act = void (*)(Con&, const Args&, ViewerFace&, const ViewerHooks&);

void act_list(Con& c, const Args& a, ViewerFace&, const ViewerHooks& h) {
  const bool everyone = a[1] == "all";
  const std::vector<Highlight> found =
      h.highlights ? h.highlights(everyone) : std::vector<Highlight>{};
  for (const std::string& row : marks_listed(found, !everyone, h.name_of)) c.print(row);
}

void act_to_time(Con& c, const Args& a, ViewerFace& f, const ViewerHooks& h) {
  const bool taken = (h.own_jump && h.own_jump(f, a[1])) || read_jump(f, a[1]);
  if (!taken) c.print("Usage: demo_jump 1:23, demo_jump +30 or demo_jump -0:10");
}

void act_to_end(Con&, const Args&, ViewerFace& f, const ViewerHooks&) { f.asks.finish = true; }

void act_hop_on(Con&, const Args&, ViewerFace& f, const ViewerHooks&) { f.asks.hops += 1; }

void act_hop_back(Con&, const Args&, ViewerFace& f, const ViewerHooks&) { f.asks.hops -= 1; }

void act_hold(Con& c, const Args& a, ViewerFace& f, const ViewerHooks&) {
  const std::optional<double> wanted = number_of(a[1]);
  const bool next = wanted.has_value() ? *wanted != 0 : !f.paused;
  const bool moved = next != f.paused;
  f.paused = next;
  if (moved || !wanted.has_value()) c.print(next ? "Paused." : "Playing.");
}

void act_place(Con& c, const Args& a, ViewerFace& f, const ViewerHooks&) {
  const std::optional<double> at = read_clock_text(a[1]);
  if (at.has_value()) {
    f.asks.seek_s = *at;
  } else {
    c.print("Write the time as seconds (83) or minutes and seconds (1:23).");
  }
}

void act_by(Con& c, const Args& a, ViewerFace& f, const ViewerHooks&) {
  const std::optional<double> by = number_of(a[1]);
  if (by.has_value()) {
    f.asks.skip_s += *by;
  } else {
    c.print("Usage: demo_skip 30 or demo_skip -10");
  }
}

void act_pace(Con& c, const Args& a, ViewerFace& f, const ViewerHooks&) {
  if (const std::optional<double> pace = number_of(a[1])) {
    f.settings.speed = std::clamp(*pace, 0.0, kTopSpeed);
  }
  c.print("Playback speed " + shown(f.settings.speed) + ".");
}

void act_follow(Con& c, const Args& a, ViewerFace& f, const ViewerHooks& h) {
  if (const std::optional<double> pick = number_of(a[1])) {
    f.settings.watched = static_cast<int>(*pick);
    if (h.watched) h.watched(f.settings.watched);
  }
  c.print(f.settings.watched < 0 ? "Following the lowest slot playing."
                                 : "Following slot " + std::to_string(f.settings.watched) + ".");
}

struct Word {
  std::string_view name;
  std::string_view help;
  Act act;
};

// Every word in name order.
constexpr std::array<Word, 10> kWords{{
    {"demo_highlights", "demo_highlights [all]: Lists the recording's highlights.", act_list},
    {"demo_jump", "demo_jump [+|-]<time>: Goes to a time, or on or back by one.", act_to_time},
    {"demo_jump_end", "demo_jump_end: Goes to just before the recording's end.", act_to_end},
    {"demo_next", "demo_next: Goes to the next highlight.", act_hop_on},
    {"demo_pause", "demo_pause [0|1]: Pauses or plays the recording.", act_hold},
    {"demo_prev", "demo_prev: Goes back to the highlight before.", act_hop_back},
    {"demo_seek", "demo_seek <time>: Goes to a time, in seconds or minutes:seconds.", act_place},
    {"demo_skip", "demo_skip <seconds>: Skips on, or back when negative.", act_by},
    {"demo_speed", "demo_speed <x>: Plays the recording at x times its pace.", act_pace},
    {"demo_track", "demo_track <slot>: Follows the player in that slot.", act_follow},
}};

// The face's settings, in the order `targets_of` lists their fields.
struct SettingText {
  std::string_view name;
  std::string_view fallback;
  double top;
  bool saved;
  std::string_view help;
};

constexpr std::array<SettingText, 5> kSettingTexts{{
    {"demo_bar", "1", 2, false,
     "When the play bar shows: never, a while after a touch, or always."},
    {"demo_skip_back", "5", 3600, false, "Seconds the back key and its arrow go back."},
    {"demo_skip_forward", "15", 3600, false, "Seconds the forward key and its arrow go on."},
    {"demo_snapshots", "10", 3600, true,
     "Seconds between the copies kept of a playing recording for going back."},
    {"demo_jump_skip_messages", "1", 1, true,
     "Whether the messages a jump passes over stay unprinted."},
}};

std::array<console::CvarTarget, 5> targets_of(ViewerSettings& s) {
  return {&s.bar, &s.skip.back_s, &s.skip.ahead_s, &s.keep_every_s, &s.quiet_jumps};
}

console::CvarSpec spec_of(const SettingText& t) {
  console::CvarSpec spec;
  spec.name = t.name;
  spec.fallback = t.fallback;
  spec.help = t.help;
  spec.flags = t.saved ? uint32_t{console::kArchive} : uint32_t{0};
  spec.min = 0;
  spec.max = t.top;
  return spec;
}

void add_settings(Con& con, ViewerFace& face) {
  const std::array<console::CvarTarget, 5> fields = targets_of(face.settings);
  for (std::size_t i = 0; i < fields.size(); ++i) {
    console::CvarSpec spec = spec_of(kSettingTexts[i]);
    if (i == 0) spec.values = "0 never, 1 a while after the pointer moves or a key, 2 always";
    std::visit(
        [&](auto target) {
          if constexpr (std::is_pointer_v<decltype(target)>) con.cvars().bind(spec, target);
        },
        fields[i]);
  }
}

}  // namespace

void add_viewer_words(console::Console& con, ViewerFace& face, const ViewerHooks& hooks) {
  // The hooks are copied once and shared by every word, so the caller's may go.
  const auto kept = std::make_shared<const ViewerHooks>(hooks);
  for (const Word& w : kWords) {
    con.add_command(std::string(w.name), std::string(w.help),
                    [&face, kept, act = w.act](Con& c, const Args& a) { act(c, a, face, *kept); });
  }
  add_settings(con, face);
  add_viewer_overlays(con, face);
}

std::vector<std::string> marks_listed(std::span<const Highlight> list, bool numbered,
                                      const std::function<std::string(int)>& name_of) {
  std::vector<std::string> lines;
  if (list.empty()) {
    lines.emplace_back("No highlights found.");
    return lines;
  }
  int number = 0;
  for (const Highlight& h : list) {
    std::string line = numbered ? std::to_string(++number) + "  " : std::string{};
    line.append(ui::play_clock(h.at_s)).append("  ");
    line.append(name_of ? name_of(h.subject) : std::string{}).append("  ");
    line.append(h.text);
    lines.push_back(std::move(line));
  }
  return lines;
}

std::string bar_title(bool own_view, std::string_view watched, std::string_view map,
                      int highlights) {
  constexpr std::string_view kDot = "  \xC2\xB7  ";
  std::string title;
  if (!own_view) title.append(watched).append(kDot);
  title.append(map).append(kDot).append(std::to_string(highlights));
  title.append(highlights == 1 ? " highlight" : " highlights");
  return title;
}

std::string overlay_clock(double seconds) {
  const long long whole = seconds > 0 ? static_cast<long long>(seconds) : 0;
  char buf[16];
  std::snprintf(buf, sizeof buf, "%02lld:%02lld:%02lld", (whole / 3600) % 100, (whole / 60) % 60,
                whole % 60);
  return buf;
}

ui::Vec2 overlay_clock_at(ui::Rect safe, float hud_top, float caption_px, float cells_x,
                          float cells_y, float text_w) {
  const float cell = 1.3f * caption_px;
  const float x =
      cells_x >= 0 ? safe.x + cells_x * cell : safe.x + safe.w + cells_x * cell - text_w;
  const float y = cells_y >= 0 ? safe.y + cells_y * cell : hud_top + cells_y * cell;
  return {x, y};
}

void add_viewer_overlays(console::Console& con, ViewerFace& face) {
  console::Cvars& v = con.cvars();
  v.bind({.name = "demo_clock",
          .fallback = "0",
          .flags = console::kArchive,
          .help = "A clock over a recording you watch.",
          .kind = console::CvarKind::integer,
          .min = 0,
          .max = 2,
          .values = "0: none (the default); 1: the time since the recording began; 2: the "
                    "recording's own game clock",
          .related = "demo_bar demo_keys"},
         &face.settings.clock);
  v.bind({.name = "demo_keys",
          .fallback = "0",
          .flags = console::kArchive,
          .help = "The watched player's keys over a recording you watch: the move keys, jump and "
                  "fire lit while held, and the mouse's path.",
          .kind = console::CvarKind::integer,
          .min = 0,
          .max = 1,
          .values = "0: hidden (the default); 1: shown when the recording keeps its players' keys",
          .related = "demo_clock sv_demo_inputs"},
         &face.settings.keys);
}

}  // namespace ge::replay
