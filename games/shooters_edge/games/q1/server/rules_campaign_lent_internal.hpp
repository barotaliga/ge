// What the two files of the campaign's lent monsters share (rules_campaign_lent.cpp and
// rules_campaign_lent_strikes.cpp): a monster's row, its texts among the program's strings, and
// what its attacks do. Internal to games/shooters_edge/games/q1/server.
//
// ge:summary The campaign's lent monsters: helpers their body and their attacks share (internal)
// ge:keywords campaign lent-monsters lent_word lent_say lent_strikes internal
// ge:skill quakec shooter
// ge:test tests/shooters_edge_campaign_lent_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "shooters_edge/classic/lent_monsters.hpp"
#include "shooters_edge/games/q1/server/rules_campaign_decl.hpp"
#include "shooters_edge/games/q1/server/rules_campaign_lent.hpp"

namespace shooters_edge::server::rules::campaign {
namespace gc = ge::classic;

namespace detail::campaign_lent {

// The row of a lent monster, or null.
const gc::LentMonster* kind_of(A& q, int32_t e);

// A sound or a missile's model of a row as the program's string; 0 when it is empty or unknown.
int32_t lent_word(A& q, std::string_view text);
void lent_say(A& q, int32_t e, float channel, std::string_view sound);

inline float lent_draw(void* of) { return static_cast<A*>(of)->random(); }
inline ge::classic::LentRoll lent_roll(A& q) { return {lent_draw, &q}; }
inline Vec3 eye_of(A& q, int32_t e) { return q.v(e, q.L.f.origin) + q.v(e, q.L.f.view_ofs); }

// `self` lets attack `a` of its row go once at its foe.
void lent_strikes(A& q, const gc::LentMonster& k, const gc::LentAttack& a, float spread,
                  float harm);

}  // namespace detail::campaign_lent

}  // namespace shooters_edge::server::rules::campaign
