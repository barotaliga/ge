// The window's cvar layers (games/shooters_edge/client/window/cvar_layers.hpp): every layer's
// settings registered as the window registers them, for each classic game, meet without a clash;
// each game's own rows are in its layer, and loading another game swaps them; the series config;
// zoom, view height, the lens and each game's gun place.
//
// ge:summary Tests the window's cvar layers: no clash in any game, Quake II's crosshair, swaps
// ge:keywords test cvar-layer game-cvars per-game-cvar clash one-name-one-meaning game-switch
// ge:keywords series-config one-config save-scope without_game_cvars add_map_cheats gl_showtris
// ge:skill console shooter testing

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include "audio/music_console.hpp"
#include "bsp/map.hpp"
#include "camera/cvars.hpp"
#include "capture/screenshot.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "console/view.hpp"
#include "hud/crosshair_code.hpp"
#include "net/net_cvars.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/client/demos/demo_playback.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/listen/coop_mode.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/window/controls.hpp"
#include "shooters_edge/client/window/cvar_layers.hpp"
#include "shooters_edge/client/window/game_start.hpp"
#include "shooters_edge/client/window/settings.hpp"
#include "shooters_edge/games/q2/net/q2_remote.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/menu_script.hpp"
#include "shooters_edge/menu/quality.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/net/remote_predict.hpp"
#include "shooters_edge/sound/ambience.hpp"
#include "shooters_edge/view/hand.hpp"
#include "temp_dir.hpp"

// Its window starts as Quake and changes game from there: the test goes with Quake's module.
// needs-module: shooters_edge/games/q1

namespace {

namespace cl = shooters_edge::client;

namespace pr = shooters_edge::profiles;

namespace con = ge::console;

// The window's settings, registered in client/window/main.cpp's order and layers (less the window's
// and the pacing's own, which link the platform: engine settings no game declares).
struct Window {
  con::Console console{false};
  cl::CoopMode coop;
  std::unique_ptr<shooters_edge::net::Remote> remote =
      std::make_unique<shooters_edge::net::Remote>();
  cl::ControlSettings controls;
  shooters_edge::look::Picture picture;
  shooters_edge::view::ViewSettings view;
  ge::camera::CameraCvars camera;
  cl::UserInfo user;
  cl::DemoPlayback playback;
  cl::Timedemo bench;
  shooters_edge::hud::Hud hud = shooters_edge::hud::make_hud();
  shooters_edge::menu::GameMenu menu;
  ge::capture::ScreenshotSettings shots;
  ge::audio::MusicConsole music;  // bgmvolume and cd, the window's before the game's
  cl::GameStart start;
  cl::GameCvarValues game;
  int crouch = 1;                     // the remote's cl_predict_crouch
  int noskins = 0;                    // the picture's stock_figures (Quake II's cl_noskins)
  bool items_still = false;           // the picture's items_still (Quake II's cl_nobob)
  int moves = 62;                     // the remote's q2_maxfps (Quake II's cl_maxfps)
  double frame_cap = 0;               // the pacing's frame cap (our cl_maxfps, Quake II's r_maxfps)
  cl::ChatExtras chat;                // the chat's extras (Quake II's cl_chat_sound)
  bool show_pause = true;             // window_cvars.cpp's scr_showpause (Quake II's scr_showpause)
  bool minimize = true;               // platform/window_cvars.cpp's vid_minimize
  bool sound_on = true;               // platform/window_cvars.cpp's s_enable
  int auto_focus = 0;                 // platform/window_cvars.cpp's s_autofocus
  bool acoustics = true;              // platform/window_cvars.cpp's s_acoustics
  ge::net::VoiceConfig voice_config;  // the engine's voice (net/net_cvars.hpp)
  ge::net::VoiceCvars voice;

  explicit Window(const pr::GameProfile& g) {
    cl::add_coop_cvars(console, coop);
    cl::add_cvars(console, controls);
    // The joined server's prediction settings (each game's negative spelling maps on cl_predict).
    shooters_edge::net::add_remote_predict_cvars(console, *remote);
    console.cvars().set_layer(cl::kLayerEngine);
    // ROOM ACOUSTICS as platform/window_cvars.cpp registers it first (main_setup.cpp): the
    // picture's switch of that name meets it as the same setting.
    console.cvars().bind({.name = "s_acoustics",
                          .fallback = "1",
                          .flags = con::kArchive,
                          .help = "Sounds echo by the room they are in.",
                          .kind = con::CvarKind::boolean},
                         &acoustics);
    console.cvars().set_layer(cl::kLayerClassic);
    shooters_edge::look::add_picture_cvars(console, picture);
    console.cvars().set_layer(cl::kLayerEngine);
    shooters_edge::view::add_view_cvars(console.cvars(), view);
    cl::add_view_camera_cvars(console.cvars(), camera);
    cl::add_user_info_cvars(console, user);
    cl::add_playback_commands(console, playback, bench);
    shooters_edge::hud::add_cvars(console, hud);
    console.cvars().set_layer(cl::kLayerShell);
    menu.add_cvars(console);
    // scr_showpause as window_cvars.cpp registers it (that file links the platform).
    console.cvars().bind({.name = "scr_showpause",
                          .fallback = "1",
                          .flags = con::kArchive,
                          .help = "Whether a paused campaign shows the pause picture.",
                          .kind = con::CvarKind::boolean,
                          .values = "0: no picture; 1: the picture while paused (the default)"},
                         &show_pause);
    console.cvars().set_layer(cl::kLayerEngine);
    ge::capture::add_screenshot_cvars(console.cvars(), shots);
    ge::audio::add_music_commands(console, music);
    // The window's minimising as platform/window_cvars.cpp registers it (that file links the
    // platform).
    console.cvars().bind(
        {.name = "vid_minimize",
         .fallback = "1",
         .flags = con::kArchive,
         .help = "Whether the full-screen game minimises when you switch to "
                 "another window, the screen going back to the desktop's own mode.",
         .kind = con::CvarKind::boolean,
         .values = "1: minimised (the default, but on a Mac); 0: it stays full "
                   "screen behind the other window (the default on a Mac)"},
        &minimize);
    voice.config = &voice_config;
    ge::net::add_voice_cvars(console.cvars(), voice);
    // The sound's switches as platform/window_cvars.cpp registers them.
    console.cvars().bind({.name = "s_enable",
                          .fallback = "1",
                          .flags = con::kArchive,
                          .help = "Whether the game makes any sound.",
                          .kind = con::CvarKind::boolean},
                         &sound_on);
    console.cvars().bind({.name = "s_autofocus",
                          .fallback = "0",
                          .flags = con::kArchive,
                          .help = "When the game is heard while you are in another window.",
                          .kind = con::CvarKind::integer,
                          .min = 0,
                          .max = 2},
                         &auto_focus);
    // The pacing's frame cap as platform/pacing.cpp registers it (that file links the platform).
    console.cvars().bind({.name = "cl_maxfps",
                          .fallback = "0",
                          .flags = con::kArchive,
                          .help = "The most frames a second, held on an even grid.",
                          .min = 0,
                          .max = 10000},
                         &frame_cap);
    cl::add_chat_extras(console, chat);
    cl::add_start_cvars(console, start, g);
    cl::add_game_cvars(console, game, g,
                       {.crosshair = &hud.crosshair,
                        .controls = &controls,
                        .crouch = &crouch,
                        .noskins = &noskins,
                        .items_still = &items_still,
                        .view = &view,
                        .moves = &moves,
                        .frame_cap = &frame_cap,
                        .light_intensity = &picture.light_intensity,
                        .light_lift = &picture.light_lift,
                        .no_glow = &picture.no_glow,
                        .q3fx = &picture.q3fx,
                        .chat = &chat});
  }
};

std::string clash_lines(const con::Console& c) {
  std::string out;
  for (const con::CvarClash& k : c.cvars().clashes()) out += con::clash_text(k) + "\n";
  return out;
}

}  // namespace

TEST(no_layer_meets_another_without_saying_how_in_any_game) {
  for (const pr::GameProfile& g : pr::kGameProfiles) {
    Window w(g);
    CHECK_MSG(w.console.cvars().clashes().empty(),
              std::string(g.id) + ": the window's cvar layers clash:\n" + clash_lines(w.console));
  }
}

// A setting a player chooses is saved (docs/console.md § Tiers): one registered without kArchive is
// lost at every restart, however it was set. So each unsaved setting is on this list, by its kind.
// A new name belongs here only when the player should have to set it again at every start.
constexpr std::string_view kUnsavedOnPurpose[] = {
    // Read-outs for whoever debugs the game or the line.
    "cg_errordecay",
    "cg_nopredict",
    "cg_showmiss",
    "cg_stats",
    "cl_nodelta",
    "cl_showmiss",
    "cl_shownet",
    "cl_showpackets",
    "cl_showsend",
    "cl_showtimedelta",
    "developer",
    "r_showimages",
    "r_speeds",
    "scr_debuggraph",
    "scr_timegraph",
    "showdrop",
    "showpackets",
    // This session's or this server's own.
    "activeaction",
    "cam_chase",
    "password",
    "spectator",
    "teamtask",
    "cl_freezedemo",
    "cl_reach",
    "cl_serverstatusresendtime",
    "com_errormessage",
    "host_framerate",
    "localid",
    "net_clientport",
    "net_ip6",
    "net_ipv6",
    "net_qport",
    "nextdemo",
    "qport",
    "r_displayrefresh",
    "r_viewfrom",
    // Set by the game's own scripts and menus as they run.
    "cg_timescalefadeend",
    "cg_timescalefadespeed",
    "ui_spselection",
    // Kept in a file of their own (video.cfg).
    "demo_video_codec",
    "demo_video_fps",
    "demo_video_hud",
    "demo_video_messages",
    "demo_video_size",
    "demo_video_text",
    // Read before the player's file is.
    "fs_autoexec",
    // The game's own way, which its original never saved either: Quake's shadows, flashes and tiled
    // bar, and the shape of the idle sway.
    "cl_sbar_fill",
    "gl_flashblend",
    "r_shadows",
    "v_ipitch_cycle",
    "v_ipitch_level",
    "v_iroll_cycle",
    "v_iroll_level",
    "v_iyaw_cycle",
    "v_iyaw_level",
};

TEST(every_setting_a_player_chooses_is_saved) {
  constexpr unsigned kNotThePlayers =
      con::kArchive | con::kCheat | con::kReadOnly | con::kServerInfo | con::kCreated;
  for (const pr::GameProfile& g : pr::kGameProfiles) {
    Window w(g);
    std::string lost;
    for (const con::Cvar* v : w.console.cvars().sorted())
      if ((v->flags & kNotThePlayers) == 0 &&
          std::find(std::begin(kUnsavedOnPurpose), std::end(kUnsavedOnPurpose), v->name) ==
              std::end(kUnsavedOnPurpose))
        lost += " " + v->name;
    CHECK_MSG(lost.empty(), std::string(g.id) + ": lost at a restart, so give each kArchive (or " +
                                "list it in kUnsavedOnPurpose):" + lost);
  }
}

TEST(q2_crosshair_is_its_own_and_the_first_games_comes_back) {
  Window w(pr::kGameProfiles[0]);
  con::Cvars& v = w.console.cvars();
  v.set("crosshair", "0", con::Source::local);  // Quake's: none
  CHECK(w.hud.crosshair.mark == 0 && !w.hud.crosshair.pictures);
  const pr::GameProfile* q2 = pr::find_game("q2");
  CHECK(q2 != nullptr);
  if (q2 == nullptr) return;
  cl::switch_game_cvars(w.console, w.game, *q2,
                        {.crosshair = &w.hud.crosshair,
                         .controls = &w.controls,
                         .crouch = &w.crouch,
                         .noskins = &w.noskins,
                         .view = &w.view});
  const con::Cvar* c = v.find("crosshair");
  CHECK(c != nullptr && c->layer == "game:q2" && c->max == 3);
  CHECK(w.hud.crosshair.pictures && w.hud.crosshair.mark == 1);  // its own default, picture 1
  v.set("crosshair", "3", con::Source::local);  // its third picture, never the engine's cross
  CHECK(w.hud.crosshair.mark == 3);
  v.set("vid_gamma", "0.8", con::Source::local);  // its spelling of gamma
  CHECK(w.picture.gamma == 0.8);
  CHECK(v.find("scr_centertime")->value == "2.5");
  CHECK(v.find("vid_minimize")->value == "0" && !w.minimize);  // stays full screen
  v.set("vid_flip_on_switch", "1", con::Source::local);        // its spelling of the same setting
  CHECK(w.minimize);
  cl::switch_game_cvars(w.console, w.game, pr::kGameProfiles[0], {.crosshair = &w.hud.crosshair});
  CHECK(v.find("crosshair")->layer != "game:q2" && v.find("crosshair")->value == "0");
  CHECK(w.hud.crosshair.mark == 0 && !w.hud.crosshair.pictures);
  CHECK(v.find("vid_gamma") == nullptr);
  CHECK(v.find("scr_centertime")->value == "2");
  CHECK(v.find("vid_flip_on_switch") == nullptr);
  CHECK(v.clashes().empty());
}

TEST(a_shared_crosshair_shows_its_own_colour_in_every_game) {
  ge::hud::CrosshairLook green;
  green.style = 2;
  green.rgb = {0, 255, 0};
  green.gap = 4;
  for (const pr::GameProfile& g : pr::kGameProfiles) {
    Window w(g);
    con::Cvars& v = w.console.cvars();
    const auto set = [&v](const char* name, const char* value) {
      if (v.find(name) != nullptr) v.set(name, value, con::Source::local);
    };
    for (const char* name : {"ch_red", "ch_green", "cg_drawcrosshair", "crosshair"}) set(name, "0");
    for (const char* name : {"ch_health", "cg_crosshairhealth"}) set(name, "1");
    std::string why;
    CHECK_MSG(ge::hud::wear_crosshair(v, w.hud.crosshair, green, &why), why);
    ge::hud::CrosshairLook worn;
    CHECK_MSG(ge::hud::crosshair_look(w.hud.crosshair, {}, &worn, &why) && worn == green,
              std::string(g.id));
    for (const char* name : {"cg_drawcrosshair", "crosshair"})
      CHECK_MSG(v.find(name) == nullptr || v.find(name)->number != 0, std::string(g.id));
    for (const char* name : {"ch_health", "cg_crosshairhealth"})
      CHECK_MSG(v.find(name) == nullptr || v.find(name)->number == 0, std::string(g.id));
  }
}

TEST(each_games_fov_and_move_speeds) {
  Window w(pr::kGameProfiles[0]);
  con::Cvars& v = w.console.cvars();
  v.set("fov", "110", con::Source::local);  // Quake's spelling of the lens
  CHECK(v.find("fov")->value == "110");
  CHECK(v.find("cl_forwardspeed")->value == "400");
  CHECK(v.find("rate")->value == "2500" && (v.find("rate")->flags & con::kUserInfo) != 0);
  CHECK(v.find("password")->value.empty());
  v.set("w_switch", "8", con::Source::local);  // Quake's servers' switch rule
  CHECK(v.find("w_switch")->value == "8" && (v.find("w_switch")->flags & con::kUserInfo) != 0);
  w.console.execute("cvar_reset w_switch; alias go \"echo go\"");
  CHECK(v.find("w_switch")->value.empty());  // its spelling of `reset`
  v.set("w_switch", "8", con::Source::local);
  w.console.clear_output();
  w.console.execute("viewalias go");
  CHECK(!w.console.output().empty() && w.console.output().back() == "go : echo go");
  const pr::GameProfile* q2 = pr::find_game("q2");
  CHECK(q2 != nullptr);
  if (q2 == nullptr) return;
  cl::switch_game_cvars(w.console, w.game, *q2,
                        {.crosshair = &w.hud.crosshair,
                         .controls = &w.controls,
                         .crouch = &w.crouch,
                         .noskins = &w.noskins,
                         .items_still = &w.items_still,
                         .view = &w.view,
                         .menu = &w.menu});
  for (const char* name : {"cl_forwardspeed", "cl_backspeed", "cl_sidespeed", "cl_upspeed"})
    CHECK_MSG(v.find(name)->value == "200", name);  // Quake II's walk
  CHECK(v.find("rate")->value == "15000");          // its servers may send more
  CHECK(v.find("w_switch") == nullptr);             // Quake II's servers have no such rule
  CHECK(!w.console.has_command("viewalias"));       // Quake's spelling of `alias <name>`
  v.set("hand", "1", con::Source::local);           // Quake II's user info
  CHECK(v.find("hand")->value == "1" && (v.find("hand")->flags & con::kUserInfo) != 0);
  CHECK(w.view.hand == 1);
  v.set("cl_gun", "3", con::Source::local);  // its own: 3 always on the left, not r_viewmodel
  CHECK(w.view.gun == 3 && w.view.draw);
  v.set("ch_x", "8", con::Source::local);  // its crosshair's place is our crosshair_x
  CHECK(v.find("crosshair_x")->value == "8" && w.hud.crosshair.offset[0] == 8);
  v.set("ch_green", "0.25", con::Source::local);
  v.set("ch_health", "1", con::Source::local);
  CHECK(w.hud.crosshair.shade[1] == 0.25 && w.hud.crosshair.by_health);
  CHECK(v.find("gender")->value == "male" && v.find("gender_auto")->value == "1");
  CHECK(cl::auto_gender("Female/athena") == "female" && cl::auto_gender("cyborg/oni911") == "male");
  CHECK(cl::auto_gender("crakhor/x") == "none" && cl::auto_gender("crackhor") == "female");
  CHECK(w.controls.mouse.rule == ge::shooter::AccelRule::per_frame);  // its own m_accel
  v.set("cl_nolerp", "1", con::Source::local);  // our r_lerpmove the other way round
  CHECK(v.find("cl_lerp")->value == "0" && !w.picture.lerp_move);
  v.set("cl_nolerp", "0", con::Source::local);
  CHECK(v.find("r_lerpmove")->value == "1" && v.find("demo_lerp")->value == "1");
  CHECK(v.find("vid_ref") != nullptr && v.synonym("vid_ref") == nullptr);  // the classic look's own
  CHECK(v.synonym("cl_nopred") == nullptr);  // Quake's spelling only while Quake is loaded
  v.set("cl_predict_crouch", "2", con::Source::local);  // the eye's height on every server
  CHECK(w.crouch == 2);
  v.set("cl_noskins", "2", con::Source::local);  // its own, beside the shared noskins
  CHECK(w.noskins == 2 && v.find("noskins")->value == "0");
  v.set("cl_nobob", "1", con::Source::local);  // its floating items lie still
  CHECK(w.items_still && v.find("fs_autoexec")->value == "1");
  v.set("ui_scale", "2", con::Source::local);  // its menus' size; its browser's sort
  v.set("ui_sortservers", "-4", con::Source::local);
  CHECK(w.menu.menu_scale() == 2 && w.menu.servers().own().column == -4);
  v.set("fov", "100", con::Source::local);
  CHECK(v.find("fov")->value == "100");
  v.set("cl_sidespeed", "300", con::Source::local);  // the player's own stays across the switch
  cl::switch_game_cvars(w.console, w.game, pr::kGameProfiles[0],
                        {.crosshair = &w.hud.crosshair,
                         .controls = &w.controls,
                         .crouch = &w.crouch,
                         .noskins = &w.noskins,
                         .items_still = &w.items_still,
                         .view = &w.view,
                         .menu = &w.menu});
  CHECK(v.find("cl_forwardspeed")->value == "400");
  CHECK(v.find("rate")->value == "2500");  // Quake's default again
  CHECK(w.controls.mouse.rule == ge::shooter::AccelRule::per_ms && v.find("hand") == nullptr);
  v.set("cl_nopred", "1", con::Source::local);  // Quake's spelling: its 1 is our cl_predict 0
  CHECK(v.find("cl_predict")->value == "0");
  CHECK(v.synonym("cl_nolerp") != nullptr);                  // Quake's own spelling of the same
  CHECK(v.find("cl_predict_crouch") == nullptr);             // and never ducks
  CHECK(v.find("cl_noskins") == nullptr && w.noskins == 0);  // its figures its own
  CHECK(v.find("cl_nobob") == nullptr && !w.items_still);    // nothing floats in Quake
  CHECK(w.menu.menu_scale() == 0 && v.find("ui_scale") == nullptr);  // its menus fill the window
  CHECK(w.menu.servers().own().column == 99);
  CHECK(v.find("fs_autoexec") == nullptr);
  CHECK(w.view.hand == 0 && w.view.gun == 1);  // its weapon always drawn
  CHECK(v.find("cl_gun") == nullptr && v.find("ch_red") == nullptr);
  CHECK(w.hud.crosshair.shade[1] == 1 && !w.hud.crosshair.by_health);  // Quake II's set aside
  CHECK(v.find("cl_sidespeed")->value == "300");
  CHECK(v.find("w_switch") != nullptr);  // Quake's again (its value from its config)
  CHECK(v.clashes().empty());
}

// The map's debugging views (cvar_layers.hpp's add_map_cheats): cheats on the picture's q3fx,
// Quake II's `gl_showtris` its spelling of `r_showtris`.
TEST(the_maps_debug_views_are_cheats_on_the_picture_and_quake_two_spells_showtris_its_way) {
  Window w(pr::kGameProfiles[0]);
  con::Cvars& v = w.console.cvars();
  v.set("r_nocull", "1", con::Source::local);
  CHECK(!w.picture.q3fx.no_cull);  // no cheats: refused
  v.set("sv_cheats", "1", con::Source::code);
  v.set("r_nocull", "1", con::Source::local);
  v.set("r_drawworld", "0", con::Source::local);
  CHECK(w.picture.q3fx.no_cull && !w.picture.q3fx.draw_world);
  const pr::GameProfile* q2 = pr::find_game("q2");
  CHECK(q2 != nullptr);
  if (q2 == nullptr) return;
  cl::switch_game_cvars(w.console, w.game, *q2,
                        {.crosshair = &w.hud.crosshair, .q3fx = &w.picture.q3fx});
  v.set("gl_showtris", "1", con::Source::local);
  CHECK(w.picture.q3fx.show_tris);
  CHECK(v.find("r_showtris") != nullptr && v.find("r_showtris")->value == "1");
  CHECK(v.find("r_novis") != nullptr);
  CHECK_MSG(v.clashes().empty(), clash_lines(w.console));
}

TEST(loading_another_game_takes_the_old_games_own_away_and_back) {
  const pr::GameProfile& first = pr::kGameProfiles[0];
  for (const pr::GameProfile& next : pr::kGameProfiles) {
    if (next.id == first.id) continue;
    Window w(first);
    con::Cvars& v = w.console.cvars();
    const auto in_layer = [&v](const std::string& layer) {
      std::vector<std::string> out;
      for (const con::Cvar* c : v.sorted())
        if (c->layer == layer) out.push_back(c->name);
      for (const con::Synonym& s : v.synonyms())
        if (s.layer == layer) out.push_back(s.name);
      return out;
    };
    const std::vector<std::string> own_first = in_layer(cl::game_layer(first.id));
    cl::switch_game_cvars(w.console, w.game, next,
                          {.crosshair = &w.hud.crosshair, .q3fx = &w.picture.q3fx});
    CHECK(in_layer(cl::game_layer(first.id)).empty());
    const std::vector<std::string> own_next = in_layer(cl::game_layer(next.id));
    cl::switch_game_cvars(w.console, w.game, first,
                          {.crosshair = &w.hud.crosshair, .q3fx = &w.picture.q3fx});
    CHECK(in_layer(cl::game_layer(next.id)).empty());
    CHECK(in_layer(cl::game_layer(first.id)) == own_first);
    for (const std::string& name : own_next)
      CHECK_MSG(v.find(name) == nullptr || v.find(name)->layer != cl::game_layer(next.id),
                name + " stayed Quake II's after Quake came back");
    CHECK_MSG(v.clashes().empty(), clash_lines(w.console));
  }
}

#if SE_BUILT_Q3 && SE_CLASSIC_ENHANCE
TEST(classic_mode_holds_a_games_own_meaning_of_a_held_setting) {
  const pr::GameProfile& first = pr::kGameProfiles[0];
  const pr::GameProfile& q3 = *pr::find_game("q3");
  Window w(first);
  const auto load = [&w](const pr::GameProfile& g) {
    cl::switch_game_cvars(w.console, w.game, g,
                          {.crosshair = &w.hud.crosshair, .q3fx = &w.picture.q3fx});
  };
  shooters_edge::menu::add_quality(w.console);  // the switch's hold
  w.console.execute("vid_classic 1");
  load(q3);
  CHECK(w.picture.q3fx.flame_pace == 1);  // its livelier flames are the modern look's
  w.console.execute("vid_classic 0");
  CHECK(w.picture.q3fx.flame_pace == 2.5f);
  // Back in Quake its own is free too, though classic mode went off while it was set aside.
  load(first);
  CHECK(w.picture.q3fx.flame_pace == 1);  // and no other game is left its flames
  w.console.execute("r_fire_speed 0.5");
  CHECK(w.picture.fire_pace == 0.5);
}
#endif

// ONE CONFIG FOR THE SERIES (client/window/settings.hpp): the series' file holds our names with the
// values they have outside the loaded game; the game's own file only its own meanings.
TEST(the_series_config_keeps_our_names_and_the_game_file_its_own_meanings) {
  Window w(pr::kGameProfiles[0]);
  con::Cvars& v = w.console.cvars();
  const pr::GameProfile* q2 = pr::find_game("q2");
  CHECK(q2 != nullptr);
  if (q2 == nullptr) return;
  v.set("crosshair", "0", con::Source::local);  // Quake's: none
  cl::switch_game_cvars(w.console, w.game, *q2,
                        {.crosshair = &w.hud.crosshair,
                         .controls = &w.controls,
                         .crouch = &w.crouch,
                         .noskins = &w.noskins,
                         .view = &w.view});
  v.set("crosshair", "3", con::Source::local);    // Quake II's third picture
  v.set("vid_gamma", "0.8", con::Source::local);  // its spelling of our gamma
  const auto outside = [](std::string_view l) { return !cl::is_game_layer(l); };
  const std::string series = w.console.save_text({.binds = true, .layers = outside});
  const std::string own = w.console.save_text({.binds = false, .layers = cl::is_game_layer});
  CHECK_MSG(series.find("\ncrosshair \"0\"") != std::string::npos, series);
  CHECK_MSG(series.find("\ngamma \"0.8\"") != std::string::npos, series);
  CHECK(series.find("vid_gamma") == std::string::npos);
  // Not set by the player: left out (a save writes only changed settings), so neither Quake's
  // default nor Quake II's 2.5 is written.
  CHECK_MSG(series.find("scr_centertime") == std::string::npos, series);
  CHECK_MSG(own.find("\ncrosshair \"3\"") != std::string::npos, own);
  CHECK(own.find("gamma") == std::string::npos && own.find("\nbind ") == std::string::npos);
  CHECK(own.find("scr_centertime") == std::string::npos);

  // Read back with Quake II loaded: the series' 0 is Quake's, Quake II keeps 3.
  Window again(pr::kGameProfiles[0]);
  cl::switch_game_cvars(again.console, again.game, *q2, {.crosshair = &again.hud.crosshair});
  again.console.cvars().set("crosshair", "2", con::Source::local);  // from the install's config
  cl::without_game_cvars(again.console, again.game, *q2, {.crosshair = &again.hud.crosshair}, [&] {
    again.console.append(series);
    again.console.run();
  });
  CHECK(again.console.cvars().find("crosshair")->value == "2");  // Quake II's, kept
  again.console.append(own);
  again.console.run();
  CHECK(again.hud.crosshair.mark == 3 && again.hud.crosshair.pictures);
  CHECK(again.picture.gamma == 0.8);
  cl::switch_game_cvars(again.console, again.game, pr::kGameProfiles[0],
                        {.crosshair = &again.hud.crosshair});
  CHECK(again.console.cvars().find("crosshair")->value == "0");
  CHECK(again.hud.crosshair.mark == 0 && !again.hud.crosshair.pictures);
}

// A GAME'S OWN VALUE (console/cvar.hpp § SCOPES): in a config, a game's spelling stands over our
// name for that game alone, saved in the game's file; the other games keep the common value.
TEST(a_games_spelling_in_a_config_is_its_own_value_over_the_common_one) {
  Window w(pr::kGameProfiles[0]);
  const pr::GameProfile* q2 = pr::find_game("q2");
  CHECK(q2 != nullptr);
  if (q2 == nullptr) return;
  const std::string scope = cl::game_scope(*q2);
  CHECK(!scope.empty() && scope != cl::game_scope(pr::kGameProfiles[0]));
  cl::switch_game_cvars(w.console, w.game, *q2,
                        {.crosshair = &w.hud.crosshair,
                         .controls = &w.controls,
                         .crouch = &w.crouch,
                         .noskins = &w.noskins,
                         .view = &w.view});
  CHECK(w.console.cvars().scope() == scope);
  w.console.append("vid_gamma 0.8\ngamma 1.1\n", con::Source::local, {"config.cfg", 1});
  w.console.run();
  CHECK(w.picture.gamma == 0.8);
  const auto mine = [&scope](std::string_view s) { return s == scope; };
  const std::string own =
      w.console.save_text({.binds = false, .layers = cl::is_game_layer, .scopes = mine});
  CHECK_MSG(own.find("set " + scope + ":gamma \"0.8\"") != std::string::npos, own);
  const auto outside = [](std::string_view l) { return !cl::is_game_layer(l); };
  const auto others = [&scope](std::string_view s) { return s != scope; };
  const std::string series =
      w.console.save_text({.binds = true, .layers = outside, .scopes = others});
  CHECK_MSG(series.find("\ngamma \"1.1\"") != std::string::npos, series);
  CHECK(series.find(":gamma") == std::string::npos);
  cl::switch_game_cvars(w.console, w.game, pr::kGameProfiles[0], {.crosshair = &w.hud.crosshair});
  CHECK(w.picture.gamma == 1.1);
  w.console.execute("gamma 1.3");  // typed: the common value, Quake II's own kept
  cl::switch_game_cvars(w.console, w.game, *q2,
                        {.crosshair = &w.hud.crosshair,
                         .controls = &w.controls,
                         .crouch = &w.crouch,
                         .noskins = &w.noskins,
                         .view = &w.view});
  CHECK(w.picture.gamma == 0.8);
}

// `scope <game> { ... }` in a config (console/scope.hpp): every game by its id or its folder, and
// Quake by `qw` too; a game not loaded keeps its value until it is.
TEST(a_config_s_scopes_know_every_game_by_its_names) {
  Window w(pr::kGameProfiles[0]);
  const pr::GameProfile* q2 = pr::find_game("q2");
  CHECK(q2 != nullptr);
  if (q2 == nullptr) return;
  const con::Cvars& v = w.console.cvars();
  CHECK(v.in_scope("qw") && v.in_scope("q1") && v.in_scope("id1") && !v.in_scope("q2"));
  CHECK(v.scope_named("q2") == "baseq2" && v.scope_named("baseq3") == "baseq3");
  CHECK(v.scope_named("q3") == "baseq3" && v.scope_named("doom") == "doom");
  CHECK(v.scope_named("wolf3d").empty());  // no game of ours yet
  w.console.append(
      "gamma 1.1\nscope qw {\n  gamma 0.9\n  alias mine qw\n}\n"
      "scope q2\ngamma 0.8\nalias mine q2\n",
      con::Source::local, {"autoexec.cfg", 1});
  w.console.run();
  CHECK_MSG(w.picture.gamma == 0.9, v.find("gamma")->value);
  const auto mine = w.console.aliases().find("mine");
  CHECK(mine != w.console.aliases().end() && mine->second.body == "qw");
  cl::switch_game_cvars(w.console, w.game, *q2,
                        {.crosshair = &w.hud.crosshair,
                         .controls = &w.controls,
                         .crouch = &w.crouch,
                         .noskins = &w.noskins,
                         .view = &w.view});
  CHECK(v.in_scope("q2") && v.in_scope("baseq2") && !v.in_scope("qw"));
  CHECK(v.scope_named("qw") == "id1");
  CHECK_MSG(w.picture.gamma == 0.8, v.find("gamma")->value);
  CHECK(v.find("gamma")->common == "1.1");
}

TEST(zoom_narrows_the_view_and_slows_the_mouse_while_held) {
  Window w(pr::kGameProfiles[0]);
  con::Cvars& v = w.console.cvars();
  v.set("sensitivity", "4", con::Source::local);
  v.set("fov", "100", con::Source::local);  // Quake's spelling of fov
  w.console.execute("+zoom");
  CHECK(v.find("fov")->value == "35");
  CHECK_MSG(v.find("sensitivity")->value == "1.4", v.find("sensitivity")->value);  // 4 * 35 / 100
  w.console.execute("+zoom");  // a second key down changes nothing
  CHECK(v.find("sensitivity")->value == "1.4");
  w.console.execute("-zoom");
  CHECK(v.find("fov")->value == "100" && v.find("sensitivity")->value == "4");
  w.console.execute("-zoom");  // nothing held: nothing to put back
  CHECK(v.find("fov")->value == "100");
  v.set("fov", "0", con::Source::local);  // the rig's own 90
  w.console.execute("+zoom");
  CHECK(std::atof(v.find("sensitivity")->value.c_str()) == 4 * 35.0 / 90);
  w.console.execute("-zoom");
  CHECK(v.find("fov")->value == "0" && v.find("sensitivity")->value == "4");
}

TEST(view_height_lifts_the_eye_and_stops_the_bob) {
  Window w(pr::kGameProfiles[0]);
  con::Cvars& v = w.console.cvars();
  v.set("v_bob", "0.02", con::Source::local);  // the classic bob, off to begin with
  cl::ViewState st;
  cl::apply_view_cvars(w.camera, st);
  CHECK(st.row.eye_lift_m == 0 && st.row.bob > 0);  // 0: the game's own eye and bob
  v.set("v_viewheight", "-6", con::Source::local);
  CHECK(w.camera.viewlift == -6);
  cl::apply_view_cvars(w.camera, st);
  CHECK(std::fabs(st.row.eye_lift_m - -6 * w.camera.unit_m) < 1e-12);
  CHECK(st.row.bob_eye == 0 && st.row.bob > 0);    // the eye's bob given up, the weapon's kept
  v.set("v_viewheight", "9", con::Source::local);  // past the range: held at 4
  CHECK(w.camera.viewlift == 4);
  // v_bob_head: the weapon's bob carried by the eye too (Quake's, gone in Quake II).
  CHECK(v.find("v_bob_head")->layer == "classic");
  v.set("v_bob_head", "1", con::Source::local);
  cl::apply_view_cvars(w.camera, st);
  CHECK(st.row.bob_eye == 1);  // the weapon's bob alone, over v_viewheight
  v.set("v_viewheight", "0", con::Source::local);
  cl::apply_view_cvars(w.camera, st);
  CHECK(st.row.bob_eye == 2);
}

TEST(autosens_slows_the_mouse_by_the_lens) {
  Window w(pr::kGameProfiles[0]);
  con::Cvars& v = w.console.cvars();
  w.controls.lens_fov = &w.camera.fov;
  CHECK(ge::shooter::auto_sens(w.controls).x == 1);  // off by default
  v.set("m_autosens", "1", con::Source::local);      // tuned at 90
  v.set("fov", "45", con::Source::local);
  const ge::shooter::AutoSens half = ge::shooter::auto_sens(w.controls);
  CHECK(half.x == 0.5);
  CHECK(std::fabs(half.y - 34.52 / 73.74) < 1e-3);  // the 4:3 heights: 2 atan(0.75 tan(fov / 2))
  v.set("m_autosens", "120", con::Source::local);   // tuned at 120
  v.set("fov", "0", con::Source::local);            // the rig's own 90
  CHECK(ge::shooter::auto_sens(w.controls).x == 0.75);
  // With it on, +zoom narrows the lens and leaves the sensitivity to it.
  v.set("sensitivity", "4", con::Source::local);
  w.console.execute("+zoom");
  CHECK(v.find("fov")->value == "35" && v.find("sensitivity")->value == "4");
  w.console.execute("-zoom");
  CHECK(v.find("fov")->value == "0");
}

// What a movement script turns the view by (client/window/main_controls.cpp): the settings' own
// degrees a count, against the turn the view takes.
TEST(a_mouse_counts_degrees_are_the_turn_it_makes) {
  Window w(pr::kGameProfiles[0]);
  con::Cvars& v = w.console.cvars();
  w.controls.lens_fov = &w.camera.fov;
  for (const char* line :
       {"m_accel 0", "sensitivity 4", "m_pitch 0.03", "m_autosens 1", "fov 45", "m_invert 1"})
    w.console.execute(line);
  const ge::shooter::MouseDegrees d = ge::shooter::mouse_degrees(w.controls);
  ge::input::InputState in;
  in.mouse.dx = 10;
  in.mouse.dy = 5;
  ge::shooter::Vec3f view{0, 90, 0};  // away from where the yaw wraps
  ge::shooter::turn_view(in, {}, w.controls, 0.01, view);
  CHECK(d.right > 0 && std::fabs(view.y - 90 + 10 * d.right) < 1e-4);  // right is a smaller yaw
  CHECK(d.down < 0 && std::fabs(view.x - 5 * d.down) < 1e-5);          // inverted
  v.set("freelook", "0", con::Source::local);
  v.set("lookstrafe", "1", con::Source::local);
  const ge::shooter::MouseDegrees none = ge::shooter::mouse_degrees(w.controls);
  CHECK(none.right == 0 && none.down == 0);  // the mouse moves him
}

TEST(each_games_gun_place_and_lens_are_its_spellings_of_ours) {
  Window w(pr::kGameProfiles[0]);
  con::Cvars& v = w.console.cvars();
  CHECK(w.view.unit_m == ge::bsp::kUnitM);
  // Quake's "right down forward" over our three, its second word ours turned over.
  CHECK(v.set("r_viewmodeloffset", "4 2", con::Source::local) == con::SetResult::changed);
  CHECK(w.view.gun_units[0] == 4 && w.view.gun_units[1] == -2 && w.view.gun_units[2] == 0);
  const con::Synonym* offset = v.synonym("r_viewmodeloffset");
  CHECK(offset != nullptr && v.synonym_value(*offset) == "4 2 0");
  v.set("r_viewmodel_size", "0.5", con::Source::local);
  const ge::viewmodel::PlaceRow row = shooters_edge::view::eye_row(w.view);
  CHECK(std::fabs(row.offset_m[0] - 4 * ge::bsp::kUnitM) < 1e-12);
  CHECK(std::fabs(row.offset_m[1] + 2 * ge::bsp::kUnitM) < 1e-12 && row.offset_m[2] == 0);
  CHECK(row.depth == 0.75 && row.fov_y > 0);  // a lens of its own
  CHECK(v.synonym("cl_gun_x") == nullptr && v.synonym("cl_gunfov") == nullptr);  // Quake II's
  // Quake II: its axes (x right, y forward, z up) and its lens.
  Window q(*pr::find_game("q2"));
  con::Cvars& u = q.console.cvars();
  CHECK(u.synonym("r_viewmodeloffset") == nullptr);  // Quake's
  u.set("cl_gun_y", "3", con::Source::local);
  u.set("cl_gun_z", "-1", con::Source::local);
  CHECK(q.view.gun_units[0] == 0 && q.view.gun_units[1] == -1 && q.view.gun_units[2] == 3);
  CHECK(u.find("cl_gunfov") == u.find("r_viewmodel_fov") && q.view.fov_deg == 95);
  CHECK(std::fabs(shooters_edge::view::eye_row(q.view).fov_y -
                  ge::camera::fov_y_of(95 * ge::core::kPi / 180, 4.0 / 3.0)) < 1e-12);
  u.set("cl_gunfov", "60", con::Source::local);  // one setting under two names
  CHECK(q.view.fov_deg == 60 && u.find("r_viewmodel_fov")->value == "60");
  // r_viewmodel_alpha: how solid the weapon is drawn, every game's.
  CHECK(q.view.alpha == 1);
  u.set("r_viewmodel_alpha", "0.4", con::Source::local);
  CHECK(q.view.alpha == 0.4);
}

TEST(the_weapons_place_and_lens_are_kept_across_a_game_change) {
  Window w(pr::kGameProfiles[0]);
  con::Cvars& v = w.console.cvars();
  v.set("r_viewmodel_x", "2", con::Source::local);
  const pr::GameProfile* q2 = pr::find_game("q2");
  CHECK(q2 != nullptr);
  if (q2 == nullptr) return;
  cl::switch_game_cvars(w.console, w.game, *q2, {.view = &w.view});
  CHECK(w.view.gun_units[0] == 2 && w.view.fov_deg == 95);
  cl::switch_game_cvars(w.console, w.game, pr::kGameProfiles[0], {.view = &w.view});
  CHECK(w.view.gun_units[0] == 2 && w.view.fov_deg == 95);
  CHECK(v.clashes().empty());
}

// The defaults every game starts with: a wide view, the weapon through a narrower lens, and
// neither the view nor the weapon moving on its own.
TEST(every_game_starts_with_the_same_wide_and_still_view) {
  for (const pr::GameProfile& game : pr::kGameProfiles) {
    Window w(game);
    con::Cvars& v = w.console.cvars();
    for (const auto& [name, value] :
         {std::pair{"fov", "110"}, std::pair{"r_viewmodel_fov", "95"},
          std::pair{"v_rollangle", "0"}, std::pair{"r_viewmodel_sway", "0"},
          std::pair{"v_breath", "0"}, std::pair{"v_bob", "0"}}) {
      const con::Cvar* c = v.find(name);
      CHECK_MSG(c != nullptr && c->value == value && c->is_default(),
                std::string(game.id) + ": " + name + " is " + (c ? c->value : "missing"));
    }
    // The lean Quake III Arena and Wolfenstein have of their own is off as v_rollangle is.
    const std::string_view id = game.id;
    if (id != "q3" && id != "rtcw") continue;
    const con::Cvar* lean = v.find("cg_runroll");
    CHECK(lean != nullptr && lean->number == 0 && lean->is_default());
    // So is their own bob, as v_bob is.
    for (const char* name : {"cg_bobup", "cg_bobpitch", "cg_bobroll"}) {
      const con::Cvar* bob = v.find(name);
      CHECK_MSG(bob != nullptr && bob->number == 0 && bob->is_default(), name);
    }
  }
}
