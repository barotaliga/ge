// Quake's own settings (q1_cvars.hpp).
//
// ge:summary Quake's own settings: its layer of the window's cvars, its spellings of ours, switches
// ge:keywords q1 qw game-cvars add_q1_cvars
// ge:skill console shooter
// ge:test tests/shooters_edge_cvar_layers_test.cpp
#include "shooters_edge/q1/client/q1_cvars.hpp"

#include "shooters_edge/classic/lamp_glows_cvar.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/q1/client/q1_net_cvars.hpp"
#include "shooters_edge/sound/ambience.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>

namespace shooters_edge::client {

namespace con = ge::console;

DrawnSwitches& q1_drawn_switches() {
  static DrawnSwitches on;
  return on;
}

void add_q1_cvars(con::Console& c, GameCvarValues& /*v*/, const GameBindings& b) {
  add_q1_net_cvars(c);
  if (b.lamp_glows != nullptr) ge::classic::add_lamp_glows_cvar(c.cvars(), *b.lamp_glows);
  // Its HUD the status bar while it is loaded (the shell's own is the corners).
  if (c.cvars().find("hud_style") != nullptr) shooters_edge::hud::add_game_look(c.cvars(), "Quake");
  if (b.crosshair != nullptr) {  // Quake II's own shares and health colour set aside
    b.crosshair->pictures = false;
    b.crosshair->shade[0] = b.crosshair->shade[1] = b.crosshair->shade[2] = 1;
    b.crosshair->by_health = false;
  }
  if (b.show_misses != nullptr) *b.show_misses = false;  // Quake II's cl_showmiss
  if (b.shownet != nullptr) *b.shownet = 0;              // and cl_shownet
  if (b.showpackets != nullptr) *b.showpackets = false;  // and cl_showpackets
  if (b.items_still != nullptr) *b.items_still = false;  // and cl_nobob
  if (b.model_shadows != nullptr) *b.model_shadows = 0;  // and gl_shadows
  if (b.menu != nullptr) {  // and ui_scale, ui_sortservers: the menus by the window
    b.menu->menu_scale() = 0;
    b.menu->servers().game_sort = shooters_edge::menu::ServersPage::kNoGameSort;
  }
  if (b.console != nullptr) {  // and con_background: the game's own picture
    b.console->back_name = "conback";
    b.console->read_back = nullptr;
  }
  if (b.light_intensity != nullptr) *b.light_intensity = 2;  // Quake II's light settings set aside
  if (b.light_lift != nullptr) *b.light_lift = 0;
  if (b.no_glow != nullptr) *b.no_glow = false;
  if (b.q2fx != nullptr) *b.q2fx = {};  // Quake II's effect switches set aside
  if (b.q3fx != nullptr) *b.q3fx = {};  // and Quake III Arena's
  if (b.q3fx != nullptr) add_map_cheats(c.cvars(), *b.q3fx);  // over the map's picture
  if (b.overhead != nullptr) {  // what shows over players' heads, off until asked for
    ge::classic::add_sign_cvar(c.cvars(), *b.overhead);
    ge::classic::add_carrier_cvar(c.cvars(), *b.overhead);
  }
  if (b.controls != nullptr) b.controls->zoom_lens = ge::shooter::kZoomFov;  // its zoom lens too
  if (b.music != nullptr) {  // its ogg_enable, ogg_shuffle and ogg_menu_track set aside
    b.music->enabled = true;
    b.music->shuffle = false;
    b.music->menu_track = 0;
    b.music->off_pauses = false;  // `cd off` stops the music
  }
  if (b.view != nullptr) {  // Quake's weapon is always drawn, in the right hand
    b.view->hand = 0;
    b.view->gun = 1;
  }
  // Its models' ground shadows (client/model_shadow.hpp): Quake II's `gl_shadows` 1 by its own
  // name, each shadow leaning one way for every model (the window's world_models.cpp); never saved.
  if (b.model_shadows != nullptr)
    c.cvars().bind({.name = "r_shadows",
                    .fallback = "0",
                    .help = "Dark shadows on the floor under the figures, monsters and items.",
                    .kind = con::CvarKind::integer,
                    .min = 0,
                    .max = 1,
                    .values = "0: none (the default); 1: under each, half dark"},
                   b.model_shadows);
  // Its glow discs for the moment's lights (shooters_edge/classic/flash_blend.hpp). Off by default,
  // where the game's GL client had them on: the moment's lights light the walls here, as the game's
  // own software picture lit them; never saved.
  if (b.flash_blend != nullptr)
    c.cvars().bind({.name = "gl_flashblend",
                    .fallback = "0",
                    .help = "Whether the flashes of guns and blasts are drawn as glowing discs "
                            "instead of lighting the walls.",
                    .kind = con::CvarKind::boolean,
                    .values = "0: they light the walls (the default); 1: glowing discs, the walls "
                              "left unlit by them",
                    .related = "r_dynamic"},
                   b.flash_blend);
  // Its tiles beside the status bar (hud/layout.hpp's draw_bar_fill): where the bar is narrower
  // than the screen, the rest of its rows tiled with the packs' backtile, as the game drew the
  // border round its view. On by default in the classic look (r_quality 0), where the game is as
  // first made; never saved.
  if (b.sbar_fill != nullptr)
    c.cvars().bind({.name = "cl_sbar_fill",
                    .fallback = "1",
                    .help = "Whether the rest of the status bar's rows, beside the bar, are tiled "
                            "with the game's border pattern.",
                    .kind = con::CvarKind::integer,
                    .min = 0,
                    .max = 2,
                    .values = "0: never, the view seen beside the bar; 1: in the classic look "
                              "(picture quality 0), the default; 2: always",
                    .related = "hud_sbar viewsize r_quality"},
                   b.sbar_fill);
  // nQuake's settings under the player's own (q1/client/nquake.hpp): read off the player's files
  // before they run, so the line a saved config holds decides the start.
  if (b.nquake != nullptr)
    c.cvars().bind({.name = "cfg_nquake",
                    .fallback = "0",
                    .flags = con::kArchive,
                    .help = "Whether the settings, binds and aliases of nQuake, the QuakeWorld "
                            "bundle, lie under your own.",
                    .kind = con::CvarKind::boolean,
                    .values = "0: the game's own (the default); 1: nQuake's, loaded at once when "
                              "turned on and before your own config at every start. Turning it "
                              "off keeps the settings it made; its binds and aliases go at the "
                              "next start"},
                   b.nquake);
  // Its players write the glyph escapes in echo and chat (console/markup.hpp: ^ before a letter
  // for the second set, $0..$9 the gold digits, $x20 a space), as nQuake's welcome and help do:
  // the engine's setting, on while Quake is loaded.
  static bool escapes = true;
  c.cvars().bind({.name = "con_escapes",
                  .fallback = "1",
                  .flags = con::kArchive,
                  .help = "Whether echo and chat read the glyph escapes: ^ before a letter for "
                          "the glyph sheet's second set, $0 to $9 for the gold digits, $xHH for "
                          "any cell.",
                  .kind = con::CvarKind::boolean,
                  .values = "0: text is kept as typed; 1: the escapes are read (Quake's default)",
                  .overlap = con::Overlap::same,
                  .related = "con_colorcodes echo say"},
                 &escapes);
  // Its ambience of water and sky (sound/ambience.hpp): how loud, and how fast it swells and fades.
  c.cvars().bind({.name = "ambient_level",
                  .fallback = "0.3",
                  .flags = con::kArchive,
                  .help = "How loud the water and wind around you sound.",
                  .kind = con::CvarKind::number,
                  .min = 0,
                  .max = 1,
                  .values = "0: silent; 0..1: that share of full (0.3 the default)",
                  .related = "ambient_fade"},
                 &ambient_settings().level);
  c.cvars().bind({.name = "ambient_fade",
                  .fallback = "100",
                  .flags = con::kArchive,
                  .help = "How fast the water and wind swell and fade as you move, in 255ths of "
                          "full a second.",
                  .kind = con::CvarKind::number,
                  .min = 1,
                  .max = 10000,
                  .values = "1..10000: that fast (100 the default: silence to full in 2.55 s)",
                  .related = "ambient_level"},
                 &ambient_settings().fade);
  // The flamethrower's jet and the bodies it lit, heard from where they burn (thrown_fire.hpp).
  c.cvars().bind(
      {.name = "s_flames",
       .fallback = "0",
       .flags = con::kArchive,
       .help = "Whether a flamethrower's jet roars for as long as it burns and whoever is "
               "on fire crackles. Only where the server gives out a flamethrower.",
       .kind = con::CvarKind::boolean,
       .values = "0: only the weapon's own sound (the default); 1: they are heard",
       .related = "sv_flamethrower s_level_sounds"},
      &q1_drawn_switches().hums);
  c.cvars().bind({.name = "s_level_sounds",
                  .fallback = "1",
                  .flags = con::kArchive,
                  .help = "Whether the level's own fixed sounds are heard: a torch's crackle, a "
                          "machine's hum, the wind at a window.",
                  .kind = con::CvarKind::boolean,
                  .values = "1: heard (the default); 0: not heard, those playing stopped at once",
                  .related = "ambient_level"},
                 &ambient_settings().statics);
  // The modern client's spellings of these: its s_ names for the ambience, its cl_ for the level's
  // own sounds, and two switches over the engine's sound (s_enable, s_autofocus) by their values.
  c.cvars().add_synonym("s_ambientlevel", "ambient_level");
  c.cvars().add_synonym("s_ambientfade", "ambient_fade");
  c.cvars().add_synonym("cl_staticsounds", "s_level_sounds");
  if (c.cvars().find("s_enable") != nullptr)  // its "no sound at all" is our sound off
    c.cvars().add_mapped_synonym("s_nosound", "s_enable", {{"1", "0"}, {"0", "1"}});
  if (c.cvars().find("s_autofocus") != nullptr)  // its 1 heard from another window, 0 not
    c.cvars().add_mapped_synonym("sys_inactivesound", "s_autofocus", {{"1", "0"}, {"0", "2"}});
  // Its voice settings over the engine's voice (net/net_cvars.cpp): when the microphone is sent
  // (its 0 sends only while the talk key is held, as ours), how long it stays open after speech,
  // whether others are heard at all, and its talk key.
  if (c.cvars().find("voice_mode") != nullptr) {
    c.cvars().add_synonym("cl_voip_send", "voice_mode");
    c.cvars().add_synonym("cl_voip_vad_delay", "voice_hangover");
    c.cvars().add_mapped_synonym("cl_voip_play", "voice_volume", {{"1", "1"}, {"0", "0"}});
  }
  if (c.has_command("+voice")) {
    c.add_command_synonym("+voip", "+voice");
    c.add_command_synonym("-voip", "-voice");
  }
  if (b.noskins != nullptr) *b.noskins = 0;             // its figures are its own (choose_figure)
  c.cvars().add_synonym("ignore_qtv", "ignore_tv");     // its spelling of the TV viewers' chat
  c.cvars().add_synonym("cl_chatmode", "con_chat");     // what a typed line is: command or chat
  c.cvars().add_synonym("sshot_format", "scr_format");  // its spellings of the screenshot's
  c.cvars().add_synonym("sshot_dir", "scr_folder");     // format, folder and JPEG quality
  c.cvars().add_synonym("image_jpeg_quality_level", "scr_quality");
  c.add_command_synonym("cvar_reset", "reset");  // its spellings of a setting's default and an
  c.add_command_synonym("viewalias", "alias");   // alias printed (`alias <name>` with no body)
  c.add_command_synonym("togglechat", "toggleconsole");  // QuakeWorld's second name for it
  c.add_command_own("toggle", "flip");  // `toggle a b c` flips each name (Quake II's cycles `a`)
  if (c.has_command("snd_restart"))     // its spelling of the sound restart (client/menu_sound.cpp)
    c.add_command_synonym("s_restart", "snd_restart");
  c.cvars().add_synonym("chase_right", "cam_side");  // the chase camera's step to the left,
  c.cvars().add_synonym("chase_back", "cam_dist");   // its distance behind, above and its switch
  c.cvars().add_synonym("chase_up", "cam_up");
  c.cvars().add_synonym("chase_active", "cam_chase");
  c.cvars().add_synonym("cl_sbar", "hud_sbar");  // QuakeWorld's old bar (1) or see-through (0)
  // The modern client's spellings of the tags cut from names: its feed's and its team table's.
  if (c.cvars().find("hud_names_prefixes") != nullptr) {
    c.cvars().add_synonym("r_tracker_name_remove_prefixes", "hud_names_prefixes");
    c.cvars().add_synonym("hud_teaminfo_name_remove_prefixes", "hud_names_prefixes");
  }
  c.cvars().add_synonym("cl_hudswap", "hud_swap");  // and the see-through bar's column on the left
  if (c.cvars().find("r_lerpmodels") != nullptr)    // the models' and the held weapon's frames
    c.cvars().add_synonym("r_lerpframes", "r_lerpmodels");
  // An old Quake config's saved name and colours: `_cl_name` is the name, `_cl_color` both
  // colours as one number (shirt times 16 plus pants), so its config dresses you as it did.
  c.cvars().add_synonym("_cl_name", "name");
  c.cvars().add_synonym("port", "sv_port");          // the port the next game is served on
  c.cvars().add_synonym("hostname", "sv_hostname");  // the name the next game is served under
  if (c.cvars().find("sv_maxclients") != nullptr)    // the player count of the next game
    c.cvars().add_synonym("maxplayers", "sv_maxclients");
  // QuakeWorld's spellings of what every game shares (docs/porting-games.md § One name):
  c.cvars().add_synonym("scr_consize", "con_height");       // the console's share of the screen
  c.cvars().add_synonym("scr_conalpha", "con_bgalpha");     // its backdrop's opacity
  c.cvars().add_synonym("gl_consolefont", "con_font");      // its charset
  c.cvars().add_synonym("r_drawparticles", "r_particles");  // the specks (its rulesets lock it)
  // Its spellings of settings named on one pattern (M21g): the renderer's gl_ prefix and the held
  // weapon's family under r_viewmodel.
  for (const auto& [name, ours] :
       {std::pair{"gl_anisotropy", "r_anisotropy"}, std::pair{"gl_modulate", "r_modulate"},
        std::pair{"gl_picmip", "r_picmip"}, std::pair{"gl_texturemode", "r_texturemode"},
        std::pair{"r_drawviewmodel", "r_viewmodel"},
        std::pair{"r_viewmodelsize", "r_viewmodel_size"},
        std::pair{"r_viewmodellastfired", "r_viewmodel_lastfired"},
        std::pair{"cl_muzzleflash", "r_muzzleflash"},
        // the view's motion and tints are v_, the cameras watching others cam_
        std::pair{"cl_bob", "v_bob"}, std::pair{"cl_bobcycle", "v_bob_cycle"},
        std::pair{"cl_bobup", "v_bob_up"}, std::pair{"cl_bobhead", "v_bob_head"},
        std::pair{"cl_rollangle", "v_rollangle"}, std::pair{"cl_rollspeed", "v_rollspeed"},
        std::pair{"cl_bonusflash", "v_bonusflash"},
        std::pair{"gl_cshiftpercent", "v_cshiftpercent"}, std::pair{"gl_polyblend", "v_blend"},
        std::pair{"cl_hightrack", "cam_hightrack"}, std::pair{"mvd_autotrack", "cam_autotrack"},
        // the crosshair's family
        std::pair{"crosshairalpha", "crosshair_alpha"},
        std::pair{"crosshaircolor", "crosshair_color"},
        std::pair{"crosshairimage", "crosshair_image"},
        std::pair{"crosshairsize", "crosshair_size"}, std::pair{"cl_crossx", "crosshair_x"},
        std::pair{"cl_crossy", "crosshair_y"},
        // the client's: prediction's family, the flood guard, the demos' demo_
        std::pair{"cl_predict_buffer", "cl_predict_weapon_buffer"},
        std::pair{"cl_predict_weaponsound", "cl_predict_weapon_sound"},
        std::pair{"cl_solid_players", "cl_predict_solid"}, std::pair{"cl_democlock", "demo_clock"},
        std::pair{"cl_startupdemo", "demo_startup"}, std::pair{"mvd_info", "demo_info"},
        std::pair{"mvd_info_setup", "demo_info_setup"},
        std::pair{"mvd_info_show_header", "demo_info_header"},
        std::pair{"mvd_status", "demo_status"},
        // the screen's overlays scr_, the console's con_, the window's vid_, the mouse's m_,
        // the chat's sounds under s_chat
        std::pair{"timegraph", "scr_timegraph"}, std::pair{"r_netgraph", "scr_netgraph"},
        std::pair{"showpause", "scr_showpause"}, std::pair{"show_speed", "scr_showspeed"},
        std::pair{"con_notifylines", "con_notify_lines"},
        std::pair{"con_notifytime", "con_notify_time"},
        std::pair{"vid_minimize_on_focus_loss", "vid_minimize"},
        std::pair{"vid_vsync_lag_fix", "vid_vsync_lagfix"}, std::pair{"in_raw", "m_raw"},
        std::pair{"s_chat_custom", "s_chat"}})
    if (c.cvars().find(ours) != nullptr) c.cvars().add_synonym(name, ours);
  // Its weapon's place, "right down forward" in game units, over our three (its second word ours
  // turned over).
  if (c.cvars().find("r_viewmodel_x") != nullptr)
    c.cvars().add_split_synonym(
        "r_viewmodeloffset", {{"r_viewmodel_x", 1}, {"r_viewmodel_y", -1}, {"r_viewmodel_z", 1}});
  // Its switches named for what they turn off, ours for what they turn on: its 1 is our 0.
  for (const auto& [name, ours] :
       {std::pair{"cl_nopred", "cl_predict"}, std::pair{"cl_nopred_weapon", "cl_predict_weapon"},
        std::pair{"cl_nolerp", "r_lerpmove"}})
    if (c.cvars().find(ours) != nullptr)
      c.cvars().add_mapped_synonym(name, ours, {{"1", "0"}, {"0", "1"}});
  c.cvars().add_synonym("in_grab_windowed_mouse", "m_grab");  // the mouse kept in a window
  if (c.cvars().find("scr_showfps") != nullptr)               // the frame rate in a corner
    c.cvars().add_synonym("show_fps", "scr_showfps");
  c.add_command_synonym("vid_reload", "r_reload");      // the textures and models read again
  c.add_command_synonym("cl_demospeed", "demo_speed");  // a played demo's speed
  c.add_command(
      "_cl_color",
      "_cl_color <shirt*16+pants>: Sets both your colours as one number, the shirt times 16 plus "
      "the pants.",
      [](con::Console& k, const con::Args& a) {
        const auto colour = [&k](const char* name) {
          const con::Cvar* v = k.cvars().find(name);
          return v != nullptr ? std::atoi(v->value.c_str()) : 0;
        };
        if (a.size() < 2) {
          k.print("\"_cl_color\" is \"" +
                  std::to_string(colour("topcolor") * 16 + colour("bottomcolor")) + "\"");
          return;
        }
        const int n = static_cast<int>(std::atof(a[1].c_str()));
        k.cvars().set("topcolor", std::to_string(std::min((n >> 4) & 15, 13)), con::Source::local);
        k.cvars().set("bottomcolor", std::to_string(std::min(n & 15, 13)), con::Source::local);
      });
  c.set_command_related("_cl_color", "color");
  // What a player reads next after each of these (the Related line in their help).
  constexpr std::pair<const char*, const char*> kRelated[] = {
      {"b_switch", "w_switch"},
      {"w_switch", "b_switch"},
      {"topcolor", "bottomcolor color team"},
      {"bottomcolor", "topcolor color team"},
      {"fs_autoexec", "exec"},
      {"+voip", "sv_voip"}};
  for (const auto& [word, related] : kRelated) c.set_related(word, related);
}

}  // namespace shooters_edge::client
