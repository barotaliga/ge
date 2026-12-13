// What a hosted client game and menu module share (q3_screen_module.hpp): the renderer's records
// in the module's memory, names by handle, pictures and scenes collected.
//
// ge:summary The records and calls a hosted Quake III Arena client game and menu module share
// ge:keywords q3 screen-module refdef refentity glconfig stretch-pic name-handle tag
// ge:skill progs shooter ui
// ge:test tests/shooters_edge_q3_cgame_host_test.cpp
#include "shooters_edge/q3/client/q3_screen_module.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

#include "progs/qvm.hpp"
#include "shooters_edge/q3/server/q3_text.hpp"

namespace shooters_edge::client {

namespace gp = ge::progs;
namespace vm3 = server::q3vm;

void Q3CgameFrame::clear() {
  pictures.clear();
  scenes.clear();
  sounds.clear();
  looping.clear();
  printed.clear();
  console.clear();
  to_server.clear();
}

namespace {

using vm3::put;
using vm3::take;
using vm3::vec_at;

// The screen: four texts the module reads for the renderer's name and powers, then numbers; the
// size, its shape and whether it fills the display are the ones it uses.
struct ScreenRecord {
  static constexpr int32_t kTextures = 11264, kWidth = 11304, kHeight = 11308, kAspect = 11312,
                           kRate = 11316, kFull = 11320, kSize = 11332;
};
// A view asked for: its rectangle, its fields of view, the eye and its axes, the time, flags.
struct ViewRecord {
  static constexpr int32_t kRect = 0, kFov = 16, kEye = 24, kAxis = 36, kTime = 72, kFlags = 76,
                           kSize = 368;
};
// A thing laid down: kind, flags, model, lighting origin, (shadow), axes, (scaled), origin, frame,
// old origin, old frame, back lerp, skin number, skin, material, colour, (texture offset),
// material time, radius, rotation.
struct ThingRecord {
  static constexpr int32_t kKind = 0, kFlags = 4, kModel = 8, kLight = 12, kAxis = 28, kOrigin = 68,
                           kFrame = 80, kOldOrigin = 84, kOldFrame = 96, kBackLerp = 100,
                           kSkin = 108, kMaterial = 112, kRgba = 116, kMaterialTime = 128,
                           kRadius = 132, kRotation = 136, kSize = 140;
};
// A tag's place: its origin and three axes.
constexpr int32_t kTagSize = 48;

float f_at(const int32_t* a, int i) { return vm3::as_float(a[i]); }

}  // namespace

namespace q3screen {

// NAMES: a handle is a name's place in its kind's list, from 1.
int32_t name_handle(Q3ScreenModule& m, Q3CgameName kind, std::string name) {
  if (name.empty()) return 0;
  std::vector<std::string>& list = m.names[static_cast<size_t>(kind)];
  if (kind == Q3CgameName::model || kind == Q3CgameName::skin)
    if (m.has && !m.has(name)) return 0;
  // A sound the files lack is warned of each time it is asked for and gets handle 0, which plays
  // the game's default sound (`name_of`).
  if (kind == Q3CgameName::sound && m.has && !m.has(name)) {
    if (m.out != nullptr)
      m.out->printed += "^3WARNING: could not find " + name + " - using default\n";
    return 0;
  }
  for (size_t i = 0; i < list.size(); ++i)
    if (server::q3_same_text(list[i], name)) return static_cast<int32_t>(i) + 1;
  list.push_back(std::move(name));
  return static_cast<int32_t>(list.size());
}

std::string_view name_of(const Q3ScreenModule& m, Q3CgameName kind, int32_t handle) {
  if (handle == 0 && kind == Q3CgameName::sound) return kQ3DefaultSound;
  if (handle <= 0) return {};
  const std::vector<std::string>& list = m.names[static_cast<size_t>(kind)];
  return handle <= static_cast<int32_t>(list.size())
             ? std::string_view(list[static_cast<size_t>(handle) - 1])
             : std::string_view();
}

int32_t give_screen(Q3ScreenModule& m, int32_t to) {
  uint8_t* p = gp::qvm_ptr(m.vm, to, ScreenRecord::kSize, "the screen's record");
  if (p == nullptr) return 0;
  std::memset(p, 0, ScreenRecord::kSize);
  static constexpr std::string_view kName = "Shooter's Edge";
  std::memcpy(p, kName.data(), kName.size());
  put<int32_t>(p + ScreenRecord::kTextures, 2048);
  put<int32_t>(p + ScreenRecord::kWidth, m.width);
  put<int32_t>(p + ScreenRecord::kHeight, m.height);
  put<float>(p + ScreenRecord::kAspect,
             static_cast<float>(m.width) / static_cast<float>(std::max(m.height, 1)));
  put<int32_t>(p + ScreenRecord::kRate, 60);
  put<int32_t>(p + ScreenRecord::kFull, 1);
  return 0;
}

// THE SCENE being laid down, and the view that draws it.
int32_t lay_thing(Q3ScreenModule& m, int32_t from) {
  const uint8_t* p = gp::qvm_ptr(m.vm, from, ThingRecord::kSize, "a thing for the scene");
  if (p == nullptr) return 0;
  Q3CgameThing t;
  t.kind = take<int32_t>(p + ThingRecord::kKind);
  t.flags = take<int32_t>(p + ThingRecord::kFlags);
  t.model = take<int32_t>(p + ThingRecord::kModel);
  t.lighting_origin = vec_at(m.vm, from + ThingRecord::kLight);
  for (int i = 0; i < 3; ++i)
    t.axis[static_cast<size_t>(i)] = vec_at(m.vm, from + ThingRecord::kAxis + 12 * i);
  t.origin = vec_at(m.vm, from + ThingRecord::kOrigin);
  t.frame = take<int32_t>(p + ThingRecord::kFrame);
  t.old_origin = vec_at(m.vm, from + ThingRecord::kOldOrigin);
  t.old_frame = take<int32_t>(p + ThingRecord::kOldFrame);
  t.back_lerp = take<float>(p + ThingRecord::kBackLerp);
  t.skin = take<int32_t>(p + ThingRecord::kSkin);
  t.material = take<int32_t>(p + ThingRecord::kMaterial);
  std::memcpy(t.rgba.data(), p + ThingRecord::kRgba, 4);
  t.material_time = take<float>(p + ThingRecord::kMaterialTime);
  t.radius = take<float>(p + ThingRecord::kRadius);
  t.rotation = take<float>(p + ThingRecord::kRotation);
  m.pending.things.push_back(t);
  return 0;
}

int32_t draw_view(Q3ScreenModule& m, int32_t from) {
  const uint8_t* p = gp::qvm_ptr(m.vm, from, ViewRecord::kSize, "a view");
  if (p == nullptr) return 0;
  Q3CgameScene s = std::move(m.pending);
  m.pending = Q3CgameScene{};
  s.x = take<int32_t>(p + ViewRecord::kRect);
  s.y = take<int32_t>(p + ViewRecord::kRect + 4);
  s.w = take<int32_t>(p + ViewRecord::kRect + 8);
  s.h = take<int32_t>(p + ViewRecord::kRect + 12);
  s.fov_x = take<float>(p + ViewRecord::kFov);
  s.fov_y = take<float>(p + ViewRecord::kFov + 4);
  s.origin = vec_at(m.vm, from + ViewRecord::kEye);
  for (int i = 0; i < 3; ++i)
    s.axis[static_cast<size_t>(i)] = vec_at(m.vm, from + ViewRecord::kAxis + 12 * i);
  s.time = take<int32_t>(p + ViewRecord::kTime);
  s.flags = take<int32_t>(p + ViewRecord::kFlags);
  s.pictures_before = m.out->pictures.size();
  m.out->scenes.push_back(std::move(s));
  return 0;
}

int32_t register_font(Q3ScreenModule& m, int32_t points, int32_t to) {
  constexpr size_t kGlyphs = 256, kGlyph = 80, kName = 32, kFont = kGlyphs * kGlyph + 4 + 64;
  std::string bytes;
  if (points <= 0) points = 12;  // a size not given: the smallest font's
  if (!m.host.read || !m.host.read("fonts/fontImage_" + std::to_string(points) + ".dat", bytes) ||
      bytes.size() != kFont)
    return 0;
  uint8_t* p = ge::progs::qvm_ptr(m.vm, to, static_cast<uint32_t>(kFont), "a font's record");
  if (p == nullptr) return 0;
  std::memcpy(p, bytes.data(), kFont);
  for (size_t g = 0; g < kGlyphs; g++) {
    uint8_t* glyph = p + g * kGlyph;
    const char* name = reinterpret_cast<const char*>(glyph + kGlyph - kName);
    const std::string picture(name, strnlen(name, kName));
    vm3::put<int32_t>(glyph + kGlyph - kName - 4,
                      picture.empty() ? 0 : name_handle(m, Q3CgameName::picture, picture));
  }
  return 0;
}

int32_t draw_picture(Q3ScreenModule& m, const int32_t* a) {
  Q3CgamePicture pic;
  pic.x = f_at(a, 1);
  pic.y = f_at(a, 2);
  pic.w = f_at(a, 3);
  pic.h = f_at(a, 4);
  pic.s1 = f_at(a, 5);
  pic.t1 = f_at(a, 6);
  pic.s2 = f_at(a, 7);
  pic.t2 = f_at(a, 8);
  pic.material = a[9];
  pic.tint = m.colour;
  m.out->pictures.push_back(pic);
  return 0;
}

int32_t film_call(Q3ScreenModule& m, int32_t which, const int32_t* a, int32_t now_ms) {
  switch (which) {
    case 0:
      return q3_film_play(m.films, m.host.read, vm3::text_at(m.vm, a[1]), a[2], a[3], a[4], a[5],
                          a[6], now_ms);
    case 1:
      return static_cast<int32_t>(q3_film_stop(m.films, a[1]));
    case 2:
      return static_cast<int32_t>(q3_film_run(m.films, a[1], now_ms));
    case 3: {
      if (a[1] < 0 || a[1] >= kQ3FilmSlots) return 0;
      const Q3Film& f = m.films.slots[static_cast<size_t>(a[1])];
      if (f.path.empty()) return 0;
      // Placed in the module's 640 by 480 screen, drawn on the real one.
      const float sx = static_cast<float>(m.width) / 640.0F;
      const float sy = static_cast<float>(m.height) / 480.0F;
      Q3CgamePicture pic;
      pic.x = f.x * sx, pic.y = f.y * sy, pic.w = f.w * sx, pic.h = f.h * sy;
      pic.film = a[1];
      m.out->pictures.push_back(pic);
      return 0;
    }
    default:
      q3_film_place(m.films, a[1], a[2], a[3], a[4], a[5]);
      return 0;
  }
}

int32_t set_colour(Q3ScreenModule& m, int32_t from) {
  m.colour = hud::Q3Tint{};
  if (from == 0) return 0;
  if (const uint8_t* p = gp::qvm_ptr(m.vm, from, 16, "a colour")) {
    m.colour.r = take<float>(p);
    m.colour.g = take<float>(p + 4);
    m.colour.b = take<float>(p + 8);
    m.colour.a = take<float>(p + 12);
  }
  return 0;
}

int32_t place_tag(Q3ScreenModule& m, int32_t to) {
  uint8_t* p = gp::qvm_ptr(m.vm, to, kTagSize, "a tag's place");
  if (p == nullptr) return 0;
  std::memset(p, 0, kTagSize);
  for (int i = 0; i < 3; ++i)
    put<float>(p + 12 + 16 * static_cast<ptrdiff_t>(i), 1.0f);  // the axes unturned
  return 0;
}

int32_t model_bounds(Q3ScreenModule& m, const int32_t* a) {
  ge::shooter::Vec3f lo, hi;
  const std::string name(name_of(m, Q3CgameName::model, a[1]));
  if (name.empty() || !m.bounds || !m.bounds(name, lo, hi)) lo = hi = ge::shooter::Vec3f{};
  if (uint8_t* p = gp::qvm_ptr(m.vm, a[2], 12, "a model's least corner")) vm3::put_vec(p, lo);
  if (uint8_t* p = gp::qvm_ptr(m.vm, a[3], 12, "a model's greatest corner")) vm3::put_vec(p, hi);
  return 0;
}

}  // namespace q3screen

}  // namespace shooters_edge::client
