// WHAT A HOSTED CLIENT GAME AND A HOSTED MENU MODULE SHARE: Quake III Arena's client game
// (q3_cgame_host.hpp) and its menus (q3_ui_host.hpp) ask the renderer for the same things by the
// same records, so one piece answers both: the screen's record (its size, its shape), names
// registered by handle (pictures, models, skins, sounds, each from 1; a model or skin the host
// says is missing is 0 so the module's own fallbacks run), a font's glyphs, the colour set and the
// pictures cut from materials, the things laid down and the view that draws them, a tag's place,
// and what a call collected (`Q3CgameFrame`).
//
// ge:summary What a hosted Quake III Arena client game and menu module share: screen, names, 2D
// ge:keywords q3 screen-module hosted-module stretch-pic refdef refentity glconfig name-handle
// ge:keywords q3screen draw_picture lay_thing draw_view give_screen mod-hud mod-menu
// ge:keywords register_font font-image glyphs team-arena
// ge:skill progs shooter ui
// ge:test tests/shooters_edge_q3_cgame_host_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "shooter/vec.hpp"
#include "shooters_edge/q3/client/q3_films.hpp"
#include "shooters_edge/q3/hud/q3_hud.hpp"
#include "shooters_edge/q3/server/q3_module_core.hpp"

namespace shooters_edge::client {

// One picture on the 2D layer, in screen pixels: the part (s, t from 0 to 1) of a material.
struct Q3CgamePicture {
  float x = 0, y = 0, w = 0, h = 0;
  float s1 = 0, t1 = 0, s2 = 1, t2 = 1;
  hud::Q3Tint tint;
  int32_t material = 0;  // a handle of `q3_cgame_name`'s pictures
  int32_t film = -1;     // a film's handle (q3_films.hpp): its picture instead of a material's
};

// A model or a sprite in a scene, as the module laid it down (the renderer's record).
struct Q3CgameThing {
  int32_t kind = 0;  // 0 a model, 2 a sprite, 3 a beam, 4 a rail's core, 5 its rings, 6 lightning
  int32_t flags = 0;
  int32_t model = 0, skin = 0, material = 0;
  ge::shooter::Vec3f origin, old_origin, lighting_origin;
  std::array<ge::shooter::Vec3f, 3> axis;
  int32_t frame = 0, old_frame = 0;
  float back_lerp = 0, radius = 0, rotation = 0, material_time = 0;
  std::array<uint8_t, 4> rgba{};
};

// One 3D view it asked for, after the pictures drawn before it.
struct Q3CgameScene {
  int32_t x = 0, y = 0, w = 0, h = 0;
  float fov_x = 90, fov_y = 73.74f;
  ge::shooter::Vec3f origin;
  std::array<ge::shooter::Vec3f, 3> axis;
  int32_t time = 0, flags = 0;  // 1: no world, only its things (a figure on the HUD)
  size_t pictures_before = 0;
  std::vector<Q3CgameThing> things;
  int32_t polys = 0, lights = 0;
};

struct Q3CgameSound {
  int32_t sound = 0;  // a handle of `q3_cgame_name`'s sounds
  int32_t entity = 0, channel = 0;
  bool local = false, placed = false;  // placed: at `origin`, else at the entity
  ge::shooter::Vec3f origin;
};

// What one call into the module drew, played and sent.
struct Q3CgameFrame {
  std::vector<Q3CgamePicture> pictures;
  std::vector<Q3CgameScene> scenes;
  std::vector<Q3CgameSound> sounds;
  std::vector<int32_t> looping;  // the sounds looping now
  std::string printed;           // its console text
  std::vector<std::string> console, to_server;
  void clear();
};

enum class Q3CgameName : uint8_t { picture, model, skin, sound };

// The sound handle 0 plays: a sound asked for by a name the files lack, or never asked for.
inline constexpr std::string_view kQ3DefaultSound = "sound/feedback/hit.wav";

// A hosted module that draws: its settings and files (the core), the screen, its names, the frame
// being collected.
struct Q3ScreenModule : server::Q3ModuleCore {
  int32_t width = 640, height = 480;  // the screen it draws on, pixels
  // Whether a model, a skin or a sound by this name is in the files; every name is when not set.
  std::function<bool(std::string_view path)> has;
  // A model's box (its first frame's least and greatest corner); false when not known.
  std::function<bool(std::string_view model, ge::shooter::Vec3f& lo, ge::shooter::Vec3f& hi)>
      bounds;
  Q3CgameFrame* out = nullptr;                    // the frame being collected
  std::array<std::vector<std::string>, 4> names;  // by handle (0 none), one list each kind
  hud::Q3Tint colour;
  Q3CgameScene pending;  // the scene being laid down
  Q3Films films;         // the films it plays
};

namespace q3screen {

// The handle for `name` of `kind`, registered on first ask; 0 for none (a model, a skin or a sound
// the files lack: a missing sound is warned of in the frame's console text).
int32_t name_handle(Q3ScreenModule& m, Q3CgameName kind, std::string name);
// The name a handle stands for, "" for none (a sound's 0: kQ3DefaultSound).
std::string_view name_of(const Q3ScreenModule& m, Q3CgameName kind, int32_t handle);
// The screen's record written at `to`.
int32_t give_screen(Q3ScreenModule& m, int32_t to);
// A thing laid down from the record at `from`, into the pending scene.
int32_t lay_thing(Q3ScreenModule& m, int32_t from);
// The pending scene drawn by the view at `from`.
int32_t draw_view(Q3ScreenModule& m, int32_t from);
// The film calls, `a[0]` counted from the first (play, stop, run, draw, place), at `now_ms`.
int32_t film_call(Q3ScreenModule& m, int32_t which, const int32_t* a, int32_t now_ms);
// A picture: `a[1..8]` x, y, w, h, s1, t1, s2, t2 as floats' bits, `a[9]` its material.
int32_t draw_picture(Q3ScreenModule& m, const int32_t* a);
// The colour the next pictures are tinted, from four floats at `from` (0: white).
int32_t set_colour(Q3ScreenModule& m, int32_t from);
// The box of model handle `a[1]` written at `a[2]` (least) and `a[3]` (greatest); zero unknown.
int32_t model_bounds(Q3ScreenModule& m, const int32_t* a);
// A font of `points` points into the module's record at `to`: the game's `fonts/fontImage_<points>
// .dat` (256 glyphs of 80 bytes, its scale, its name) copied as it lies, each glyph's picture
// registered by the name it carries. Nothing is written when the game has no such file.
int32_t register_font(Q3ScreenModule& m, int32_t points, int32_t to);
// A tag's place written at `to`: at the model's origin, unturned.
int32_t place_tag(Q3ScreenModule& m, int32_t to);

}  // namespace q3screen

}  // namespace shooters_edge::client
