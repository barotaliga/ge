// The window's settings for any game (engine/platform/window_cvars.hpp): the cvars write the
// settings, volume is held to 0..1. No window is opened.
//
// ge:summary Tests the window's settings: vid_fullscreen, vid_display, volume, vid_displays
// ge:keywords test window-cvars vid_fullscreen vid_display volume vid_displays vid_geometry
// ge:keywords vid_minimize
// ge:skill platform testing
#include "platform/window_cvars.hpp"

#include "check.hpp"
#include "console/console.hpp"

TEST(the_window_cvars_write_the_settings) {
  ge::console::Console con;
  ge::platform::WindowCvars w;
  ge::platform::add_window_cvars(con, w);
  CHECK(!w.fullscreen && w.display == 0 && w.volume == 0.7);
  con.execute("vid_fullscreen 1; vid_display 2; volume 3");
  CHECK(w.fullscreen == 1);
  CHECK(w.display == 2);
  CHECK(w.volume == 1);  // clamped
  CHECK(con.has_command("vid_displays"));
#if !defined(__APPLE__)
  CHECK(w.minimize_on_focus_loss);  // a full screen gives way to another window
#endif
  con.execute("vid_minimize 0");
  CHECK(!w.minimize_on_focus_loss);
  CHECK(w.effects == 1 && w.ambience == 1);  // the faders under volume, whole by default
  con.execute("s_effectsvolume 0.4; s_ambientvolume 2");
  CHECK(w.effects == 0.4 && w.ambience == 1);  // clamped
  CHECK((con.cvars().find("s_effectsvolume")->flags & ge::console::kArchive) != 0);
}

// What a player chose for the window and the sound is there after a restart.
TEST(the_players_choices_are_saved_and_read_back) {
  const char* const chosen[][2] = {{"vid_fullscreen", "2"},
                                   {"vid_display", "1"},
                                   {"vid_modelist", "desktop 640x480"},
                                   {"volume", "0.4"},
                                   {"s_hrtf", "2"}};
  ge::console::Console con, next;
  ge::platform::WindowCvars w, again;
  ge::platform::add_window_cvars(con, w);
  ge::platform::add_window_cvars(next, again);
  for (const auto& [name, value] : chosen) con.execute(std::string(name) + " \"" + value + "\"");
  next.execute(con.save_text());
  for (const auto& [name, value] : chosen) CHECK(next.cvars().find(name)->value == value);
  CHECK(again.volume == 0.4 && again.fullscreen == 2);
}

TEST(alt_enter_flips_full_screen) {
  ge::console::Console con;
  ge::platform::WindowCvars w;
  ge::platform::add_window_cvars(con, w);
  ge::platform::InputSnapshot in;
  in.pressed[static_cast<size_t>(ge::platform::Key::enter)] = true;
  CHECK(!ge::platform::alt_enter(in, con));  // ENTER alone
  in.held[226] = true;
  CHECK(ge::platform::alt_enter(in, con) && w.fullscreen);
  CHECK(ge::platform::alt_enter(in, con) && !w.fullscreen);
  con.execute("vid_fullscreen 3");  // the mode Alt+Enter comes back to is the last one used
  CHECK(ge::platform::alt_enter(in, con) && w.fullscreen == 0);
  CHECK(con.cvars().find("vid_fullscreen_last")->value == "3");
  CHECK(ge::platform::alt_enter(in, con) && w.fullscreen == 3);
}

TEST(vid_modelist_names_the_full_screen_modes) {
  ge::platform::FullMode m;
  std::string why;
  const std::string list = "desktop 1920x1080@144 1280x720 800x600:16@60 2x2 bad";
  CHECK(!ge::platform::full_mode_of(list, 1, m, &why) && why.empty());  // the desktop's own
  CHECK(ge::platform::full_mode_of(list, 2, m) && m.width == 1920 && m.height == 1080 &&
        m.hz == 144 && m.bpp == 0);
  CHECK(ge::platform::full_mode_of(list, 3, m) && m.width == 1280 && m.hz == 0);
  CHECK(ge::platform::full_mode_of(list, 4, m) && m.width == 800 && m.bpp == 16 && m.hz == 60);
  CHECK(!ge::platform::full_mode_of(list, 5, m, &why) && why == "Mode 2x2@0:0 doesn't look sane");
  CHECK(!ge::platform::full_mode_of(list, 6, m, &why) && why == "Mode 6 is malformed");
  CHECK(!ge::platform::full_mode_of(list, 7, m, &why) && why == "Mode 7 not found");
  ge::console::Console con;
  ge::platform::WindowCvars w;
  ge::platform::add_window_cvars(con, w);
  CHECK(w.modelist.rfind("desktop", 0) == 0);  // headless: the desktop alone
  CHECK(con.cvars().find("vid_hwgamma") != nullptr);
}

TEST(s_auto_focus_silences_a_window_minimised_or_out_of_focus) {
  ge::console::Console con;
  ge::platform::WindowCvars w;
  ge::platform::add_window_cvars(con, w);
  CHECK(ge::platform::heard_volume(w, false, true) == 0.7);  // 0: always heard
  con.execute("s_autofocus 1");
  CHECK(ge::platform::heard_volume(w, false, false) == 0.7);
  CHECK(ge::platform::heard_volume(w, true, true) == 0);
  con.execute("s_autofocus 2");
  CHECK(ge::platform::heard_volume(w, false, false) == 0);
  CHECK(ge::platform::heard_volume(w, true, false) == 0.7);
  con.execute("s_enable 0");  // no sound at all, in focus or not
  CHECK(ge::platform::heard_volume(w, true, false) == 0);
  con.execute("s_enable 2");  // another game's other mixer: ours plays
  CHECK(ge::platform::heard_volume(w, true, false) == 0.7);
}

TEST(the_window_style_follows_noborder_alwaysontop_and_noresize) {
  // vid_noborder drops the border and title bar; the defaults are a
  // window's usual: a border, among the others, resized by its edges.
  ge::console::Console con;
  ge::platform::WindowCvars w;
  ge::platform::add_window_cvars(con, w);
  ge::platform::WindowStyle s = ge::platform::window_style(w);
  CHECK(s.border && !s.on_top && s.resizable);
  con.execute("vid_noborder 1; vid_alwaysontop 1; vid_noresize 1");
  s = ge::platform::window_style(w);
  CHECK(!s.border && s.on_top && !s.resizable);
  con.execute("vid_noborder 0");
  CHECK(ge::platform::window_style(w).border);
}

TEST(vid_geometry_reads_a_size_a_place_or_both) {
  ge::platform::WindowPlace p;
  CHECK(ge::platform::window_place_of("640x480", p) && p.width == 640 && p.height == 480 &&
        !p.has_place);
  CHECK(ge::platform::window_place_of("800x600+10-20", p) && p.width == 800 && p.height == 600 &&
        p.has_place && p.x == 10 && p.y == -20);
  CHECK(ge::platform::window_place_of("+5+7", p) && p.width == 0 && p.has_place && p.x == 5 &&
        p.y == 7);
  for (const char* bad :
       {"", "640", "640x", "x480", "0x480", "640x480+5", "640x480+a+b", "640x480 ", "+5"})
    CHECK_MSG(!ge::platform::window_place_of(bad, p), bad);
  ge::console::Console con;
  ge::platform::WindowCvars w;
  ge::platform::add_window_cvars(con, w);
  con.execute("vid_geometry 1024x768+0+0");
  CHECK(w.geometry == "1024x768+0+0");
}

TEST(the_mouse_grab_and_the_sound_extras_are_settings_of_the_window) {
  ge::console::Console con;
  ge::platform::WindowCvars w;
  ge::platform::add_window_cvars(con, w);
  CHECK(ge::platform::grab_allowed(w, false));
  CHECK(w.acoustics && !w.swap_stereo && !ge::platform::two_ears_on(w));
  con.execute("m_grab 0; s_hrtf 1; s_swapstereo 1; s_acoustics 0");
  CHECK(!ge::platform::grab_allowed(w, false) && ge::platform::grab_allowed(w, true));
  CHECK(!ge::platform::two_ears_on(w));  // the device names no headphones
  CHECK(w.swap_stereo && !w.acoustics);
  con.execute("s_hrtf 2");
  CHECK(ge::platform::two_ears_on(w));
}
