// A display's modes as lists (screen_modes.hpp).
//
// ge:summary Aspect ratios, sizes and rates sorted out of a display's modes; the nearest to a wish
// ge:keywords aspect_of offered aspects_in sizes_in rates_in nearest_mode lists_mode mode_text
// ge:skill ui platform
// ge:test tests/ui_screen_rows_test.cpp
#include "ui/screen_modes.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdlib>
#include <tuple>

namespace ge::ui {

namespace {

struct Aspect {
  std::string_view name;
  double ratio, slack;  // the share a size may be off by
};
// Narrow to wide, the order they are listed in. 1366x768 and 1360x768 are sold as 16:9, and the
// panels sold as 21:9 run from 2.33 to 2.4.
constexpr std::array<Aspect, 7> kAspects{{{"5:4", 5.0 / 4, 0.012},
                                          {"4:3", 4.0 / 3, 0.012},
                                          {"3:2", 3.0 / 2, 0.012},
                                          {"16:10", 16.0 / 10, 0.012},
                                          {"16:9", 16.0 / 9, 0.012},
                                          {"21:9", 2.37, 0.02},
                                          {"32:9", 32.0 / 9, 0.012}}};
constexpr std::string_view kPortrait = "Portrait", kOther = "Other";

constexpr std::array<ScreenMode, 8> kWindowSizes{{{1920, 1080, 0},
                                                  {1600, 900, 0},
                                                  {1280, 720, 0},
                                                  {1680, 1050, 0},
                                                  {1280, 800, 0},
                                                  {1280, 960, 0},
                                                  {1024, 768, 0},
                                                  {800, 600, 0}}};

size_t aspect_rank(std::string_view name) {
  for (size_t i = 0; i < kAspects.size(); ++i)
    if (kAspects[i].name == name) return i;
  return kAspects.size() + (name == kOther ? 1 : 0);
}

// A whole number at the front of `text`, taken off it.
bool take_number(std::string_view& text, int& out) {
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), out);
  if (error != std::errc{} || out < 0) return false;
  text.remove_prefix(static_cast<size_t>(end - text.data()));
  return true;
}

bool larger(const ScreenMode& a, const ScreenMode& b) {
  return std::tie(a.width, a.height, a.hz) > std::tie(b.width, b.height, b.hz);
}

}  // namespace

std::string mode_text(const ScreenMode& mode) {
  std::string text = std::to_string(mode.width) + "x" + std::to_string(mode.height);
  if (mode.hz > 0) text += "@" + std::to_string(mode.hz);
  return text;
}

bool mode_of(std::string_view text, ScreenMode& out) {
  ScreenMode m;
  if (!take_number(text, m.width) || text.empty() || (text[0] != 'x' && text[0] != 'X'))
    return false;
  text.remove_prefix(1);
  if (!take_number(text, m.height) || m.width == 0 || m.height == 0) return false;
  if (!text.empty()) {
    if (text[0] != '@') return false;
    text.remove_prefix(1);
    if (!take_number(text, m.hz) || !text.empty()) return false;
  }
  out = m;
  return true;
}

std::string_view aspect_of(int width, int height) {
  if (width <= 0 || height <= 0) return kOther;
  if (height > width) return kPortrait;
  const double ratio = double(width) / double(height);
  for (const Aspect& a : kAspects)
    if (ratio >= a.ratio * (1 - a.slack) && ratio <= a.ratio * (1 + a.slack)) return a.name;
  return kOther;
}

std::vector<ScreenMode> offered(const ScreenFacts& on, ScreenCover cover, const ScreenMode& keep) {
  std::vector<ScreenMode> out;
  if (cover == ScreenCover::borderless) {
    out.push_back(on.own);
    return out;
  }
  if (cover == ScreenCover::full) {
    out = on.modes;
  } else {
    const ScreenMode desk = on.desk();
    const auto fits = [&](const ScreenMode& m) {
      if (desk.width == 0 || (m.width <= desk.width && m.height <= desk.height))
        out.push_back({m.width, m.height, 0});
    };
    for (const ScreenMode& m : on.modes) fits(m);
    for (const ScreenMode& m : kWindowSizes) fits(m);
  }
  if (keep.width > 0 && keep.height > 0)
    out.push_back({keep.width, keep.height, cover == ScreenCover::full ? keep.hz : 0});
  std::sort(out.begin(), out.end(), larger);
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return out;
}

std::vector<std::string_view> aspects_in(const std::vector<ScreenMode>& modes) {
  std::vector<std::string_view> out;
  out.reserve(modes.size());
  for (const ScreenMode& m : modes) out.push_back(aspect_of(m.width, m.height));
  std::sort(out.begin(), out.end(),
            [](std::string_view a, std::string_view b) { return aspect_rank(a) < aspect_rank(b); });
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return out;
}

std::vector<ScreenMode> sizes_in(const std::vector<ScreenMode>& modes, std::string_view aspect) {
  std::vector<ScreenMode> out;
  for (const ScreenMode& m : modes)
    if (aspect_of(m.width, m.height) == aspect) out.push_back({m.width, m.height, 0});
  std::sort(out.begin(), out.end(), larger);
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return out;
}

std::vector<int> rates_in(const std::vector<ScreenMode>& modes, int width, int height) {
  std::vector<int> out;
  for (const ScreenMode& m : modes)
    if (m.width == width && m.height == height) out.push_back(m.hz);
  std::sort(out.begin(), out.end(), std::greater<>());
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return out;
}

ScreenMode nearest_mode(const std::vector<ScreenMode>& modes, const ScreenMode& want,
                        std::string_view aspect) {
  const ScreenMode* best = nullptr;
  // The slowest rate at least as fast as the one wished for; failing that, the fastest there is.
  constexpr int kSlower = 100000;
  const auto rate_miss = [&](int hz) {
    if (want.hz <= 0) return -hz;
    return hz >= want.hz ? hz - want.hz : kSlower + want.hz - hz;
  };
  const auto miss = [&](const ScreenMode& m) {
    return std::tuple(std::abs(m.height - want.height), std::abs(m.width - want.width),
                      rate_miss(m.hz));
  };
  for (const ScreenMode& m : modes) {
    if (!aspect.empty() && aspect_of(m.width, m.height) != aspect) continue;
    if (best == nullptr || miss(m) < miss(*best)) best = &m;
  }
  return best != nullptr ? *best : want;
}

bool lists_mode(const ScreenFacts& on, const ScreenMode& mode) {
  return std::any_of(on.modes.begin(), on.modes.end(), [&](const ScreenMode& m) {
    return m.width == mode.width && m.height == mode.height && (mode.hz == 0 || m.hz == mode.hz);
  });
}

}  // namespace ge::ui
