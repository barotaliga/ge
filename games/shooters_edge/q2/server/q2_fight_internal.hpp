// Quake II runner's fight, the parts its files share: the constants, the small helpers and
// the calls one file makes into another. Not part of the public API (q2_fight.hpp).
//
// ge:summary Quake II runner's fight: the helpers and cross-file calls of q2_fight*.cpp
// ge:keywords q2 fight fight-helpers
// ge:skill shooter
// ge:test tests/shooters_edge_q2_fight_test.cpp
#pragma once

#include "shooter/hit_rules.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "shooters_edge/q2/server/q2_fight.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <utility>
#include <vector>

#include "brush/trace.hpp"
#include "core/libm/libm.hpp"
#include "core/num.hpp"
#include "shooter/aim_help.hpp"
#include "shooters_edge/q2/defs/q2_arms.hpp"
#include "shooters_edge/q2/defs/q2_monster_mind.hpp"
#include "shooters_edge/q2/server/q2_arena_arms.hpp"
#include "shooters_edge/q2/server/q2_bar.hpp"
#include "shooters_edge/q2/server/q2_event.hpp"
#include "shooters_edge/q2/server/q2_fight_kit.hpp"
#include "shooters_edge/q2/server/q2_flash.hpp"
#include "shooters_edge/q2/server/q2_gibs.hpp"
#include "shooters_edge/q2/server/q2_gz.hpp"
#include "shooters_edge/q2/server/q2_lent_arms.hpp"
#include "shooters_edge/q2/server/q2_map.hpp"
#include "shooters_edge/q2/server/q2_mods.hpp"
#include "shooters_edge/q2/server/q2_monsters.hpp"
#include "shooters_edge/q2/server/q2_own_arms.hpp"
#include "shooters_edge/q2/server/q2_powers.hpp"
#include "shooters_edge/q2/server/q2_quake_arms.hpp"
#include "shooters_edge/q2/server/q2_reckoning.hpp"
#include "shooters_edge/q2/server/q2_screens.hpp"
#include "shooters_edge/server/messages.hpp"
#include "shooters_edge/server/shot_help.hpp"

namespace shooters_edge::server {
namespace detail::q2_fight {
namespace num = ge::core::num;
namespace gc = ge::classic;

constexpr float kMass = 200;                // a player's
constexpr float kRange = gc::kQ2ShotRange;  // a line shot's reach
constexpr int32_t kWorldMask = sh::kSqSolid | sh::kSqWindow;
constexpr int32_t kShotMask = kWorldMask | sh::kSqMonster | sh::kSqDeadMonster;  // and bodies
constexpr int32_t kSurfSky = 0x4;  // a sky surface: a shot that reaches it is gone
constexpr uint32_t kEveryone = 0xffffffffu;
// The carried weapons' names, in a client's order (it numbers them from 1); a pack's after the
// base game's, registered only under it (the trap has none).
struct Carried {  // NOLINT(clang-analyzer-optin.performance.Padding): read in this order
  SqWeapon weapon;
  const char* name;
  gc::Q2Pack pack = gc::Q2Pack::base;
};
constexpr Carried kCarried[] = {
    {SqWeapon::blaster, "#w_blaster.md2"},
    {SqWeapon::shotgun, "#w_shotgun.md2"},
    {SqWeapon::super_shotgun, "#w_sshotgun.md2"},
    {SqWeapon::machinegun, "#w_machinegun.md2"},
    {SqWeapon::chaingun, "#w_chaingun.md2"},
    {SqWeapon::hand_grenade, "#a_grenades.md2"},
    {SqWeapon::grenade_launcher, "#w_glauncher.md2"},
    {SqWeapon::rocket_launcher, "#w_rlauncher.md2"},
    {SqWeapon::hyperblaster, "#w_hyperblaster.md2"},
    {SqWeapon::railgun, "#w_railgun.md2"},
    {SqWeapon::bfg, "#w_bfg.md2"},
    {SqWeapon::phalanx, "#w_phalanx.md2", gc::Q2Pack::reckoning},
    {SqWeapon::ion_ripper, "#w_ripper.md2", gc::Q2Pack::reckoning},
    {SqWeapon::disruptor, "#w_disrupt.md2", gc::Q2Pack::ground_zero},  // its numbers 12 to 16
    {SqWeapon::etf_rifle, "#w_etfrifle.md2", gc::Q2Pack::ground_zero},
    {SqWeapon::plasma_beam, "#w_plasma.md2", gc::Q2Pack::ground_zero},
    {SqWeapon::prox_launcher, "#w_plauncher.md2", gc::Q2Pack::ground_zero},
    {SqWeapon::chainfist, "#w_chainfist.md2", gc::Q2Pack::ground_zero},
};

constexpr const char* kClick = gc::kQ2NoAmmo;
constexpr const char* kBoom = gc::kQ2RocketBoom;
constexpr const char* kGrenadeBoom = gc::kQ2GrenadeBoom;
constexpr const char* kBounce = gc::kQ2GrenadeBounce;
constexpr const char* kHandBounce = "weapons/hgrenb1a.wav";
constexpr const char* kFuse = "weapons/hgrenc1b.wav";  // the hand grenade's fuse lit
// The loops a shot or a player carries, by `SqLoop` (porting note: q2-render-fx.md § Entity
// loop sounds).
constexpr const char* kLoops[kSqLoops] = {
    "misc/lasfly.wav",      "weapons/rockfly.wav",  kFuse,
    "weapons/bfg__l1a.wav", "weapons/rg_hum.wav",   "weapons/bfg_hum.wav",
    "weapons/hyprbl1a.wav", "weapons/chngnl1a.wav", "player/fry.wav",
    "weapons/traploop.wav", "weapons/phaloop.wav",  // The Reckoning's two, under it only
    "spheres/d_idle.wav",   "spheres/h_idle.wav",   "spheres/h_active.wav",  // Ground Zero's five
    "spheres/h_lurk.wav",   "spheres/v_idle.wav"};
constexpr const char* kGib = "misc/udeath.wav";
// A player's own voice, which each client takes from that player's model's folder (the `*`
// names), and the body's plain sounds beside it (porting note: q2-player-sounds.md).
constexpr const char* kOwnSounds[] = {
    "*death1.wav",    "*death2.wav",   "*death3.wav",   "*death4.wav",   "*fall1.wav",
    "*fall2.wav",     "*gurp1.wav",    "*gurp2.wav",    "*jump1.wav",    "*pain25_1.wav",
    "*pain25_2.wav",  "*pain50_1.wav", "*pain50_2.wav", "*pain75_1.wav", "*pain75_2.wav",
    "*pain100_1.wav", "*pain100_2.wav"};
constexpr const char* kBodySounds[] = {
    "player/gasp1.wav",   "player/gasp2.wav",   "player/watr_in.wav",   "player/watr_out.wav",
    "player/watr_un.wav", "player/lava_in.wav", "player/u_breath1.wav", "player/u_breath2.wav",
    "player/land1.wav",   "player/drown1.wav",  "player/burn1.wav",     "player/burn2.wav",
    "player/step1.wav",   "player/step2.wav",   "player/step3.wav",     "player/step4.wav",
    "items/damage2.wav",  "items/protect2.wav", "items/airout.wav",     "items/damage.wav",
    "items/protect.wav",  "items/protect4.wav", "items/damage3.wav",    "misc/power1.wav",
    "misc/power2.wav",    "player/lava1.wav",   "player/lava2.wav",     "weapons/lashit.wav"};
// The channels a player's sounds take: one sound a channel, a new one replacing it (0 stacks).
constexpr int kAutoChannel = 0, kVoiceChannel = 2, kItemChannel = 3, kBodyChannel = 4;
constexpr double kPainEvery = 0.75;  // a pain cry at most once in this long, s
constexpr float kGibHealth = -40;    // a death under this throws the body apart

inline bool grenade(SqShot k) { return k == SqShot::grenade || k == SqShot::hand_grenade; }
// A bolt's kinds: a blow on what it meets and gone (the ion ripper's bounces off a wall).
inline bool bolt_like(SqShot k) {
  return k == SqShot::bolt || k == SqShot::blue_bolt || k == SqShot::spit || k == SqShot::ripper ||
         k == SqShot::green_bolt;
}

inline bool deathmatch(const Q2Server& s) { return s.cvars.find("deathmatch")->on(); }
inline bool dmflag(const Q2Server& s, int bit) {
  return deathmatch(s) && (s.cvars.find("dmflags")->integer() & bit) != 0;
}
inline int skill(const Q2Server& s) {
  return std::clamp(static_cast<int>(s.cvars.find("skill")->number), 0, 3);
}

inline sh::Vec3f unpack(const int32_t v[3]) {
  return {float(v[0]) * 0.125f, float(v[1]) * 0.125f, float(v[2]) * 0.125f};
}
inline void pack(int32_t out[3], sh::Vec3f v) {
  const float in[3] = {v.x, v.y, v.z};
  for (int i = 0; i < 3; i++)
    out[i] = static_cast<int16_t>(std::clamp(num::to_int32(double(in[i]) * 8), -32768, 32767));
}

inline sh::Vec3f centre_of(const Q2Player& p) {
  return unpack(p.move.origin) + (p.mins + p.maxs) * 0.5f;
}

inline bool fightable(const Q2Server& s, int i) {
  return s.clients[i].active && !s.clients[i].spectator && s.players[i].alive;
}

inline float crandom(Q2Server& s) { return float(2 * (ge::core::next(s.rng) - 0.5)); }

inline const std::string& name_of(const Q2Server& s, int slot) {
  static const std::string kNobody = "someone";
  if (slot < 0 || slot >= sh::kMaxClients) return kNobody;
  for (const auto& [k, v] : s.clients[slot].userinfo)
    if (k == "name") return v;
  return kNobody;
}

// While a blow is dealt, how it landed (the obituary's words).
struct BlowHow {
  Q2Server& s;
  int was;
  BlowHow(Q2Server& server, int how) : s(server), was(server.blow_how) { s.blow_how = how; }
  ~BlowHow() { s.blow_how = was; }
  BlowHow(const BlowHow&) = delete;
  BlowHow& operator=(const BlowHow&) = delete;
};

// While a rocket's blows are dealt, midair knows where its shooter stood (`rocket_from_z`).
struct RocketBlow {
  Q2Server& s;
  float was;
  RocketBlow(Q2Server& server, const Q2Missile& m) : s(server), was(server.rocket_from_z) {
    if (m.kind == SqShot::rocket) s.rocket_from_z = m.fired_z;
  }
  ~RocketBlow() { s.rocket_from_z = was; }
  RocketBlow(const RocketBlow&) = delete;
  RocketBlow& operator=(const RocketBlow&) = delete;
};

using LagScope = FightLagScope;  // q2_fight_kit.hpp

void sound(Q2Server& s, int ent, sh::Vec3f at, const char* sample, float volume = 1);
void muzzle_flash(Q2Server& s, int slot, sh::Vec3f origin, int value);
void body_sound(Q2Server& s, int slot, int channel, const std::string& sample);
int variant(const Q2Server& s, int slot, uint32_t salt, int n);
void effect(Q2Server& s, const char* name, sh::Vec3f at, sh::Vec3f way = {});
void line_effect(Q2Server& s, const char* name, sh::Vec3f from, sh::Vec3f to, int ent);
void print_to(Q2Server& s, int slot, std::string text);
void gib(Q2Server& s, int ent, sh::Vec3f at, const SqGibThrow& t);
void print_all(Q2Server& s, std::string text, int level = 1);
Line shoot_line(Q2Server& s, sh::Vec3f from, sh::Vec3f to, uint32_t skip, int skip_entity = -1);
bool reaches(const Q2Server& s, sh::Vec3f at, sh::Vec3f o);
sh::HitBody body_of(const Q2Player& p);
bool can_damage(Q2Server& s, sh::Vec3f at, int i, const sh::HitRules& hits = sh::kQ2Hits);
const sh::HitRules& hits_of(int weapon);
float push_of(int weapon, int knockback, bool own);
int midair_level(const Q2Server& s);
float midair_height(const Q2Server& s, int i);
void midair_hurt(Q2Server& s, int target, int attacker, sh::Vec3f dir, int damage, int knockback,
                 bool energy, int weapon, bool no_armour);
void mark_hit(const Q2Server& s, Q2Player& p, int bit, int points);
void hurt(Q2Server& s, int target, int attacker, sh::Vec3f dir, int damage, int knockback,
          bool energy, int weapon, bool no_armour = false, bool past_invulnerable = false);
int monster_hurt_by(int attacker, int from);
void blast(Q2Server& s, sh::Vec3f at, int attacker, int damage, float radius, int ignore,
           int weapon, bool energy = false, int ignore_entity = -1, int from = -1,
           uint32_t skip = 0);
Q2Missile* new_missile(Q2Server& s);
size_t missile_row(const Q2Server& s, const Q2Missile& m);
void explode(Q2Server& s, Q2Missile& m, sh::Vec3f at, int ignore, int ignore_entity = -1);
void bullet(Q2Server& s, int slot, sh::Vec3f origin, sh::Vec3f start, const sh::ViewAxes& ax,
            float h, float v, int damage, int kick, int weapon);
// A bullet's line from `start` toward `end` (its spread already in) through water, slime or lava:
// `l` the line as shot. Where it goes in from the air the liquid splashes and the course bends by
// twice the spread (`h`, `v`) from there, `l` traced again; the wet part is returned in `wet_from`
// (true when there is one) for the bubbles `wet_bubbles` sends once the hit is known.
bool wet_course(Q2Server& s, sh::Vec3f start, sh::Vec3f end, float h, float v, uint32_t skip,
                int skip_entity, Line& l, sh::Vec3f& wet_from);
void wet_bubbles(Q2Server& s, sh::Vec3f wet_from, sh::Vec3f to);
void rail(Q2Server& s, int slot, sh::Vec3f start, const sh::ViewAxes& ax, int damage, int kick,
          int weapon);
bool aim_helped_weapon(const Q2Server& s, int slot, int w);
void tell_bend(Q2Server& s, int slot, int target);
sh::AimLeeway aim_leeway(const Q2Server& s);
sh::Vec3f led_velocity(Q2Server& s, int slot, int w, sh::Vec3f start, sh::Vec3f velocity,
                       float gravity, sh::Vec3f view_forward);
sh::Vec3f helped_forward(Q2Server& s, int slot, int w, sh::Vec3f eye, sh::Vec3f forward);
sh::Vec3f muzzle_aim(Q2Server& s, int slot, sh::Vec3f from, sh::Vec3f forward);
float machinegun_climb(const Q2Server& s, int slot);
void offer_dodge(Q2Server& s, int slot, sh::Vec3f start, sh::Vec3f forward, float speed);
void launch(Q2Server& s, int slot, SqShot kind, sh::Vec3f origin, sh::Vec3f start,
            const sh::ViewAxes& ax, int damage, int quad, int weapon,
            float speed = gc::kQ2GrenadeSpeed, double fuse = gc::kQ2GrenadeFuse, int splash = 0);
void throw_grenade(Q2Server& s, int slot, float speed, double fuse);
void weapon_kick(Q2Server& s, int slot, int w, sh::Vec3f forward);
void fire(Q2Server& s, int slot, int shots);
WorldShot shot_kind(SqShot k);
int loop_of(const Q2Server& s, SqLoop k);
int player_loop(const Q2Server& s, const Q2Player& p);
int shot_loop(const Q2Server& s, const Q2Missile& m);
void water_sounds(Q2Server& s, int slot);
bool body_frame(Q2Server& s, int slot);
bool same_word(const std::string& a, const std::string& b);

}  // namespace detail::q2_fight

}  // namespace shooters_edge::server
