// Tests: Quake III Arena's loading picture (games/shooters_edge/games/q3/client/q3_loading.cpp):
// the level's bare name from what a load names, the picture stretched with its grain laid over
// twice over and clamped, the grain repeated across and down, the unknown map's picture where the
// level has none, nothing where neither is there, and the picture put together once a level.
//
// ge:summary Tests: Quake III Arena's loading picture: the level's picture, its grain, fallbacks
// ge:keywords test q3 loading levelshot detail-grain unknownmap q3_loading_compose
// ge:skill ui testing
// ge:test tests/shooters_edge_q3_loading_test.cpp
#include <cstddef>
#include <cstdint>

#include "check.hpp"
#include "shooters_edge/games/q3/client/q3_loading.hpp"

namespace {

namespace client = shooters_edge::client;
namespace ui = ge::ui;

// A picture `w` by `h` of one grey.
ui::Image grey(int w, int h, uint8_t level) {
  ui::Image img;
  img.width = w, img.height = h;
  img.rgba.assign(size_t(w) * size_t(h) * 4, level);
  return img;
}

uint8_t red_at(const ui::Image& img, int x, int y) {
  return img.rgba[(size_t(y) * size_t(img.width) + size_t(x)) * 4];
}

TEST(a_load_names_its_level_by_its_bare_name) {
  CHECK(client::q3_loading_map("maps/q3tourney2.bsp") == "q3tourney2");
  CHECK(client::q3_loading_map("q3ctf3") == "q3ctf3");
  CHECK(client::q3_loading_map("").empty());
}

TEST(the_grain_lays_twice_over_the_picture_and_full_stays_full) {
  const ui::Image shot = grey(4, 4, 100);
  const ui::Image half = grey(8, 8, 128);  // a middle grey leaves the picture almost as it is
  const ui::Image out = client::q3_loading_compose(shot, &half, 20, 10);
  CHECK(out.width == 20 && out.height == 10 && out.rgba.size() == size_t{20} * 10 * 4);
  CHECK(red_at(out, 7, 3) == 100 && out.rgba[3] == 255);
  const ui::Image light = grey(8, 8, 200);
  CHECK(red_at(client::q3_loading_compose(shot, &light, 20, 10), 0, 0) == 157);
  const ui::Image bright = grey(2, 2, 250);
  CHECK(red_at(client::q3_loading_compose(bright, &light, 6, 6), 5, 5) == 255);  // clamped
  CHECK(red_at(client::q3_loading_compose(shot, nullptr, 6, 6), 2, 2) == 100);   // no grain
  CHECK(client::q3_loading_compose(ui::Image{}, &light, 6, 6).empty());
}

TEST(the_grain_repeats_two_and_a_half_times_across_and_twice_down) {
  // A grain of a black column then a white one: two and a half repeats over 20 pixels make each
  // column four pixels wide (darkest about pixel 1, lightest about pixel 5), eight a repeat.
  ui::Image grain = grey(2, 2, 255);
  for (int y = 0; y < 2; ++y)
    for (size_t c = 0; c < 3; ++c) grain.rgba[size_t(y) * 8 + c] = 0;
  const ui::Image out = client::q3_loading_compose(grey(1, 1, 120), &grain, 20, 8);
  CHECK(red_at(out, 1, 0) + 100 < red_at(out, 5, 0));  // dark, then light
  CHECK(red_at(out, 1, 0) == red_at(out, 9, 0) && red_at(out, 5, 0) == red_at(out, 13, 0));
  CHECK(red_at(out, 5, 1) == red_at(out, 5, 5));
}

TEST(the_level_without_a_picture_shows_the_unknown_maps_and_none_at_all_draws_nothing) {
  client::Q3HudArt art;  // no files: only the pictures put in by hand
  art.pictures["menu/art/unknownmap"].image = grey(4, 4, 90);
  client::Q3Loading loading;
  ui::DrawList dl;
  dl.begin(1280, 960);
  CHECK(client::draw_q3_loading(dl, loading, art, "maps/q3dm7.bsp", 1280, 960));
  CHECK(loading.map == "q3dm7" && loading.picture.width == client::kQ3LoadingWidth);
  CHECK(dl.size() == 1 && dl.cmds()[0].box.rect.w == 1280 && dl.cmds()[0].box.rect.h == 960);
  CHECK(dl.cmds()[0].box.image == &loading.picture && red_at(loading.picture, 9, 9) == 90);
  // The level's own picture, once a level: the same level does not put it together again.
  art.pictures["levelshots/q3dm8"].image = grey(4, 4, 30);
  CHECK(client::draw_q3_loading(dl, loading, art, "q3dm8", 640, 480));
  CHECK(red_at(loading.picture, 9, 9) == 30);
  loading.picture.rgba[0] = 7;
  CHECK(client::draw_q3_loading(dl, loading, art, "q3dm8", 640, 480) &&
        loading.picture.rgba[0] == 7);
  client::Q3HudArt bare;
  client::Q3Loading none;
  CHECK(!client::draw_q3_loading(dl, none, bare, "q3dm8", 640, 480));
  CHECK(!client::draw_q3_loading(dl, none, bare, "", 640, 480));
}

TEST(the_lines_tell_another_machines_server_and_the_levels_rules) {
  client::Q3LoadingTold told;
  told.map = "q3dm7";
  told.server_info = "\\sv_hostname\\^1Far ^7Away\\g_gametype\\1\\timelimit\\15\\fraglimit\\20";
  told.system_info = "\\sv_pure\\1\\sv_cheats\\0";
  told.greeting = client::greeting_of(told.server_info, "Temple of Retribution", {}, "be nice");
  const auto lines = client::q3_loading_lines(told);
  CHECK(lines.size() == 7u);
  CHECK(lines[0].text == "Far Away" && lines[1].text == "Pure Server");
  CHECK(lines[2].text == "be nice" && lines[3].text == "Temple of Retribution");
  CHECK(lines[4].text == "Tournament" && lines[5].text == "timelimit 15");
  CHECK(lines[6].text == "fraglimit 20");
  CHECK(lines[1].y - lines[0].y == lines[2].y - lines[1].y);  // even rows
  CHECK(lines[3].y - lines[2].y > lines[2].y - lines[1].y);   // a gap after the server
  // The window's own server: only the level's lines; flags count captures, cheats are said.
  told.local = true;
  told.server_info = "\\g_gametype\\4\\fraglimit\\20\\capturelimit\\8";
  told.system_info = "\\sv_cheats\\1";
  told.greeting.level.clear();
  const auto own = client::q3_loading_lines(told);
  CHECK(own.size() == 3u && own[0].text == "CHEATS ARE ENABLED");
  CHECK(own[1].text == "Capture The Flag" && own[2].text == "capturelimit 8");
  told.server_info = "\\g_gametype\\7\\capturelimit\\8";  // Team Arena's types named too
  const auto harvest = client::q3_loading_lines(told);
  CHECK(harvest.size() == 3u && harvest[1].text == "Harvester");
}

}  // namespace
