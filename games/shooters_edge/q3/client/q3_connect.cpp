// Quake III Arena's connecting screen (q3_connect.hpp).
//
// ge:summary The connecting screen's lines, sizes and times, and the screen drawn
// ge:keywords q3 connect connecting-screen download-progress
// ge:skill ui net
// ge:test tests/shooters_edge_q3_connect_test.cpp
#include "shooters_edge/q3/client/q3_connect.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "shooters_edge/q3/menu/q3_look.hpp"

namespace shooters_edge::client {

namespace {

constexpr int64_t kKilo = 1024, kMega = kKilo * kKilo, kGiga = kMega * kKilo;

// `value` of `unit` with two decimals cut, not rounded: `1.20 MB`.
std::string hundredths(int64_t value, int64_t unit, const char* name) {
  const int64_t whole = value / unit, part = (value % unit) * 100 / unit;
  return std::to_string(whole) + (part < 10 ? ".0" : ".") + std::to_string(part) + " " + name;
}

}  // namespace

std::string q3_readable_size(int64_t bytes) {
  if (bytes > kGiga) return hundredths(bytes, kGiga, "GB");
  if (bytes > kMega) return hundredths(bytes, kMega, "MB");
  if (bytes > kKilo) return std::to_string(bytes / kKilo) + " KB";
  return std::to_string(bytes) + " bytes";
}

std::string q3_time_left(int64_t seconds) {
  constexpr int64_t kMinute = 60, kHour = 60 * kMinute;
  if (seconds > kHour)
    return std::to_string(seconds / kHour) + " hr " + std::to_string(seconds % kHour / kMinute) +
           " min";
  if (seconds > kMinute)
    return std::to_string(seconds / kMinute) + " min " + std::to_string(seconds % kMinute) + " sec";
  return std::to_string(seconds) + " sec";
}

std::vector<Q3ConnectLine> q3_connect_lines(const JoinShown& shown) {
  using Place = Q3ConnectLine::Place;
  std::vector<Q3ConnectLine> out;
  if (!shown.map.empty()) out.push_back({"Loading " + shown.map, Place::centre, 16, 1.0f});
  out.push_back({"Connecting to " + shown.server, Place::centre, 64});
  if (shown.file.empty()) {
    using Step = JoinShown::Step;
    const std::string asked = std::to_string(shown.asked);
    out.push_back({shown.step == Step::challenge    ? "Awaiting challenge..." + asked
                   : shown.step == Step::connection ? "Awaiting connection..." + asked
                                                    : std::string("Awaiting gamestate..."),
                   Place::centre, 128});
    return out;
  }
  // The rows of a download: the file, the time left, the bytes come, the rate.
  constexpr float kFileY = 128, kLeftY = 160, kCopiedY = 192, kRateY = 224;
  constexpr int64_t kEstimateFrom = 4096;  // bytes come before the time left is guessed
  out.push_back({"Downloading:", Place::label, kFileY});
  out.push_back({"Estimated time left:", Place::label, kLeftY});
  out.push_back({"Transfer rate:", Place::label, kRateY});
  const bool sized = shown.size > 0;
  out.push_back(
      {sized ? shown.file + " (" + std::to_string(shown.got * 100 / shown.size) + "%)" : shown.file,
       Place::value, kFileY});
  const std::string copied =
      sized ? "(" + q3_readable_size(shown.got) + " of " + q3_readable_size(shown.size) + " copied)"
            : "(" + q3_readable_size(shown.got) + " copied)";
  const auto whole_s = static_cast<int64_t>(shown.for_s);
  const int64_t rate = whole_s > 0 ? shown.got / whole_s : 0;
  std::string left = "estimating";
  if (shown.got >= kEstimateFrom && whole_s > 0 && sized && rate > 0 && shown.size >= kKilo) {
    const int64_t all_s = shown.size / rate;
    left = q3_time_left(all_s - shown.got / kKilo * all_s / (shown.size / kKilo));
  }
  out.push_back({left, Place::value, kLeftY});
  out.push_back({copied, Place::value, kCopiedY});
  if (shown.got >= kEstimateFrom && rate > 0)
    out.push_back({q3_readable_size(rate) + "/Sec", Place::value, kRateY});
  return out;
}

bool draw_q3_connect(ge::ui::DrawList& dl, Q3Loading& loading, const Q3HudArt& art,
                     const JoinShown& shown, int width, int height) {
  const menu::Q3MenuArt* menu_art = q3_loading_letters(loading, art);
  if (menu_art == nullptr) return false;
  constexpr float kCentre = 320, kLabelX = 8, kPastLabels = 16, kShadow = 2;
  constexpr ge::ui::Color kWhite{1, 1, 1, 1}, kBlack{0, 0, 0, 1};
  const menu::Q3Layout layout = menu::q3_screen({.width = width, .height = height});
  const menu::Q3Pen pen{dl, layout};
  dl.rect({0, 0, static_cast<float>(width), static_cast<float>(height)}, kBlack);
  if (!menu_art->logo.empty())
    pen.picture(&menu_art->logo, {0, 0, kQ3LoadingWidth, kQ3LoadingHeight});
  const menu::Q3Letters& letters = menu_art->words;
  const std::vector<Q3ConnectLine> lines = q3_connect_lines(shown);
  float labels = 0;
  for (const Q3ConnectLine& line : lines)
    if (line.place == Q3ConnectLine::Place::label)
      labels = std::max(labels, letters.width(line.text) * line.size);
  for (const Q3ConnectLine& line : lines) {
    const float wide = letters.width(line.text) * line.size;
    const float x = line.place == Q3ConnectLine::Place::centre  ? kCentre - wide / 2
                    : line.place == Q3ConnectLine::Place::label ? kLabelX
                                                                : labels + kPastLabels;
    pen.words(letters, line.text, x + kShadow, line.y + kShadow, line.size, kBlack);
    pen.words(letters, line.text, x, line.y, line.size, kWhite);
  }
  return true;
}

}  // namespace shooters_edge::client
