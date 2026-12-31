// THE GRAPPLE on our Quake II server: a hook on a cable, capture the flag's, or any match's
// (`sv_grapple q2`). What the hook does is every game's (games/q2/defs/q2_hook.hpp); how it is held
// is here. A hook in a door or a lift goes with it. A fall hurts nobody on a hook, nor for two
// frames after.
//
// IN THE HAND. Everyone has it from his first life on, a weapon that takes no ammunition, and keeps
// the hook by keeping attack pressed. While he hangs he may take another weapon: his hands are then
// free and the hook stays, until he takes the grapple up again and lets go of attack, goes through
// a teleporter, or dies.
//
// ON A KEY (`hook`, `unhook`: the window's `+hook`), where the match took it from capture the flag:
// thrown past whatever he holds, and there for as long as the key is.
//
// The hook in flight is one of the world's missiles (`SqShot::grapple`); `Q2Player::grapple` says
// which, and what it has hold of.
//
// ge:summary Quake II's grapple: the hook thrown, what it bites, the pull, letting go, the cable
// ge:keywords q2-grapple grapple grappling-hook hook cable pull weapon_grapple off-hand-hook q2-ctf
// ge:keywords te_grapple_cable sv_grapple cr_grapple
// ge:skill shooter
// ge:test tests/shooters_edge_q2_grapple_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "shooter/vec.hpp"
#include "shooters_edge/games/q2/defs/q2_hook.hpp"

namespace shooters_edge::server {

struct Q2Missile;
struct Q2Server;

using ge::classic::Q2Hook;

struct Q2GrappleSeat {
  Q2Hook hook = Q2Hook::none;
  int missile = -1;         // its row in `Q2Server::missiles`
  int mover = -1;           // the entity it is in; -1 the world
  ge::shooter::Vec3f in{};  // and where in it, off its origin
  bool on_key = false;      // thrown by its key, past the weapon he holds
  double let_go_at = -100;  // level time
};

std::span<const char* const> grapple_sounds();  // what a level lists

// The hook is thrown: the hand fires.
void grapple_fire(Q2Server& s, int slot);
// `hook` and `unhook`, his key's: true when the word was one of them, whether or not he may.
bool grapple_command(Q2Server& s, int slot, std::string_view word);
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
