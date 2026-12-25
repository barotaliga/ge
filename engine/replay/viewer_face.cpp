// The viewer's face (viewer_face.hpp): typed times, speed steps, the bar's linger, the keys, the
// pointer on the bar, and one step's asks turned into one seek.
//
// ge:summary The viewer's face: times, speeds, linger, keys, the bar's pointer, the step's plan
// ge:keywords replay viewer face keys pointer plan_step seek skip share end hops
// ge:skill replay
// ge:test tests/replay_viewer_face_test.cpp
#include "replay/viewer_face.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <ranges>
#include <utility>

namespace ge::replay {

namespace {

// One part of a typed time: digits with at most one point, nothing else.
std::optional<double> clock_part(std::string_view part) {
  if (part.empty()) return std::nullopt;
  double whole = 0, scale = 0;
  bool digits = false;
  for (const char c : part) {
    if (c == '.' && scale == 0) {
      scale = 1;
      continue;
    }
    if (c < '0' || c > '9') return std::nullopt;
    digits = true;
    const double d = c - '0';
    if (scale == 0) {
      whole = whole * 10 + d;
    } else {
      scale /= 10;
      whole += d * scale;
    }
  }
  if (!digits) return std::nullopt;
  return whole;
}

constexpr double kEpsilon = 1e-9;

// The speeds the arrow keys step through, slowest first.
constexpr std::array<double, 6> kViewerSpeeds{0.25, 0.5, 1, 2, 4, 8};

}  // namespace

std::optional<double> read_clock_text(std::string_view text) {
  std::vector<std::string_view> parts;
  std::size_t from = 0;
  while (true) {
    const std::size_t colon = text.find(':', from);
    parts.push_back(text.substr(from, colon - from));
    if (colon == std::string_view::npos) break;
    from = colon + 1;
  }
  if (parts.size() > 3) return std::nullopt;
  double total = 0;
  for (const std::string_view part : parts) {
    const std::optional<double> value = clock_part(part);
    if (!value) return std::nullopt;
    total = total * 60 + *value;
  }
  return total;
}

double speed_after(double speed, int dir) {
  if (dir > 0) {
    const auto up =
        std::ranges::find_if(kViewerSpeeds, [speed](double s) { return s > speed + kEpsilon; });
    return up == kViewerSpeeds.end() ? kViewerSpeeds.back() : *up;
  }
  const auto down = std::ranges::find_if(std::views::reverse(kViewerSpeeds),
                                         [speed](double s) { return s < speed - kEpsilon; });
  return down == std::views::reverse(kViewerSpeeds).end() ? kViewerSpeeds.front() : *down;
}

void linger(ViewerFace& face, double now) { face.bar_until = now + kBarLingerS; }

bool bar_shown(const ViewerFace& face, double now) {
  switch (face.settings.bar) {
    case 2:
      return true;
    case 1:
      return face.paused || now <= face.bar_until;
    default:
      return false;
  }
}

namespace {

using KeyAct = void (*)(ViewerFace& face, double length_s);

struct KeyRow {
  uint16_t usage;
  KeyAct act;
};

void toggle_pause(ViewerFace& f, double) { f.paused = !f.paused; }
void skip_on(ViewerFace& f, double) { f.asks.skip_s += f.settings.skip.ahead_s; }
void skip_back(ViewerFace& f, double) { f.asks.skip_s -= f.settings.skip.back_s; }
void go_faster(ViewerFace& f, double) { f.settings.speed = speed_after(f.settings.speed, 1); }
void go_slower(ViewerFace& f, double) { f.settings.speed = speed_after(f.settings.speed, -1); }
void hop_on(ViewerFace& f, double) { f.asks.hops += 1; }
void hop_back(ViewerFace& f, double) { f.asks.hops -= 1; }
void to_start(ViewerFace& f, double) { f.asks.seek_s = 0; }
void to_last_second(ViewerFace& f, double length_s) { f.asks.seek_s = std::max(0.0, length_s - 1); }

// By USB HID usage.
constexpr std::array<KeyRow, 14> kKeyRows{{
    {44, toggle_pause},    // space
    {14, toggle_pause},    // k
    {79, skip_on},         // right
    {15, skip_on},         // l
    {80, skip_back},       // left
    {13, skip_back},       // j
    {82, go_faster},       // up
    {81, go_slower},       // down
    {78, hop_on},          // page down
    {17, hop_on},          // n
    {75, hop_back},        // page up
    {19, hop_back},        // p
    {74, to_start},        // home
    {77, to_last_second},  // end
}};

}  // namespace

bool press_key(ViewerFace& face, uint16_t usage, double length_s, double now) {
  const auto row =
      std::ranges::find_if(kKeyRows, [usage](const KeyRow& r) { return r.usage == usage; });
  if (row == kKeyRows.end()) return false;
  row->act(face, length_s);
  linger(face, now);
  return true;
}

double pointer_frame(ViewerFace& face, const ui::PlayBarLayout& layout, double length_s, float x,
                     float y, bool down, double now) {
  if (x != face.last_x || y != face.last_y) linger(face, now);
  face.last_x = x;
  face.last_y = y;
  if (!bar_shown(face, now) && !face.pointer.dragging) {
    face.pointer.was_down = down;  // a press held from before is not new when the bar shows
    return -1;
  }
  switch (ui::play_bar_pointer(face.pointer, layout, length_s, x, y, down)) {
    case ui::PlayBarAct::toggle:
      face.paused = !face.paused;
      return -1;
    case ui::PlayBarAct::seek:
      face.asks.seek_s = face.pointer.at_s;
      return -1;
    case ui::PlayBarAct::live:
      face.asks.live = true;
      return -1;
    case ui::PlayBarAct::drag:
      return face.pointer.at_s;
    case ui::PlayBarAct::none:
      return -1;
  }
  return -1;
}

double play_seconds(const ViewerFace& face, double wall_s) {
  return face.paused ? 0 : wall_s * face.settings.speed;
}

bool hold_at_end(ViewerFace& face, bool hold, double now) {
  if (!hold) return false;
  if (!face.paused) linger(face, now);
  face.paused = true;
  return true;
}

}  // namespace ge::replay
