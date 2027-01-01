// Quake III Arena's connecting screen (q3_connect.hpp).
//
// ge:summary The connecting screen's lines, and the screen drawn
// ge:keywords q3 connect connecting-screen download-progress
// ge:skill ui net
// ge:test tests/shooters_edge_q3_connect_test.cpp
#include "shooters_edge/games/q3/client/q3_connect.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "shooters_edge/client/join/download_words.hpp"
#include "shooters_edge/games/q3/menu/q3_look.hpp"

namespace shooters_edge::client {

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
    // The server's words, a line each and broken between words where the screen ends.
    constexpr size_t kLineLetters = 48, kMostLines = 6;
    float y = 192;
    for (std::string_view left = shown.answer; !left.empty() && out.size() < 2 + kMostLines;) {
      size_t stop = std::min(left.find('\n'), left.size());
      if (stop > kLineLetters) {
        const size_t space = left.substr(0, kLineLetters + 1).rfind(' ');
        stop = space == left.npos || space == 0 ? kLineLetters : space;
      }
      out.push_back({std::string(left.substr(0, stop)), Place::centre, y});
      left.remove_prefix(stop);
      if (!left.empty() && (left.front() == ' ' || left.front() == '\n')) left.remove_prefix(1);
      y += 24;
    }
    return out;
  }
  // The rows of a download: the file, the time left, the bytes come, the rate.
  constexpr float kFileY = 128, kLeftY = 160, kCopiedY = 192, kRateY = 224;
  out.push_back({"Downloading:", Place::label, kFileY});
  out.push_back({"Estimated time left:", Place::label, kLeftY});
  out.push_back({"Transfer rate:", Place::label, kRateY});
  const DownloadWords words = download_words(shown);
  out.push_back({words.file, Place::value, kFileY});
  out.push_back({words.left, Place::value, kLeftY});
  out.push_back({words.copied, Place::value, kCopiedY});
  if (!words.rate.empty()) out.push_back({words.rate, Place::value, kRateY});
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
