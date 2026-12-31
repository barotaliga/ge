// How Quake II's monsters die in the classic campaign (classic remix's `cr_monsters q2`): as they
// do in their own game, by the same tables. The death run and the cry are chosen by the killing
// blow or by chance (games/q2/defs/q2_monster_deaths.hpp); the roster's `End` says what is left: a
// corpse that shots still meet and tear apart, a blast at once (a flyer), a fall that blasts where
// it lands (a hover). A body torn apart leaves its own pieces, thrown as Quake II throws them
// (games/q2/defs/q2_gib_rules.hpp): flesh lies where it lands, metal bounces. The campaign's own
// `monster_die` counts the kill and fires its targets first (campaign_ai.cpp).
//
// ge:summary Quake II's monsters' deaths, corpses and gibs in the classic campaign
// ge:keywords campaign cr_monsters remix q2-monsters death corpse gibs explode crash metal
// ge:skill quakec shooter
// ge:test tests/shooters_edge_campaign_monsters_test.cpp
#include "shooters_edge/games/q1/server/rules_campaign_q2_kinds_internal.hpp"

#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_gib_rules.hpp"
#include "shooters_edge/games/q2/defs/q2_monster_deaths.hpp"
#endif

namespace shooters_edge::server::rules::campaign {

#if SE_BUILT_Q2

namespace sh = ge::shooter;
using namespace detail::campaign_q2_kinds;
using gc::roster::End;

namespace {

sh::Vec3f kit(Vec3 v) { return {v.x, v.y, v.z}; }
Vec3 own(sh::Vec3f v) { return {v.x, v.y, v.z}; }

void think_at(A& q, int32_t e, Fn fn, float at) {
  q.set_i(e, q.L.f.think, q.fn(fn));
  q.set_f(e, q.L.f.nextthink, at);
}

// The body is gone from the world: unseen, untouched, and freed on the next think (whoever struck
// it is still at work on it).
void vanish(A& q) {
  const int32_t me = q.self();
  q.setmodel(me, q.s(s_empty));
  q.set_f(me, q.L.f.takedamage, kDamageNo);
  q.set_f(me, q.L.f.solid, kSolidNot);
  q.set_f(me, q.L.f.movetype, kMovetypeNone);
  think_at(q, me, fn_remove_self, q.time() + 0.1f);
}

void burst(A& q) {
  effect_explosion(q, q.v(q.self(), q.L.f.origin));
  vanish(q);
}

// The points of the blow that took it from the health it last had to the health it has.
int blow_of(A& q) {
  const int32_t me = q.self();
  return static_cast<int>(q.f(me, f_sq_health) - q.f(me, q.L.f.health));
}

}  // namespace

// Its fall is over: it lies in the corpse's box. Until then it kept the box it stood in, so the
// pellets behind the one that killed it still land.
void sq_lies(A& q) {
  const int32_t me = q.self();
  const int run = run_of(q, me);
  const gc::roster::Kind& k = kind_of(run);
  float lo[3] = {k.mins.x, k.mins.y, k.mins.z}, hi[3] = {k.maxs.x, k.maxs.y, k.maxs.z};
  gc::q2_mind::corpse_box(kSqRuns[run].classname, lo, hi);
  q.setsize(me, {lo[0], lo[1], lo[2]}, {hi[0], hi[1], hi[2]});
}

// Torn apart: the cry, its own pieces, and nothing left of the body.
void sq_tear_apart(A& q) {
  const int32_t me = q.self();
  namespace gibs = gc::q2_gibs;
  q.sound(me, kChanVoice, shared(q, kSqTorn), 1, kAttnNorm);
  const Vec3 at = q.v(me, q.L.f.origin);
  const gibs::Body body{kit(at + q.v(me, q.L.f.mins)), kit(at + q.v(me, q.L.f.maxs)),
                        kit(q.v(me, q.L.f.velocity)), blow_of(q)};
  gibs::apart(
      gibs::set_of(kSqRuns[run_of(q, me)].classname), body,
      [&q](float lo, float hi) { return lo + q.random() * (hi - lo); },
      [&q](gibs::Piece piece, const gibs::Line& line, const gibs::Thrown& t) {
        const int32_t g = q.spawn();
        q.set_i(g, q.L.f.classname, q.s(s_gib));
        q.set_f(g, q.L.f.movetype, line.metal ? kMovetypeBounce : kMovetypeToss);
        q.set_f(g, q.L.f.solid, kSolidNot);
        q.set_v(g, q.L.f.velocity, own(t.velocity));
        q.set_v(g, q.L.f.avelocity, own(t.spin));
        q.setmodel(g, shared(q, kSqPieces + int{piece}));
        q.setsize(g, {0, 0, 0}, {0, 0, 0});
        q.setorigin(g, own(t.origin));
        think_at(q, g, fn_remove_self, q.time() + t.lasts);
      });
  vanish(q);
}

// Counted and its targets fired (monster_die): what becomes of the body.
void sq_dies(A& q) {
  const int32_t me = q.self();
  const int run = run_of(q, me);
  const gc::roster::Kind& k = kind_of(run);
  const float flags = q.f(me, q.L.f.flags);  // what flew or swam falls
  q.set_f(me, q.L.f.flags, (flags - band(flags, kFlFly)) - band(flags, kFlSwim));
  if (k.end != End::explode && q.f(me, q.L.f.health) <= q.f(me, f_gib_health)) {
    sq_tear_apart(q);
    return;
  }
  const gc::q2_death::DeathChoice c =
      gc::q2_death::choose(kSqRuns[run].classname, blow_of(q), roll_of(q));
  q.set_f(me, f_sq_health, q.f(me, q.L.f.health));  // the next blow's is told from here
  int32_t cry = word(q, run, kSqDeath);
  if (c.sound != nullptr && std::string_view(c.sound) == sq_word(run, kSqDeath2))
    cry = word(q, run, kSqDeath2);
  q.sound(me, kChanVoice, cry, 1, c.everywhere ? kAttnNone : kAttnNorm);
  if (k.end == End::explode) {
    burst(q);
    return;
  }
  q.set_f(me, f_sq_falls_until, k.end == End::crash ? q.time() + k.death_time + 15 : 0);
  // A corpse: solid to shots, each blow on it taken by `corpse_hit` until it is torn apart.
  q.set_f(me, q.L.f.takedamage, kDamageYes);
  q.set_i(me, f_th_hurt, q.fn(fn_corpse_hit));
  q.set_f(me, q.L.f.solid, kSolidBbox);
  if (const gc::SqMonsterPoses* p = poses_of(run)) {
    int n = 0;
    while (n < static_cast<int>(std::size(p->death)) && !p->death[n].none()) n++;
    if (n > 0)
      anim_begin(q,
                 frames_of(p->death[gc::q2_death::fallen_run(
                     kSqRuns[run].classname, kSqRuns[run].classname, c.run, n, false, [&q](int of) {
                       return static_cast<int>(q.random() * static_cast<float>(of)) % of;
                     })]));
  }
  corpse_fall(q);
}

// Whether its death ends in a crash: where it is down, or has fallen too long, it blasts.
bool sq_crashes(A& q) {
  const int32_t me = q.self();
  const float until = q.f(me, f_sq_falls_until);
  if (until == 0) return false;
  if (on(band(q.f(me, q.L.f.flags), kFlOnground)) || q.time() >= until)
    burst(q);
  else
    think_at(q, me, fn_corpse_fall, q.time() + 0.1f);
  return true;
}

#else  // no Quake II in this build: nothing it runs dies

void sq_tear_apart(A& /*q*/) {}
void sq_dies(A& /*q*/) {}
void sq_lies(A& /*q*/) {}
bool sq_crashes(A& /*q*/) { return false; }

#endif  // SE_BUILT_Q2

}  // namespace shooters_edge::server::rules::campaign
