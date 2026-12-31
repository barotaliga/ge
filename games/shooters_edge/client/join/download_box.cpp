// The file coming, in a box in the game's letters (download_box.hpp).
//
// ge:summary The file coming from a joined server, in a box in the loaded game's own letters
// ge:keywords download download-box joining-screen glyphs text-box
// ge:skill ui net
// ge:test tests/shooters_edge_download_box_test.cpp
#include "shooters_edge/client/join/download_box.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

#include "shooters_edge/client/join/download_words.hpp"
#include "shooters_edge/menu/classic_view.hpp"

namespace shooters_edge::client {
namespace {

constexpr int kColumns = 34;  // glyphs a line: the longest line with sizes in MB fits

}  // namespace

std::vector<std::string> download_box_lines(const JoinShown& shown, int columns) {
  DownloadWords words = download_words(shown);
  const auto most = static_cast<size_t>(std::max(columns, 16));
  if (words.file.size() > most)
    words.file = "..." + words.file.substr(words.file.size() - most + 3);
  std::vector<std::string> lines = {std::move(words.file), "Time left: " + words.left,
                                    std::move(words.copied)};
  if (!words.rate.empty()) lines.push_back("Transfer rate: " + words.rate);
  for (std::string& line : lines)
    if (line.size() > most) line.resize(most);
  return lines;
}

void draw_download_box(ge::ui::DrawList& list, const menu::ClassicArt& art,
                       const std::optional<JoinShown>& coming, bool classic, int width,
                       int height) {
  if (!coming || classic || art.glyphs.empty()) return;
  const std::vector<std::string> lines = download_box_lines(*coming, kColumns);
  const menu::ClassicLayout screen = menu::classic_screen(art, width, height);
  const menu::ClassicPen pen{list, art, screen};
  constexpr int kRows = 7;  // the lines with a blank one after the name, and one at each end
  const float left = (320 - 8 * static_cast<float>(kColumns + 2)) / 2;
  const float top = (200 - 8 * static_cast<float>(kRows + 2)) / 2;
  pen.box(left, top, kColumns, kRows);
  float y = top + 16;
  for (size_t i = 0; i < lines.size(); ++i) {
    const float wide = art.glyph_width * static_cast<float>(lines[i].size());
    pen.text(lines[i], (320 - wide) / 2, y, i == 0);  // the name in the sheet's second set
    y += i == 0 ? 16 : 8;
  }
}

}  // namespace shooters_edge::client
