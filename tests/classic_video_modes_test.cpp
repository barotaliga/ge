// Tests: a classic game's video modes by number (classic/video_modes.hpp): a mode's size from the
// game's table or the custom one, the display's mode picked for the full screen, a window resized
// in place, and the list printed; the window held as it is while another game is loaded.
//
// ge:summary Tests: a classic game's video mode by number onto the window's settings
// ge:keywords test video-mode r_mode modelist vid_geometry vid_fullscreen custom-size
// ge:skill classic testing
#include <array>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/classic/video_modes.hpp"

namespace gc = ge::classic;
namespace con = ge::console;

namespace {

constexpr std::array<gc::ClassicMode, 3> kTable = {
    {{300, 200, ""}, {600, 400, ""}, {900, 500, "wide"}}};

}  // namespace

TEST(a_modes_size_is_its_row_or_the_custom_one) {
  int w = 0, h = 0;
  CHECK(gc::classic_mode_size(kTable, 1, 0, 0, w, h) && w == 600 && h == 400);
  CHECK(gc::classic_mode_size(kTable, -1, 1600, 1024, w, h) && w == 1600 && h == 1024);
  CHECK(!gc::classic_mode_size(kTable, 3, 0, 0, w, h));
  CHECK(!gc::classic_mode_size(kTable, -2, 0, 0, w, h));
  CHECK(!gc::classic_mode_size(kTable, -1, 0, 1024, w, h));
}

TEST(the_full_screen_takes_the_displays_mode_of_that_size_and_rate) {
  const std::string list = "desktop 640x480@60 800x600@60 640x480@75:32 bad";
  CHECK(gc::classic_modelist_pick(list, 640, 480, 0) == 2);
  CHECK(gc::classic_modelist_pick(list, 640, 480, 75) == 4);
  CHECK(gc::classic_modelist_pick(list, 640, 480, 85) == 2);  // no such rate: the size alone
  CHECK(gc::classic_modelist_pick(list, 1024, 768, 0) == 0);
  CHECK(gc::classic_geometry_with_size("800x600+20+30", 640, 480) == "640x480+20+30");
  CHECK(gc::classic_geometry_with_size("800x600", 320, 240) == "320x240");
}

TEST(the_modes_settings_resize_the_window_and_list_the_table) {
  con::Console c;
  con::Cvars& v = c.cvars();
  v.add({.name = "vid_fullscreen", .fallback = "0"});
  v.add({.name = "vid_modelist",
         .fallback = "desktop 600x400@60 900x500@60 900x500@75",
         .kind = con::CvarKind::text});
  v.add({.name = "vid_geometry", .fallback = "1024x768+10+10", .kind = con::CvarKind::text});
  std::vector<std::string> said;
  c.set_sink([&said](std::string_view line) { said.emplace_back(line); });
  gc::add_classic_mode_settings(c, {.table = kTable, .fallback_mode = 1});
  CHECK(v.find("r_mode")->value == "1");  // registering moves no window
  CHECK(v.find("vid_geometry")->value == "1024x768+10+10");
  c.execute("r_mode 0\n");
  CHECK(v.find("vid_geometry")->value == "300x200+10+10");
  c.execute("r_customwidth 700; r_customheight 500; r_mode -1\n");
  CHECK(v.find("vid_geometry")->value == "700x500+10+10");
  // In full screen the display's own mode of that size is chosen, at the rate asked for.
  c.execute("vid_fullscreen 1; r_displayrefresh 75; r_mode 2\n");
  CHECK(v.find("vid_fullscreen")->value == "4");
  c.execute("r_mode 1\n");
  CHECK(v.find("vid_fullscreen")->value == "2");
  said.clear();
  c.execute("modelist\n");
  CHECK(said.size() == 3 && said[0] == "Mode  0: 300x200" && said[2] == "Mode  2: 900x500 (wide)");
}

TEST(a_mode_the_list_does_not_name_is_asked_of_the_display) {
  con::Console c;
  con::Cvars& v = c.cvars();
  v.add({.name = "vid_fullscreen", .fallback = "0"});
  v.add({.name = "vid_modelist", .fallback = "desktop 300x200@60", .kind = con::CvarKind::text});
  v.add({.name = "vid_resolution", .fallback = "", .kind = con::CvarKind::text});
  gc::add_classic_mode_settings(c, {.table = kTable, .fallback_mode = 1});
  c.execute("vid_fullscreen 1; r_mode 2\n");
  CHECK(v.find("vid_resolution")->value == "900x500" && v.find("vid_fullscreen")->value == "1");
  c.execute("r_displayrefresh 75\n");
  CHECK(v.find("vid_resolution")->value == "900x500@75");
  c.execute("r_mode 0\n");  // the list names this one: no resolution stands over it
  CHECK(v.find("vid_resolution")->value.empty() && v.find("vid_fullscreen")->value == "2");
}

TEST(a_game_loaded_again_moves_no_window) {
  con::Console c;
  con::Cvars& v = c.cvars();
  v.add({.name = "vid_fullscreen", .fallback = "0"});
  v.add({.name = "vid_geometry", .fallback = "", .kind = con::CvarKind::text});
  const auto load = [&] {
    const con::CvarLayer layer(v, "game:test");
    gc::add_classic_mode_settings(c, {.table = kTable, .fallback_mode = 1});
  };
  load();
  c.execute("vid_geometry 1280x720\n");  // the player's own window
  v.drop_layer("game:test");             // another game, then this one again
  load();
  CHECK(v.find("vid_geometry")->value == "1280x720");
  c.execute("r_mode 0\n");  // the setting still sizes the window when it is set
  CHECK(v.find("vid_geometry")->value == "300x200");
}

TEST(the_start_configs_mode_moves_no_window) {
  con::Console c;
  con::Cvars& v = c.cvars();
  v.add({.name = "vid_fullscreen", .fallback = "0"});
  v.add({.name = "vid_geometry", .fallback = "", .kind = con::CvarKind::text});
  gc::add_classic_mode_settings(c, {.table = kTable, .fallback_mode = 1});
  c.execute("vid_geometry 1280x720\n");  // the window as it was saved
  {
    const gc::ClassicModeQuiet starting;  // the game's configs restate the mode it was saved with
    c.execute("r_mode 0\n");
  }
  CHECK(v.find("r_mode")->value == "0");
  CHECK(v.find("vid_geometry")->value == "1280x720");
  c.execute("r_mode 2\n");  // the player's own change after them sizes it
  CHECK(v.find("vid_geometry")->value == "900x500");
}

TEST(another_game_loaded_leaves_the_window_as_the_player_has_it) {
  con::Console c;
  con::Cvars& v = c.cvars();
  v.add({.name = "vid_fullscreen", .fallback = "0"});
  v.add({.name = "vid_modelist", .fallback = "desktop 300x200@60", .kind = con::CvarKind::text});
  v.add({.name = "vid_geometry", .fallback = "", .kind = con::CvarKind::text});
  v.add({.name = "vid_noborder", .fallback = "0"});
  c.execute("vid_fullscreen 1; vid_geometry 1280x720+5+5\n");
  {
    const gc::ClassicWindowHeld switching(c);
    gc::add_classic_mode_settings(c, {.table = kTable, .fallback_mode = 1});
    c.execute("r_mode 0; vid_fullscreen 0; vid_geometry 640x480; vid_noborder 1\n");
  }
  CHECK(v.find("r_mode")->value == "0");
  CHECK(v.find("vid_fullscreen")->value == "1");
  CHECK(v.find("vid_geometry")->value == "1280x720+5+5");
  CHECK(v.find("vid_noborder")->value == "0");
  c.execute("vid_fullscreen 0; r_mode 2\n");  // the player's own change, in the new game
  CHECK(v.find("vid_geometry")->value == "900x500+5+5");
}
