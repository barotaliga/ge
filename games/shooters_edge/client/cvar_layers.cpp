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

#include "classic/content/profile.hpp"
#include "core/num_text.hpp"
#include "shooters_edge/client/picture_files.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/q2/client/q2_session.hpp"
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

// Quake II's effect switches (classic/q2_fx_switches.hpp) on `v`, bound to `x`.
void add_q2_fx_cvars(con::Cvars& v, ge::classic::Q2FxSwitches& x) {
  v.bind({.name = "cl_disable_particles",
          .fallback = "0",
          .flags = con::kArchive,
          .help = "Which specks are left out, as a sum.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 63,
          .values = "0: none (the default); add 1 a grenade's explosion, 2 a grenade's trail, 4 a "
                    "rocket's explosion, 8 a rocket's trail, 16 blood, 32 a blaster bolt's trail"},
         &x.no_particles);
  v.bind({.name = "cl_disable_explosions",
          .fallback = "0",
          .flags = con::kArchive,
          .help = "Which explosions' balls of fire are left out, as a sum (their light stays).",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 3,
          .values = "0: none (the default); add 1 a grenade's, 2 a rocket's"},
         &x.no_explosions);
  v.bind({.name = "cl_dlight_hacks",
          .fallback = "0",
          .flags = con::kArchive,
          .help = "Changes to the lights the shots and explosions give, as a sum.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 7,
          .values = "0: none (the default); add 2 for explosions lighting half as far, 4 for no "
                    "light from a machine gun's or a chain gun's flash",
          .related = "cl_muzzlelight_time gl_dlight_falloff"},
         &x.light_hacks);
  v.bind({.name = "cl_muzzlelight_time",
          .fallback = "16",
          .flags = con::kArchive,
          .help = "How long a gun's flash lights the room, in milliseconds.",
          .min = 0,
          .max = 1000,
          .values = "16: the default; 0: no light; 1..1000: that long, the light fading over it",
          .related = "cl_muzzleflashes cl_dlight_hacks"},
         &x.muzzle_light_ms);
  v.bind({.name = "cl_muzzleflashes",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Whether fire shows at the guns of other players and monsters as they shoot.",
          .kind = con::CvarKind::boolean,
          .values = "1: it shows (the default); 0: only their light",
          .related = "cl_muzzlelight_time"},
         &x.muzzle_models);
  v.bind({.name = "cl_footsteps",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Whether you hear the players' footsteps.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 2,
          .values = "1: you do (the default); 0: none; 2: the same as 1, the game's own four "
                    "steps",
          .related = "g_footsteps"},
         &x.footsteps);
  v.bind({.name = "s_ambient",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Which of the sounds that go round and round as things move are heard.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 3,
          .values = "1: all of them (the default); 0: none; 2: only those of a thing you can "
                    "see; 3: only your own",
          .related = "al_merge_looping"},
         &x.ambient);
  v.bind({.name = "al_merge_looping",
          .fallback = "1",
          .help = "Whether many things making the same looping sound are heard as one sound, so "
                  "they are not louder together than the game meant.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 2,
          .values = "1: merged, except with headphone sound (the default); 0: each heard on its "
                    "own; 2: always merged",
          .related = "s_ambient"},
         &x.merge_looping);
  v.bind({.name = "cl_railtrail_type",
          .fallback = "0",
          .flags = con::kArchive,
          .help = "How a railgun's shot is drawn.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 2,
          .values = "0: the game's own trail of specks (the default); 1: a beam; 2: a beam with a "
                    "line spiralling round it"},
         &x.rail_type);
  v.bind({.name = "cl_railtrail_time",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Seconds a railgun's beam takes to fade.",
          .kind = con::CvarKind::number,
          .min = 0,
          .max = 10,
          .values = "0..10: seconds (1 the default)"},
         &x.rail_time);
  v.bind({.name = "cl_railcore_color",
          .fallback = "red",
          .flags = con::kArchive,
          .help = "The colour of a railgun's beam.",
          .kind = con::CvarKind::text,
          .values = "a colour's name (red the default; black, green, yellow, blue, cyan, "
                    "magenta, white) or #rgb or #rrggbb"},
         &x.core_colour);
  v.bind({.name = "cl_railcore_width",
          .fallback = "2",
          .flags = con::kArchive,
          .help = "How wide a railgun's beam is.",
          .kind = con::CvarKind::number,
          .min = 0,
          .max = 64,
          .values = "0..64: the game's units (2 the default)"},
         &x.core_width);
  v.bind({.name = "cl_railspiral_color",
          .fallback = "blue",
          .flags = con::kArchive,
          .help = "The colour of the line spiralling round a railgun's beam.",
          .kind = con::CvarKind::text,
          .values = "a colour's name (blue the default; black, red, green, yellow, cyan, "
                    "magenta, white) or #rgb or #rrggbb"},
         &x.spiral_colour);
  v.bind({.name = "cl_railspiral_radius",
          .fallback = "3",
          .flags = con::kArchive,
          .help = "How far the spiralling line keeps from a railgun's beam.",
          .kind = con::CvarKind::number,
          .min = 0,
          .max = 64,
          .values = "0..64: the game's units (3 the default)"},
         &x.spiral_radius);
  v.bind({.name = "cl_hit_markers",
          .fallback = "2",
          .flags = con::kArchive,
          .help = "What shows when your shot hurts someone, on servers that tell.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 2,
          .values = "2: a red mark at the centre and a sound (the default); 1: the mark alone; "
                    "0: nothing",
          .related = "scr_hit_marker_time"},
         &x.hit_markers);
  v.bind({.name = "scr_hit_marker_time",
          .fallback = "500",
          .flags = con::kArchive,
          .help = "Milliseconds the hit mark takes to fade.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 10000,
          .values = "500: the default; 0: no mark; 1..10000: that many milliseconds",
          .related = "cl_hit_markers"},
         &x.hit_marker_ms);
  // The picture's switches: none saved in the config, as the game keeps them.
  v.bind({.name = "gl_partscale",
          .fallback = "2",
          .help = "How big the specks are; the far ones are drawn larger, so they still show.",
          .kind = con::CvarKind::number,
          .min = 0,
          .max = 100,
          .values = "2: the default; a number: that size, twice the default at 4",
          .related = "gl_partshape gl_partstyle"},
         &x.part_scale);
  v.bind({.name = "gl_partstyle",
          .fallback = "0",
          .help = "How the specks lie over what is behind them.",
          .kind = con::CvarKind::boolean,
          .values = "0: laid over it (the default); 1: added to it, so they glow",
          .related = "gl_partscale gl_partshape"},
         &x.additive_parts);
  v.bind({.name = "gl_partshape",
          .fallback = "0",
          .help = "The specks' shape.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 2,
          .values = "0: a soft round dot (the default); 1: a hard square; 2: a sharp round dot",
          .related = "gl_partscale gl_partstyle"},
         &x.part_shape);
  v.bind({.name = "gl_beamstyle",
          .fallback = "0",
          .help = "How the lasers and the railgun's beam are drawn.",
          .kind = con::CvarKind::boolean,
          .values = "0: a soft glowing strip (the default); 1: a plain solid tube",
          .related = "r_beams"},
         &x.round_beams);
  v.bind({.name = "gl_drawsky",
          .fallback = "1",
          .help = "Whether the sky is drawn.",
          .kind = con::CvarKind::boolean,
          .values = "1: the sky (the default); 0: solid black",
          .related = "r_skyname"},
         &x.draw_sky);
  v.bind({.name = "gl_bilerp_skies",
          .fallback = "1",
          .help = "Whether the sky is smoothed.",
          .kind = con::CvarKind::boolean,
          .values = "1: smoothed (the default); 0: sharp pixels"},
         &x.smooth_sky);
  v.bind({.name = "gl_saturation",
          .fallback = "1",
          .help = "How much colour the walls and floors keep.",
          .kind = con::CvarKind::number,
          .min = 0,
          .max = 1,
          .values = "1: as painted (the default); 0..1: that share of it; 0: grey",
          .related = "gl_coloredlightmaps"},
         &x.saturation);
  v.bind({.name = "gl_invert",
          .fallback = "0",
          .help = "Whether the walls and floors are drawn as a negative.",
          .kind = con::CvarKind::boolean,
          .values = "0: as painted (the default); 1: their colours inverted",
          .related = "gl_saturation"},
         &x.invert);
  v.bind({.name = "gl_waterwarp",
          .fallback = "0",
          .help = "Whether the view ripples while you are under water, slime or lava.",
          .kind = con::CvarKind::boolean,
          .values = "0: still (the default); 1: it ripples",
          .related = "r_waterwarp"},
         &x.water_warp);
  v.bind({.name = "gl_fog",
          .fallback = "1",
          .help = "Whether fog is drawn.",
          .kind = con::CvarKind::boolean,
          .values = "1: the fog the map or the fog command sets (the default); 0: none at all",
          .related = "r_fog"},
         &x.fog);
  // The light on the walls and the models.
  for (const auto& [name, help, field] :
       {std::tuple{"gl_modulate_world", "How bright the walls' light is, times r_modulate.",
                   &x.modulate_world},
        std::tuple{"gl_modulate_entities",
                   "How bright the light on the players, monsters and items is, times r_modulate.",
                   &x.modulate_entities}})
    v.bind({.name = name,
            .fallback = "1",
            .help = help,
            .kind = con::CvarKind::number,
            .min = 0,
            .max = 1000000,
            .values = "1: the default; a number: that many times as bright"},
           field);
  v.bind({.name = "gl_doublelight_entities",
          .fallback = "1",
          .help = "Whether the players, monsters and items take r_modulate's light twice.",
          .kind = con::CvarKind::boolean,
          .values = "1: twice, as the game always drew them (the default); 0: once"},
         &x.double_light);
  v.bind({.name = "gl_dotshading",
          .fallback = "1",
          .help = "Whether the players, monsters and items are shaded brighter on one side.",
          .kind = con::CvarKind::boolean,
          .values = "1: shaded (the default); 0: lit evenly all round",
          .related = "gl_shadows"},
         &x.dot_shading);
  v.bind({.name = "gl_coloredlightmaps",
          .fallback = "1",
          .help = "How much colour the walls' light keeps.",
          .kind = con::CvarKind::number,
          .min = 0,
          .max = 1,
          .values = "1: its colours (the default); 0..1: that share; 0: white light",
          .related = "gl_saturation"},
         &x.lightmap_saturation);
  v.bind({.name = "cl_lerp_lightstyles",
          .fallback = "0",
          .help = "Whether flickering and pulsing lights change smoothly.",
          .kind = con::CvarKind::boolean,
          .values = "0: in steps, ten a second (the default); 1: smoothly"},
         &x.lerp_styles);
  v.bind({.name = "cl_rollhack",
          .fallback = "1",
          .help = "Which way the other players lean as they run sideways.",
          .kind = con::CvarKind::boolean,
          .values = "1: away from the way they move, as the game always drew it (the default); "
                    "0: into it",
          .related = "run_roll"},
         &x.roll_hack);
  v.bind({.name = "gl_dlight_falloff",
          .fallback = "1",
          .help = "Whether the edge of a flash's or a rocket's light on the walls is soft.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 1,
          .values = "1: it fades out (the default); 0: a hard edge",
          .related = "r_dynamic"},
         &x.dlight_falloff);
  v.bind({.name = "cl_smooth_explosions",
          .fallback = "1",
          .help = "Whether explosions fade smoothly, or move on frame by frame, ten a second.",
          .kind = con::CvarKind::boolean,
          .values = "1: smoothly (the default); 0: frame by frame",
          .related = "r_explosions"},
         &x.smooth_explosions);
}

// THE FIRST CLASSIC GAME: every name it shares with the layers under it means there what it means
// in the game (its crosshair: 0 none, 1 its own +, 2 a dot, as the engine's marks begin), so it has
// no settings of its own yet, and its crosshair numbers the engine's marks. Its spelling of the
// lens, `fov`, is one name in every game (90 in both); `cvar_reset` is `reset`, `viewalias` is
// `alias`. `cl_novweps` keeps its servers from showing the weapons players carry (the connect
// leaves the visible weapons' bit out: net/qw_remote.cpp). Its servers' switch rules, `w_switch`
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
  if (b.mouse != nullptr) b.mouse->per_frame = false;    // m_accel: counts a millisecond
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
  if (b.music != nullptr) {             // its ogg_enable, ogg_shuffle and ogg_menu_track set aside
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
  // Its glow discs for the moment's lights (classic/flash_blend.hpp). Off by default, where the
  // game's GL client had them on: the moment's lights light the walls here, as the game's own
  // software picture lit them; never saved.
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
  if (b.noskins != nullptr) *b.noskins = 0;  // its figures are its own (choose_figure)
  if (b.screen != nullptr) {  // Quake II's view and 2D settings set aside, the shared ones kept
    const Screen2D shared = *b.screen;
    *b.screen = Q2Screen{};
    static_cast<Screen2D&>(*b.screen) = shared;
  }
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
  c.cvars().add_synonym("cl_sbar", "hud_sbar");     // QuakeWorld's old bar (1) or see-through (0)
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
        std::pair{"cl_nolerp", "cl_lerp"}})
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

// QUAKE II (porting/shooters-edge/cvar-meanings.md):
// - `crosshair` is its own: 0 none, 1 to 3 its own pictures (ch1, ch2, ch3), never the engine's
//   marks, so a Quake II player's config keeps its crosshair;
// - `scr_centertime` is the same setting, 2.5 seconds by default where Quake's is 2, and
//   `cl_timeout` 120 where Quake's is 60;
// - its own spellings of settings we have under Quake's names, the same thing in each:
//   `vid_gamma` (`gamma`: higher darker in both), `s_volume` (`volume`), `con_alpha`
//   (`con_bgalpha`), `gl_dynamic` (`r_dynamic`), `gl_lightmap` (`r_lightmap`),
//   `cl_vwep` (`r_drawvweps`: the weapon a figure carries, 1 in both), and its crosshair's `ch_x`,
//   `ch_y` (`crosshair_x`, `crosshair_y`), `ch_scale` (`crosshair_size`) and `ch_alpha`
//   (`crosshair_alpha`); its own `ch_red`, `ch_green`, `ch_blue` and `ch_health` colour it;
//   `netgraph` (`scr_netgraph`) and `ogg_volume` (`bgmvolume`); its
//   `ogg_enable` is the music's switch (`cd on|off`); `ogg` its spelling of `music`;
// - the move keys' speeds are the same settings, 200 walking by default where Quake's
//   are 400 (Quake II has no back speed of its own: `cl_backspeed` keeps the forward's 200);
// - its player's user info: `hand`, `gender` and `gender_auto`; its own `m_accel` (per frame);
//   `cl_nolerp` (our `cl_lerp` the other way round) and `cl_predict_crouch` (the eye's height
//   predicted with the moves; Quake never ducks);
// - its weapon's place and lens: `cl_gun_x/y/z` and `cl_gunfov`, its spellings of ours
//   (`r_viewmodel_fov` 90 by default while it is loaded); its own `cl_gun`, the weapon drawn and
//   its side (`hand` 1 or `cl_gun` 3 draw it mirrored on the left);
// - its own `cl_maxfps`, the moves a second (ours, the frame cap, set aside while it is loaded),
//   and `r_maxfps`, the frame cap, kept with its own settings;
// - the maps' light: `intensity` and `gl_brightness` (Quake's stay 2 and 0; `r_modulate`, the
//   lightmaps' scale, is every game's: the classic look's);
// - `r_anisotropy` the classic look's, 1 (none) by default where Quake's is 0 (the renderer's
//   own); `gl_swapinterval` its spelling of `vid_vsync`, `demo` its spelling of `playdemo`,
//   `maxclients` of `sv_maxclients`;
// - its chat: its own `cl_chat_sound` (one sound by number or name) and `con_auto_chat` (2 says a
//   typed line to the team, where our `con_chat` 2 tells a command by its first word);
// - its view and 2D (q2_view.hpp): `scr_scale`, `scr_alpha`, the lag graph's
//   `scr_lag_*`, `cl_adjustfov`, `uf`, `cl_kickangles`; and `s_underwater` the same setting as
//   Quake's (room_ear.hpp), on by default where Quake's is off;
// - its browsers: `ui_sortdemos` (`menu_demo_sort`, by name by default where ours lists the newest
//   first) and `ui_colorservers` (`sb_colorservers`); its own `ui_sortservers` (one column either
//   way, in place of `sb_sortservers`) and `ui_pingrate` (from `rate`, in place of
//   `sb_infospersec`); `ui_scale`, the menus' size; `al_device` its spelling of `s_device`;
// - its words for the menu's pages (`menu_savegame`, `menu_loadgame`, `menu_startserver`...: its
//   default F2, F3 and F5 keys run them), spellings of ours.
void add_q2(con::Console& c, const GameBindings& b) {
  con::Cvars& v = c.cvars();
  // Its whole set of configs run again on a game change (client/install_configs.cpp's
  // run_game_settings), autoexec.cfg after config.cfg.
  // Joining an IPv6 server (net/qw_remote.cpp's `own_v6`), the socket on `net_ip6`'s address.
  v.add({.name = "net_ipv6",
         .fallback = "1",
         .help = "Whether the client may join a server by an IPv6 address.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 2,
         .values = "0: IPv4 only; 1: IPv6 too (the default); 2: the same"});
  v.add({.name = "net_ip6",
         .fallback = "",
         .help = "The IPv6 address on this computer the client sends from when it joins by IPv6.",
         .kind = con::CvarKind::text,
         .values = "\"\": any of them (the default); ADDRESS: that one",
         .related = "net_ip net_port"});
  v.add({.name = "fs_autoexec",
         .fallback = "1",
         .help = "Whether autoexec.cfg runs again after config.cfg when another game is loaded.",
         .kind = con::CvarKind::boolean,
         .values = "0: config.cfg alone; 1: autoexec.cfg and postexec.cfg after it (the default)"});
  // Its `m_accel` adds the frame's counts times the setting (held within 0..1), no time in it.
  if (b.mouse != nullptr) b.mouse->per_frame = true;
  if (b.crosshair != nullptr) {
    b.crosshair->pictures = true;
    v.bind({.name = "crosshair",
            .fallback = "1",
            .flags = con::kArchive,
            .help = "The crosshair: one of the game's own pictures.",
            .kind = con::CvarKind::integer,
            .min = 0,
            .max = 3,
            .values = "0: none; 1, 2, 3: the game's crosshair pictures (1 the default)",
            .overlap = con::Overlap::own},
           &b.crosshair->mark);
  }
  // The maps' light, as its own renderer works it out: a wall shows its painted colour times its
  // light / 255 plus gl_brightness, times r_modulate (the classic look's), times intensity (2: a
  // light of 128 shows the colour as painted).
  if (b.light_intensity != nullptr)
    v.bind({.name = "intensity",
            .fallback = "2",
            .flags = con::kArchive,
            .help = "How bright the walls are lit: their light times this.",
            .min = 1,
            .max = 5,
            .values = "1..5: 2 the default, as the maps were lit; 3 a third brighter again",
            .related = "gl_brightness r_modulate"},
           b.light_intensity);
  if (b.light_lift != nullptr)
    v.bind({.name = "gl_brightness",
            .fallback = "0",
            .flags = con::kArchive,
            .help = "Light added to every wall, so the darkest corners show.",
            .min = -1,
            .max = 1,
            .values = "-1..1: 0 the default; 0.1 to 0.3 lifts the dark corners",
            .related = "intensity gamma"},
           b.light_lift);
  v.add({.name = "r_anisotropy",  // the classic look's (classic/app/look.cpp): none by default
         .fallback = "1",
         .flags = con::kArchive,
         .help = "How sharp the textures stay on surfaces seen at a slant, when they are smoothed.",
         .min = 0,
         .max = 16,
         .values = "1: off (the default); 2..16: that many samples, sharper; 0: the renderer's own",
         .overlap = con::Overlap::same,
         .related = "r_texturemode r_picmip"});
  v.add({.name = "v_damagecshift_frac",  // the classic look's: a frame here, flat in Quake
         .fallback = "0.2",
         .flags = con::kArchive,
         .help = "How deep a hit's flash reaches in from the screen's edges, so the middle stays "
                 "clear.",
         .kind = con::CvarKind::number,
         .min = 0,
         .max = 0.5,
         .values = "0.2: a frame a fifth of the screen's shorter side deep (the default); "
                   "0..0.5: that share, fading inward; 0: over the whole view",
         .overlap = con::Overlap::same});
  if (v.find("vid_vsync") != nullptr)  // the window's (platform/pacing.cpp)
    v.add_synonym("gl_swapinterval", "vid_vsync");
  if (c.has_command("playdemo")) c.add_command_synonym("demo", "playdemo");  // its demo's name
  if (v.find("sv_maxclients") != nullptr)  // the player count of the next game, its spelling
    v.add_synonym("maxclients", "sv_maxclients");
  v.add_synonym("cheats", "sv_cheats");  // its spelling: the cheats its own server allows
  v.add({.name = "rate",  // the bytes a second its servers may send: more than Quake's
         .fallback = "15000",
         .flags = con::kArchive | con::kUserInfo,
         .help = "How many bytes a second a joined server may send you.",
         .kind = con::CvarKind::integer,
         .min = 500,
         .max = 1000000,
         .values = "500..1000000: that many bytes a second, held to the server's own bounds "
                   "(15000 the default)",
         .overlap = con::Overlap::same,
         .related = "cl_c2spps"});
  v.add({.name = "cl_timeout",  // Quake II's servers are waited for longer
         .fallback = "120",
         .flags = con::kArchive,
         .help = "How long a joined server may send nothing before you leave it, in seconds.",
         .min = 0,
         .max = 86400,
         .values = "0: never; 1..86400: that many seconds (120 the default)",
         .overlap = con::Overlap::same,
         .related = "connect"});
  v.add({.name = "m_side",  // the same sidestep as Quake's, a whole unit a count
         .fallback = "1",
         .flags = con::kArchive,
         .help = "How far the mouse's sideways moves sidestep you when they do (+strafe held, or "
                 "lookstrafe with +mlook).",
         .min = -10,
         .max = 10,
         .values = "-10..10: units a count at sensitivity 1 (1 the default)",
         .overlap = con::Overlap::same});
  v.add({.name = "s_underwater",  // its own client muffles the world under water; Quake's never
         .fallback = "1",
         .flags = con::kArchive,
         .help = "Whether the world sounds muffled while your head is under water.",
         .kind = con::CvarKind::boolean,
         .values = "1: muffled (the default); 0: as in the air",
         .overlap = con::Overlap::same});
  if (b.screen != nullptr) add_q2_screen_cvars(v, *b.screen);
  // Its cl_gibs, our cl_gibfilter the other way round: its 1 (drawn) is our 0.
  if (v.find("cl_gibfilter") != nullptr)
    v.add_mapped_synonym("cl_gibs", "cl_gibfilter", {{"1", "0"}, {"0", "1"}});
  if (b.no_glow != nullptr)  // over r_itempulse
    v.bind({.name = "cl_noglow",
            .fallback = "0",
            .flags = con::kArchive,
            .help = "Whether the items lying about never pulse with light.",
            .kind = con::CvarKind::boolean,
            .values = "0: they pulse as r_itempulse says (the default); 1: never"},
           b.no_glow);
  if (b.q2fx != nullptr) add_q2_fx_cvars(v, *b.q2fx);
  const con::CvarSpec music_on{.name = "ogg_enable",
                               .fallback = "1",
                               .flags = con::kArchive,
                               .help = "Whether the game's music plays.",
                               .kind = con::CvarKind::boolean,
                               .values = "1: it plays (the default); 0: no music",
                               .related = "ogg_shuffle music"};
  const con::CvarSpec shuffle{.name = "ogg_shuffle",
                              .fallback = "0",
                              .flags = con::kArchive,
                              .help =
                                  "Whether the game's music plays every track in a random "
                                  "order instead of each level's own.",
                              .kind = con::CvarKind::boolean,
                              .values = "0: each level's own track (the default); 1: shuffled",
                              .related = "ogg_enable"};
  const con::CvarSpec menu_track{.name = "ogg_menu_track",
                                 .fallback = "0",
                                 .flags = con::kArchive,
                                 .help = "The track played while no game is running.",
                                 .kind = con::CvarKind::integer,
                                 .min = 0,
                                 .max = 99,
                                 .values = "0: none (the default); 1..99: that track",
                                 .related = "ogg_enable"};
  if (b.music != nullptr) {
    v.bind(music_on, &b.music->enabled);
    v.bind(shuffle, &b.music->shuffle);
    v.bind(menu_track, &b.music->menu_track);
    b.music->off_pauses = true;  // ogg_enable 0 pauses the music where it is, 1 resumes it
  } else {
    v.add(music_on), v.add(shuffle), v.add(menu_track);
  }
  // Its words for the main menu's pages (its default F2, F3 and F5 keys among them).
  for (const auto& [theirs, ours] :
       {std::pair<const char*, const char*>{"menu_game", "menu_singleplayer"},
        {"menu_loadgame", "menu_load"},
        {"menu_savegame", "menu_save"},
        {"menu_startserver", "menu_host"},
        {"menu_joinserver", "menu_servers"},
        {"menu_playerconfig", "menu_setup"}})
    c.add_command_synonym(theirs, ours);
  c.add_command_synonym("ogg", "music");       // its music player (engine/audio/music_console.hpp)
  c.add_command_synonym("seek", "demo_jump");  // its spelling: a time, or + or - and one
  v.add({.name = "menu_demo_sort",             // its demo browser lists by name (demos_page.hpp)
         .fallback = "1",
         .flags = con::kArchive,
         .help = "The order DEMOS lists the recordings in.",
         .kind = con::CvarKind::integer,
         .min = -3,
         .max = 3,
         .values = "1: by name, A to Z (the default); -1: Z to A; 2: oldest first; -2: newest "
                   "first; 3: smallest first; -3: largest first; 0: by name",
         .overlap = con::Overlap::same});
  v.add_synonym("ui_sortdemos", "menu_demo_sort");
  if (v.find("demo_snapshots") != nullptr)  // the demo transport's (shooter/demo_transport.hpp)
    v.add_synonym("cl_demosnaps", "demo_snapshots");
  if (v.find("s_device") != nullptr)  // the window's (platform/window_cvars.hpp)
    v.add_synonym("al_device", "s_device");
  if (v.find("s_hrtf") != nullptr)  // the classic games' (client/room_ear.hpp)
    v.add_synonym("al_hrtf", "s_hrtf");
  if (v.find("vid_minimize") != nullptr) {  // the window's (platform/window_cvars)
    // Its full screen stays when another window takes the focus, unless asked to flip back.
    v.add({.name = "vid_minimize",
           .fallback = "0",
           .flags = con::kArchive,
           .help = "Whether the full-screen game minimises when you switch to another window, the "
                   "screen going back to the desktop's own mode.",
           .kind = con::CvarKind::boolean,
           .values = "0: it stays full screen behind the other window (the default); 1: minimised",
           .overlap = con::Overlap::same,
           .related = "vid_alwaysontop"});
    v.add_synonym("vid_flip_on_switch", "vid_minimize");
  }
  for (int k = 0; k < 16; k++)  // its address book, asked by JOIN A GAME (servers_page.hpp)
    v.add({.name = "adr" + std::to_string(k),
           .fallback = "",
           .flags = con::kArchive,
           .help = "A server in your address book, asked whenever the server list refreshes.",
           .kind = con::CvarKind::text,
           .values = "\"\": none (the default); TEXT: a server's address, host:port"});
  v.add({.name = "scr_centertime",
         .fallback = "2.5",
         .flags = con::kArchive,
         .help = "How long a message in the middle of the screen stays, in seconds.",
         .min = 0,
         .max = 30,
         .values = "0..30: that many seconds (2.5 the default)",
         .overlap = con::Overlap::same,
         .related = "scr_printspeed"});
  v.add({.name = "scr_template",  // its screenshots are numbered, quake000 up
         .fallback = "quakeXXX",
         .flags = con::kArchive,
         .help = "The screenshot's file name, its X's numbered.",
         .kind = con::CvarKind::text,
         .values = "quakeXXX: quake000, quake001 ... (the default); \"\": named by the time; "
                   "NAME: that name, its last run of X's the first free number",
         .overlap = con::Overlap::same,
         .related = "scr_folder"});
  for (const auto& [name, ours] :
       {std::pair{"vid_gamma", "gamma"}, std::pair{"s_volume", "volume"},
        std::pair{"gl_dynamic", "r_dynamic"}, std::pair{"gl_lightmap", "r_lightmap"},
        std::pair{"ch_x", "crosshair_x"}, std::pair{"ch_y", "crosshair_y"},
        std::pair{"ch_scale", "crosshair_size"}, std::pair{"ch_alpha", "crosshair_alpha"},
        std::pair{"cl_vwep", "r_drawvweps"}, std::pair{"con_alpha", "con_bgalpha"},
        std::pair{"cl_entities", "r_drawentities"}, std::pair{"cl_particles", "r_particles"},
        std::pair{"cl_lights", "r_dynamic"}, std::pair{"cl_blend", "v_blend"},
        std::pair{"gl_screenshot_format", "scr_format"},
        std::pair{"gl_screenshot_quality", "scr_quality"},
        std::pair{"gl_screenshot_template", "scr_template"},
        std::pair{"gl_screenshot_compression", "scr_compression"},
        std::pair{"netgraph", "scr_netgraph"}, std::pair{"ogg_volume", "bgmvolume"},
        std::pair{"ui_colorservers", "sb_colorservers"},
        // its renderer's prefix (M21g: the picture is r_)
        std::pair{"gl_anisotropy", "r_anisotropy"}, std::pair{"gl_modulate", "r_modulate"},
        std::pair{"gl_picmip", "r_picmip"}, std::pair{"gl_texturemode", "r_texturemode"},
        std::pair{"cl_gunalpha", "r_viewmodel_alpha"}, std::pair{"gl_polyblend", "v_blend"},
        std::pair{"gl_damageblend_frac", "v_damagecshift_frac"},
        std::pair{"cl_thirdperson", "cam_chase"},
        std::pair{"cl_thirdperson_angle", "cam_chase_angle"},
        // its downloads over HTTP under cl_http, its demos' pause under demo_
        std::pair{"cl_http_downloads", "cl_http"},
        std::pair{"cl_http_blocking_timeout", "cl_http_timeout"},
        std::pair{"cl_http_default_url", "cl_http_url"},
        std::pair{"cl_http_max_connections", "cl_http_maxconnections"},
        std::pair{"cl_demowait", "demo_wait"},
        // the screen's graphs scr_, the console's con_, the window's vid_, the mouse's m_
        std::pair{"timegraph", "scr_timegraph"}, std::pair{"debuggraph", "scr_debuggraph"},
        std::pair{"graphheight", "scr_debuggraph_height"},
        std::pair{"graphscale", "scr_debuggraph_scale"},
        std::pair{"graphshift", "scr_debuggraph_shift"}, std::pair{"r_netgraph", "scr_netgraph"},
        std::pair{"com_date_format", "con_dateformat"},
        std::pair{"com_time_format", "con_timeformat"}, std::pair{"console_prefix", "con_prefix"},
        std::pair{"con_notifylines", "con_notify_lines"},
        std::pair{"con_notifytime", "con_notify_time"},
        std::pair{"win_alwaysontop", "vid_alwaysontop"}, std::pair{"win_noborder", "vid_noborder"},
        std::pair{"win_noresize", "vid_noresize"}, std::pair{"win_notitle", "vid_notitle"},
        std::pair{"_vid_fullscreen", "vid_fullscreen_last"},
        std::pair{"vid_minimize_on_focus_loss", "vid_minimize"},
        std::pair{"in_mouse_release", "m_release"}, std::pair{"in_grab", "m_grab"},
        std::pair{"s_underwater_gain_hf", "s_underwater_treble"},
        std::pair{"s_auto_focus", "s_autofocus"}, std::pair{"homedir", "fs_homedir"},
        std::pair{"net_enable_ipv6", "net_ipv6"}})
    v.add_synonym(name, ours);
  // Its chat sound (0 none, 1 talk, 2 talk1, or a name) over s_chat (chat_lines.hpp), and
  // what a line typed in the console is (0 a command, 1 said, 2 said to the team) over con_chat.
  if (b.chat != nullptr) add_q2_chat_sound(c, *b.chat), add_q2_chat_place(c, *b.chat);
  if (b.console_view != nullptr) {
    v.bind({.name = "con_auto_chat",
            .fallback = "0",
            .flags = con::kArchive,
            .help = "What a line typed in the console without a slash is.",
            .kind = con::CvarKind::integer,
            .min = 0,
            .max = 2,
            .values = "0: a command (the default); 1: said to everyone; 2: said to your team",
            .related = "con_chat"},
           &b.console_view->game_chat);
    // Its stamps on every console line, not only chat's (the classic layer's `con_timestamps`).
    v.bind({.name = "con_timestamps",
            .fallback = "0",
            .help = "Whether every console line begins with the time it came.",
            .kind = con::CvarKind::boolean,
            .values = "0: no time (the default); 1: the time, as con_timestampsformat writes it",
            .overlap = con::Overlap::own,
            .related = "con_timeformat"},
           &b.console_view->stamps);
    if (b.chat != nullptr) b.chat->timestamps = 0;  // its chat lines stamped as every line is
    v.bind({.name = "con_timestampsformat",
            .fallback = "%H:%M:%S ",
            .help = "How the time before each console line is written, in strftime's words.",
            .kind = con::CvarKind::text,
            .values = "\"%H:%M:%S \": hours, minutes and seconds (the default); TEXT: that form",
            .related = "con_timestampscolor con_timestamps"},
           &b.console_view->stamp_format);
    v.bind({.name = "con_timestampscolor",
            .fallback = "#aaa",
            .help = "The colour of the time before each console line.",
            .kind = con::CvarKind::text,
            .values = "#aaa: light grey (the default); #rgb, #rrggbb, #rrggbbaa, a colour's name "
                      "or 0..7",
            .related = "con_timestampsformat con_timestamps"},
           &b.console_view->stamp_colour);
    // Its Tab: the word completed to what the matches share, the matches listed.
    v.bind({.name = "com_completion_mode",
            .fallback = "1",
            .help = "How Tab lists the commands and settings a word could be.",
            .kind = con::CvarKind::integer,
            .min = 0,
            .max = 2,
            .values = "0: one a line; 1: in columns (the default); 2: in columns, commands, "
                      "settings and aliases apart"},
           &b.console_view->list_mode);
    v.bind({.name = "com_completion_treshold",
            .fallback = "50",
            .help = "How many matches Tab lists before it asks first.",
            .kind = con::CvarKind::integer,
            .min = 0,
            .values = "50: fifty (the default); a number: that many"},
           &b.console_view->list_threshold);
  }
  // Its cl_nolerp, our cl_lerp the other way round: its 1 (the newest frame's places) is our 0.
  if (v.find("cl_lerp") != nullptr)
    v.add_mapped_synonym("cl_nolerp", "cl_lerp", {{"1", "0"}, {"0", "1"}});
  if (b.show_misses != nullptr)
    v.bind({.name = "cl_showmiss",
            .fallback = "0",
            .help = "Whether each miss of your moves' prediction is printed, with its size.",
            .kind = con::CvarKind::boolean,
            .values = "0: not printed (the default); 1: the frame and how far off, in units",
            .related = "cl_predict"},
           b.show_misses);
  if (b.shownet != nullptr)
    v.bind({.name = "cl_shownet",
            .fallback = "0",
            .help = "Whether each message from the server you joined is printed, as its size.",
            .kind = con::CvarKind::integer,
            .min = 0,
            .max = 3,
            .values = "0: none (the default); 1..3: each message's size in bytes",
            .related = "cl_showpackets showpackets"},
           b.shownet);
  if (b.showpackets != nullptr)
    v.bind({.name = "cl_showpackets",
            .fallback = "0",
            .help = "Whether each packet you send to the server you joined is printed.",
            .kind = con::CvarKind::boolean,
            .values = "0: none (the default); 1: each one, its sequences and size",
            .related = "cl_shownet"},
           b.showpackets);
  if (b.console != nullptr) {
    if (b.files != nullptr)
      b.console->read_back = [files = b.files](std::string_view name, ge::ui::Image* out) {
        return read_console_back(*files, name, out);
      };
    v.bind({.name = "con_background",
            .fallback = "conback",
            .help = "The picture behind the console, one of the game's under pics/.",
            .kind = con::CvarKind::text,
            .values = "conback: the game's own (the default); NAME: that picture, the game's own "
                      "when it is not there",
            .related = "con_bgimage"},
           &b.console->back_name);
  }
  if (b.menu != nullptr) {
    v.bind({.name = "ui_sortservers",
            .fallback = "0",
            .help = "How JOIN A GAME sorts its servers: by one column, either way.",
            .kind = con::CvarKind::integer,
            .min = -5,
            .max = 5,
            .values = "0: as they are found (the default); 1 name, 2 game, 3 map, 4 players (the "
                      "busiest first), 5 ping; -1..-5: the same the other way",
            .related = "sb_sortservers"},
           &b.menu->servers().game_sort);
    v.bind({.name = "ui_pingrate",
            .fallback = "0",
            .help = "How many servers JOIN A GAME asks a second.",
            .kind = con::CvarKind::integer,
            .min = 0,
            .max = 100,
            .values = "0: from your rate (the default; 33 at 15000); 1..100: that many a second",
            .related = "sb_infospersec"},
           &b.menu->servers().game_ping_rate);
  }
  if (b.menu != nullptr)
    v.bind({.name = "ui_scale",
            .fallback = "0",
            .help = "How large the menus are drawn.",
            .min = 0,
            .max = 10,
            .values = "0: as large as fits the window (the default); 1..10: that many times the "
                      "game's own size",
            .related = "scr_scale"},
           &b.menu->menu_scale());
  if (b.items_still != nullptr)
    v.bind({.name = "cl_nobob",
            .fallback = "0",
            .help = "Whether the items the game makes float rise and sink as they lie.",
            .kind = con::CvarKind::boolean,
            .values = "0: they float (the default); 1: they lie still"},
           b.items_still);
  if (b.model_shadows != nullptr)
    v.bind({.name = "gl_shadows",
            .fallback = "0",
            .flags = con::kArchive,
            .help = "Dark shadows on the floor under the figures, monsters and items.",
            .kind = con::CvarKind::integer,
            .min = 0,
            .max = 2,
            .values = "0: none (the default); 1: under each, half dark; 2: the same, fading as "
                      "it rises off the floor",
            .related = "gl_dotshading"},
           b.model_shadows);
  if (b.crouch != nullptr)
    v.bind({.name = "cl_predict_crouch",
            .fallback = "1",
            .help = "Whether the eye's height is predicted with your moves on a server joined, so "
                    "ducking lowers the view at once.",
            .kind = con::CvarKind::integer,
            .min = 0,
            .max = 2,
            .values = "0: the view follows the server; 1: on our servers, which say how they move "
                      "you (the default); 2: on every server"},
           b.crouch);
  // Its own `cl_noskins`, beside the shared `noskins` (whose 2 keeps skins but fetches none).
  if (b.noskins != nullptr)
    v.bind({.name = "cl_noskins",
            .fallback = "0",
            .help = "Whether players are drawn in their own figures and skins.",
            .kind = con::CvarKind::integer,
            .min = 0,
            .max = 2,
            .values = "0: each in their own (the default); 1: everyone as the stock male; 2: "
                      "women as the stock female, everyone else as the stock male",
            .related = "noskins"},
           b.noskins);
  // Its powers' shells and its items' pulse are its own look, on in it (Quake's default
  // is off, the shells and the pulse never in it).
  for (const auto& [name, help] :
       {std::pair{"r_powershells", "Whether a player with a power wears a coloured shell."},
        std::pair{"r_itempulse", "Whether the items lying about pulse with light."}})
    v.add({.name = name,
           .fallback = "1",
           .flags = con::kArchive,
           .help = help,
           .kind = con::CvarKind::boolean,
           .values = "0: none; 1: on, as the game draws them (the default)",
           .overlap = con::Overlap::same});
  // The player as its servers read him: the hand his weapon is held in (the shot leaves from that
  // side), and the words his own deaths are told in (gender_auto: picked from his skin's figure).
  const con::CvarSpec hand{
      .name = "hand",
      .fallback = "0",
      .flags = con::kArchive | con::kUserInfo,
      .help = "The hand you hold your weapon in; the server fires from that side.",
      .kind = con::CvarKind::integer,
      .min = 0,
      .max = 2,
      .values =
          "0: right (the default); 1: left, the weapon drawn on the left; 2: in the middle, "
          "no weapon drawn",
      .related = "cl_gun aimfix"};
  if (b.view != nullptr)
    v.bind(hand, &b.view->hand);
  else
    v.add(hand);
  // Its crosshair's own colour: shares of red, green and blue over the picture, or the player's
  // health (white at full, yellow at two thirds, red at a third).
  if (b.crosshair != nullptr) {
    const char* names[3] = {"ch_red", "ch_green", "ch_blue"};
    const char* words[3] = {"red", "green", "blue"};
    for (int k = 0; k < 3; ++k)
      v.bind({.name = names[k],
              .fallback = "1",
              .flags = con::kArchive,
              .help = std::string("How much ") + words[k] + " the crosshair shows.",
              .min = 0,
              .max = 1,
              .values = "0..1: that share (1 the default)"},
             &b.crosshair->shade[k]);
    v.bind({.name = "ch_health",
            .fallback = "0",
            .flags = con::kArchive,
            .help = "Whether the crosshair takes the colour of your health.",
            .kind = con::CvarKind::boolean,
            .values = "0: its own colour (the default); 1: red, green rising from 33 health to "
                      "66 and blue from 66 to 99 (white at full health), black when dead",
            .related = "ch_red ch_green ch_blue"},
           &b.crosshair->by_health);
  }
  // Its own `cl_gun`, not our `r_viewmodel`: its 2 and 3 force the side, where Quake's 2 hides
  // the weapon at a wide lens. Both have to allow the weapon for it to be drawn.
  const con::CvarSpec gun_drawn{
      .name = "cl_gun",
      .fallback = "1",
      .flags = con::kArchive,
      .help = "Whether the held weapon is drawn, and on which side.",
      .kind = con::CvarKind::integer,
      .min = -1,
      .max = 3,
      .values =
          "1: on the side of your hand (the default); 2: always on the right; 3: always on "
          "the left; 0 or -1: not drawn",
      .related = "hand"};
  if (b.view != nullptr)
    v.bind(gun_drawn, &b.view->gun);
  else
    v.add(gun_drawn);
  if (b.flash_blend != nullptr) *b.flash_blend = false;  // Quake's glow discs set aside
  // Its weapon's own lens, 90 degrees across, where Quake's takes the view's.
  v.add({.name = "r_viewmodel_fov",
         .fallback = "90",
         .flags = con::kArchive,
         .help = "How wide a lens the weapon in your hands is drawn through, in degrees across "
                 "a 4:3 screen as fov is. A narrower lens draws the weapon bigger, a wider one "
                 "smaller and further off; the room around you does not change.",
         .kind = con::CvarKind::number,
         .min = 0,
         .max = 170,
         .values = "0: the same lens as your view, fov; 1..170: that many degrees across (90 the "
                   "default)",
         .overlap = con::Overlap::same,
         .related = "fov r_viewmodel r_viewmodel_x r_viewmodel_y r_viewmodel_z"});
  // Its spellings of the weapon's place (right, forward, up) and lens: ours under its names.
  for (const auto& [name, ours] :
       {std::pair{"cl_gun_x", "r_viewmodel_x"}, std::pair{"cl_gun_y", "r_viewmodel_z"},
        std::pair{"cl_gun_z", "r_viewmodel_y"}, std::pair{"cl_gunfov", "r_viewmodel_fov"}})
    if (c.cvars().find(ours) != nullptr) c.cvars().add_synonym(name, ours);
  // Its move rate and its frame cap: its `cl_maxfps` is the moves a second (ours, the frame cap, is
  // set aside while it is loaded and comes back with its value after), its `r_maxfps` the frame
  // cap, starting at the cap in force when the game loads and kept with the game's own settings.
  const con::CvarSpec moves{
      .name = "cl_maxfps",
      .fallback = "62",
      .flags = con::kArchive,
      .help = "How many moves a second you send the server.",
      .kind = con::CvarKind::integer,
      .min = 0,
      .max = 125,
      .values = "62: the default; 10..125: that many, whole milliseconds apart; 0: 125",
      .overlap = con::Overlap::own};
  if (b.moves != nullptr)
    v.bind(moves, b.moves);
  else
    v.add(moves);
  const con::CvarSpec stuff{
      .name = "cl_ignore_stufftext",
      .fallback = "0",
      .flags = con::kArchive,
      .help = "Which console lines a server you join may run on your client.",
      .kind = con::CvarKind::integer,
      .min = 0,
      .max = 2,
      .values =
          "0: every one (the default); 1: only those stufftext-whitelist.txt names; 2: the "
          "same, each one refused said",
      .related = "stuff"};
  if (b.stuff_level != nullptr)
    v.bind(stuff, b.stuff_level);
  else
    v.add(stuff);
  const std::string cap = b.frame_cap != nullptr ? ge::core::num::to_string(*b.frame_cap) : "0";
  const con::CvarSpec frames{
      .name = "r_maxfps",
      .fallback = cap,
      .flags = con::kArchive,
      .help =
          "The most frames a second drawn; kept with this game's own settings (cl_maxfps in "
          "the other games).",
      .min = 0,
      .max = 10000,
      .values =
          "0: no cap; 0..10000: that many (the cap in force when the game loaded, the "
          "default)"};
  if (b.frame_cap != nullptr)
    v.bind(frames, b.frame_cap);
  else
    v.add(frames);
  v.add({.name = "gender",
         .fallback = "male",
         .flags = con::kArchive | con::kUserInfo,
         .help = "How the server words your own deaths: his, her or its.",
         .kind = con::CvarKind::text,
         .values = "male (the default), female or none"});
  v.add({.name = "gender_auto",
         .fallback = "1",
         .flags = con::kArchive,
         .help = "Whether your gender follows your skin's figure when you join.",
         .kind = con::CvarKind::boolean,
         .values = "1: male for the male and cyborg figures, female for the female ones, else "
                   "none (the default); 0: as you set it"});
  for (const char* name : {"cl_forwardspeed", "cl_backspeed", "cl_sidespeed", "cl_upspeed"})
    v.add({.name = name,
           .fallback = "200",
           .flags = con::kArchive,
           .help = "The speed a move key asks for, walking; running asks cl_movespeedkey times it.",
           .kind = con::CvarKind::integer,
           .min = 0,
           .max = 2000,
           .values = "0..2000: units a second, the server capping it (200 the default)",
           .overlap = con::Overlap::same});
  // What a player reads next after each of these (the Related line in their help).
  constexpr std::pair<const char*, const char*> kRelated[] = {
      {"ch_red", "ch_green ch_blue crosshair"},
      {"ch_green", "ch_red ch_blue crosshair"},
      {"ch_blue", "ch_red ch_green crosshair"},
      {"r_powershells", "r_powerupglow"}};
  for (const auto& [word, related] : kRelated) c.set_related(word, related);
}

struct GameRows {
  std::string_view game;  // the game profile's id
  void (*add)(con::Console&, const GameBindings&);
};
constexpr GameRows kGameCvars[] = {{"q1", add_first}, {"q2", add_q2}};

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
    add_screen_2d_cvars(c.cvars(), b.screen != nullptr ? *b.screen : v.screen);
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
  if (game.id == "q2") add_q2_session_cvars(c.cvars(), v.session);
  if (b.view != nullptr) {  // gun_next, gun_prev and gun_model over the game's own weapons
    b.view->gun_frame = 0;
    b.view->gun_model = -1;
    shooters_edge::view::add_gun_commands(c, *b.view, game.held_weapons);
  }
  if (!v.log) v.log = std::make_shared<ConsoleLog>();
  v.log->mode = 0;  // Quake II's logfile and the rest; its file closed by the next line printed
  v.log->flush = 0;
  if (game.id == "q2") add_console_log_cvars(c.cvars(), *v.log);
  if (!v.log_hooked && c.sink()) {
    v.log_hooked = true;
    c.set_sink([&c, log = v.log, before = c.sink()](std::string_view line) {
      if (log->mode > 0 || log->file->file != nullptr)  // its opening or closing shown first
        console_log_line(*log, c.search_path().empty() ? "." : c.search_path().front(), line,
                         std::time(nullptr), before);
      before(line);
    });
  }
  GameBindings bound = b;
  if (bound.screen == nullptr) bound.screen = &v.screen;
  for (const GameRows& row : kGameCvars)
    if (row.game == game.id) row.add(c, bound);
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
