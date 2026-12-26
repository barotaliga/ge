// THE GRAPPLE of capture the flag on our Quake II server: a hook on a cable, everyone's from his
// first life on, held as a weapon that takes no ammunition.
//
// Fired, the hook flies straight at 650 units/s. A player or a thing that can be hurt takes 10
// from it, and it is gone; the sky takes it too. Anywhere else it bites: from then on its owner is
// drawn to it at 650 units/s, whatever he was doing, and hangs there once he is within 64 units. A
// hook in a door or a lift goes with it. The cable shows while the hook is 64 units off or more.
//
// HOLDING ON. With the grapple in hand he keeps the hook by keeping attack pressed. While he
// hangs he may take another weapon: his hands are then free and the hook stays, until he takes the
// grapple up again and lets go of attack, goes through a teleporter, or dies. A fall hurts nobody
// on a hook, nor for two frames after.
//
// The hook in flight is one of the world's missiles (`SqShot::grapple`); `Q2Player::grapple` says
// which, and what it has hold of.
//
// ge:summary Quake II's grapple: the hook thrown, what it bites, the pull, letting go, the cable
// ge:keywords q2-grapple grapple grappling-hook hook cable pull weapon_grapple off-hand-hook q2-ctf
// ge:keywords te_grapple_cable
// ge:skill shooter
// ge:test tests/shooters_edge_q2_grapple_test.cpp
#pragma once

#include <cstdint>
#include <span>

#include "shooter/vec.hpp"

namespace shooters_edge::server {

struct Q2Missile;
struct Q2Server;

inline constexpr float kHookSpeed = 650;  // units/s, the hook's flight and its owner's pull
inline constexpr float kHookNear = 64;    // units: he hangs, and the cable is not drawn

enum class Q2Hook : uint8_t { none, flying, bitten, hanging };

struct Q2GrappleSeat {
  Q2Hook hook = Q2Hook::none;
  int missile = -1;         // its row in `Q2Server::missiles`
  int mover = -1;           // the entity it is in; -1 the world
  ge::shooter::Vec3f in{};  // and where in it, off its origin
  double let_go_at = -100;  // level time
};

std::span<const char* const> grapple_sounds();  // what a level lists

// The hand fires: the hook is thrown.
void grapple_fire(Q2Server& s, int slot);
// The hook's own step among the missiles: true when `m` is one.
bool grapple_missile(Q2Server& s, Q2Missile& m);
// The hand's step while a hook is out: true when this was all of it.
bool grapple_hand(Q2Server& s, int slot, bool attack);
// After each of his moves: what the cable does to his speed.
void grapple_pull(Q2Server& s, int slot);
void grapple_let_go(Q2Server& s, int slot);

// Whether the hook has him (or let him go just now, for a fall).
bool grapple_has(const Q2Server& s, int slot);
bool grapple_breaks_fall(const Q2Server& s, int slot);

}  // namespace shooters_edge::server
