// Ground Zero's bosses, the parts their files share: who a boss is, its frames, the small
// helpers and the calls one file makes into another. Not part of the public API (q2_gz.hpp).
//
// ge:summary Ground Zero's bosses: the helpers and cross-file calls of q2_gz_bosses*.cpp
// ge:keywords q2 ground-zero boss boss-helpers
// ge:skill shooter
// ge:test tests/shooters_edge_q2_gz_bosses_test.cpp
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

#include "core/libm/libm.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_fight_kit.hpp"
#include "shooters_edge/games/q2/server/q2_gibs.hpp"
#include "shooters_edge/games/q2/server/q2_map.hpp"
#include "shooters_edge/games/q2/server/q2_monster_ai.hpp"
#include "shooters_edge/games/q2/server/q2_monsters.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"

namespace shooters_edge::server::monster_ai {
namespace detail::q2_gz_bosses {
constexpr std::string_view kCarrier = "monster_carrier";
constexpr std::string_view kWidow = "monster_widow";
constexpr std::string_view kWidow2 = "monster_widow2";
constexpr const char* kStalker = "monster_stalker";
constexpr const char* kFlyer = "monster_flyer";
constexpr const char* kKamikaze = "monster_kamikaze";
constexpr const char* kLegs = "models/monsters/legs/tris.md2";
constexpr const char* kSpawnSound = "medic_commander/monsterspawn1.wav";
constexpr const char* kRailSound = "gladiator/railgun.wav";
constexpr int kSpares = 12;  // bodies made with the map for each boss's brood
constexpr double kDegrees = 57.29577951308232;

enum class Who : uint8_t { none, carrier, widow, widow2 };

inline Who who(std::string_view classname) {
  if (classname == kCarrier) return Who::carrier;
  if (classname == kWidow) return Who::widow;
  if (classname == kWidow2) return Who::widow2;
  return Who::none;
}
inline Who who(const Q2Monster& m) { return who(kind(m).classname); }

// The moves a boss plays by hand: their first model frame and their frames.
enum Move : uint8_t {
  kNone,
  // The carrier's.
  kGunsIn,
  kGuns,
  kGunsOut,
  kGrenadesIn,
  kGrenades,
  kGrenadesOut,
  kRockets,
  kRail,
  kLaunch,
  kCarrierFlinch,
  kCarrierPain,
  // The widow's.
  kBlasterIn,
  kBlaster,
  kBlasterOut,
  kBlasterOutRight,
  kBlasterOutLeft,
  kRailIn,
  kRailAhead,
  kRailRight,
  kRailLeft,
  kCharge,
  kSpawn,
  kKick,
  kWidowFlinch,
  kWidowPain,
  // Her second stage's.
  kBeamIn,
  kBeam,
  kBeamOut,
  kDisruptor,
  kSpawn2,
  kTongue,
  kWidow2Pain,
};
struct Frames {
  int16_t first, count;
};
constexpr Frames kFrames[] = {
    {0, 0},   {13, 8}, {21, 3},  {24, 4},  {28, 6},  {34, 4},  {38, 6},  {28, 1},   {0, 9},
    {44, 18}, {44, 4}, {62, 10}, {59, 3},  {61, 19}, {80, 2},  {116, 5}, {121, 5},  {126, 4},
    {32, 9},  {41, 9}, {50, 9},  {24, 8},  {82, 18}, {161, 8}, {113, 3}, {100, 13}, {35, 4},
    {39, 5},  {40, 2}, {28, 7},  {10, 18}, {47, 8},  {55, 5},
};

// ---- Helpers ----

inline float wrap(float a) {
  while (a > 180) a -= 360;
  while (a < -180) a += 360;
  return a;
}

inline int row_of(const Q2Server& s, const Q2Monster& m) {
  return static_cast<int>(&m - s.monsters.data());
}

inline sh::ViewAxes axes(const Q2Entity& e) {
  return sh::angle_vectors(sh::Vec3f{0, e.angles.y, 0});
}

// A point on the boss's body: `f` forward, `r` right (negative left), `u` up from its origin.
inline sh::Vec3f at_body(const Q2Entity& e, float f, float r, float u) {
  const sh::ViewAxes ax = axes(e);
  return e.origin + ax.forward * f + ax.right * r + sh::Vec3f{0, 0, u};
}

// The angles (pitch positive down, yaw) of direction `d`.
inline sh::Vec3f angles_of(sh::Vec3f d) {
  const double flat = double(sh::length(sh::Vec3f{d.x, d.y, 0}));
  return {static_cast<float>(-ge::core::libm::atan2(double(d.z), flat) * kDegrees),
          static_cast<float>(ge::core::libm::atan2(double(d.y), double(d.x)) * kDegrees), 0};
}

inline sh::Vec3f unit(sh::Vec3f d) {
  sh::normalize(d);
  return d;
}

// Its enemy's bearing from its facing, degrees to the right.
inline float bearing_right(const Q2Server& s, const Q2Monster& m) {
  const Q2Entity& e = s.entities[size_t(m.entity)];
  return wrap(e.angles.y - yaw_to(foe_at(s, m.enemy) - e.origin));
}

inline bool enemy_player(const Q2Monster& m) { return m.enemy >= 0 && m.enemy < sh::kMaxClients; }

inline bool coop(const Q2Server& s) {
  return s.cvars.find("coop")->on() && !s.cvars.find("deathmatch")->on();
}

inline int players_in(const Q2Server& s) {
  int n = 0;
  for (int i = 0; i < sh::kMaxClients; i++)
    if (hunted(s, i)) n++;
  return n;
}

// Its slots for its brood: the carrier's by skill; a widow's by skill, more in co-op.
inline int slots(const Q2Server& s, Who w) {
  const int sk = std::clamp(skill(s), 0, 3);
  if (w == Who::carrier) {
    constexpr int kSlots[4] = {3, 6, 6, 9};
    return kSlots[sk];
  }
  constexpr int kSlots[4] = {3, 3, 4, 6};
  int n = kSlots[sk];
  if (coop(s)) n = std::min(6, n + sk * std::max(0, players_in(s) - 1));
  return n;
}
inline int left(const Q2Server& s, const Q2Monster& m) { return slots(s, who(m)) - m.called; }

inline void show(Q2Monster& m, int frame, Frames run) {
  m.pose.shown = frame;
  m.pose.shown_run = {static_cast<int16_t>(run.first),
                      static_cast<int16_t>(run.first + std::max<int16_t>(run.count, 1) - 1)};
}

inline void begin(Q2Monster& m, Move mv) {
  m.boss.move = mv;
  m.boss.frame = 0;
}

// A turn toward `ideal` of at most `most` degrees.
inline void turn_by(Q2Entity& e, float ideal, float most) {
  const float d = std::clamp(wrap(ideal - e.angles.y), -most, most);
  e.angles.y += d;
  if (e.angles.y < 0) e.angles.y += 360;
  if (e.angles.y >= 360) e.angles.y -= 360;
}

// A frame's move: toward its enemy (unless it steers by hand), then `dist` along its facing.
inline void charge(Q2Server& s, Q2Monster& m, float dist) {
  Q2Entity& e = body(s, m);
  if (!m.boss.manual && foe_alive(s, m.enemy)) {
    m.ideal_yaw = yaw_to(foe_at(s, m.enemy) - e.origin);
    turn(e, kind(m), m.ideal_yaw);
  }
  if (dist != 0) step(s, m, forward_of(e.angles.y) * dist);
}

// A gun's flash at `from` along `d`: the protocol's monster flash `value`.
inline void flash(Q2Server& s, const Q2Monster& m, sh::Vec3f from, sh::Vec3f d, int value) {
  fight_monster_line(s, "te_monster_flash.boss", m.entity, from, from + d * 16.0f, value);
}

// A bullet from `from` toward `to`, spread `h` across and `v` up at 8192.
inline void bullet(Q2Server& s, const Q2Monster& m, sh::Vec3f from, sh::Vec3f to, int damage,
                   int kick, float h, float v) {
  const sh::ViewAxes ax = sh::angle_vectors(angles_of(to - from));
  const float high = crandom(s) * v;
  const float wide = crandom(s) * h;
  const sh::Vec3f end = from + ax.forward * 8192.0f + ax.right * wide + ax.up * high;
  fight_monster_bullet(s, m.entity, from, end, damage, kick, cause_of(m));
}

// A blow to its enemy within `reach` of a point `reach` forward: `lo`..`hi`, a push of `kick`
// along its facing (half in the air for a player).
inline bool hit(Q2Server& s, Q2Monster& m, float reach, int lo, int hi, float kick) {
  if (!foe_alive(s, m.enemy)) return false;
  const Q2Entity& e = body(s, m);
  const sh::Vec3f at = foe_at(s, m.enemy);
  if (sh::length(at - e.origin) > reach + 32 || !reaches(s, m, m.enemy, kOpaque)) return false;
  const int dmg = lo + static_cast<int>(random01(s) * (hi - lo + 1));
  const sh::Vec3f dir = forward_of(e.angles.y);
  hurt_foe(s, m, dmg, dir);
  if (enemy_player(m)) {
    const bool grounded = s.players[m.enemy].on_ground;
    fight_kick(s, m.enemy, dir * (grounded ? kick : kick * 0.5f));
  }
  return true;
}

// A blast where something on its body bursts: the effect and its small pieces.
inline void debris(Q2Server& s, sh::Vec3f at, int meat, int metal, float factor) {
  for (int i = 0; i < meat; i++) gibs_debris(s, s.gib_models[0], at, {}, factor * 0.5f);
  for (int i = 0; i < metal; i++) gibs_debris(s, s.gib_models[3], at, {}, factor);
}
inline void boom(Q2Server& s, sh::Vec3f at, const char* name = "te_explosion1") {
  fight_effect(s, name, at);
}
// A large piece of the widow (`model` its file) thrown from `at`.
inline void widow_gib(Q2Server& s, const char* model, sh::Vec3f at, float factor) {
  const auto found = std::find(s.models.begin(), s.models.end(), model);
  if (found != s.models.end())
    gibs_debris(s, static_cast<int>(found - s.models.begin()), at, {}, factor);
}

int grow_one(Q2Server& s, Q2Monster& m, const char* classname, sh::Vec3f at);
Q2Monster* bring(Q2Server& s, Q2Monster& m, int i, int foe);
void shield_up(Q2Server& s, Q2Monster& m);
void answer(Q2Server& s, Q2Monster& m);
void carrier_guns(Q2Server& s, Q2Monster& m);
void carrier_grenade(Q2Server& s, Q2Monster& m);
void carrier_rockets(Q2Server& s, Q2Monster& m, int foe);
void coop_check(Q2Server& s, Q2Monster& m);
bool rail_ready(const Q2Server& s, const Q2Monster& m);
void start_rail(Q2Server& s, Q2Monster& m, Move mv);
void carrier_choose(Q2Server& s, Q2Monster& m);
void carrier_guns_again(Q2Server& s, Q2Monster& m);
bool carrier_attacks(Q2Server& s, Q2Monster& m);
bool carrier_frame(Q2Server& s, Q2Monster& m, int mv, int i);
void carrier_pain(Q2Server& s, Q2Monster& m, int damage);
int widow_damage(const Q2Monster& m, int base);
sh::Vec3f widow_muzzle(const Q2Entity& e);
void widow_bolt(Q2Server& s, Q2Monster& m, sh::Vec3f from, sh::Vec3f d, int value);
int blaster_frame(float right);
float blaster_angle(int k);
int blaster_flash(int k);
void blaster_fire(Q2Server& s, Q2Monster& m, int k);
void widow_grow(Q2Server& s, Q2Monster& m, float side, float up);
void widow_bring(Q2Server& s, Q2Monster& m, bool pick);
bool blaster_ready(const Q2Server& s, const Q2Monster& m);
int run_frame(const Q2Monster& m);
void widow_choose(Q2Server& s, Q2Monster& m, int run);
bool widow_first(Q2Server& s, Q2Monster& m, bool& go);
bool widow_attacks(Q2Server& s, Q2Monster& m);
bool widow_frame(Q2Server& s, Q2Monster& m, int mv, int i);
void widow_pain(Q2Server& s, Q2Monster& m, int damage, bool second);
sh::Vec3f widow2_muzzle(const Q2Entity& e);
void heat_beam(Q2Server& s, Q2Monster& m, sh::Vec3f at, int value);
sh::Vec3f beam_mark(const Q2Server& s, const Q2Monster& m);
void disruptor(Q2Server& s, Q2Monster& m);
sh::Vec3f tongue_start(const Q2Entity& e);
bool tongue_reaches(const Q2Entity& e, sh::Vec3f p);
bool tongue_reaches_foe(const Q2Server& s, const Q2Monster& m);
void pull(Q2Server& s, Q2Monster& m);
void widow2_choose(Q2Server& s, Q2Monster& m);
bool widow2_attacks(Q2Server& s, Q2Monster& m);
void beam_again(Q2Server& s, Q2Monster& m);
bool widow2_frame(Q2Server& s, Q2Monster& m, int mv, int i);
void widow_dies(Q2Server& s, Q2Monster& m);
int dead_frame(int n);
void blast2(Q2Server& s, sh::Vec3f at);
void widow2_dies(Q2Server& s, Q2Monster& m);
const char* brood_class(Who w);

}  // namespace detail::q2_gz_bosses

}  // namespace shooters_edge::server::monster_ai
