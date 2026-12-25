// Quake II's monsters in the classic campaign, the parts their files share (campaign_q2.hpp): a
// monster's kind, eye and the skill, the mind's random numbers, and the calls one file makes into
// the other. Not part of the public API.
//
// ge:summary Quake II's monsters in the campaign: the helpers campaign_q2_kinds*.cpp share
// ge:keywords campaign q2-monsters campaign-helpers
// ge:skill progs shooter
// ge:test tests/shooters_edge_campaign_rules_test.cpp
#pragma once

#include <algorithm>
#include <cstdint>
#include <string_view>

#include "shooters_edge/q1/server/rules_campaign_decl.hpp"
#include "shooters_edge/q1/server/rules_campaign_q2.hpp"
#if SE_BUILT_Q2
#include "shooters_edge/q2/defs/q2_monster_mind.hpp"
#include "shooters_edge/q2/defs/q2_monster_poses.hpp"
#include "shooters_edge/q2/defs/q2_muzzles.hpp"

namespace shooters_edge::server::rules::campaign {
namespace gc = ge::classic;

namespace detail::campaign_q2_kinds {
using gc::roster::Fire;

inline int run_of(A& q, int32_t e) { return static_cast<int>(q.f(e, f_sq_kind)); }
inline const gc::roster::Kind& kind_of(int run) {
  return gc::roster::kKinds[sq_roster_of(kSqRuns[run].classname)];
}
inline int32_t word(A& q, int run, int w) { return q.str(kStringCount + run * kSqWords + w); }
inline int32_t shared(A& q, int w) { return q.str(kStringCount + kSqRunCount * kSqWords + w); }

// Attack `slot` of a kind: 0 and 1 its blows, 2 to 4 its ranged attacks.
inline const gc::roster::Attack& attack_of(const gc::roster::Kind& k, int slot) {
  return slot < 2 ? k.melee[slot] : k.missile[slot - 2];
}

inline Vec3 frames_of(gc::SqSpan s) {
  if (s.none()) return {0, 0, 0};
  return {static_cast<float>(s.first), static_cast<float>(s.last), 1};
}

inline const gc::SqMonsterPoses* poses_of(int run) {
  for (const gc::SqMonsterPoses& p : gc::kSqMonsterPoses)
    if (std::string_view(p.classname) == kSqRuns[run].classname) return &p;
  return nullptr;
}

inline Vec3 eye_of(A& q, int32_t e) { return q.v(e, q.L.f.origin) + q.v(e, q.L.f.view_ofs); }

inline int skill_of(A& q) { return static_cast<int>(q.cvar(q.s(s_skill))); }

// The campaign's random numbers as Quake II's mind draws them.
inline auto roll_of(A& q) {
  return [&q] { return static_cast<double>(q.random()); };
}

// The chase's state as Quake II's mind reads it, from the monster's fields and back.
struct ChaseState {
  bool lost = false, on_trail = false, side_step = false;
  Vec3 goal{}, real_goal{};
  double search_time = 0, trail_time = 0;
};

float distance_to(A& q, int32_t e);
bool clear_to(A& q, int32_t foe);
bool shot_at(A& q, int32_t foe);
float points(A& q, const gc::roster::Attack& a);
Vec3 gun_at(A& q, int run, Fire fire, int n, int barrel = 0);
// Missile `g` made a grenade: it bounces, and bursts for `dmg` on a body or 2.5 s on.
constexpr float kLobUp = 200;  // u/s a lob is thrown up by
int32_t lobbed(A& q, int32_t g, float dmg);
// One shot of `a` outside an attack (a duck's, the run's); and attack `slot` begun.
void shoot_once(A& q, const gc::roster::Attack& a);
void start_attack(A& q, int slot);
// One frame of the duck `d` it is in; false once it is over.
bool duck_on(A& q, const gc::roster::Duck& d);
const gc::roster::Duck* duck_row(int run);
bool soldier(int run);
void duck_box(A& q, int run, bool low);
void duck_done(A& q, int run);
void dodge(A& q, int32_t shooter, float dist, float speed);
int32_t mark(A& q, int i);
int32_t new_mark(A& q);
ChaseState chase_of(A& q, int32_t me);
void spawn(A& q, int run);
bool raisable(A& q, int32_t e);
void raise(A& q, int32_t c);

}  // namespace detail::campaign_q2_kinds

}  // namespace shooters_edge::server::rules::campaign
#endif  // SE_BUILT_Q2
