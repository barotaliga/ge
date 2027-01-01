// The window's cvar layers as each game spells them: Quake II's frame caps, light, chat, session
// settings, log file, sidestep, screenshots and menu words; the names every game shares reaching
// one setting; the camera, the 2D switch, sound spellings, competitive settings and colours.
//
// ge:summary Tests: each classic game's spellings of our settings through the cvar layers
// ge:keywords test cvar-layer spelling synonym q2 cl_maxfps intensity chat logfile screenshots
// ge:keywords competitive color
// ge:skill console shooter testing

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include "audio/music_console.hpp"
#include "bsp/map.hpp"
#include "camera/cvars.hpp"
#include "capture/screenshot.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "console/view.hpp"
#include "net/net_cvars.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/classic/rulesets.hpp"
#include "shooters_edge/client/demos/demo_playback.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/listen/coop_mode.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/window/controls.hpp"
#include "shooters_edge/client/window/cvar_layers.hpp"
#include "shooters_edge/client/window/game_start.hpp"
#include "shooters_edge/client/window/settings.hpp"
#include "shooters_edge/client/window/window_log.hpp"
#include "shooters_edge/games/q2/net/q2_remote.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/menu_script.hpp"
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
  int grab = 1;                       // platform/window_cvars.cpp's m_grab
  ge::net::VoiceConfig voice_config;  // the engine's voice (net/net_cvars.hpp)
  ge::net::VoiceCvars voice;

  explicit Window(const pr::GameProfile& g) {
    cl::add_coop_cvars(console, coop);
    cl::add_cvars(console, controls);
    // The remote's cl_predict as net/remote.cpp registers it (each game's negative spelling
    // maps on it); cl_lerp is the picture's r_lerpmove.
    console.cvars().add({.name = "cl_predict", .fallback = "1", .kind = con::CvarKind::boolean});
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
    console.cvars().bind({.name = "m_grab",
                          .fallback = "1",
                          .flags = con::kArchive,
                          .help = "Whether the game takes the mouse while it is in a window.",
                          .kind = con::CvarKind::integer,
                          .min = 0,
                          .max = 2},
                         &grab);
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
                        .chat = &chat});
  }
};

}  // namespace

TEST(quake_twos_cl_maxfps_is_its_move_rate_and_r_maxfps_its_frame_cap) {
  Window w(pr::kGameProfiles[0]);
  con::Cvars& v = w.console.cvars();
  v.set("cl_maxfps", "144", con::Source::local);  // our frame cap, in Quake
  CHECK(w.frame_cap == 144);
  const pr::GameProfile* q2 = pr::find_game("q2");
  const cl::GameBindings b{
      .crosshair = &w.hud.crosshair, .view = &w.view, .moves = &w.moves, .frame_cap = &w.frame_cap};
  cl::switch_game_cvars(w.console, w.game, *q2, b);
  // Loaded: its cl_maxfps the moves a second, its r_maxfps the cap, started at the one in force.
  CHECK(v.find("cl_maxfps")->value == "62" && w.moves == 62);
  CHECK(v.find("r_maxfps")->value == "144" && w.frame_cap == 144);
  v.set("cl_maxfps", "125", con::Source::local);
  v.set("r_maxfps", "200", con::Source::local);
  CHECK(w.moves == 125 && w.frame_cap == 200);
  CHECK(shooters_edge::net::q2_move_ms(125) == 8 && shooters_edge::net::q2_move_ms(62) == 16);
  CHECK(shooters_edge::net::q2_move_ms(0) == 8 && shooters_edge::net::q2_move_ms(4) == 100);
  // Saved: the cap set in it with the game's own settings, ours with the series'.
  const auto outside = [](std::string_view l) { return !cl::is_game_layer(l); };
  const std::string series = w.console.save_text({.binds = false, .layers = outside});
  const std::string own = w.console.save_text({.binds = false, .layers = cl::is_game_layer});
  CHECK_MSG(own.find("\nr_maxfps \"200\"") != std::string::npos, own);
  CHECK_MSG(own.find("\ncl_maxfps \"125\"") != std::string::npos, own);
  CHECK(series.find("r_maxfps") == std::string::npos);
  CHECK_MSG(series.find("\ncl_maxfps \"144\"") != std::string::npos, series);  // ours kept
  // Left: our cl_maxfps comes back with its value, the cap with it.
  cl::switch_game_cvars(w.console, w.game, pr::kGameProfiles[0], b);
  CHECK(v.find("r_maxfps") == nullptr || v.find("r_maxfps")->layer != cl::game_layer(q2->id));
  CHECK_MSG(v.find("cl_maxfps")->value == "144", v.find("cl_maxfps")->value);
  CHECK_MSG(w.frame_cap == 144, std::to_string(w.frame_cap));
}

// Quake II's light settings, with its defaults and limits, scale the maps' light in both looks;
// Quake's own light stays as it was, and r_modulate (every game's) keeps the player's value.
TEST(quake_twos_intensity_and_gl_modulate_light_its_maps) {
  Window w(*pr::find_game("q2"));
  con::Cvars& v = w.console.cvars();
  CHECK(v.find("intensity")->value == "2" && v.find("r_modulate")->value == "1");
  v.set("intensity", "3", con::Source::local);
  v.set("r_modulate", "2", con::Source::local);
  CHECK(w.picture.light_intensity == 3 && w.picture.light_modulate == 2);
  CHECK(shooters_edge::look::light_scale(w.picture) == 3);  // 3 x 2 / 2
  namespace look = shooters_edge::look;
  const ge::bsp::app::Options o = look::world_options(look::Look::classic, {}, w.picture);
  CHECK(o.classic_light == 3);
  const ge::bsp::app::Options m = look::world_options(look::Look::modern, {}, w.picture);
  CHECK(m.painted_gain == 3);  // the modern look scales the light where the classic does
  v.set("intensity", "9", con::Source::local);  // held to 1..5
  CHECK(w.picture.light_intensity <= 5);
  // Quake loaded: its maps lit as they were.
  cl::switch_game_cvars(
      w.console, w.game, pr::kGameProfiles[0],
      {.light_intensity = &w.picture.light_intensity, .light_lift = &w.picture.light_lift});
  CHECK(v.find("intensity") == nullptr);
  // r_modulate is every game's (the classic look's): the player's 2 kept.
  CHECK(v.find("r_modulate") != nullptr && v.find("r_modulate")->value == "2");
  CHECK(shooters_edge::look::light_scale(w.picture) == 2 && w.picture.light_lift == 0);
}

// The names every game shares (docs/porting-games.md § One name, one meaning): QuakeWorld's
// spellings reach ours while Quake is loaded, and the settings once Quake II's alone are every
// game's, keeping the player's value across a game change.
TEST(the_names_every_game_shares_reach_one_setting_in_both) {
  Window w(pr::kGameProfiles[0]);
  con::Cvars& v = w.console.cvars();
  con::ConsoleView view(w.console);  // con_height, con_bgalpha, con_font: the console's own
  v.add({.name = "vid_vsync", .fallback = "0"});       // the window's (platform/pacing.cpp)
  v.add({.name = "scr_showfps", .fallback = "0"});     // the window's too
  v.add({.name = "sv_maxclients", .fallback = "32"});  // the listen server's (listen_console)
  w.console.add_command("playdemo", "the window's (client/demos/demo_playback.cpp)",
                        [](con::Console&, const con::Args&) {});
  w.console.add_command("snd_restart", "the window's (client/sound/menu_sound.cpp)",
                        [](con::Console&, const con::Args&) {});
  cl::switch_game_cvars(w.console, w.game, pr::kGameProfiles[0], {});  // read again with them
  CHECK(w.console.has_command("s_restart"));     // QuakeWorld's spelling of the sound restart
  v.set("maxplayers", "8", con::Source::local);  // Quake's word for the next game's players
  CHECK(v.find("sv_maxclients")->value == "8");
  v.set("scr_consize", "0.3", con::Source::local);
  v.set("scr_conalpha", "0.6", con::Source::local);
  v.set("gl_consolefont", "terminal", con::Source::local);
  CHECK(v.find("con_height")->value == "0.3" && v.find("con_bgalpha")->value == "0.6");
  CHECK(v.find("con_font")->value == "terminal");
  v.set("r_drawparticles", "0", con::Source::local);  // its rulesets lock this name
  CHECK(v.find("r_particles")->value == "0" && !w.picture.particles);
  // A name on the rulesets' lists that no setting answers to locks nothing. These are the window's
  // own, registered outside the layers this test loads; any other name here is a slip.
  std::string unknown;
  for (const con::RuleLock& l : ge::classic::qw_rulesets()[1].locks)
    if (v.find(l.name) == nullptr) unknown += std::string(l.name) + " ";
  CHECK_MSG(unknown == "cr_enabled r_viewfrom r_carrier_mark r_player_signs loc_draw r_shadows ",
            unknown);
  v.set("cl_net_clientport", "27001", con::Source::local);
  v.set("in_grab_windowed_mouse", "0", con::Source::local);
  CHECK(v.find("net_clientport")->value == "27001" && w.grab == 0);
  CHECK(v.find("r_modulate")->layer == cl::kLayerClassic && w.picture.anisotropy == 0);
  CHECK(v.find("v_damagecshift_frac")->value == "0" && w.picture.damage_frac == 0);  // Quake's
  v.set("r_modulate", "1.5", con::Source::local);
  CHECK(w.picture.light_modulate == 1.5);
  v.set("show_fps", "1", con::Source::local);  // QuakeWorld's spelling of the frame rate shown
  CHECK(v.find("scr_showfps")->value == "1");
  v.set("cl_sbar", "1", con::Source::local);  // and of the old bar, and its column
  v.set("cl_hudswap", "1", con::Source::local);
  CHECK(v.find("hud_sbar") != nullptr && v.find("hud_sbar")->value == "1");
  CHECK(v.find("hud_swap") != nullptr && v.find("hud_swap")->value == "1");
  CHECK(w.console.has_command("togglechat"));
  w.console.execute("cl_sbar 0; cl_hudswap 0; toggle cl_sbar cl_hudswap");  // Quake flips each
  CHECK(v.find("hud_sbar")->value == "1" && v.find("hud_swap")->value == "1");
  const pr::GameProfile* q2 = pr::find_game("q2");
  CHECK(q2 != nullptr);
  if (q2 == nullptr) return;
  cl::switch_game_cvars(w.console, w.game, *q2, {});
  CHECK(v.find("scr_consize") == nullptr && v.find("cl_net_clientport") == nullptr);
  CHECK(v.find("m_grab")->value == "0" && w.grab == 0);  // the player's, kept
  CHECK(v.find("net_clientport")->value == "27001" && w.picture.light_modulate == 1.5);
  CHECK(v.find("r_anisotropy")->value == "1" && w.picture.anisotropy == 1);  // Quake II's 1
  // v_damagecshift_frac: Quake's flash flat (0), Quake II's a frame a fifth of the view deep.
  CHECK(v.find("v_damagecshift_frac")->value == "0.2" && w.picture.damage_frac == 0.2);
  v.set("gl_swapinterval", "1", con::Source::local);  // its spelling of the window's vsync
  CHECK(v.find("vid_vsync")->value == "1");
  CHECK(w.console.has_command("demo"));  // its spellings of playdemo
  CHECK(w.console.has_command("demomap"));
  CHECK(!w.console.has_command("s_restart"));
  CHECK(v.find("maxplayers") == nullptr && v.synonym("maxplayers") == nullptr);
  cl::switch_game_cvars(w.console, w.game, pr::kGameProfiles[0], {});
  CHECK(v.find("gl_swapinterval") == nullptr && v.find("m_grab")->value == "0");
  CHECK(!w.console.has_command("demo"));
  CHECK(v.clashes().empty());
}

TEST(one_camera_behind_the_player_in_every_game) {
  Window w(pr::kGameProfiles[0]);
  con::Cvars& v = w.console.cvars();
  CHECK(v.find("cam_dist")->value == "100" && w.game.session.dist == v.find("cam_dist"));
  v.set("chase_back", "80", con::Source::local);  // Quake's spellings of the distance and switch
  CHECK(v.find("cam_dist")->value == "80" && w.playback.behind == 80);
  v.set("sv_cheats", "1", con::Source::server);  // the server allows cheats
  v.set("chase_active", "1", con::Source::local);
  CHECK(v.find("cam_chase")->value == "1" && w.game.session.third_person);
  const pr::GameProfile* q2 = pr::find_game("q2");
  CHECK(q2 != nullptr);
  if (q2 == nullptr) return;
  cl::switch_game_cvars(w.console, w.game, *q2, {});
  CHECK(v.find("chase_back") == nullptr && w.game.session.third_person);  // the switch is kept
  v.set("cl_thirdperson_range", "40", con::Source::local);  // Quake II's spelling of the distance
  CHECK(v.find("cam_dist")->value == "40" && w.game.session.dist->number == 40);
  CHECK(v.find("cam_chase")->layer == cl::kLayerClassic);
  cl::switch_game_cvars(w.console, w.game, pr::kGameProfiles[0], {});
  CHECK(v.find("cl_thirdperson_range") == nullptr && v.find("chase_active") != nullptr);
  CHECK(v.clashes().empty());
}

TEST(the_2d_switch_and_the_frame_graph_are_every_games) {
  // scr_draw2d and scr_timegraph in the classic layer (screen_2d.hpp): Quake's r_timegraph the same
  // graph, and a value set in one game held in the next.
  Window w(pr::kGameProfiles[0]);
  con::Cvars& v = w.console.cvars();
  CHECK(v.find("scr_draw2d") != nullptr && v.find("scr_draw2d")->layer == cl::kLayerClassic);
  v.set("r_timegraph", "1", con::Source::local);
  v.set("scr_draw2d", "1", con::Source::local);
  CHECK(w.game.screen_2d.time_graph && w.game.screen_2d.draw2d == 1);
  const pr::GameProfile* q2 = pr::find_game("q2");
  CHECK(q2 != nullptr);
  if (q2 == nullptr) return;
  cl::switch_game_cvars(w.console, w.game, *q2, {});
  CHECK(w.game.screen_2d.time_graph && w.game.screen_2d.draw2d == 1);  // kept
  v.set("scr_draw2d", "3", con::Source::local);
  cl::switch_game_cvars(w.console, w.game, pr::kGameProfiles[0], {});
  CHECK(w.game.screen_2d.draw2d == 3 && v.find("scr_draw2d")->value == "3");
  CHECK(v.clashes().empty());
}

TEST(quakes_modern_sound_spellings_reach_our_sound_settings) {
  // The modern client's sound lines in a Quake config: the ambience by its s_ names, the level's
  // fixed sounds, no sound at all and the sound in another window by their values.
  Window w(pr::kGameProfiles[0]);
  con::Cvars& v = w.console.cvars();
  v.set("s_ambientlevel", "0.5", con::Source::local);
  v.set("s_ambientfade", "40", con::Source::local);
  CHECK(v.find("ambient_level")->value == "0.5" && v.find("ambient_fade")->value == "40");
  CHECK(shooters_edge::ambient_settings().statics);
  v.set("cl_staticSounds", "0", con::Source::local);
  CHECK(!shooters_edge::ambient_settings().statics && v.find("s_level_sounds")->value == "0");
  v.set("cl_staticsounds", "1", con::Source::local);
  CHECK(shooters_edge::ambient_settings().statics);
  // A feature another game brought gives Quake no setting it did not ask for.
  CHECK(v.find("s_flames") == nullptr && v.find("sv_flamethrower") == nullptr);
  v.set("s_nosound", "1", con::Source::local);
  CHECK(!w.sound_on);
  v.set("s_nosound", "0", con::Source::local);
  CHECK(w.sound_on);
  v.set("sys_inactivesound", "0", con::Source::local);
  CHECK(w.auto_focus == 2);  // heard only from the game's own window
  v.set("sys_inactivesound", "1", con::Source::local);
  CHECK(w.auto_focus == 0);
  v.set("cl_voip_send", "1", con::Source::local);  // sent when they speak
  CHECK(v.find("voice_mode")->value == "1");
  v.set("cl_voip_vad_delay", "0.5", con::Source::local);
  CHECK(v.find("voice_hangover")->value == "0.5");
  v.set("cl_voip_play", "0", con::Source::local);
  CHECK(v.find("voice_volume")->value == "0");
  CHECK(v.clashes().empty());
  v.set("ambient_level", "0.3", con::Source::local);  // the shared settings as they were
  v.set("ambient_fade", "100", con::Source::local);
}

TEST(the_competitive_settings_are_every_classic_games) {
  // What a competition player tunes to see clearly, one setting each in every classic game: the
  // plain sky, the liquids seen through, the team's and the enemy's skins, the flames, the
  // crosshair's picture, the tints' strengths and the weapon's place.
  const char* names[] = {
      "r_fastsky",         "r_skyname",        "r_skyfog",          "r_wateralpha",
      "r_fog_density",     "teamskin",         "enemyskin",         "r_fullbrightskins",
      "r_drawflame",       "crosshair_image",  "v_contentblend",    "v_damagecshift",
      "v_quadcshift",      "v_pentcshift",     "v_suitcshift",      "v_ringcshift",
      "v_cshiftpercent",   "r_viewmodel_size", "r_viewmodel_alpha", "v_bob_head",
      "r_water_clear",     "r_mirrors",        "r_shadows_live",    "r_fx_lights_reach",
      "r_explosions_bend", "r_water_under",    "r_fx_lights_bold"};
  for (const pr::GameProfile& g : pr::kGameProfiles) {
    Window w(g);
    for (const char* n : names) {
      const con::Cvar* c = w.console.cvars().find(n);
      CHECK_MSG(c != nullptr, std::string(g.id) + ": " + n + " is not registered");
      if (c == nullptr) continue;
      const bool default_only =  // the game's default for it, a `same` row
          !c->earlier.empty() && c->earlier.back().how == con::Overlap::same;
      CHECK_MSG(default_only || c->layer == cl::kLayerClassic || c->layer == cl::kLayerEngine ||
                    c->layer == cl::kLayerShooter,
                std::string(g.id) + ": " + n + " is the game's own (" + c->layer + ")");
    }
  }
}

TEST(color_sets_both_colours_as_quake_keeps_them) {
  Window w(pr::kGameProfiles[0]);
  con::Cvars& v = w.console.cvars();
  w.console.execute("color 4");
  CHECK(v.find("topcolor")->value == "4" && v.find("bottomcolor")->value == "4");
  w.console.execute("color 15 17");  // past 13: 13; 17 wraps to 1
  CHECK(v.find("topcolor")->value == "13" && v.find("bottomcolor")->value == "1");
  w.console.clear_output();
  w.console.execute("color");
  CHECK(!w.console.output().empty() && w.console.output()[0].find("13") != std::string::npos);
}

TEST(an_old_quake_configs_cl_name_and_cl_color_dress_you) {
  Window w(pr::kGameProfiles[0]);
  con::Cvars& v = w.console.cvars();
  CHECK(v.find("name") == nullptr || v.synonym("_cl_name") != nullptr);  // name: the settings'
  w.console.execute("_cl_color \"77.000000\"");  // shirt 4, pants 13, as Quake saved them
  CHECK(v.find("topcolor")->value == "4" && v.find("bottomcolor")->value == "13");
  w.console.clear_output();
  w.console.execute("_cl_color");
  CHECK(!w.console.output().empty() && w.console.output()[0] == "\"_cl_color\" is \"77\"");
}

TEST(q2_chat_sound_and_typed_lines_are_its_own_and_go_with_it) {
  Window w(pr::kGameProfiles[0]);
  con::Cvars& v = w.console.cvars();
  ge::console::ConsoleView con_view(w.console);  // its game_chat and stamps, as the window's
  CHECK(w.chat.named_sound.empty() && con_view.game_chat == -1);  // Quake: s_chat, con_chat
  CHECK(v.find("cl_chat_sound") == nullptr);
  CHECK(v.find("cl_chat_notify") != nullptr && v.find("scr_chathud") != nullptr);  // both games
  const pr::GameProfile* q2 = pr::find_game("q2");
  CHECK(q2 != nullptr);
  if (q2 == nullptr) return;
  v.set("con_timestamps", "2", con::Source::local);  // Quake's: chat lines, the seconds too
  CHECK(w.chat.shape.stamps == 2);
  const cl::GameBindings b{.chat = &w.chat, .console_view = &con_view};
  cl::switch_game_cvars(w.console, w.game, *q2, b);
  CHECK(w.chat.named_sound == "1" && con_view.game_chat == 0);
  // Its own con_timestamps: every console line stamped, the chat's own stamps set aside.
  CHECK(w.chat.shape.stamps == 0 && !con_view.stamps && v.find("con_timestamps")->value == "0");
  v.set("con_timestamps", "1", con::Source::local);
  CHECK(con_view.stamps);
  con_view.add(ge::console::LineKind::output, "stamped");
  CHECK(!con_view.lines().back().stamp.empty() && con_view.lines().back().text == "stamped");
  v.set("cl_chat_sound", "2", con::Source::local);
  CHECK(std::string(cl::q2_chat_sound(w.chat.named_sound)) == "misc/talk1.wav");
  cl::switch_game_cvars(w.console, w.game, pr::kGameProfiles[0], b);
  CHECK(w.chat.named_sound.empty() && con_view.game_chat == -1);
  CHECK(!con_view.stamps && w.chat.shape.stamps == 2);  // Quake's chat stamps back
  con_view.add(ge::console::LineKind::output, "plain");
  CHECK(con_view.lines().back().stamp.empty());
  CHECK(v.clashes().empty());
}

TEST(q2s_chat_lines_place_is_its_own_and_goes_with_it) {
  Window w(pr::kGameProfiles[0]);
  const pr::GameProfile* q2 = pr::find_game("q2");
  CHECK(q2 != nullptr);
  if (q2 == nullptr) return;
  // Its chat lines' place in its own pixels, only while it is loaded (others: hud_chat_*).
  cl::switch_game_cvars(w.console, w.game, *q2, {.chat = &w.chat});
  w.console.execute("scr_chathud_x 20; scr_chathud_y -100");
  CHECK(w.chat.hud_x == 20 && w.chat.hud_y == -100);
  cl::switch_game_cvars(w.console, w.game, pr::kGameProfiles[0], {.chat = &w.chat});
  CHECK(w.console.cvars().find("scr_chathud_x") == nullptr);
}

TEST(q2_spells_our_effect_switches_and_runs_its_own_session_settings) {
  Window w(pr::kGameProfiles[0]);
  con::Cvars& v = w.console.cvars();
  CHECK(v.find("cl_entities") == nullptr && v.find("cl_beginmapcmd") != nullptr);  // every game's
  v.set("cl_beginmapcmd", "record", con::Source::local);                           // Quake too
  CHECK(w.game.session.begin_cmd == "record");
  const pr::GameProfile* q2 = pr::find_game("q2");
  CHECK(q2 != nullptr);
  if (q2 == nullptr) return;
  cl::switch_game_cvars(w.console, w.game, *q2, {});
  v.set("cl_entities", "0", con::Source::local);   // our r_drawentities
  v.set("cl_particles", "0", con::Source::local);  // our r_particles
  v.set("cl_lights", "0", con::Source::local);     // our r_dynamic
  v.set("cl_blend", "0", con::Source::local);      // our v_blend
  CHECK(!w.picture.draw_entities && !w.picture.particles && !w.picture.dynamic);
  CHECK(!w.picture.poly_blend);
  const cl::GameBindings gibs{
      .no_glow = &w.picture.no_glow, .q2fx = &w.picture.q2fx, .music = &w.music};
  cl::switch_game_cvars(w.console, w.game, *q2, gibs);
  v.set("cl_gibs", "0", con::Source::local);  // our cl_gibfilter the other way round
  CHECK(w.picture.gib_filter);
  v.set("cl_muzzleflashes", "0", con::Source::local);
  v.set("cl_footsteps", "0", con::Source::local);
  v.set("s_ambient", "3", con::Source::local);
  v.set("ogg_volume", "0.25", con::Source::local);  // our bgmvolume
  v.set("ogg_enable", "0", con::Source::local);     // the music's switch
  CHECK(w.music.volume == 0.25 && !w.music.enabled);
  v.set("cl_hit_markers", "1", con::Source::local);
  v.set("scr_hit_marker_time", "250", con::Source::local);
  CHECK(w.game.hit_marks.show == 1 && w.game.hit_marks.fade_ms == 250);  // every game's
  CHECK(v.find("cl_hit_markers")->layer == cl::kLayerShooter);
  v.set("scr_showpause", "0", con::Source::local);  // its spelling of our scr_showpause
  CHECK(!w.show_pause && w.picture.q2fx.footsteps == 0 && w.picture.q2fx.ambient == 3);
  const ge::classic::Q2FxSwitches& fx = w.picture.q2fx;
  CHECK(!fx.muzzle_models);
  // The picture as Quake II draws it while it is loaded: specks grown with depth from round
  // dots, the models lit twice, the other players' lean the game's own, the soft falloff.
  CHECK(fx.part_scale == 2 && fx.part_shape == 0);
  CHECK(fx.double_light && fx.roll_hack && fx.dlight_falloff == 1);
  CHECK(w.picture.anisotropy == 1);  // every game's, Quake II's 1 (none) while it is loaded
  v.set("r_anisotropy", "16", con::Source::local);
  CHECK(w.picture.anisotropy == 16);
  v.set("cl_beginmapcmd", "record", con::Source::local);
  v.set("cl_autopause", "0", con::Source::local);
  CHECK(w.game.session.begin_cmd == "record" && !w.game.session.autopause);
  CHECK(v.find("sv_running") != nullptr && v.find("cl_running")->value == "1");
  cl::switch_game_cvars(w.console, w.game, pr::kGameProfiles[0], gibs);
  CHECK(w.picture.gib_filter);          // one setting: the player's kept
  CHECK(w.picture.q2fx.muzzle_models);  // set aside
  CHECK(v.find("cl_muzzleflashes") == nullptr && v.synonym("netgraph") == nullptr);
  CHECK(w.picture.q2fx.footsteps == 1 && w.picture.q2fx.ambient == 1 && w.music.enabled);
  CHECK(w.picture.q2fx.part_scale == 0 && w.picture.q2fx.part_shape == -1);  // the engine's own
  CHECK(w.picture.anisotropy == 16);  // r_anisotropy is every game's: the player's 16 kept
  CHECK(!w.picture.q2fx.double_light && !w.picture.q2fx.roll_hack);
  CHECK(w.picture.q2fx.dlight_falloff == -1);
  CHECK(w.game.session.begin_cmd == "record" && w.game.session.autopause &&
        w.game.session.timescale == 1);
  CHECK(v.find("cl_beginmapcmd") != nullptr && v.find("sv_running") == nullptr);
  CHECK(v.clashes().empty());
}

TEST(q2s_logfile_keeps_what_the_console_prints) {
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / "se_layers_logfile";
  ge::test::clear_dir(dir);
  con::Console c;
  std::vector<std::string> shown;
  c.set_sink([&shown](std::string_view l) { shown.emplace_back(l); });
  c.set_search_path({dir});
  cl::WindowLog log;  // the engine's con_logfile, the window's sink wrapped
  cl::add_window_log(c, log);
  cl::GameCvarValues v;
  const pr::GameProfile* q2 = pr::find_game("q2");
  CHECK(q2 != nullptr);
  if (q2 == nullptr) return;
  cl::add_game_cvars(c, v, *q2, {});
  c.execute("logfile 2; logfile_prefix \"\"");
  c.print("kept");
  const std::string opened =
      "Logging console to " + (dir / "logs" / "console.log").generic_string();
  // The console's own sink still sees it, after the log's opening.
  CHECK(shown.size() == 2 && shown[0] == opened && shown[1] == "kept");
  c.execute("logfile 0");
  c.print("not kept");
  CHECK(shown.size() == 4 && shown[2] == "Closing console log." && shown[3] == "not kept");
  std::ifstream in(dir / "logs" / "console.log");
  std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  CHECK_MSG(text == opened + "\nkept\nClosing console log.\n", text);
  ge::test::clear_dir(dir);
}

TEST(quake_twos_m_side_is_quakes_sidestep_a_whole_unit_a_count) {
  // m_side is one setting in both games (shooter/controls.cpp): Quake's default 0.8, Quake II's 1,
  // the field written by whichever is loaded; Quake's comes back when Quake II leaves.
  Window w(pr::kGameProfiles[0]);
  con::Cvars& v = w.console.cvars();
  CHECK(v.find("m_side")->value == "0.8" && w.controls.m_side == 0.8);
  const cl::GameBindings b{.view = &w.view};
  cl::switch_game_cvars(w.console, w.game, *pr::find_game("q2"), b);
  CHECK(v.find("m_side")->value == "1" && w.controls.m_side == 1);
  cl::switch_game_cvars(w.console, w.game, pr::kGameProfiles[0], b);
  CHECK(v.find("m_side")->value == "0.8" && w.controls.m_side == 0.8);
}

TEST(a_game_that_offers_no_signs_shows_none) {
  // The signs over players' heads are each game's own to offer: Quake has both settings, Quake III
  // Arena the carrier's alone (its signs always show), and what was on is off where it is not.
  if (pr::find_game("q3") == nullptr) return;
  Window w(pr::kGameProfiles[0]);
  con::Cvars& v = w.console.cvars();
  ge::classic::SignSwitches on;
  const cl::GameBindings b{.view = &w.view, .overhead = &on};
  cl::switch_game_cvars(w.console, w.game, *pr::find_game("q2"), b);
  CHECK(!on.signs && !on.carriers);
  w.console.execute("r_player_signs 1");
  CHECK(on.signs);
  cl::switch_game_cvars(w.console, w.game, *pr::find_game("q3"), b);
  CHECK(v.find("r_player_signs") == nullptr && v.find("r_carrier_mark") != nullptr);
  CHECK(!on.signs && !on.carriers);
}

TEST(quake_twos_screenshots_are_numbered_quake000_up) {
  // scr_template is the engine's (capture/screenshot.hpp): named by the time unless a game names
  // a template; Quake II's are quakeXXX, spelled gl_screenshot_template.
  Window w(pr::kGameProfiles[0]);
  con::Cvars& v = w.console.cvars();
  CHECK(v.find("scr_template")->value.empty() && w.shots.name_template.empty());
  const cl::GameBindings b{.view = &w.view};
  cl::switch_game_cvars(w.console, w.game, *pr::find_game("q2"), b);
  CHECK(w.shots.name_template == "quakeXXX");
  w.console.execute("gl_screenshot_template shotXX");
  CHECK(w.shots.name_template == "shotXX");
  cl::switch_game_cvars(w.console, w.game, pr::kGameProfiles[0], b);  // one setting: the player's
  CHECK(v.find("scr_template")->value == "shotXX" && w.shots.name_template == "shotXX");
}

// Quake II's `serverrecord` and `serverstop` are `record` and `stop` while it is loaded, never a
// line of chat; Quake has neither.
TEST(q2_server_recording_words_are_the_window_s_record_and_stop) {
  for (const pr::GameProfile& g : pr::kGameProfiles) {
    Window w(g);
    std::string ran;
    for (const char* word : {"record", "stop"})
      w.console.add_command(word, "", [&ran](ge::console::Console&, const ge::console::Args& a) {
        ran += a[0] + (a.size() > 1 ? " " + a[1] : "") + ";";
      });
    w.console.execute("serverrecord m1");
    w.console.execute("serverstop");
    const size_t ends = ran.find(" m1;");
    CHECK_MSG((ends != std::string::npos) == (std::string_view(g.id) == "q2"),
              std::string(g.id) + ": " + ran);
  }
}

// Quake II's words for the menu's pages run ours while it is loaded: its default F2, F3 and F5
// keys (`menu_savegame`, `menu_loadgame`, `menu_startserver`) open SAVE, LOAD and START SERVER.
// Quake has none of them.
TEST(q2_menu_words_open_our_pages) {
  constexpr const char* kWords[] = {"menu_game",        "menu_loadgame",   "menu_savegame",
                                    "menu_startserver", "menu_joinserver", "menu_playerconfig"};
  for (const pr::GameProfile& g : pr::kGameProfiles)
    for (const char* word : kWords) {
      Window w(g);
      w.console.execute(word);
      CHECK_MSG(w.menu.toggling() == (std::string_view(g.id) == "q2"),
                std::string(g.id) + ": " + word);
    }
  // pushmenu takes Quake II's page names (a menu script's too) for ours.
  CHECK(shooters_edge::menu::script_page("addressbook") == "addresses");
  CHECK(shooters_edge::menu::script_page("keys") == "controls");
  CHECK(shooters_edge::menu::script_page("dmflags") == "gameflags");
  CHECK(shooters_edge::menu::script_page("host") == "host");
}
