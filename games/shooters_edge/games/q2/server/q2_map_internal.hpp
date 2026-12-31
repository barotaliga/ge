// Quake II's movers and triggers, the parts their files share: the constants, the small
// helpers and the calls one file makes into another. Not part of the public API (q2_map.hpp).
//
// ge:summary Quake II's movers and triggers: the helpers and cross-file calls of q2_map*.cpp
// ge:keywords q2 movers triggers map-helpers
// ge:skill shooter
// ge:test tests/shooters_edge_q2_map_test.cpp
#pragma once

#include "shooters_edge/games/q2/server/q2_map.hpp"

#include "shooters_edge/classic/teleporters.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/trace.hpp"
#include "core/libm/libm.hpp"
#include "core/num.hpp"
#include "core/prng.hpp"
#include "shooter/mover_motion.hpp"
#include "shooter/turned.hpp"
#include "shooters_edge/games/q2/server/q2_campaign.hpp"
#include "shooters_edge/games/q2/server/q2_event.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_gz.hpp"
#include "shooters_edge/games/q2/server/q2_lines.hpp"
#include "shooters_edge/games/q2/server/q2_map_kinds.hpp"
#include "shooters_edge/games/q2/server/q2_monsters.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/games/q2/server/q2_targets.hpp"
#include "shooters_edge/server/messages.hpp"

namespace shooters_edge::server {
namespace gc = ge::classic;

namespace detail::q2_map {
namespace num = ge::core::num;

constexpr float kStep = 0.1f;
constexpr sh::MoverFrame kFrame{kStep, 10};
constexpr uint32_t kEveryone = 0xffffffffu;
constexpr float kDoorReach = 64;  // how far a door's field reaches out from it, across the floor
constexpr int kMaxUseDepth = 16;  // a chain of uses deeper than this is a loop: it stops

using namespace q2map;

constexpr float kStatic =
    3;  // a mover's start and stop: heard only near it (silent past ~410 units)
inline const char* kTalk = "misc/talk1.wav";
inline const char* kWindfly = "misc/windfly.wav";
inline const char* kElectro = "world/electro.wav";

inline bool deathmatch(const Q2Server& s) { return s.cvars.find("deathmatch")->on(); }

inline const std::string& key(const Q2Server& s, const Q2Entity& e, const char* name) {
  static const std::string kEmpty;
  if (e.block < 0 || size_t(e.block) >= s.map->entities.size()) return kEmpty;
  return s.map->entities[size_t(e.block)].get_any_case(name);
}

inline float number(const Q2Server& s, const Q2Entity& e, const char* name, float fallback) {
  const std::string& v = key(s, e, name);
  return v.empty() ? fallback : std::strtof(v.c_str(), nullptr);
}

inline sh::Vec3f unpack(const int32_t v[3]) {
  return {float(v[0]) * 0.125f, float(v[1]) * 0.125f, float(v[2]) * 0.125f};
}

inline void pack(int32_t out[3], sh::Vec3f v) {
  const float in[3] = {v.x, v.y, v.z};
  for (int i = 0; i < 3; i++)
    out[i] = static_cast<int16_t>(std::clamp(num::to_int32(double(in[i]) * 8), -32768, 32767));
}

// A move rounded to eighths, each axis half away from zero.
inline sh::Vec3f eighths(sh::Vec3f v) {
  const auto r = [](float x) {
    const double q = double(x) * 8;
    return float(double(q < 0 ? -num::to_int32(-q + 0.5) : num::to_int32(q + 0.5)) * 0.125);
  };
  return {r(v.x), r(v.y), r(v.z)};
}

inline void sound_at(Q2Server& s, int ent, sh::Vec3f at, const std::string& sample,
                     float volume = 1, float attenuation = 1, int channel = 2) {
  if (sample.empty()) return;
  NetEvent ev;
  ev.kind = EventKind::sound;
  ev.to = kEveryone;
  ev.ent = ent;
  ev.level = channel;  // the voice by default
  ev.origin = at;
  ev.values[0] = volume * 255.0f;
  ev.values[1] = attenuation;
  ev.text = sample;
  event(s, std::move(ev));
}

inline void effect(Q2Server& s, const char* name, sh::Vec3f at) {
  NetEvent ev;
  ev.kind = EventKind::point_effect;
  ev.to = kEveryone;
  ev.origin = at;
  ev.text = name;
  event(s, std::move(ev));
}

inline void print_all(Q2Server& s, std::string text) {
  NetEvent ev;
  ev.kind = EventKind::print;
  ev.to = kEveryone;
  ev.reliable = true;
  ev.level = 2;
  ev.text = std::move(text);
  event(s, std::move(ev));
}

inline std::string name_of(const Q2Server& s, int slot) {
  if (slot < 0 || slot >= sh::kMaxClients) return "someone";
  for (const auto& [k, v] : s.clients[slot].userinfo)
    if (k == "name") return v;
  return "someone";
}

inline Class class_of(std::string_view c) { return class_of_name(c); }

inline Class class_of(const Q2Entity& e) { return Class(e.classname.map_class()); }

inline bool is_door(Class c) { return c == kDoor || c == kDoorRotating; }
inline bool is_ship(const Q2Entity& e) {
  return e.classname == "misc_viper" || e.classname == "misc_strogg_ship" ||
         e.classname == "misc_crashviper" || e.classname == "misc_transport";
}
// The Reckoning's transport: a ship that sets off at once, unseen until its first use.
inline bool is_transport(const Q2Entity& e) { return e.classname == "misc_transport"; }

int index_of(const Q2Server& s, const Q2Entity& e);

inline bool brush(const Q2Entity& e) { return !e.model.empty() && e.model[0] == '*'; }
// Whether a box at `at` is inside mover `e`'s own brushes where it now stands (its box alone is far
// larger than a turned or an L-shaped mover: a thing beside a fan is not in the fan). `mask` is
// what stops the box: a mover's front may be a clip brush only players meet.
bool in_mover(const Q2Server& s, const Q2Entity& e, sh::Vec3f at, sh::Vec3f mins, sh::Vec3f maxs,
              int32_t mask = sh::kSqSolid | sh::kSqWindow);

// A turning mover's box is the cube round the sphere its corners sweep.
inline float reach(const Q2Entity& e) { return sh::turned_reach(e.mins, e.maxs); }
inline sh::Vec3f abs_min(const Q2Entity& e) {
  if (!e.turns) return e.origin + e.mins;
  const float r = reach(e);
  return e.origin - sh::Vec3f{r, r, r};
}
inline sh::Vec3f abs_max(const Q2Entity& e) {
  if (!e.turns) return e.origin + e.maxs;
  const float r = reach(e);
  return e.origin + sh::Vec3f{r, r, r};
}

// A point `d` from a mover's origin, in the mover's own frame at `angles`, and back (the one
// turned brush every game shares: shooter/turned.hpp).
using sh::to_world;
inline sh::Vec3f to_local(sh::Vec3f d, sh::Vec3f angles) { return sh::to_model(d, angles); }

inline bool overlap(sh::Vec3f alo, sh::Vec3f ahi, sh::Vec3f blo, sh::Vec3f bhi) {
  return alo.x < bhi.x && ahi.x > blo.x && alo.y < bhi.y && ahi.y > blo.y && alo.z < bhi.z &&
         ahi.z > blo.z;
}
// The same with faces that meet counted: a door's field is set off by a box that only reaches it.
inline bool meets(sh::Vec3f alo, sh::Vec3f ahi, sh::Vec3f blo, sh::Vec3f bhi) {
  return alo.x <= bhi.x && ahi.x >= blo.x && alo.y <= bhi.y && ahi.y >= blo.y && alo.z <= bhi.z &&
         ahi.z >= blo.z;
}

// The way of an entity's `angle` (−1 up, −2 down) or `angles`: their forward axis.
inline sh::Vec3f way_of(const Q2Server& s, const Q2Entity& e) {
  const std::string& angle = key(s, e, "angle");
  if (!angle.empty()) {
    const float a = std::strtof(angle.c_str(), nullptr);
    if (a == -1) return {0, 0, 1};
    if (a == -2) return {0, 0, -1};
  }
  if (e.angles.x == 0 && e.angles.y == 0 && e.angles.z == 0) return {1, 0, 0};
  return sh::angle_vectors({e.angles.x, e.angles.y, 0}).forward;
}

// Whether a trigger has a way at all: an angle other than 0, or angles. With none, a push stops
// the toucher and a trigger_multiple asks no facing.
inline bool has_angle(const Q2Server& s, const Q2Entity& e) {
  return std::strtof(key(s, e, "angle").c_str(), nullptr) != 0 || e.angles.x != 0 ||
         e.angles.y != 0 || e.angles.z != 0;
}

// What stops player `p`'s box: his own clip brushes with the solid ones.
inline int32_t player_mask(const Q2Player& p) {
  return p.alive ? sh::kSqMaskPlayerSolid : sh::kSqMaskDeadSolid;
}
// What stops a monster's box (or a corpse's): the monsters' clip brushes with the solid ones.
inline constexpr int32_t kBodyMask = sh::kSqSolid | sh::kSqWindow | sh::kSqMonster | 0x20000;

// Whether a player's box at `at` fits (in no solid of the map or a mover).
inline bool fits(const Q2Server& s, const Q2Player& p, sh::Vec3f at) {
  const ge::classic::Q2Trace t = map_trace(s, at, p.mins, p.maxs, at, player_mask(p));
  return !t.start_solid && !t.all_solid;
}
// A monster's box (or a corpse's) at `at`, clear of the world, the movers and the other monsters.
inline bool fits_body(const Q2Server& s, const Q2Entity& b, int entity, sh::Vec3f at) {
  const ge::classic::Q2Trace t = map_trace(s, at, b.mins, b.maxs, at, kBodyMask, entity);
  return !t.start_solid && !t.all_solid;
}

inline int index_of(const Q2Server& s, const Q2Entity& e) {
  return static_cast<int>(&e - s.entities.data());
}

void arrived(Q2Server& s, Q2Entity& e);
void door_go_up(Q2Server& s, Q2Entity& e, int activator);
void door_go_down(Q2Server& s, Q2Entity& e);
void plat_go_up(Q2Server& s, Q2Entity& e);
void plat_go_down(Q2Server& s, Q2Entity& e);
void use(Q2Server& s, int target, int activator, int depth, int other = -1);
void fire_targets(Q2Server& s, int ent, int activator, int depth, bool late = false);
void begin_move(Q2Entity& e, sh::Vec3f dest, int arrive);
void begin_turn(Q2Entity& e, sh::Vec3f dest, int arrive);
void step_move(Q2Server& s, Q2Entity& e);
void push_things(Q2Server& s, const Q2Entity& e, sh::Vec3f move, sh::Vec3f from,
                 sh::Vec3f from_angles);
int push(Q2Server& s, Q2Entity& e, sh::Vec3f move, sh::Vec3f turn, bool stop_type);
void blocked(Q2Server& s, Q2Entity& e, int slot);
void door_portals(Q2Server& s, const Q2Entity& e, bool open);
void door_use(Q2Server& s, Q2Entity& e, int activator);
void button_press(Q2Server& s, Q2Entity& e, int activator);
void secret_use(Q2Server& s, Q2Entity& e);
int corner_named(Q2Server& s, const std::string& name);
void train_next(Q2Server& s, Q2Entity& e);
void think(Q2Server& s, Q2Entity& e);
void trigger_fire(Q2Server& s, Q2Entity& e, int activator);
void place_player(Q2Server& s, int slot, sh::Vec3f origin, sh::Vec3f angles);
bool stand_player(Q2Server& s, int slot, sh::Vec3f origin, sh::Vec3f angles, sh::Vec3f velocity);
void teleport(Q2Server& s, Q2Entity& pad, int slot);
int quake_teleport_dest(Q2Server& s, const Q2Entity& e);
void quake_teleport(Q2Server& s, const Q2Entity& e, int slot);
void touch(Q2Server& s, Q2Entity& e, int slot);
void explosion(Q2Server& s, int i, int activator, int depth);
int disc_model(Q2Server& s);
void spawn_one(Q2Server& s, Q2Entity& e, Class c);
void link_doors(Q2Server& s);
void world_patterns(Q2Server& s);

}  // namespace detail::q2_map

}  // namespace shooters_edge::server
