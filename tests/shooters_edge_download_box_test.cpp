// The file coming in the game's letters (games/shooters_edge/client/join/download_box.hpp): the
// box's lines, and when it is drawn: with a file coming, outside classic mode, once the glyphs are
// read.
//
// ge:summary Tests: the download box's lines, and when it is drawn
// ge:keywords test download download-box joining-screen classic-mode
// ge:skill ui testing
#include <optional>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/join/download_box.hpp"
#include "shooters_edge/menu/classic_art.hpp"
#include "ui/draw.hpp"

namespace client = shooters_edge::client;

namespace {

client::JoinShown coming() {
  client::JoinShown s;
  s.file = "maps/dm3.bsp";
  s.got = 40960;
  s.size = 122880;
  s.for_s = 2;
  return s;
}

}  // namespace

TEST(the_box_tells_the_file_the_time_left_the_bytes_and_the_rate) {
  const std::vector<std::string> lines = client::download_box_lines(coming(), 34);
  CHECK(lines ==
        std::vector<std::string>({"maps/dm3.bsp (33%)", "Time left: 4 sec",
                                  "(40 KB of 120 KB copied)", "Transfer rate: 20 KB/Sec"}));
  client::JoinShown s = coming();
  s.for_s = 0;  // no pace yet
  s.file = "textures/a_very_long_folder/of_a_very_long_name.wal";
  const std::vector<std::string> first = client::download_box_lines(s, 34);
  CHECK(first.size() == 3 && first[0].size() == 34);
  CHECK(first[0].starts_with("...") && first[0].ends_with("name.wal (33%)"));
}

TEST(the_box_is_drawn_for_a_file_coming_outside_classic_mode) {
  shooters_edge::menu::ClassicArt art;
  const auto drawn = [&](const std::optional<client::JoinShown>& shown, bool classic) {
    ge::ui::DrawList list;
    list.begin(1280, 800);
    client::draw_download_box(list, art, shown, classic, 1280, 800);
    return list.size();
  };
  CHECK(drawn(coming(), false) == 0);  // no glyphs read
  art.glyphs.width = art.glyphs.height = 128;
  art.glyphs.rgba.assign(size_t{128} * 128 * 4, 255);
  CHECK(drawn(coming(), false) > 40);
  CHECK(drawn(coming(), true) == 0 && drawn(std::nullopt, false) == 0);
}
