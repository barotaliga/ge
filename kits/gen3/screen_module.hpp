// WHAT A HOSTED CLIENT GAME AND A HOSTED MENU MODULE SHARE: a game's client game module and its
// menus module (Quake III Arena's hosts them in q3_cgame_host.hpp and q3_ui_host.hpp) ask the
// renderer for the same things by the same records, so one piece answers both: the screen's record
// (its size, its shape), names registered by handle (pictures, models, skins, sounds, each from 1;
// a model or skin the host says is missing is 0 so the module's own fallbacks run), a font's
// glyphs, the colour set and the pictures cut from materials, the things laid down and the view
// that draws them, a tag's place, and what a call collected (`ScreenFrame`).
//
// ge:summary What a hosted client game and menu module share: the screen, names, 2D, scenes
// ge:keywords screen-module hosted-module stretch-pic refdef refentity glconfig name-handle
// ge:keywords screen draw_picture lay_thing draw_view give_screen mod-hud mod-menu
// ge:keywords register_font font-image glyphs team-arena
// ge:skill gen3 quakec ui
// ge:test tests/shooters_edge_q3_cgame_host_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/films.hpp"
#include "gen3/module_core.hpp"
#include "shooter/vec.hpp"

namespace ge::gen3 {

// The colour a picture is tinted, each part from 0 to 1.
struct ScreenTint {
  float r = 1, g = 1, b = 1, a = 1;
  bool operator==(const ScreenTint&) const = default;
};

// One picture on the 2D layer, in screen pixels: the part (s, t from 0 to 1) of a material.
struct ScreenPicture {
  float x = 0, y = 0, w = 0, h = 0;
  float s1 = 0, t1 = 0, s2 = 1, t2 = 1;
  ScreenTint tint;
  int32_t material = 0;  // a handle of `screen::name_of`'s pictures
  int32_t film = -1;     // a film's handle (films.hpp): its picture instead of a material's
};

// A model or a sprite in a scene, as the module laid it down (the renderer's record).
struct ScreenThing {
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
struct ScreenScene {
  int32_t x = 0, y = 0, w = 0, h = 0;
  float fov_x = 90, fov_y = 73.74f;
  ge::shooter::Vec3f origin;
  std::array<ge::shooter::Vec3f, 3> axis;
  int32_t time = 0, flags = 0;  // 1: no world, only its things (a figure on the HUD)
  size_t pictures_before = 0;
  std::vector<ScreenThing> things;
  int32_t polys = 0, lights = 0;
};

struct ScreenSound {
  int32_t sound = 0;  // a handle of `screen::name_of`'s sounds
  int32_t entity = 0, channel = 0;
  bool local = false, placed = false;  // placed: at `origin`, else at the entity
  ge::shooter::Vec3f origin;
};

// What one call into the module drew, played and sent.
struct ScreenFrame {
  std::vector<ScreenPicture> pictures;
  std::vector<ScreenScene> scenes;
  std::vector<ScreenSound> sounds;
  std::vector<int32_t> looping;  // the sounds looping now
  std::string printed;           // its console text
  std::vector<std::string> console, to_server;
  void clear();
};

enum class ScreenName : uint8_t { picture, model, skin, sound };

// The sound handle 0 plays: a sound asked for by a name the files lack, or never asked for (the
// generation's own file, the one Quake III Arena ships).
inline constexpr std::string_view kDefaultSound = "sound/feedback/hit.wav";

// A hosted module that draws: its settings and files (the core), the screen, its names, the frame
// being collected.
struct ScreenModule : ModuleCore {
  int32_t width = 640, height = 480;  // the screen it draws on, pixels
  // Whether a model, a skin or a sound by this name is in the files; every name is when not set.
  std::function<bool(std::string_view path)> has;
  // A model's box (its first frame's least and greatest corner); false when not known.
  std::function<bool(std::string_view model, ge::shooter::Vec3f& lo, ge::shooter::Vec3f& hi)>
      bounds;
  ScreenFrame* out = nullptr;                     // the frame being collected
  std::array<std::vector<std::string>, 4> names;  // by handle (0 none), one list each kind
  ScreenTint colour;
  ScreenScene pending;  // the scene being laid down
  Films films;          // the films it plays
};

namespace screen {

// The handle for `name` of `kind`, registered on first ask; 0 for none (a model, a skin or a sound
// the files lack: a missing sound is warned of in the frame's console text).
int32_t name_handle(ScreenModule& m, ScreenName kind, std::string name);
// The name a handle stands for, "" for none (a sound's 0: kDefaultSound).
std::string_view name_of(const ScreenModule& m, ScreenName kind, int32_t handle);
// The screen's record written at `to`.
int32_t give_screen(ScreenModule& m, int32_t to);
// A thing laid down from the record at `from`, into the pending scene.
int32_t lay_thing(ScreenModule& m, int32_t from);
// The pending scene drawn by the view at `from`.
int32_t draw_view(ScreenModule& m, int32_t from);
// The film calls, `a[0]` counted from the first (play, stop, run, draw, place), at `now_ms`.
int32_t film_call(ScreenModule& m, int32_t which, const int32_t* a, int32_t now_ms);
// A picture: `a[1..8]` x, y, w, h, s1, t1, s2, t2 as floats' bits, `a[9]` its material.
int32_t draw_picture(ScreenModule& m, const int32_t* a);
// The colour the next pictures are tinted, from four floats at `from` (0: white).
int32_t set_colour(ScreenModule& m, int32_t from);
// The box of model handle `a[1]` written at `a[2]` (least) and `a[3]` (greatest); zero unknown.
int32_t model_bounds(ScreenModule& m, const int32_t* a);
// A font of `points` points into the module's record at `to`: the game's `fonts/fontImage_<points>
// .dat` (256 glyphs of 80 bytes, its scale, its name) copied as it lies, each glyph's picture
// registered by the name it carries. Nothing is written when the game has no such file.
int32_t register_font(ScreenModule& m, int32_t points, int32_t to);
// A tag's place written at `to`: at the model's origin, unturned.
int32_t place_tag(ScreenModule& m, int32_t to);

}  // namespace screen

}  // namespace ge::gen3
