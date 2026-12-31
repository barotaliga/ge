// Quake II's other single-player entities, the parts their files share: their kinds, the
// figures, the models and the small helpers. Not part of the public API (q2_targets.hpp).
//
// ge:summary Quake II's other entities: the helpers and cross-file calls of q2_targets*.cpp
// ge:keywords q2 targets target-helpers
// ge:skill shooter
// ge:test tests/shooters_edge_q2_targets_test.cpp
#pragma once

#include "shooters_edge/games/q2/server/q2_targets.hpp"
#include "shooters_edge/games/q2/server/q2_wire.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>

#include "bsp/map.hpp"
#include "core/libm/libm.hpp"
#include "core/prng.hpp"
#include "shooters_edge/games/q2/defs/q2_names.hpp"
#include "shooters_edge/games/q2/server/q2_combat.hpp"
#include "shooters_edge/games/q2/server/q2_event.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_gibs.hpp"
#include "shooters_edge/games/q2/server/q2_gz.hpp"
#include "shooters_edge/games/q2/server/q2_items.hpp"
#include "shooters_edge/games/q2/server/q2_lines.hpp"
#include "shooters_edge/games/q2/server/q2_map.hpp"
#include "shooters_edge/games/q2/server/q2_monsters.hpp"
#include "shooters_edge/games/q2/server/q2_reckoning.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"

namespace shooters_edge::server {
namespace detail::q2_targets {
constexpr float kStep = 0.1f;
constexpr uint32_t kEveryone = 0xffffffffu;
constexpr int32_t kSolid = sh::kSqSolid;

enum Kind : uint8_t {
  kNone,
  kKey,
  kCounter,
  kMonsterJump,
  kGravity,
  kKillbox,
  kSplash,
  kBlaster,
  kShake,
  kTempEntity,
  kExplosive,
  kBarrel,
  kLaser,
  kMalLaser,  // The Reckoning's pulsing laser: the laser's beam, burning once a `wait` + 0.1 s
  kLightRamp,
  kConveyor,
  kDeadSoldier,
  kFigure,
  kString,
  kCharacter,
  kObject,
  kSpawner,
  kBomb,
  kBreach,
  kTurretBase,
  kShip,  // a fly-by ship: the map runs it as a train; only its row is drawn here
  kClock,
  kGibPart,
};

// Asked of every entity many times a frame, so the names are a table built once (docs/perf.md
// § The single-player campaigns).
inline Kind kind_of(std::string_view c) {
  static constexpr std::pair<std::string_view, Kind> kKinds[] = {
      {"trigger_key", kKey},
      {"trigger_counter", kCounter},
      {"trigger_monsterjump", kMonsterJump},
      {"trigger_gravity", kGravity},
      {"func_killbox", kKillbox},
      {"target_splash", kSplash},
      {"target_blaster", kBlaster},
      {"target_earthquake", kShake},
      {"target_temp_entity", kTempEntity},
      {"func_explosive", kExplosive},
      {"misc_explobox", kBarrel},
      {"target_laser", kLaser},
      {"target_mal_laser", kMalLaser},
      {"target_lightramp", kLightRamp},
      {"func_conveyor", kConveyor},
      {"misc_deadsoldier", kDeadSoldier},
      {"misc_eastertank", kFigure},
      {"misc_easterchick", kFigure},
      {"misc_easterchick2", kFigure},
      {"misc_bigviper", kFigure},
      {"misc_blackhole", kFigure},
      {"misc_banner", kFigure},
      {"misc_satellite_dish", kFigure},
      {"light_mine1", kFigure},
      {"light_mine2", kFigure},
      {"viewthing", kFigure},
      {"misc_gib_arm", kGibPart},
      {"misc_gib_leg", kGibPart},
      {"misc_gib_head", kGibPart},
      {"target_string", kString},
      {"target_character", kCharacter},
      {"func_object", kObject},
      {"target_spawner", kSpawner},
      {"misc_viper_bomb", kBomb},
      {"turret_breach", kBreach},
      {"turret_base", kTurretBase},
      {"misc_viper", kShip},
      {"misc_strogg_ship", kShip},
      {"misc_crashviper", kShip},
      {"misc_transport", kShip},
      {"func_clock", kClock},
  };
  static const ge::classic::NameTable<Kind> kTable(kKinds, kNone);
  return kTable(c);
}
inline Kind kind_of(const Q2Entity& e) { return Kind(e.classname.target_kind()); }

// The still figures: model, box, and the frames they loop at 10 a second.
struct Figure {
  std::string_view classname;
  const char* model;
  sh::Vec3f mins, maxs;
  int first, last;
  bool solid;
};
constexpr Figure kFigures[] = {
    {"misc_eastertank",
     "models/monsters/tank/tris.md2",
     {-32, -32, -16},
     {32, 32, 32},
     254,
     292,
     true},
    {"misc_easterchick",
     "models/monsters/bitch/tris.md2",
     {-32, -32, 0},
     {32, 32, 32},
     208,
     246,
     true},
    {"misc_easterchick2",
     "models/monsters/bitch/tris.md2",
     {-32, -32, 0},
     {32, 32, 32},
     248,
     286,
     true},
    {"misc_bigviper",
     "models/ships/bigviper/tris.md2",
     {-176, -120, -24},
     {176, 120, 72},
     0,
     0,
     true},
    {"misc_blackhole", "models/objects/black/tris.md2", {-64, -64, 0}, {64, 64, 8}, 0, 18, false},
    // The banner waves from a frame of its own; the dish turns once on each use (0 to 38). The
    // lamps and the banner have no size of their own.
    {"misc_banner", "models/objects/banner/tris.md2", {}, {}, 0, 15, false},
    {"misc_satellite_dish",
     "models/objects/satellite/tris.md2",
     {-64, -64, 0},
     {64, 64, 128},
     0,
     0,
     true},
    {"light_mine1", "models/objects/minelite/light1/tris.md2", {}, {}, 0, 0, true},
    {"light_mine2", "models/objects/minelite/light2/tris.md2", {}, {}, 0, 0, true},
    // A developer's model on show: the banner's first 7 frames, from half a second in.
    {"viewthing", "models/objects/banner/tris.md2", {-16, -16, -24}, {16, 16, 32}, 0, 6, true},
};
constexpr int kDishLast = 38;
inline const Figure* figure_of(std::string_view c) {
  for (const Figure& f : kFigures)
    if (f.classname == c) return &f;
  return nullptr;
}

inline const char* kBarrelModel = "models/objects/barrels/tris.md2";
inline const char* kBodyModel = "models/deadbods/dude/tris.md2";
inline const char* kBombModel = "models/objects/bomb/tris.md2";
constexpr int kSpares = 8;  // the monsters a spawner can make (made waiting as the map loads)
inline const char* kShakeSound =
    "world/qua"
    "ke.wav";  // the rumble (the pack's own file name)

inline bool deathmatch(const Q2Server& s) { return s.cvars.find("deathmatch")->on(); }
inline bool coop(const Q2Server& s) { return !deathmatch(s) && s.cvars.find("coop")->on(); }
inline float crandom(Q2Server& s) { return float(2 * (ge::core::next(s.rng) - 0.5)); }

inline std::string key(const Q2Server& s, const Q2Entity& e, const char* name) {
  if (e.block < 0 || size_t(e.block) >= s.map->entities.size()) return {};
  return s.map->entities[size_t(e.block)].get(name);
}
inline float number(const Q2Server& s, const Q2Entity& e, const char* name, float fallback) {
  const std::string v = key(s, e, name);
  return v.empty() ? fallback : std::strtof(v.c_str(), nullptr);
}

inline sh::Vec3f unpack(const int32_t v[3]) {
  return {float(v[0]) * 0.125f, float(v[1]) * 0.125f, float(v[2]) * 0.125f};
}

inline void sound_at(Q2Server& s, int e, sh::Vec3f at, const char* sample,
                     bool everywhere = false) {
  NetEvent ev;
  ev.kind = EventKind::sound;
  ev.to = kEveryone;
  ev.ent = map_row(e);
  ev.level = 2;
  ev.origin = at;
  ev.values[0] = 255;
  ev.values[1] = everywhere ? 0.0f : 1.0f;
  ev.text = sample;
  event(s, std::move(ev));
}

inline bool alive(const Q2Server& s, int slot) {
  return slot >= 0 && slot < sh::kMaxClients && s.clients[slot].active && s.players[slot].alive;
}

inline void add_model(Q2Server& s, Q2Entity& e, const char* model) {
  const auto found = std::find(s.models.begin(), s.models.end(), model);
  e.modelindex = static_cast<int>(found - s.models.begin());
  if (found == s.models.end()) s.models.emplace_back(model);
}
inline void add_sound(Q2Server& s, const char* sample) {
  if (std::find(s.sounds.begin(), s.sounds.end(), sample) == s.sounds.end())
    s.sounds.emplace_back(sample);
}

inline sh::Vec3f way(float yaw) { return sh::angle_vectors({0, yaw, 0}).forward; }
inline sh::Vec3f way_of(const Q2Entity& e) {  // its angle: -1 up, -2 down
  if (e.angles.y == -1) return {0, 0, 1};
  if (e.angles.y == -2) return {0, 0, -1};
  return sh::angle_vectors(e.angles).forward;
}
inline sh::Vec3f centre(const Q2Entity& e) { return e.origin + (e.mins + e.maxs) * 0.5f; }

inline bool overlap(sh::Vec3f alo, sh::Vec3f ahi, sh::Vec3f blo, sh::Vec3f bhi) {
  return alo.x < bhi.x && ahi.x > blo.x && alo.y < bhi.y && ahi.y > blo.y && alo.z < bhi.z &&
         ahi.z > blo.z;
}

constexpr double kDegrees = 180.0 / 3.14159265358979323846;

int gib_part(std::string_view classname);
int chunk_model(Q2Server& s, int n);
float rnd1(Q2Server& s);
void blow(Q2Server& s, int i, int attacker, int cause, const sh::Vec3f* from = nullptr);
int player_in(const Q2Server& s, sh::Vec3f lo, sh::Vec3f hi);
float gravity(const Q2Server& s);
void fall_object(Q2Server& s, int i);
void fly_bomb(Q2Server& s, int i);
float wrap180(float a);
void clock_reset(Q2Entity& e);
std::string two(int v);
std::string clock_text(int seconds, int style);
void clock_think(Q2Server& s, int i);
uint32_t laser_colour(int spawnflags);
void laser_think(Q2Server& s, int i);
void turn_breach(Q2Server& s, int i);

}  // namespace detail::q2_targets

}  // namespace shooters_edge::server
