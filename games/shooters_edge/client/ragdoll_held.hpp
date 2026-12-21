// What a limp figure holds or carries (ragdolls.hpp): the pieces of its mesh that are no part of
// its body (a gun in the hand, an axe on the back). Each goes stiffly with the limb it touches, and
// the limp body has no ball for it, so where the body lies it would pass through the floor: it is
// turned about its GRIP (where it touches the body) until neither of its ends is past the surface
// it met, then moved out by the little that is left.
//
// ge:summary v_ragdoll: a limp body's gun and axe kept out of the floor and the walls about the grip
// ge:keywords ragdoll held-piece weapon gun grip keep_held_out floor
// ge:skill shooter
// ge:test tests/shooters_edge_own_rig_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "ragdoll/body.hpp"

namespace shooters_edge::client {

struct HeldPiece {
  std::vector<uint32_t> verts;
  uint32_t grip = 0;  // its vertex nearest the body
  uint32_t near = 0;  // the body's vertex nearest it
};

// The pieces of a figure standing as `verts`: `pieces` numbers each vertex's, 0 the body's (empty:
// all body). A piece of nothing, or on a figure with no body, is left out.
std::vector<HeldPiece> held_pieces(std::span<const ge::core::Vec3> verts,
                                   std::span<const uint8_t> pieces);

// `held` in the posed mesh `verts` (world m) brought out of what `world` has in its way.
void keep_held_out(std::span<const HeldPiece> held, const ge::ragdoll::World& world,
                   std::span<ge::core::Vec3> verts);

}  // namespace shooters_edge::client
