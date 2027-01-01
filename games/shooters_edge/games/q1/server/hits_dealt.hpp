// THE HITS A PLAYER DEALT, told to him alone (`kHitDealt`, server/messages.hpp) at the end of each
// frame: what the hit marker shows (`cl_hit_markers`). Known, never guessed:
//
// - OUR OWN RULES note each blow in the player's field `hit_dealt` (`rules_common_combat.cpp`).
// - ANY OTHER PROGRAM (Quake's own, a mod's) has no such field. Its blows all go through one
// function
//   the game's own source names, `T_Damage(target, inflictor, attacker, damage)`, so the server
//   watches its calls (`quakec::Watch`) and counts what the target lost over one: health and
//   armour. A blow that took nothing (a shield, a teammate spared) is no hit. A program without
//   that function, or with one of another shape, tells none.
//
// A hit is on a monster or on another player; never on himself, a teammate (co-op's players, or the
// same team under `teamplay`), a door or a button.
//
// ge:summary The blows a player dealt, noted by our rules or read off T_Damage, told to him alone
// ge:keywords hit-marker hits-dealt t_damage watch hit_dealt hit_dealt_event watch_hits tell_hits
// ge:skill shooter quakec
// ge:test tests/shooters_edge_hits_dealt_test.cpp
#pragma once

#include <array>
#include <cstdint>

#include "shooter/server.hpp"

namespace shooters_edge::server {

struct QcServer;

struct HitsDealt {
  // A call of `T_Damage` under way: a blow that kills can set off another inside it.
  struct Blow {
    int depth = 0;  // the program's own, so one that faulted is dropped
    int target = 0, attacker = 0;
    float had = 0;
  };
  static constexpr int kNested = 32;
  std::array<Blow, kNested> under_way{};
  int count = 0;
  std::array<float, ge::shooter::kMaxClients> dealt{};  // by player's slot, this frame
};

// Watches the program's `T_Damage` from here on; nothing for our own rules.
void watch_hits(QcServer& s);
// Tells each player what he dealt since the last call, and clears it.
void tell_hits(QcServer& s);

}  // namespace shooters_edge::server
