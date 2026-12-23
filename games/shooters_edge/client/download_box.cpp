// The file coming, in a box in the game's letters (download_box.hpp).
//
// ge:summary The file coming from a joined server, in a box in the loaded game's own letters
// ge:keywords download download-box joining-screen glyphs text-box
// ge:skill ui net
// ge:test tests/shooters_edge_download_box_test.cpp
#include "shooters_edge/client/download_box.hpp"

#include <algorithm>
#include <cstddef>
#include <string_view>
#include <utility>

#include "shooters_edge/classic/classic_mode.hpp"
#include "shooters_edge/client/download_words.hpp"
#include "shooters_edge/menu/classic_view.hpp"

namespace shooters_edge::client {
namespace {

constexpr std::string_view kSwitch = "scr_downloadbox";
constexpr int kColumns = 34;  // glyphs a line: the longest line with sizes in MB fits

}  // namespace

void add_download_box_cvar(ge::console::Cvars& cvars) {
  ge::classic::classic_mode(
      cvars.add({.name = std::string(kSwitch),
                 .fallback = "0",
                 .flags = ge::console::kArchive,
                 .help = "Whether a box tells how a download goes while a server's files come "
                         "down: the file, the time left, how much has come and how fast.",
                 .kind = ge::console::CvarKind::boolean,
                 .values = "0: the console's line alone, as the game told it (the default); 1: the "
                           "box too",
                 .related = "connect"}));
}

bool download_box_on(const ge::console::Cvars& cvars) {
  const auto set = [&](std::string_view name) {
    const ge::console::Cvar* c = cvars.find(name);
    return c != nullptr && c->value != "0";
  };
  return set(kSwitch) && !set("vid_classic");
}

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
                       const std::optional<JoinShown>& coming, bool on, int width, int height) {
  if (!on || !coming || art.glyphs.empty()) return;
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
