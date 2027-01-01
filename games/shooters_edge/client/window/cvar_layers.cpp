// The window's cvar layers and each classic game's own settings (cvar_layers.hpp).
//
// ge:summary The window's cvar layers: each game's own settings, the switch, the clashes printed
// ge:keywords cvar-layer game-cvars per-game-cvar same own clash game-switch crosshair
// ge:keywords vid_gamma s_volume gl_dynamic gl_lightmap cl_gun scr_centertime
// ge:keywords intensity gl_modulate cl_blend cl_entities cl_particles cl_lights
// ge:keywords cl_gibs logfile
// ge:keywords cl_muzzlelight_time cl_muzzleflashes
// ge:keywords sshot_format sshot_dir image_jpeg_quality_level gl_screenshot_format
// ge:keywords gl_screenshot_quality gl_screenshot_template gl_screenshot_compression
// ge:keywords gl_anisotropy
// ge:keywords common-settings scr_consize scr_conalpha gl_consolefont
// ge:keywords r_drawparticles in_grab_windowed_mouse cl_net_clientport vid_reload gl_swapinterval
// ge:keywords chase_active chase_back vid_flip_on_switch v_damagecshift_frac
// ge:keywords gl_picmip gl_texturemode r_wallcolor r_floorcolor r_skycolor r_drawviewmodel
// ge:keywords r_viewmodelsize r_viewmodeloffset r_viewmodellastfired cl_muzzleflash cl_gunalpha
// ge:keywords cl_bob cl_bobcycle cl_bobup cl_rollangle cl_rollspeed gl_cshiftpercent gl_polyblend
// ge:keywords know_scopes game-names
// ge:keywords add_map_cheats r_novis r_nocull r_drawworld r_showtris
// ge:keywords crosshairsize crosshaircolor cl_crossx cl_thirdperson cl_hightrack mvd_autotrack
// ge:skill console shooter
// ge:test tests/shooters_edge_cvar_layers_test.cpp
#include "shooters_edge/client/window/cvar_layers.hpp"

#include "shooters_edge/client/module/client_module.hpp"

#include "core/num_text.hpp"
#include "shooters_edge/classic/classic_mode.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/picture_files.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/sound/ambience.hpp"

#include <algorithm>
#include <cstdlib>
#include <tuple>
#include <utility>
#include <vector>

namespace shooters_edge::client {

namespace con = ge::console;

namespace {

// The held weapon's place, size, lens and see-through, every classic game's
// (docs/porting/settings.md § The common names).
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

void know_scopes(con::Cvars& v, std::string_view loaded) {
  std::vector<std::string> names;
  for (const ge::classic::content::Profile& row : ge::classic::content::kProfiles) {
    const std::string scope = con::lower(row.base_dir);
    for (const std::string_view name : {row.id, row.multiplayer_dir}) {
      if (name.empty()) continue;
      v.know_scope(name, scope);
      if (row.id == loaded) names.emplace_back(name);
    }
  }
  v.set_scope_names(names);
}

void without_game_cvars(con::Console& c, GameCvarValues& v, const profiles::GameProfile& game,
                        const GameBindings& b, const std::function<void()>& run) {
  // The game's own settings' values (not a `same` one's: that is the series'
  // setting); of a held one, the player's.
  std::vector<std::pair<std::string, std::string>> kept;
  for (const con::Cvar* cv : c.cvars().sorted()) {
    if (cv->layer != v.layer ||
        (!cv->earlier.empty() && cv->earlier.back().how == con::Overlap::same))
      continue;
    std::string value = cv->value;
    if (cv->lock) value = cv->lock->wanted;
    kept.emplace_back(cv->name, std::move(value));
  }
  if (!v.layer.empty()) c.drop_layer(v.layer);
  run();
  add_game_cvars(c, v, game, b);
  for (const auto& [name, value] : kept) c.cvars().set(name, value, con::Source::local);
}

void add_game_cvars(con::Console& c, GameCvarValues& v, const profiles::GameProfile& game,
                    const GameBindings& b) {
  v.layer = game_layer(game.id);
  know_scopes(c.cvars(), game.id);
  c.cvars().set_scope(game_scope(game));  // its own values over the common ones (cvar.hpp)
  if (c.cvars().find("cl_beginmapcmd") == nullptr) {  // every game's session cvars, once
    con::CvarLayer classic(c.cvars(), kLayerClassic);
    add_shared_session_cvars(c.cvars(), v.session);
    add_shared_gun_cvars(c.cvars(), b);
    // the 2D switch and the graph along the bottom (screen_2d.hpp)
    add_screen_2d_cvars(c.cvars(), v.screen_2d);
    con::CvarLayer shooter(c.cvars(), kLayerShooter);
    ge::shooter::add_hit_mark_cvars(c.cvars(), v.hit_marks);
    ge::shooter::add_voice_from_cvar(c.cvars(), v.voice_from);
  }
  con::CvarLayer layer(c.cvars(), v.layer);
  if (b.chat != nullptr) b.chat->named_sound.clear();  // only Quake II's cl_chat_sound sets it
  if (b.overhead != nullptr) *b.overhead = {};         // the signs, for a game that offers them
  if (b.console_view != nullptr) {  // only Quake II's typed-line rule and stamps set them
    b.console_view->game_chat = -1;
    b.console_view->stamps = false;
  }
  {  // only Quake II's cvars set them; what the frames saw is kept
    Session fresh;
    fresh.joined = v.session.joined;
    fresh.map = v.session.map;
    fresh.begin_cmd = v.session.begin_cmd;  // the map commands are every game's (classic layer)
    fresh.change_cmd = v.session.change_cmd;
    fresh.disconnect_cmd = v.session.disconnect_cmd;
    // the camera behind you is every game's too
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
  for (const auto& [id, state] : v.module_state)  // every other game's own state off
    if (id != game.id) state->set_aside();
  if (b.controls != nullptr)  // m_accel counts a millisecond unless the game reads it otherwise
    b.controls->mouse.rule = ge::shooter::AccelRule::per_ms;
  if (b.controls != nullptr)  // a key held at a read moves whole, unless the game counts parts
    b.controls->held_parts = false;
  if (b.controls != nullptr)  // and asks for its cl_forwardspeed and kin
    b.controls->whole_key = 0;
  if (b.q3fx != nullptr)  // the maps' flames as scripted, unless the game asks for livelier ones
    b.q3fx->flame_pace = ge::classic::Q3FxSwitches{}.flame_pace;
  GameBindings bound = b;
  // Every other game's own screen settings, and the rules' view, back to their defaults: the
  // loaded game's own (if it has them) are bound again below.
  for (const std::unique_ptr<GameScreen>& s : v.screens)
    if (game.id != s->module->id) s->set_aside();
  v.rules_view = RulesView{};
  con::set_game_key_names(nullptr);  // a game's own key names, set again by its module's cvars
  c.on_unbound_key(nullptr);         // and its line for a key no bind takes
  if (const ClientModule* m = client_module(game.id); m != nullptr && m->add_cvars != nullptr)
    m->add_cvars(c, v, bound);  // a game module's own settings
  // Classic mode as it stands, on this game's own meaning of a held name (r_fire_speed) and on one
  // that came back from under another game's.
  if (const con::Cvar* classic = c.cvars().find("vid_classic"); classic != nullptr) {
    for (const ge::classic::ClassicHold& h : ge::classic::classic_holds()) {
      // One set aside leaves its lock on the name, with its own value to give back: not this one's.
      con::Cvar* own = c.cvars().find(h.name);
      if (own == nullptr || own->lock == nullptr || own->earlier.empty() ||
          own->lock != own->earlier.back().was->lock)
        continue;
      own->lock = nullptr;
      c.cvars().reset(*own, con::Source::code);
    }
    ge::classic::hold_classic_mode(c.cvars(), classic->number != 0);
  }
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

void add_map_cheats(ge::console::Cvars& v, ge::classic::Q3FxSwitches& on) {
  namespace gc = ge::console;
  struct Cheat {
    const char *name, *fallback, *help, *values, *related;
    bool ge::classic::Q3FxSwitches::*field;
  };
  static constexpr Cheat kCheats[] = {
      {"r_novis", "0", "Ignores what the map says can be seen from where you stand.",
       "0: off (the default); 1: only the view's edges leave walls out", "r_nocull",
       &ge::classic::Q3FxSwitches::no_vis},
      {"r_nocull", "0", "Draws walls outside the view's edges too.",
       "0: off (the default); 1: nothing is left out by the view's edges", "r_novis",
       &ge::classic::Q3FxSwitches::no_cull},
      {"r_drawworld", "1", "Draws the level's walls, floors and sky.",
       "1: drawn (the default); 0: only doors, lifts and what moves", "r_drawentities",
       &ge::classic::Q3FxSwitches::draw_world},
      {"r_showtris", "0", "Draws the edges of every triangle in sight over the picture.",
       "0: off (the default); 1: white edges, never hidden by a wall", "r_drawworld",
       &ge::classic::Q3FxSwitches::show_tris}};
  for (const Cheat& c : kCheats)
    v.bind({.name = c.name,
            .fallback = c.fallback,
            .flags = gc::kCheat,
            .help = c.help,
            .kind = gc::CvarKind::boolean,
            .values = c.values,
            .related = c.related},
           &(on.*c.field));
}

}  // namespace shooters_edge::client
