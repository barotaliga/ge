// THE WINDOW'S CVAR LAYERS (docs/porting-games.md § One name, one meaning): every cvar the window
// registers belongs to a layer, so a name two layers both register is never merged silently
// (console/cvar.hpp § LAYERS):
//
//   engine   any game's: the window, the pacing, the camera, the console, screenshots, the HUD kit
//   shooter  every shooter's: the move buttons and mouse look, a demo's transport
//   classic  the classic plugin's: the picture over classic maps (vid_classic and kin)
//   shell    Shooter's Edge's own: its HUD, menus, coop, the held weapon
//   game:<id>  the LOADED classic game's own settings (`kGameCvars`): taken away when another
//              game is loaded, and the new game's put in their place
//
// Each game's settings say how each of its names meets the layers under it: `same` (one setting:
// the game's own default and words), `own` (the game's meaning of the name: the layers' setting
// waits while the game is loaded), a synonym (the game's own spelling of one of ours) or a name of
// its own. The loaded (primary) game decides what a shared name means; what no classic game had
// (an improvement every game gets) stays in the lower layers. A name that meets a lower layer's
// without saying so is a clash: nothing is printed to the player, and
// tests/shooters_edge_cvar_layers_test.cpp fails on it. What each name means in each classic game
// is porting/shooters-edge/cvar-meanings.md (a reader's facts); the census is docs/porting-games.md
// § One name, one meaning.
//
// ge:summary The window's cvar layers: engine, shooter, classic, shell and the loaded game's own
// ge:keywords cvar-layer layer game-cvars per-game-cvar one-name-one-meaning same own clash
// ge:keywords game-switch drop_layer game_layer crosshair vid_gamma s_volume
// ge:keywords gl_dynamic gl_lightmap cl_gun scr_centertime q2-crosshair
// ge:skill console shooter
// ge:test tests/shooters_edge_cvar_layers_test.cpp
#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>

#include "audio/music_console.hpp"
#include "console/console.hpp"
#include "console/view.hpp"
#include "hud/crosshair.hpp"
#include "shooter/controls.hpp"
#include "shooter/hit_marks.hpp"
#include "shooter/voice_from.hpp"
#include "shooters_edge/classic/app/q2_fx_switches.hpp"
#include "shooters_edge/classic/app/q3_fx_switches.hpp"
#include "shooters_edge/classic/sign_switches.hpp"
#include "shooters_edge/client/chat/chat_lines.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/hud/screen_2d.hpp"
#include "shooters_edge/client/module/game_screen.hpp"
#include "shooters_edge/client/view/rules_view.hpp"
#include "shooters_edge/client/window/session.hpp"
#include "shooters_edge/menu/classic_console.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/view/hand.hpp"

namespace shooters_edge::menu {
class GameMenu;
}

namespace shooters_edge::client {

inline constexpr std::string_view kLayerEngine = "engine";
inline constexpr std::string_view kLayerShooter = "shooter";
inline constexpr std::string_view kLayerClassic = "classic";
inline constexpr std::string_view kLayerShell = "shell";
// Each classic game's folder (`fs_basedir_<id>`): every game's like the shell's, kept in a file of
// its own (kept_games.hpp) and so left out of the series' config.
inline constexpr std::string_view kLayerInstalls = "installs";

// "game:<id>": the layer of a game's own settings.
std::string game_layer(std::string_view game_id);
// Whether `layer` is a game's own ("game:<id>").
bool is_game_layer(std::string_view layer);
// The game's scope for its own values of common settings (console/cvar.hpp § SCOPES): its base
// folder's name, as a player types it before a colon (`<folder>:gamma 0`; `game:` the loaded).
std::string game_scope(const profiles::GameProfile& game);
// The names every game goes by in a config's `scope` (console/scope.hpp): its id and its
// multiplayer folder ("q1" and "qw" are one game here, with one set of settings), beside its base
// folder. Games this build leaves out too: another build of the player's reads the same configs.
// `loaded` is the id of the game being loaded.
void know_scopes(ge::console::Cvars& v, std::string_view loaded);

struct TeamChat;

// What a game's own settings write: the window's structs they bind to.
struct GameBindings {
  // The game's files: `crosshair_image`'s picture is read from them (picture_files.hpp).
  const SearchPath* files = nullptr;
  ge::hud::CrosshairSettings* crosshair = nullptr;  // Quake II's own `crosshair`
  // The window's controls: Quake II's own `m_accel` (its mouse, per frame), Quake III Arena's
  // `cg_zoomfov` (its zoom_lens).
  ge::shooter::Controls* controls = nullptr;
  int* crouch = nullptr;         // Quake II's `cl_predict_crouch` (the eye's height predicted)
  bool* show_misses = nullptr;   // Quake II's `cl_showmiss` (each prediction miss printed)
  int* shownet = nullptr;        // Quake II's `cl_shownet` (each message's size printed)
  bool* showpackets = nullptr;   // Quake II's `cl_showpackets` (each packet sent shown)
  int* noskins = nullptr;        // Quake II's `cl_noskins` (the picture's stock_figures)
  bool* items_still = nullptr;   // Quake II's `cl_nobob` (the picture's items_still)
  int* model_shadows = nullptr;  // Quake II's `gl_shadows` (the picture's model_shadows)
  bool* flash_blend = nullptr;   // Quake's `gl_flashblend` (the picture's flash_blend); off in II
  int* sbar_fill = nullptr;      // Quake's `cl_sbar_fill` (the HUD's sbar_fill); 0 in II and III
  // Quake's `cfg_nquake`: the QuakeWorld bundle's configs under the player's settings
  // (games/q1/client/nquake.hpp's NquakePreset::on); no such setting in II.
  bool* nquake = nullptr;
  // The held weapon's settings: Quake II's `hand` (2 draws no weapon), `cl_gun_x/y/z` and
  // `cl_gunfov`; Quake's `r_viewmodel_size` and `r_viewmodel_offset`.
  shooters_edge::view::ViewSettings* view = nullptr;
  int* moves = nullptr;         // Quake II's own `cl_maxfps`: its moves a second
  int* stuff_level = nullptr;   // Quake II's `cl_ignore_stufftext` (classic/protocol/stuff_filter)
  double* frame_cap = nullptr;  // the window's frame cap (our `cl_maxfps`), Quake II's `r_maxfps`
  // The maps' light: Quake II's `intensity` and `gl_brightness` (the picture's light_intensity and
  // light_lift: shooters_edge/classic/app/look.hpp); Quake keeps 2 and 0. `r_modulate` is every
  // game's.
  double* light_intensity = nullptr;
  double* light_lift = nullptr;
  bool* no_glow = nullptr;  // Quake II's `cl_noglow` (the picture's no_glow); false in Quake
  // Quake II's effect switches (the picture's q2fx: shooters_edge/classic/app/q2_fx_switches.hpp);
  // off in Quake.
  ge::classic::Q2FxSwitches* q2fx = nullptr;
  // Quake III Arena's (the picture's q3fx); on in every other game.
  ge::classic::Q3FxSwitches* q3fx = nullptr;
  // What shows over players' heads (the picture's overhead): off in a game that offers no setting.
  ge::classic::SignSwitches* overhead = nullptr;
  // The chat's extras: Quake II's own `cl_chat_sound` (chat_lines.hpp), "" in every other game.
  ChatExtras* chat = nullptr;
  // The player's chat (team_chat.hpp): Quake's and Quake II's words for the player aimed at and for
  // whoever hurt you last (aimed_player.hpp).
  TeamChat* team_chat = nullptr;
  // The console's view: Quake II's `con_auto_chat` (console/view.hpp's game_chat; -1 in every other
  // game, our `con_chat` rules) and its stamps on every line (`con_timestamps`,
  // `con_timestampsformat`, `con_timestampscolor`; off in every other game).
  ge::console::ConsoleView* console_view = nullptr;
  // The music (audio/music_console.hpp): Quake II's `ogg_enable` (its switch, `cd on|off`),
  // `ogg_shuffle` and `ogg_menu_track`; on, unshuffled and no menu track in every other game.
  ge::audio::MusicConsole* music = nullptr;
  // The console's look: Quake II's `con_background` (its picture under `pics/`, read from `files`);
  // the game's own `conback` in every other game.
  shooters_edge::menu::ClassicConsole* console = nullptr;
  // The main menu: Quake II's `ui_scale`, the menus' size (classic_art.hpp's scale; 0, by the
  // window, in every other game), and its browser's `ui_sortservers` (servers_page.hpp's
  // `own().column`; `sb_sortservers` in every other game).
  shooters_edge::menu::GameMenu* menu = nullptr;
};

// The cheats over the map's picture a game of the 29 and 38 maps binds in its own layer (Quake III
// Arena binds its own spellings): `r_novis`, `r_nocull`, `r_drawworld`, `r_showtris`, onto the
// picture's q3fx (the world draw reads them).
void add_map_cheats(ge::console::Cvars& v, ge::classic::Q3FxSwitches& on);

// Quake II's gender for a skin ("male/grunt"): its figure's folder, male for male and cyborg,
// female for female and crackhor, else none.
std::string auto_gender(std::string_view skin);

// A game module's own settings' state kept in GameCvarValues across switches (Quake II's console
// log: its file and the console's sink wrapped once). The module derives from it.
struct ModuleCvarState {
  virtual ~ModuleCvarState() = default;
  // Its settings off: another game is loaded.
  virtual void set_aside() {}
};

// The loaded game's layer.
struct GameCvarValues {
  std::string layer;  // "game:<id>", or "" before a game is loaded
  // The session round the game (session.hpp): every game's map commands, chase view and mouse
  // (classic layer); a game's own settings over it (Quake II's clock, cl_autopause, state cvars).
  Session session;
  // Every game's 2D switch and graph (screen_2d.hpp) and the rules' view (rules_view.hpp): the
  // classic layer's, a game's own spellings over them.
  Screen2D screen_2d;
  RulesView rules_view;
  // Every game's hit marks (shooter layer; drawn by client/hud/hit_mark.hpp).
  ge::shooter::HitMarkSettings hit_marks;
  // Whose voice is heard in every game (shooter layer; client/chat/voices_heard.hpp).
  ge::shooter::VoiceFromSettings voice_from;
  // The game modules' own screens (game_screen.hpp), made once by the window: their settings bound
  // while their game is loaded and set aside when another is.
  std::vector<std::unique_ptr<GameScreen>> screens;
  // The game modules' own settings' state that outlives a switch (Quake II's console log), by
  // game id: made by the module's add_cvars the first time it is loaded, set aside when another
  // game is.
  std::map<std::string, std::unique_ptr<ModuleCvarState>, std::less<>> module_state;
};
// The loaded game's own settings on `con`, in its layer (`kGameCvars` in cvar_layers.cpp says
// what each game gives each name).
void add_game_cvars(ge::console::Console& con, GameCvarValues& v, const profiles::GameProfile& game,
                    const GameBindings& b);
// `run` with the loaded game's layer away (the series config read in our meanings), then the layer
// back with the values its own settings had before (a config read earlier set them).
void without_game_cvars(ge::console::Console& con, GameCvarValues& v,
                        const profiles::GameProfile& game, const GameBindings& b,
                        const std::function<void()>& run);
// Another game loaded: the old game's layer taken away, `now`'s registered. Returns how many
// cvars and names moved.
int switch_game_cvars(ge::console::Console& con, GameCvarValues& v,
                      const profiles::GameProfile& now, const GameBindings& b);

}  // namespace shooters_edge::client
