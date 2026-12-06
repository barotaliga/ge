// The window's cvar layers and each classic game's own settings (cvar_layers.hpp).
//
// ge:summary The window's cvar layers: each game's own settings, the switch, the clashes printed
// ge:keywords cvar-layer game-cvars per-game-cvar same own clash game-switch crosshair
// ge:keywords vid_gamma s_volume gl_dynamic gl_lightmap cl_gun scr_centertime
// ge:keywords intensity gl_modulate gl_brightness cl_blend cl_entities cl_particles cl_lights
// ge:keywords cl_gibs cl_noglow logfile cl_disable_particles cl_disable_explosions
// ge:keywords cl_dlight_hacks cl_muzzlelight_time cl_muzzleflashes
// ge:keywords sshot_format sshot_dir image_jpeg_quality_level gl_screenshot_format
// ge:keywords gl_screenshot_quality gl_screenshot_template gl_screenshot_compression
// ge:keywords gl_partscale gl_partstyle gl_partshape gl_beamstyle gl_drawsky gl_bilerp_skies
// ge:keywords gl_saturation gl_invert gl_anisotropy gl_waterwarp gl_fog gl_bilerp_pics
// ge:keywords gl_gamma_scale_pics gl_modulate_world gl_modulate_entities gl_doublelight_entities
// ge:keywords gl_dotshading gl_coloredlightmaps cl_lerp_lightstyles cl_rollhack
// ge:keywords cl_smooth_explosions common-settings scr_consize scr_conalpha gl_consolefont
// ge:keywords r_drawparticles in_grab_windowed_mouse cl_net_clientport vid_reload gl_swapinterval
// ge:keywords chase_active chase_back vid_flip_on_switch v_damagecshift_frac
// ge:keywords gl_picmip gl_texturemode r_wallcolor r_floorcolor r_skycolor r_drawviewmodel
// ge:keywords r_viewmodelsize r_viewmodeloffset r_viewmodellastfired cl_muzzleflash cl_gunalpha
// ge:keywords cl_bob cl_bobcycle cl_bobup cl_rollangle cl_rollspeed gl_cshiftpercent gl_polyblend
// ge:keywords crosshairsize crosshaircolor cl_crossx cl_thirdperson cl_hightrack mvd_autotrack
// ge:skill console shooter
// ge:test tests/shooters_edge_cvar_layers_test.cpp
#include "shooters_edge/client/cvar_layers.hpp"

#include "shooters_edge/client/client_module.hpp"

#include "core/num_text.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/picture_files.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/sound/ambience.hpp"

#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <tuple>
#include <utility>
#include <vector>

namespace shooters_edge::client {

namespace con = ge::console;

namespace {

// THE FIRST CLASSIC GAME: every name it shares with the layers under it means there what it means
// in the game (its crosshair: 0 none, 1 its own +, 2 a dot, as the engine's marks begin), so it has
// no settings of its own yet, and its crosshair numbers the engine's marks. Its spelling of the
// lens, `fov`, is one name in every game (90 in both); `cvar_reset` is `reset`, `viewalias` is
// `alias`. `cl_novweps` keeps its servers from showing the weapons players carry (the connect
// leaves the visible weapons' bit out: q1/net/qw_remote.cpp). Its servers' switch rules, `w_switch`
// and `b_switch`, are user info a server reads on a pickup (the Quake II has none). Its weapon's
// `r_viewmodel_size`, `r_viewmodeloffset` (its "right down forward" over r_viewmodel_x/y/z) and
// `r_viewmodel_lastfired` (a recording's weapon the one that last fired). Its `r_lerpframes` (the
// models' and the held weapon's frames blended) is `r_lerpmodels`. The held weapon's place, size,
// lens and see-through, every classic game's (docs/porting/settings.md § The common names).
void add_shared_gun_cvars(con::Cvars& v, const GameBindings& b) {
  // The weapon's depth (QuakeWorld's spelling of it).
  const con::CvarSpec size{
      .name = "r_viewmodel_size",
      .fallback = "1",
      .flags = con::kArchive,
      .help =
          "How long the held weapon looks: under 1 it is squashed toward "
          "you.",
      .min = 0,
      .max = 1,
      .values = "1: its full length (the default); 0..1: down to half as long"};
  // A recording's weapon: the one that last fired, kept while the player flicks through others.
  const con::CvarSpec last_fired{
      .name = "r_viewmodel_lastfired",
      .fallback = "0",
      .flags = con::kArchive,
      .help =
          "Whether a recording played back shows the weapon last fired while the player "
          "looks through others.",
      .kind = con::CvarKind::boolean,
      .values =
          "0: the weapon held (the default); 1: the weapon that last fired, until another "
          "one fires"};
  if (b.view != nullptr) {
    v.bind(size, &b.view->size);
    v.bind(last_fired, &b.view->last_fired);
  } else {
    v.add(size);
    v.add(last_fired);
  }
  const con::CvarSpec gun_alpha{
      .name = "r_viewmodel_alpha",
      .fallback = "1",
      .flags = con::kArchive,
      .help = "How solid the held weapon is drawn.",
      .min = 0,
      .max = 1,
      .values = "1: solid (the default); 0.1..0.9: see-through; 0: not seen"};
  if (b.view != nullptr)
    v.bind(gun_alpha, &b.view->alpha);
  else
    v.add(gun_alpha);
}

void add_first(con::Console& c, const GameBindings& b) {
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
  if (b.menu != nullptr) {  // and ui_scale, ui_sortservers, ui_pingrate: the menus by the window
    b.menu->menu_scale() = 0;
    b.menu->servers().game_sort = shooters_edge::menu::ServersPage::kNoGameSort;
    b.menu->servers().game_ping_rate = -1;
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
  // Its ambience of water and sky (sound/ambience.hpp): how loud, and how fast it swells and fades.
  c.cvars().bind({.name = "ambient_level",
                  .fallback = "0.3",
                  .help = "How loud the water and wind around you sound.",
                  .kind = con::CvarKind::number,
                  .min = 0,
                  .max = 1,
                  .values = "0: silent; 0..1: that share of full (0.3 the default)",
                  .related = "ambient_fade"},
                 &ambient_settings().level);
  c.cvars().bind({.name = "ambient_fade",
                  .fallback = "100",
                  .help = "How fast the water and wind swell and fade as you move, in 255ths of "
                          "full a second.",
                  .kind = con::CvarKind::number,
                  .min = 1,
                  .max = 10000,
                  .values = "1..10000: that fast (100 the default: silence to full in 2.55 s)",
                  .related = "ambient_level"},
                 &ambient_settings().fade);
  c.cvars().bind({.name = "s_level_sounds",
                  .fallback = "1",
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
  if (b.noskins != nullptr) *b.noskins = 0;              // its figures are its own (choose_figure)
  c.cvars().add_synonym("_snd_mixahead", "s_mixahead");  // its spelling (client/room_ear.hpp)
  c.cvars().add_synonym("ignore_qtv", "ignore_tv");      // its spelling of the TV viewers' chat
  c.cvars().add_synonym("cl_chatmode", "con_chat");      // what a typed line is: command or chat
  c.cvars().add_synonym("sshot_format", "scr_format");   // its spellings of the screenshot's
  c.cvars().add_synonym("sshot_dir", "scr_folder");      // format, folder and JPEG quality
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
  // Its spellings of settings named on one pattern (M21g): the renderer's gl_ prefix, the flat
  // walls' and fast sky's colours, and the held weapon's family under r_viewmodel.
  for (const auto& [name, ours] :
       {std::pair{"gl_anisotropy", "r_anisotropy"}, std::pair{"gl_modulate", "r_modulate"},
        std::pair{"gl_picmip", "r_picmip"}, std::pair{"gl_texturemode", "r_texturemode"},
        std::pair{"r_wallcolor", "r_drawflat_wall"}, std::pair{"r_floorcolor", "r_drawflat_floor"},
        std::pair{"r_skycolor", "r_fastsky_color"}, std::pair{"r_drawviewmodel", "r_viewmodel"},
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
        std::pair{"cl_solid_players", "cl_predict_solid"},
        std::pair{"cl_fp_messages", "cl_floodprot_messages"},
        std::pair{"cl_fp_persecond", "cl_floodprot_persecond"},
        std::pair{"cl_democlock", "demo_clock"}, std::pair{"cl_democlock_x", "demo_clock_x"},
        std::pair{"cl_democlock_y", "demo_clock_y"}, std::pair{"cl_startupdemo", "demo_startup"},
        std::pair{"mvd_info", "demo_info"}, std::pair{"mvd_info_setup", "demo_info_setup"},
        std::pair{"mvd_info_show_header", "demo_info_header"},
        std::pair{"mvd_info_x", "demo_info_x"}, std::pair{"mvd_info_y", "demo_info_y"},
        std::pair{"mvd_status", "demo_status"}, std::pair{"mvd_status_x", "demo_status_x"},
        std::pair{"mvd_status_y", "demo_status_y"},
        // the screen's overlays scr_, the console's con_, the window's vid_, the mouse's m_,
        // the chat's sounds under s_chat
        std::pair{"timegraph", "scr_timegraph"}, std::pair{"graphheight", "scr_debuggraph_height"},
        std::pair{"r_netgraph", "scr_netgraph"}, std::pair{"showpause", "scr_showpause"},
        std::pair{"show_speed", "scr_showspeed"}, std::pair{"con_notifylines", "con_notify_lines"},
        std::pair{"con_notifytime", "con_notify_time"},
        std::pair{"vid_minimize_on_focus_loss", "vid_minimize"},
        std::pair{"vid_vsync_lag_fix", "vid_vsync_lagfix"},
        std::pair{"vid_vsync_lag_tweak", "vid_vsync_lagfix_spare"}, std::pair{"in_raw", "m_raw"},
        std::pair{"s_chat_custom", "s_chat"}, std::pair{"s_mm1_file", "s_chat_all"},
        std::pair{"s_mm1_volume", "s_chat_all_volume"}, std::pair{"s_mm2_file", "s_chat_team"},
        std::pair{"s_mm2_volume", "s_chat_team_volume"},
        std::pair{"s_otherchat_file", "s_chat_other"},
        std::pair{"s_otherchat_volume", "s_chat_other_volume"},
        std::pair{"s_spec_file", "s_chat_spec"}, std::pair{"s_spec_volume", "s_chat_spec_volume"}})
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
  c.cvars().add_synonym("cl_net_clientport", "net_clientport");  // the client's own port
  c.cvars().add_synonym("in_grab_windowed_mouse", "m_grab");     // the mouse kept in a window
  if (c.cvars().find("scr_showfps") != nullptr)                  // the frame rate in a corner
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
  c.cvars().add({.name = "cl_novweps",
                 .fallback = "0",
                 .flags = con::kArchive,
                 .help = "Whether you tell servers not to show the weapons players carry.",
                 .kind = con::CvarKind::boolean,
                 .values = "0: they may (the default); 1: they show none, from the next connect",
                 .related = "r_drawvweps"});
  c.cvars().add({.name = "cl_pext_weaponprediction",
                 .fallback = "1",
                 .flags = con::kArchive,
                 .help = "Whether you ask servers for your weapon's state, so your shots show "
                         "as you fire.",
                 .kind = con::CvarKind::boolean,
                 .values = "1: ask (the default); 0: don't, from the next connect"});
  c.cvars().add({.name = "cl_pext_lagteleport",
                 .fallback = "1",
                 .flags = con::kArchive,
                 .help = "Whether the moves you made before a server's turn reached you go where "
                         "you now face, so a teleporter never walks you the old way.",
                 .kind = con::CvarKind::boolean,
                 .values = "1: they do, on servers that offer it (the default); 0: they go the old "
                           "way for a moment, from the next connect"});
  c.cvars().add({.name = "cl_native",
                 .fallback = "1",
                 .flags = con::kArchive,
                 .help = "Whether you join our own servers through the engine's secure link, "
                         "the game the same either way.",
                 .kind = con::CvarKind::boolean,
                 .values = "1: through the link where a server offers it (the default); 0: the "
                           "classic way, from the next connect",
                 .related = "connect"});
  for (const auto& [name, help] :
       {std::pair{"w_switch", "The best weapon a server may switch you to on picking one up."},
        std::pair{"b_switch",
                  "The best weapon a server may switch you to on picking up a "
                  "backpack."}})
    c.cvars().add({.name = name,
                   .fallback = "",
                   .flags = con::kArchive | con::kUserInfo,
                   .help = help,
                   .kind = con::CvarKind::text,
                   .values = "\"\": the server's own rule (the default); 1..8: up to that weapon's "
                             "number"});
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

struct GameRows {
  std::string_view game;  // the game profile's id
  void (*add)(con::Console&, const GameBindings&);
};
constexpr GameRows kGameCvars[] = {{"q1", add_first}};

}  // namespace

std::string auto_gender(std::string_view skin) {
  std::string figure(skin.substr(0, skin.find('/')));
  for (char& ch : figure)
    if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
  if (figure == "male" || figure == "cyborg") return "male";
  if (figure == "female" || figure == "crackhor") return "female";
  return "none";
}

std::string game_layer(std::string_view game_id) { return "game:" + std::string(game_id); }

bool is_game_layer(std::string_view layer) { return layer.starts_with("game:"); }

std::string game_scope(const profiles::GameProfile& game) {
  const ge::classic::content::Profile* row = ge::classic::content::find_profile(game.id);
  return con::lower(row != nullptr ? row->base_dir : game.id);
}

void without_game_cvars(con::Console& c, GameCvarValues& v, const profiles::GameProfile& game,
                        const GameBindings& b, const std::function<void()>& run) {
  // The game's own settings' values (not a `same` one's: that is the series' setting).
  std::vector<std::pair<std::string, std::string>> kept;
  for (const con::Cvar* cv : c.cvars().sorted())
    if (cv->layer == v.layer &&
        (cv->earlier.empty() || cv->earlier.back().how != con::Overlap::same))
      kept.emplace_back(cv->name, cv->value);
  if (!v.layer.empty()) c.drop_layer(v.layer);
  run();
  add_game_cvars(c, v, game, b);
  for (const auto& [name, value] : kept) c.cvars().set(name, value, con::Source::local);
}

void add_game_cvars(con::Console& c, GameCvarValues& v, const profiles::GameProfile& game,
                    const GameBindings& b) {
  v.layer = game_layer(game.id);
  c.cvars().set_scope(game_scope(game));  // its own values over the common ones (cvar.hpp)
  if (c.cvars().find("cl_beginmapcmd") == nullptr) {  // every game's session cvars, once
    con::CvarLayer classic(c.cvars(), kLayerClassic);
    add_shared_session_cvars(c.cvars(), v.session);
    add_shared_gun_cvars(c.cvars(), b);
    // the 2D switch and the graph along the bottom (screen_2d.hpp)
    add_screen_2d_cvars(c.cvars(), v.screen_2d);
  }
  con::CvarLayer layer(c.cvars(), v.layer);
  if (b.chat != nullptr) b.chat->named_sound.clear();  // only Quake II's cl_chat_sound sets it
  if (b.console_view != nullptr) {  // only Quake II's con_auto_chat and stamps set them
    b.console_view->game_chat = -1;
    b.console_view->stamps = false;
    b.console_view->list_mode = -1;  // our own Tab
  }
  {  // only Quake II's cvars set them; what the frames saw is kept
    Session fresh;
    fresh.joined = v.session.joined;
    fresh.map = v.session.map;
    fresh.begin_cmd = v.session.begin_cmd;  // the map commands are every game's (classic layer)
    fresh.change_cmd = v.session.change_cmd;
    fresh.disconnect_cmd = v.session.disconnect_cmd;
    fresh.grab = v.session.grab;  // m_grab is every game's too, and the camera behind you
    fresh.third_person = v.session.third_person;
    fresh.third_angle = v.session.third_angle;
    fresh.third_range = v.session.third_range;
    fresh.dist = v.session.dist;
    v.session = fresh;
  }
  if (b.view != nullptr) {  // gun_next, gun_prev and gun_model over the game's own weapons
    b.view->gun_frame = 0;
    b.view->gun_model = -1;
    shooters_edge::view::add_gun_commands(c, *b.view, game.held_weapons);
  }
  if (!v.log) v.log = std::make_shared<ConsoleLog>();
  v.log->mode = 0;  // Quake II's logfile and the rest; its file closed by the next line printed
  v.log->flush = 0;
  if (!v.log_hooked && c.sink()) {
    v.log_hooked = true;
    c.set_sink([&c, log = v.log, before = c.sink()](std::string_view line) {
      if (log->mode > 0 || log->file->file != nullptr)  // its opening or closing shown first
        console_log_line(*log, c.search_path().empty() ? "." : c.search_path().front(), line,
                         std::time(nullptr), before);
      before(line);
    });
  }
  if (b.controls != nullptr)  // m_accel counts a millisecond unless the game reads it otherwise
    b.controls->mouse.rule = ge::shooter::AccelRule::per_ms;
  GameBindings bound = b;
  // Every other game's own screen settings, and the rules' view, back to their defaults: the
  // loaded game's own (if it has them) are bound again below.
  for (const std::unique_ptr<GameScreen>& s : v.screens)
    if (game.id != s->module->id) s->set_aside();
  v.rules_view = RulesView{};
  con::set_game_key_names(nullptr);  // a game's own key names, set again by its module's cvars
  c.on_unbound_key(nullptr);         // and its line for a key no bind takes
  for (const GameRows& row : kGameCvars)
    if (row.game == game.id) row.add(c, bound);
  if (const ClientModule* m = client_module(game.id); m != nullptr && m->add_cvars != nullptr)
    m->add_cvars(c, v, bound);   // a game module's own settings
  if (b.crosshair != nullptr) {  // crosshair_image's picture read again from this game's files
    if (b.files != nullptr) add_crosshair_reader(*b.crosshair, *b.files);
    b.crosshair->picture_of.clear();
  }
}

int switch_game_cvars(con::Console& c, GameCvarValues& v, const profiles::GameProfile& now,
                      const GameBindings& b) {
  const int moved = v.layer.empty() ? 0 : c.drop_layer(v.layer);
  const size_t before = c.cvars().size() + c.cvars().synonyms().size();
  add_game_cvars(c, v, now, b);
  return moved + static_cast<int>(c.cvars().size() + c.cvars().synonyms().size() - before);
}

}  // namespace shooters_edge::client
