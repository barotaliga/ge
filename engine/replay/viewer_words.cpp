// The viewer's words (viewer_words.hpp): the console words and settings over the face, the
// highlight list, the bar's title and the overlay clock.
//
// ge:summary The viewer's console words and settings, highlight lines, title and clock
// ge:keywords replay viewer words console highlight-list bar_title overlay_clock
// ge:skill replay console
// ge:test tests/replay_viewer_words_test.cpp
#include "replay/viewer_words.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdio>
#include <optional>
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
  double value = 0;
  const char* end = text.data() + text.size();
  const auto [ptr, ec] = std::from_chars(text.data(), end, value);
  if (ec != std::errc{} || ptr != end || text.empty()) return std::nullopt;
  return value;
}

std::string shown(double value) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%g", value);
  return buf;
}

void add_speed_and_track(Con& con, ViewerFace& face, const ViewerHooks& hooks) {
  con.add_command("demo_speed", "demo_speed <x>: Plays the recording at x times its pace.",
                  [&face](Con& c, const Args& a) {
                    if (const auto x = number_of(a[1]))
                      face.settings.speed = std::clamp(*x, 0.0, kTopSpeed);
                    c.print("Playback speed " + shown(face.settings.speed) + ".");
                  });
  con.add_command("demo_track", "demo_track <slot>: Follows the player in that slot.",
                  [&face, watched = hooks.watched](Con& c, const Args& a) {
                    if (const auto slot = number_of(a[1])) {
                      face.settings.watched = static_cast<int>(*slot);
                      if (watched) watched(face.settings.watched);
                    }
                    const int slot = face.settings.watched;
                    c.print(slot < 0 ? "Following the lowest slot playing."
                                     : "Following slot " + std::to_string(slot) + ".");
                  });
}

void add_pause(Con& con, ViewerFace& face) {
  con.add_command("demo_pause", "demo_pause [0|1]: Pauses or plays the recording.",
                  [&face](Con& c, const Args& a) {
                    const bool before = face.paused;
                    const auto asked = number_of(a[1]);
                    face.paused = asked ? *asked != 0 : !face.paused;
                    if (asked && face.paused == before) return;
                    c.print(face.paused ? "Paused." : "Playing.");
                  });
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

void add_seeks(Con& con, ViewerFace& face, const ViewerHooks& hooks) {
  con.add_command("demo_seek", "demo_seek <time>: Goes to a time, in seconds or minutes:seconds.",
                  [&face](Con& c, const Args& a) {
                    if (const auto t = read_clock_text(a[1])) {
                      face.asks.seek_s = *t;
                      return;
                    }
                    c.print("Write the time as seconds (83) or minutes and seconds (1:23).");
                  });
  con.add_command("demo_jump", "demo_jump [+|-]<time>: Goes to a time, or on or back by one.",
                  [&face, own = hooks.own_jump](Con& c, const Args& a) {
                    if (own && own(face, a[1])) return;
                    if (read_jump(face, a[1])) return;
                    c.print("Usage: demo_jump 1:23, demo_jump +30 or demo_jump -0:10");
                  });
  con.add_command("demo_jump_end", "demo_jump_end: Goes to just before the recording's end.",
                  [&face](Con&, const Args&) { face.asks.finish = true; });
  con.add_command("demo_skip", "demo_skip <seconds>: Skips on, or back when negative.",
                  [&face](Con& c, const Args& a) {
                    if (const auto s = number_of(a[1])) {
                      face.asks.skip_s += *s;
                      return;
                    }
                    c.print("Usage: demo_skip 30 or demo_skip -10");
                  });
  con.add_command("demo_next", "demo_next: Goes to the next highlight.",
                  [&face](Con&, const Args&) { ++face.asks.hops; });
  con.add_command("demo_prev", "demo_prev: Goes back to the highlight before.",
                  [&face](Con&, const Args&) { --face.asks.hops; });
}

void add_list(Con& con, const ViewerHooks& hooks) {
  con.add_command("demo_highlights", "demo_highlights [all]: Lists the recording's highlights.",
                  [list = hooks.highlights, names = hooks.name_of](Con& c, const Args& a) {
                    const bool all = a[1] == "all";
                    const std::vector<Highlight> found =
                        list ? list(all) : std::vector<Highlight>{};
                    for (const std::string& line : highlight_lines(found, !all, names))
                      c.print(line);
                  });
}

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
  add_speed_and_track(con, face, hooks);
  add_pause(con, face);
  add_seeks(con, face, hooks);
  add_list(con, hooks);
  add_settings(con, face);
}

std::vector<std::string> highlight_lines(std::span<const Highlight> list, bool numbered,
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

}  // namespace ge::replay
