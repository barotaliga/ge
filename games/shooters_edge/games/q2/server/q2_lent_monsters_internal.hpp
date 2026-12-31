// What the two files of Quake II's lent monsters share (q2_lent_monsters.cpp the frame,
// q2_lent_monster_strikes.cpp the attacks). Not for anything outside them.
//
// ge:summary Quake II's lent monsters' shared helpers: sounds, an attack's points and its cause
// ge:keywords q2 lent-monsters lent_say lent_cause lent_points
// ge:skill shooter
// ge:test tests/shooters_edge_q2_lent_monsters_test.cpp
#pragma once

#include <string_view>

#include "shooters_edge/classic/lent_monsters.hpp"
#include "shooters_edge/games/q2/server/q2_monsters_internal.hpp"

namespace shooters_edge::server::detail::q2_lent {

inline constexpr int kWeapon = 1, kVoice = 2, kBody = 4;  // the channels a sound takes

// The draws the shared think asks for, off the match's own.
inline float lent_draw(void* s) {
  return static_cast<float>(monster_ai::random01(*static_cast<Q2Server*>(s)));
}
inline gc::LentRoll lent_roll(Q2Server& s) { return {lent_draw, &s}; }

// `sound` from the monster on `channel`, as far as `reach` has it (1 the usual); empty: none.
void lent_say(Q2Server& s, const Q2Monster& m, std::string_view sound, int channel = kVoice,
              float reach = 1);
// What a hit of attack `a` takes, by its draw.
float lent_points(Q2Server& s, const gc::LentAttack& a);
// A thing thrown from `from` along `dir` by attack `a`, its row's place `place`, told by `cause`.
void lent_throws(Q2Server& s, const Q2Monster& m, const gc::LentAttack& a, int place, int cause,
                 sh::Vec3f from, sh::Vec3f dir, float harm);
// What one of Quake's kinds throws, by its place among them (q2_quake_monsters.cpp); null: no such.
const gc::LentAttack* quake_thrown(int place);
// The cause a death by attack `a` of `m` is told by (`lent_obituary`).
int lent_cause(const Q2Monster& m, const gc::LentAttack& a);

}  // namespace shooters_edge::server::detail::q2_lent
