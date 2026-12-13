// A DEAD BODY SHOT APART (v_ragdoll_gibs, the modern look's limp bodies): a body lying limp
// (v_ragdoll) that is shot or blasted again takes each blow's damage, the game's own raw damage
// whatever the body's health or armour was, and once it has taken kCorpseBurstDamage it bursts
// into pieces. The pieces fly by the energy the blow that burst it let go: a nail or a pellet's
// worth only tips them out where the body lay, a load of buckshot scatters them, a rocket throws
// them across the room. Worked out here once for every game, the same burst and seed giving the
// same pieces.
//
// - **The damage** (`blow_damage`, `blast_damage_at`): a round's by its kind and count (a pellet
//   4 a pellet, a nail 9, a blade 20, the arc 30); a blast's 120 at its heart, 20 less a metre out.
// - **The speed** (`burst_speed`): kBurstMsPerDamage m/s a point of the bursting blow's damage,
//   from kBurstLeastMs up to kBurstMostMs, each piece 0.6 to 1.4 of it.
// - **The pieces** (`corpse_burst`): kBurstGibs to kBurstGibs + 2 pieces and the head, each set off
//   from a point of the limp body (the head from its highest) with that point's own way, pushed
//   along the round's way spread by a cone (kBurstCone), or away from a blast's heart and a share
//   up; each piece of its own variant, size (kBurstScaleLo..Hi) and spin, so no two are alike.
//
// ge:summary A dead limp body shot apart: the damage it takes, its burst and its pieces' throws
// ge:keywords corpse-burst corpse gib v_ragdoll_gibs ragdoll-gibs shootable-corpse blow-damage
// ge:keywords blast-damage burst_speed corpse_burst raw-damage energy pieces head
// ge:skill shooter
// ge:test tests/shooters_edge_corpse_burst_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "shooters_edge/app/weapon_fx.hpp"

namespace shooters_edge::effects {

inline constexpr double kCorpseBurstDamage = 40;  // a limp body bursts once it has taken this
inline constexpr double kPelletDamage = 4, kNailDamage = 9, kBladeDamage = 20, kArcDamage = 30;
inline constexpr double kBlastDamage = 120;         // at a blast's heart
inline constexpr double kBlastFalloffPerM = 20;     // and this much less a metre out
inline constexpr double kBurstMsPerDamage = 0.075;  // m/s a point of the bursting blow's damage
inline constexpr double kBurstLeastMs = 0.3, kBurstMostMs = 14;
inline constexpr int kBurstGibs = 4;        // pieces at least, the head besides
inline constexpr double kBurstCone = 0.45;  // a round's spread about its way
inline constexpr double kBurstScaleLo = 0.8, kBurstScaleHi = 1.25;
inline constexpr double kBurstBlastLift = 0.35;  // a blast's push turned up

// A round's raw damage by its kind and the message's count (a shotgun's pellets).
double blow_damage(BloodBy by, int count);
// A blast's damage `dist_m` from its heart.
double blast_damage_at(double dist_m);
// The speed a burst's pieces set off at, m/s, by the damage of the blow that burst it.
double burst_speed(double damage);

// A limp body bursting: its points (world m, y up) and their ways (m/s), the bursting blow's
// damage and its way (a round's, unit) or its heart (a blast's).
struct CorpseBurst {
  std::span<const double> at;   // x, y, z a point
  std::span<const double> vel;  // the same
  double damage = 0;
  double dir[3] = {0, 0, 1};
  bool blast = false;
  double centre[3] = {0, 0, 0};
};

struct BurstPiece {
  bool head = false;
  uint8_t variant = 0;  // which of the game's pieces (0..2)
  float scale = 1;
  double at[3] = {0, 0, 0}, vel[3] = {0, 0, 0};  // world m, m/s
  double spin[3] = {0, 0, 0};                    // rad/s about its own axes
};

// The pieces of `b` on `seed`; none when it has no points.
void corpse_burst(const CorpseBurst& b, uint32_t seed, std::vector<BurstPiece>& out);

}  // namespace shooters_edge::effects
