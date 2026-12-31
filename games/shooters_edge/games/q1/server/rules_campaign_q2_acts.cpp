// Quake II's monsters' attacks in the classic campaign: defs/q2_monster_attacks.hpp, the code
// Quake II's own rules run, over the campaign's world. An attack is begun, timed, aimed, spread and
// carried on by that code; here are the campaign's own kinds of harm it deals (a bolt, a bullet, a
// grenade, a rocket, a rail's line, a blow, a leap) and the fields an attack is kept in between
// two thinks.
//
// ge:summary Quake II's monsters' attacks in the campaign: the host of the shared attack code
// ge:keywords campaign q2-monsters q2_acts host one-path attack-loop aim spread leap
// ge:skill quakec shooter
// ge:test tests/shooters_edge_campaign_rules_test.cpp
#include "shooters_edge/games/q1/server/rules_campaign_q2_kinds_internal.hpp"

#if SE_BUILT_Q2  // the whole file: Quake II's monsters, in a build with Quake II

#include "shooters_edge/games/q2/defs/q2_monster_attacks.hpp"
#include "shooters_edge/games/q2/defs/q2_shots.hpp"

namespace shooters_edge::server::rules::campaign {

namespace sh = ge::shooter;
namespace acts = gc::q2_acts;
using namespace detail::campaign_q2_kinds;

namespace {

using gc::roster::Attack;

sh::Vec3f kit(Vec3 v) { return {v.x, v.y, v.z}; }
Vec3 own(sh::Vec3f v) { return {v.x, v.y, v.z}; }

constexpr float kAimed = 1, kStruck = 2;  // `sq_marks`

// The campaign's world as the attacks see it, the monster `self`, and its attack in hand.
struct Acts {
  A& q;
  int32_t me = q.self();
  int32_t enemy = q.i(me, q.L.f.enemy);
  int run = run_of(q, me);
  bool begun = false;  // an attack began
  acts::Q2Assault m{};

  explicit Acts(A& game) : q(game) {
    m.attack = static_cast<int>(q.f(me, f_sq_slot));
    m.burst_frame = static_cast<int>(q.f(me, f_sq_shot));
    m.loops = static_cast<int>(q.f(me, f_sq_loops));
    const float marks = q.f(me, f_sq_marks);
    m.aimed = on(band(marks, kAimed));
    m.struck = on(band(marks, kStruck));
    m.fire_at = q.f(me, f_sq_next);
    m.burst_until = q.f(me, f_sq_end);
    m.busy_until = q.f(me, f_sq_rest);
    m.attack_finished = q.f(me, f_attack_finished);
    m.aim_at = kit(q.v(me, f_sq_aim));
  }
  void keep() {
    q.set_f(me, f_sq_slot, static_cast<float>(m.attack));
    q.set_f(me, f_sq_shot, static_cast<float>(m.burst_frame));
    q.set_f(me, f_sq_loops, static_cast<float>(m.loops));
    q.set_f(me, f_sq_marks, (m.aimed ? kAimed : 0) + (m.struck ? kStruck : 0));
    q.set_f(me, f_sq_next, static_cast<float>(m.fire_at));
    q.set_f(me, f_sq_end, static_cast<float>(m.burst_until));
    q.set_f(me, f_sq_rest, static_cast<float>(m.busy_until));
    q.set_f(me, f_attack_finished, static_cast<float>(m.attack_finished));
    q.set_v(me, f_sq_aim, own(m.aim_at));
  }

  const gc::roster::Kind& kind() { return kind_of(run); }
  double now() { return q.time(); }
  double roll() { return q.random(); }
  float crandom() { return q.random() * 2 - 1; }
  int skill() { return skill_of(q); }

  sh::Vec3f at() { return kit(q.v(me, q.L.f.origin)); }
  float yaw() { return q.v(me, q.L.f.angles).y; }
  void face(float yaw, bool turns) {
    q.set_f(me, q.L.f.ideal_yaw, yaw);
    if (!turns) return;
    Vec3 a = q.v(me, q.L.f.angles);
    a.y = yaw;
    q.set_v(me, q.L.f.angles, a);
  }
  bool foe_lives() { return enemy != 0 && q.f(enemy, q.L.f.health) > 0; }
  sh::Vec3f foe() { return kit(q.v(enemy, q.L.f.origin)); }
  void foe_box(sh::Vec3f& lo, sh::Vec3f& hi) {
    lo = kit(q.v(enemy, q.L.f.mins));
    hi = kit(q.v(enemy, q.L.f.maxs));
  }
  sh::Vec3f mark(float lead) { return kit(eye_of(q, enemy) + q.v(enemy, q.L.f.velocity) * lead); }
  bool sees_foe() { return clear_to(q, enemy); }
  bool line_to_foe() { return clear_to(q, enemy); }
  float yaw_to(sh::Vec3f d) { return q.vectoyaw(own(d)); }
  sh::ViewAxes axes(float yaw) {
    q.makevectors({0, yaw, 0});
    return {kit(q.v_forward()), kit(q.v_right()), kit(q.v_up())};
  }

  gc::Q2Axes<sh::Vec3f> turned(sh::Vec3f from, sh::Vec3f to) {
    q2_whole_vectors(q, own(to - from));
    return {kit(q.v_forward()), kit(q.v_right()), kit(q.v_up())};
  }

  sh::Vec3f muzzle(const Attack& a, int n, int barrel) {
    return kit(gun_at(q, run, a.fire, n, barrel));
  }
  // The lob is thrown up as well (`grenade`), so it aims level with its hand, not up at his eye.
  sh::Vec3f lob_from(sh::Vec3f from) { return {from.x, from.y, eye_of(q, me).z}; }
  void flash(const Attack& a, int /*n*/, int barrel, sh::Vec3f /*to*/) {
    if (barrel != 0) return;
    const bool blow = a.fire == Fire::club || a.fire == Fire::zap || a.fire == Fire::tongue;
    q.sound(me, kChanWeapon, word(q, run, blow ? kSqBlow : kSqShot), 1, kAttnNorm);
  }
  void cry(const char* /*sound*/) {}  // no kind of the campaign's has one of its own
  static float spread_kept() { return 1; }

  // Something that flies from `from` along `dir`, `points` on what it strikes.
  int32_t thrown(int model, sh::Vec3f from, sh::Vec3f dir, float speed, int points, float lob) {
    aim_along(q, own(dir));
    return monster_missile_along(q, own(from), shared(q, model), speed, static_cast<float>(points),
                                 lob);
  }
  void bolt(const Attack& a, sh::Vec3f from, sh::Vec3f dir) {
    const int32_t b = thrown(kSqLaser, from, dir, a.speed, a.damage, 0);
    q.set_i(b, f_deathtype, q.s(s_lasered));
  }
  void grenade(const Attack& a, sh::Vec3f from, sh::Vec3f dir) {
    const int32_t g = thrown(kSqGrenade, from, dir, a.speed, 0, 0);
    const gc::Q2Axes<sh::Vec3f> aim{.forward = dir, .right = {}, .up = {}};
    q.set_v(g, q.L.f.velocity, own(gc::q2_grenade_throw(*this, aim, a.speed)));
    lobbed(q, g, static_cast<float>(a.damage));
  }
  void rocket(const Attack& a, sh::Vec3f from, sh::Vec3f dir) {
    const int32_t r = thrown(kSqRocket, from, dir, a.speed > 0 ? a.speed : 500, 0, 0);
    q.set_f(r, f_dmg, static_cast<float>(a.damage));
    q.set_i(r, f_deathtype, q.s(s_blown_apart));
    q.set_i(r, q.L.f.touch, q.fn(fn_sq_rocket_touch));
  }
  void ball(const Attack& a, sh::Vec3f from, sh::Vec3f dir) { rocket(a, from, dir); }
  void bullet(const Attack& a, sh::Vec3f from, sh::Vec3f dir) {
    aim_along(q, own(dir));
    fire_pellets_from(q, own(from), 1, static_cast<float>(a.damage), 0, acts::kFar);
  }
  void rail(const Attack& a, sh::Vec3f from, sh::Vec3f to) {
    aim_along(q, own(to - from));
    q.traceline(own(from), own(from) + q.v_forward() * acts::kFar, 0, me);
    const Vec3 end = q.gv(q.L.g.trace_endpos);
    const int32_t hit = q.gi(q.L.g.trace_ent);
    effect_beam(q, own(from), end);
    if (hit == 0 || !on(q.f(hit, q.L.f.takedamage))) return;
    q.set_i(hit, f_deathtype, q.s(s_shot));
    damage(q, hit, me, me, static_cast<float>(a.damage));
  }
  static void volley_done(const Attack& /*a*/) {}
  void beam(const Attack& a, int /*i*/) {
    if (clear_to(q, enemy)) hurt(a.damage, {});
  }

  void hurt(int points, sh::Vec3f /*dir*/) {
    q.set_i(enemy, f_deathtype, q.s(s_mauled));
    damage(q, enemy, me, me, static_cast<float>(points));
  }
  void push(sh::Vec3f by) { q.set_v(enemy, q.L.f.velocity, q.v(enemy, q.L.f.velocity) + own(by)); }
  void stop_and_push(sh::Vec3f by) { q.set_v(enemy, q.L.f.velocity, own(by)); }
  void line(sh::Vec3f from, sh::Vec3f to) { effect_beam(q, own(from), own(to)); }
  sh::Vec3f mouth() { return kit(gun_at(q, run, Fire::drain, 0)); }
  void lift() { q.setorigin(me, q.v(me, q.L.f.origin) + Vec3{0, 0, 1}); }
  void sparks(sh::Vec3f at) { effect_impact(q, own(at), 1, 0); }
  void leap(sh::Vec3f velocity) {
    const Attack& a = kind().missile[0];
    q.set_f(me, f_dmg, static_cast<float>(acts::points(*this, a)));
    lift();
    lands_no_flag(q, me);
    q.set_v(me, q.L.f.velocity, own(velocity));
    q.set_i(me, q.L.f.touch, q.fn(fn_sq_leap_touch));
    q.sound(me, kChanVoice, word(q, run, kSqSight), 1, kAttnNorm);
  }

  // ---- Ducking and dying ----
  bool has_foe() { return enemy != 0; }
  void turn_to_foe() { face_enemy(q); }
  void walk(float dist) { q.walkmove(yaw(), dist); }
  void duck_box(bool down) { detail::campaign_q2_kinds::duck_box(q, run, down); }
  double duck_low(double /*kept*/) { return now() + gc::q2_mind::kDuckLow; }
  sh::Vec3f along(float pitch, float yaw) {
    q.makevectors({pitch, yaw, 0});
    return kit(q.v_forward());
  }

  static bool own_shot(const Attack& /*a*/, sh::Vec3f /*from*/) { return false; }
  // An attack's frames, one of its two where it has two.
  void begins(const Attack& /*a*/) {
    begun = true;
    Vec3 frames = q.v(me, f_fr_run);
    if (const gc::SqMonsterPoses* p = poses_of(run)) {
      const bool two = !p->attack[m.attack][1].none() && q.random() < 0.5f;
      const gc::SqSpan span = p->attack[m.attack][two ? 1 : 0];
      if (!span.none()) frames = frames_of(span);
    }
    anim_begin(q, frames);
  }
  static double again_more() { return 0; }
  static int checked(int i, gc::q2_mind::Range /*r*/) { return i; }
  static bool calls_instead(bool /*melee*/) { return false; }
  static bool own_choice(bool /*melee*/, float /*dist*/) { return false; }
  static bool always_fires() { return false; }
  static bool holds_ground() { return false; }
  static void held_fire(gc::q2_mind::Range /*r*/) {}

  // The attack's first frame shown; its shots fall on the next thinks.
  void started() {
    keep();
    think_again(q, fn_sq_attack_step);
    frame_loop(q, q.v(me, f_fr_now));
  }
};

}  // namespace

void detail::campaign_q2_kinds::shoot_once(A& q, const Attack& a) {
  Acts h(q);
  h.m.loops = 0;
  h.m.aimed = false;
  acts::shoot(h.m, h, a, 0);
}

bool detail::campaign_q2_kinds::duck_on(A& q, const gc::roster::Duck& d) {
  Acts h(q);
  acts::Q2Ducking u{static_cast<int>(q.f(h.me, f_sq_duck_frame)) - 1,
                    !on(q.f(h.me, f_sq_duck_still)), on(q.f(h.me, f_sq_duck_shoot)),
                    on(q.f(h.me, f_sq_ducked)), q.f(h.me, f_sq_duck_hold)};
  h.m.loops = 0;
  h.m.aimed = false;
  const bool more = acts::duck(u, h.m, h, d, kSqRuns[h.run].classname);
  q.set_f(h.me, f_sq_duck_frame, static_cast<float>(u.duck_frame + 1));
  q.set_f(h.me, f_sq_duck_still, u.duck_fresh ? 0.0f : 1.0f);
  q.set_f(h.me, f_sq_ducked, u.ducked ? 1.0f : 0.0f);
  q.set_f(h.me, f_sq_duck_hold, static_cast<float>(u.duck_hold));
  return more;
}

// What it fires as it falls (acts::dying). Called on each step of the fall (corpse_fall).
void sq_dying_shot(A& q) {
  Acts h(q);
  acts::dying(h, kSqRuns[h.run].classname, static_cast<int>(q.v(h.me, f_fr_now).x),
              static_cast<int>(q.f(h.me, q.L.f.frame)));
}

void detail::campaign_q2_kinds::start_attack(A& q, int slot) {
  Acts h(q);
  acts::begin(h.m, h, slot);
  h.started();
}

// THE DECISION TO ATTACK, Quake II's: a clear shot, facing him within 45 degrees, then the attack
// the shared code takes this frame, if any; it starts at once.
bool sq_choose(A& q) {
  Acts h(q);
  if (h.enemy == 0 || !shot_at(q, h.enemy)) return false;
  if (!gc::q2_mind::faces(h.yaw(), h.yaw_to(h.foe() - h.at()))) return false;  // the run turns it
  acts::choose(h.m, h);
  if (h.begun)
    h.started();
  else
    h.keep();
  return h.begun;
}

// A step of an attack: what the shared code does this frame, and the run again once it is over (a
// leap's when it is down).
void sq_attack_step(A& q) {
  think_again(q, fn_sq_attack_step);
  Acts h(q);
  frame_loop(q, q.v(h.me, f_fr_now));
  acts::step(h.m, h);
  const Attack& a = acts::attack_at(h.kind(), h.m.attack);
  const bool leapt = a.fire == Fire::leap && h.m.burst_frame > 0;
  const double free_at = h.now() + static_cast<double>(a.recover);
  if (leapt && on(band(q.f(h.me, q.L.f.flags), kFlOnground)) &&
      h.now() > h.m.fire_at + acts::kSlack && h.m.busy_until > free_at + acts::kSlack) {
    h.m.busy_until = free_at;  // down again: free to attack
    h.m.attack_finished = h.now();
  }
  h.keep();
  if (h.now() + acts::kSlack >= h.m.busy_until) monster_run(q);
}

}  // namespace shooters_edge::server::rules::campaign

#endif  // SE_BUILT_Q2
