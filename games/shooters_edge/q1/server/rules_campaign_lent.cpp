// A MONSTER ANOTHER GAME'S MODULE LENDS, IN THE CLASSIC CAMPAIGN (classic remix's `cr_monsters
// rtcw`): the row says what it is (classic/lent_monsters.hpp), the shared think what it does next
// (classic/lent_monsters_play.hpp), and this file is its body in Quake's world: what it sees,
// how it steps, falls, gets up again and dies. What its attacks do is rules_campaign_lent_strikes.
//
// - **Until it finds a foe** it stands and walks its path as the campaign's own monsters do
//   (rules_campaign_ai.cpp), showing its own frames, and notices him by its own game's rule.
// - **Then** `lent_run` is its run: one think of the shared mind every 0.1 s. It goes for him as
//   Quake's monsters do, straight or feeling its way round what stands between.
// - **Hurt**, its row says how much of the blow it takes and whether it flinches; killed, it may
//   lie a while and get up. A blow that comes back at it from its own shot (a crate that blows up
//   beside it) lands in the middle of a think: `lent_busy` keeps the two apart.
// - **What it keeps** is the shared `LentLife`, in nine vectors, so a save holds it.
//
// ge:summary Lent monsters in the classic campaign: spawn, think, senses, steps, pain, rising
// ge:keywords campaign lent-monsters cr_monsters monster_lent lent_run lent_hurt lent_die
// ge:keywords lent-body lent_lies cover hide rises remix
// ge:skill progs shooter bots
// ge:test tests/shooters_edge_campaign_lent_test.cpp
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "shooters_edge/classic/lent_monsters_play.hpp"
#include "shooters_edge/profiles/remix_monsters.hpp"
#include "shooters_edge/q1/server/rules_campaign_decl.hpp"
#include "shooters_edge/q1/server/rules_campaign_lent_internal.hpp"

namespace shooters_edge::server::rules::campaign {

using namespace detail::campaign_lent;

namespace {

std::unique_ptr<LentTable>& table_now() {
  static std::unique_ptr<LentTable> t;
  return t;
}

constexpr Fd kLifeFields[] = {f_lent_life0, f_lent_life1, f_lent_life2, f_lent_life3, f_lent_life4,
                              f_lent_life5, f_lent_life6, f_lent_life7, f_lent_life8};
static_assert(gc::kLentNumbers <= 3 * std::size(kLifeFields), "a life fits its fields");

gc::LentLife life_of(A& q, int32_t e) {
  gc::LentNumbers n{};
  for (size_t i = 0; i < n.size(); i += 3) {
    const Vec3 v = q.v(e, kLifeFields[i / 3]);
    const float at[3] = {v.x, v.y, v.z};
    for (size_t j = 0; j < 3 && i + j < n.size(); j++) n[i + j] = at[j];
  }
  return gc::lent_life(n);
}

void keep(A& q, int32_t e, const gc::LentLife& l) {
  const gc::LentNumbers n = gc::lent_numbers(l);
  for (size_t i = 0; i < n.size(); i += 3) {
    float at[3] = {};
    for (size_t j = 0; j < 3 && i + j < n.size(); j++) at[j] = n[i + j];
    q.set_v(e, kLifeFields[i / 3], {at[0], at[1], at[2]});
  }
}

// How far a yaw is from another, 0 to 180.
float apart(float a, float b) {
  const float d = std::fabs(a - b);
  const float r = d - 360 * std::floor(d / 360);
  return r > 180 ? 360 - r : r;
}
float turned_from(A& q, int32_t e, float yaw, Vec3 to) {
  return apart(yaw, q.vectoyaw(to - q.v(e, q.L.f.origin)));
}

int skill_of(A& q) { return std::clamp(int(q.cvar(q.s(s_skill))), 0, 3); }

float draw(void* of) { return static_cast<A*>(of)->random(); }

bool dead(A& q, int32_t e) { return (q.f(e, q.L.f.health) <= 0) | (q.f(e, q.L.f.takedamage) == 0); }

// The body the shared think moves: `self`.
struct Body {
  A& q;
  const gc::LentMonster& k;
  int32_t me;

  int32_t foe() const { return q.i(me, q.L.f.enemy); }
  Vec3 at() const { return q.v(me, q.L.f.origin); }

  float now() const { return q.time(); }
  gc::LentRoll roll() const { return {draw, &q}; }

  bool sense(gc::LentSense& s) const {
    const int32_t him = foe();
    if (him == 0 || dead(q, him)) return false;
    const Vec3 to = q.v(him, q.L.f.origin);
    s.health = q.f(me, q.L.f.health);
    s.skill = static_cast<int16_t>(skill_of(q));
    s.full = q.f(me, q.L.f.max_health);
    s.dist = q.vlen(to - at());
    s.rise = to.z - at().z;
    s.turned = turned_from(q, me, q.v(me, q.L.f.angles).y, to);
    s.watched = turned_from(q, him, q.v(him, q.L.f.angles).y, at());
    s.sees = can_see(q, him);
    if (s.sees) {
      q.traceline(eye_of(q, me), eye_of(q, him), 0, me);
      s.clear = (q.gf(q.L.g.trace_fraction) >= 1) | (q.gi(q.L.g.trace_ent) == him);
      q.set_f(me, f_search_time, q.time() + 5);
    }
    s.foe_fired = q.f(him, f_show_hostile) >= q.time();
    return true;
  }

  void face(float degrees) const {
    q.set_f(me, q.L.f.yaw_speed, degrees);
    q.set_f(me, q.L.f.ideal_yaw, q.vectoyaw(q.v(foe(), q.L.f.origin) - at()));
    q.changeyaw();
  }

  bool moved_from(Vec3 was) const {
    const Vec3 d = at() - was;
    return d.x * d.x + d.y * d.y > 1;
  }
  bool go(float step) const {
    const Vec3 was = at();
    q.set_f(me, q.L.f.yaw_speed, k.turn * gc::kLentThink);
    q.set_i(me, q.L.f.goalentity, foe());
    q.movetogoal(step);
    return moved_from(was);
  }
  bool aside(float step, int side) const {
    const float yaw = q.vectoyaw(q.v(foe(), q.L.f.origin) - at());
    return on(q.walkmove(side < 0 ? yaw + 90 : yaw - 90, step));
  }
  bool back(float step) const {
    return on(q.walkmove(q.vectoyaw(at() - q.v(foe(), q.L.f.origin)), step));
  }

  // Whether he sees a place its eye would be at: a line past everyone, stopped by the walls.
  bool hidden(Vec3 p) const {
    q.traceline(p + q.v(me, q.L.f.view_ofs), eye_of(q, foe()), 1, me);
    return q.gf(q.L.g.trace_fraction) < 1;
  }
  // The nearest place out of his sight it can walk straight to, of 16 ways and 3 distances.
  bool find_cover(Vec3& spot) const {
    const Vec3 lo = q.v(me, q.L.f.mins), hi = q.v(me, q.L.f.maxs), from = at();
    for (const float r : {96.0f, 192.0f, 320.0f})
      for (int i = 0; i < 16; i++) {
        q.makevectors({0, 22.5f * static_cast<float>(i), 0});
        const Vec3 p = from + q.v_forward() * r;
        if (!hidden(p)) continue;
        q.tracebox(from + Vec3{0, 0, 18}, lo, hi, p + Vec3{0, 0, 18}, 1, me);
        if (q.gf(q.L.g.trace_fraction) < 1) continue;
        spot = p;
        return true;
      }
    return false;
  }
  gc::LentCover hide(float step) const {
    Vec3 spot = q.v(me, f_lent_spot);
    const auto flat = [&] {
      const Vec3 d = spot - at();
      return q.vlen({d.x, d.y, 0});
    };
    if (flat() > 400 || !hidden(spot)) {  // none yet, or he has come round to where it sees him
      if (!find_cover(spot)) return gc::LentCover::none;
      q.set_v(me, f_lent_spot, spot);
    }
    const float left = flat();
    if (left <= step) return gc::LentCover::there;
    const float yaw = q.vectoyaw(spot - at());
    q.set_f(me, q.L.f.yaw_speed, k.turn * gc::kLentThink);
    q.set_f(me, q.L.f.ideal_yaw, yaw);
    q.changeyaw();
    return on(q.walkmove(yaw, step)) ? gc::LentCover::going : gc::LentCover::none;
  }

  void show(int frame) const {
    if (!on(q.f(me, q.L.f.deadflag))) q.set_f(me, q.L.f.frame, static_cast<float>(frame));
  }
  void say(std::string_view sound) const { lent_say(q, me, kChanVoice, sound); }
  void strike(const gc::LentAttack& a, int /*shot*/, float spread, float harm) const {
    if (!dead(q, me)) lent_strikes(q, k, a, spread, harm);
  }
};

// The kind of a blow by what the rules say it was dealt with.
gc::LentHarm harm_of(A& q, int32_t how) {
  struct Word {
    std::string_view how;
    gc::LentHarm harm;
  };
  static constexpr Word kWords[] = {
      {"cut down", gc::LentHarm::blade},    {"mauled", gc::LentHarm::blade},
      {"blown apart", gc::LentHarm::blast}, {"gibbed by a grenade", gc::LentHarm::blast},
      {"shafted", gc::LentHarm::arc},       {"discharged", gc::LentHarm::arc},
      {"burned", gc::LentHarm::fire},       {"squished", gc::LentHarm::other},
      {"telefragged", gc::LentHarm::other}, {"blown up by a grenade", gc::LentHarm::blast},
      {"satans power", gc::LentHarm::other}};
  for (const Word& w : kWords)
    if (q.is(how, w.how)) return w.harm;
  return gc::LentHarm::shot;
}

// The blow just off its health, as its own rules take it: some of it may be given back.
gc::LentTaken takes(A& q, const gc::LentMonster& k, gc::LentLife& l) {
  const int32_t me = q.self();
  const int32_t by = q.ge(g_damage_attacker);
  gc::LentBlow b;
  b.harm = harm_of(q, q.i(me, f_deathtype));
  b.health = std::max(q.f(me, f_lent_health), q.f(me, q.L.f.health));
  b.points = b.health - q.f(me, q.L.f.health);
  b.skill = static_cast<int16_t>(skill_of(q));
  b.turned = by == 0 ? 0 : turned_from(q, me, q.v(me, q.L.f.angles).y, q.v(by, q.L.f.origin));
  const gc::LentTaken t = gc::lent_struck(k, l, b, q.time(), {draw, &q});
  q.set_f(me, q.L.f.health, q.f(me, q.L.f.health) + (1 - t.share) * b.points);
  q.set_f(me, f_lent_health, q.f(me, q.L.f.health));
  return t;
}

void show_run(A& q, const gc::LentMonster& k, int run) {
  const gc::LentFrames f = gc::lent_frames(k, run);
  anim_begin(q, {static_cast<float>(f.first), static_cast<float>(f.first + f.count - 1), 1});
}

// Down, not solid to shots, for as long as its row has it lie there.
void lies_down(A& q, const gc::LentMonster& k) {
  const int32_t me = q.self();
  q.set_f(me, q.L.f.solid, kSolidNot);
  q.set_f(me, q.L.f.takedamage, kDamageNo);
  q.set_f(me, q.L.f.health, q.f(me, q.L.f.max_health));
  const int run = k.first_death + std::min(k.deaths - 1, int(q.random() * float(k.deaths)));
  show_run(q, k, run);
  q.set_f(me, f_lent_up,
          q.time() + float(gc::lent_frames(k, run).count) * gc::kLentThink + k.lies_s);
  lent_lies(q);
}

// Whether nobody stands where it would get up.
bool room_to_rise(A& q) {
  const int32_t me = q.self();
  const Vec3 at = q.v(me, q.L.f.origin);
  q.tracebox(at, q.v(me, q.L.f.mins), q.v(me, q.L.f.maxs), at, 0, me);
  return q.gf(q.L.g.trace_startsolid) == 0;
}

}  // namespace

namespace detail::campaign_lent {

const gc::LentMonster* kind_of(A& q, int32_t e) {
  const LentTable* t = lent_table();
  const int i = static_cast<int>(q.f(e, f_lent_kind)) - 1;
  if (t == nullptr || i < 0 || size_t(i) >= t->from->kinds.size()) return nullptr;
  return &t->from->kinds[size_t(i)];
}

int32_t lent_word(A& q, std::string_view text) {
  const LentTable* t = lent_table();
  if (t == nullptr || text.empty()) return 0;
  const auto from = t->texts.begin() + std::ptrdiff_t(t->from->kinds.size());
  const auto it = std::lower_bound(from, t->texts.end(), text);
  if (it == t->texts.end() || *it != text) return 0;
  return q.str(static_cast<int>(t->strings.size() - t->texts.size()) +
               static_cast<int>(it - t->texts.begin()));
}

void lent_say(A& q, int32_t e, float channel, std::string_view sound) {
  if (const int32_t s = lent_word(q, sound); s != 0) q.sound(e, channel, s, 1, kAttnNorm);
}

}  // namespace detail::campaign_lent

const LentTable* lent_table() { return table_now().get(); }

std::string lent_model(std::string_view name) { return "lent/rtcw/" + std::string(name); }

const LentTable& lent_table_of(const ge::classic::LentMonsters& from,
                               std::span<const char* const> own) {
  // Kept for good: a program made with the last one still points at it.
  static std::vector<std::unique_ptr<LentTable>> kept;
  std::unique_ptr<LentTable>& now = table_now();
  if (now != nullptr && now->from == &from) return *now;
  if (now != nullptr) kept.push_back(std::move(now));
  now = std::make_unique<LentTable>();
  now->from = &from;
  std::vector<std::string> words;
  const auto add = [&words](std::string_view w) {
    if (!w.empty()) words.emplace_back(w);
  };
  for (const gc::LentMonster& k : from.kinds) {
    now->texts.push_back(lent_model(k.name));
    gc::lent_each_word(k, add, add);
  }
  std::sort(words.begin(), words.end());
  words.erase(std::unique(words.begin(), words.end()), words.end());
  now->texts.insert(now->texts.end(), words.begin(), words.end());
  now->strings.assign(own.begin(), own.end());
  for (const std::string& t : now->texts) now->strings.push_back(t.c_str());
  return *now;
}

bool lent_runs(A& q, int32_t e) { return (e != 0) && (q.f(e, f_lent_kind) > 0); }

namespace {

// Whether one that walks can stand in for one that hung here: a dry floor not far below.
bool floor_below(A& q) {
  const Vec3 at = q.v(q.self(), q.L.f.origin);
  q.traceline(at, at - Vec3{0, 0, 512}, 1, q.self());
  if (q.gf(q.L.g.trace_fraction) >= 1) return false;
  return q.pointcontents(q.gv(q.L.g.trace_endpos) + Vec3{0, 0, 4}) > kContentWater;
}

// The one it stood for, by its own spawn.
void as_it_was(A& q) {
  const int32_t me = q.self();
  const int32_t was = q.i(me, f_was);
  const int spawn = function_named(q.text(was));
  if (spawn < 0 || spawn == fn_monster_lent) {
    q.remove(me);
    return;
  }
  q.set_i(me, q.L.f.classname, was);
  q.call(q.fn(static_cast<Fn>(spawn)));
}

}  // namespace

// THE SPAWN. A monster no module lends in this build is the one it stood for, and so is a flyer
// with nothing under it to walk on.
void monster_lent(A& q) {
  const int32_t me = q.self();
  std::string_view name = q.text(q.i(me, f_lent));
  name.remove_prefix(std::min(name.size(), name.find('/') + 1));
  const LentTable* t = lent_table();
  const auto kinds = t != nullptr ? t->from->kinds : std::span<const gc::LentMonster>();
  size_t i = 0;
  while (i < kinds.size() && kinds[i].name != name) i++;
  if (i == kinds.size() || (profiles::flies(q.text(q.i(me, f_was))) && !floor_below(q))) {
    as_it_was(q);
    return;
  }
  if (no_monsters_here(q)) return;
  const gc::LentMonster& k = kinds[i];
  q.set_f(me, f_lent_kind, static_cast<float>(i + 1));
  gc::lent_each_word(
      k, [&](std::string_view s) { q.precache_sound(lent_word(q, s)); },
      [&](std::string_view m) { q.precache_model(lent_word(q, m)); });
  const int32_t model = q.str(static_cast<int>(t->strings.size() - t->texts.size() + i));
  q.precache_model(model);
  q.precache_model(q.s(s_h_player_mdl));
  q.set_i(me, f_head_model, q.s(s_h_player_mdl));
  q.set_i(me, f_gib_noise, k.gibbed.empty() ? q.s(s_empty) : lent_word(q, k.gibbed));
  q.set_f(me, f_gib_health, std::max(k.gib_health, -99.0f));  // a dying blow counts no lower
  q.set_f(me, f_walk_step, k.walk_speed * gc::kLentThink);
  q.set_f(me, f_run_step, k.run_speed * gc::kLentThink);
  q.set_i(me, f_th_die, q.fn(fn_lent_die));
  const auto frames = [&](int run) {
    const gc::LentFrames f = gc::lent_frames(k, run);
    return Vec3{static_cast<float>(f.first), static_cast<float>(f.first + f.count - 1), 1};
  };
  q.set_v(me, f_fr_stand, frames(k.stand));
  q.set_v(me, f_fr_walk, frames(k.walk));
  q.set_v(me, f_fr_run, frames(k.run));
  q.set_f(me, f_death_solid, 2);
  // It leaves what the map's own would have: the map was laid out with that ammunition in it.
  if (q.is(q.i(me, f_was), "monster_army")) q.set_f(me, f_drop_ammo, kDropShells);
  if (q.is(q.i(me, f_was), "monster_enforcer")) q.set_f(me, f_drop_ammo, kDropCells);
  if (q.is(q.i(me, f_was), "monster_ogre")) q.set_f(me, f_drop_ammo, kDropRockets);
  walkmonster_start(q, model, k.health[size_t(skill_of(q))], {k.mins[0], k.mins[1], k.mins[2]},
                    {k.maxs[0], k.maxs[1], k.maxs[2]});
  q.set_v(me, q.L.f.view_ofs, {0, 0, k.eye});
  q.set_f(me, q.L.f.yaw_speed, k.turn * gc::kLentThink);
  q.set_f(me, f_lent_health, q.f(me, q.L.f.health));
  q.set_i(me, f_th_run, q.fn(fn_lent_run));
  q.set_i(me, f_th_hurt, q.fn(fn_lent_hurt));
  fit_where_placed(q, me, true);
}

// Whether it notices `foe`, by its own game's rule.
bool lent_sees(A& q, int32_t foe) {
  const int32_t me = q.self();
  const gc::LentMonster* k = kind_of(q, me);
  if (k == nullptr) return false;
  gc::LentGlance g;
  const Vec3 to = q.v(foe, q.L.f.origin);
  g.dist = q.vlen(to - q.v(me, q.L.f.origin));
  g.turned = turned_from(q, me, q.v(me, q.L.f.angles).y, to);
  g.skill = static_cast<int16_t>(skill_of(q));
  g.clear = can_see(q, foe);
  g.fired = q.f(foe, f_show_hostile) >= q.time();
  return gc::lent_notices(*k, g, {draw, &q});
}

// It has found a foe: its call, one of its row's, and its mind set going.
void lent_found(A& q) {
  const int32_t me = q.self();
  const gc::LentMonster* k = kind_of(q, me);
  if (k == nullptr) return;
  gc::LentLife l = life_of(q, me);
  gc::lent_wakes(l, q.time(), q.f(me, q.L.f.health));
  keep(q, me, l);
  const int32_t call = lent_word(q, gc::lent_one_of(k->sight, {draw, &q}));
  q.set_i(me, q.L.f.noise, call != 0 ? call : q.s(s_empty));
}

// At its post: now and then a word to itself.
void lent_idles(A& q) {
  const int32_t me = q.self();
  const gc::LentMonster* k = lent_runs(q, me) ? kind_of(q, me) : nullptr;
  if (k == nullptr || k->idle[0].empty() || q.random() >= 0.01f) return;
  const int32_t s = lent_word(q, gc::lent_one_of(k->idle, {draw, &q}));
  if (s != 0) q.sound(me, kChanVoice, s, 1, kAttnIdle);
}

// Whether it turns on another lent one that hurt it: not on one of its own side.
bool lent_fights(A& q, int32_t attacker) {
  const gc::LentMonster* a = kind_of(q, attacker);
  const gc::LentMonster* k = kind_of(q, q.self());
  return a != nullptr && k != nullptr && a->side != k->side;
}

void lent_run(A& q) {
  think_again(q, fn_lent_run);
  const int32_t me = q.self();
  const gc::LentMonster* k = kind_of(q, me);
  if (k == nullptr) return;
  if ((q.coop() != 0) & (q.f(me, f_search_time) < q.time()) && look_for_target(q)) return;
  const float e = q.f(me, q.L.f.effects);
  q.set_f(me, q.L.f.effects, e - band(e, kEfMuzzleflash));
  gc::LentLife l = life_of(q, me);
  Body b{q, *k, me};
  q.set_f(me, f_lent_busy, 1);
  const bool goes_on = gc::lent_think(*k, l, b);
  q.set_f(me, f_lent_busy, 0);
  if (on(q.f(me, q.L.f.deadflag)) | (q.f(me, q.L.f.takedamage) == 0)) return;  // killed by it
  keep(q, me, l);
  if (!goes_on) lost_enemy(q);
}

// BEING HURT: it turns on whoever did it as the campaign's own do, then its row's pain.
void lent_hurt(A& q) {
  const int32_t me = q.self();
  const gc::LentMonster* k = kind_of(q, me);
  if (k == nullptr || on(q.f(me, f_lent_busy))) {
    q.set_f(me, f_lent_health, q.f(me, q.L.f.health));
    return;
  }
  monster_hurt(q);
  gc::LentLife l = life_of(q, me);
  const gc::LentTaken t = takes(q, *k, l);
  keep(q, me, l);
  lent_say(q, me, kChanVoice, t.says);
  if (t.flinches && q.i(me, q.L.f.enemy) != 0) {
    q.set_f(me, q.L.f.frame, static_cast<float>(gc::lent_frame_at(*k, l, q.time())));
    think_again(q, fn_lent_run);
  }
}

// A blow that took its last health: unless its row took less of it than that, it lies down to get
// up again, or dies as any of the campaign's do.
void lent_die(A& q) {
  const int32_t me = q.self();
  const gc::LentMonster* k = kind_of(q, me);
  if (k == nullptr) {
    monster_die(q);
    return;
  }
  gc::LentLife l = life_of(q, me);
  const gc::LentTaken t = takes(q, *k, l);
  if (q.f(me, q.L.f.health) > 0) {
    keep(q, me, l);
    lent_say(q, me, kChanVoice, t.says);
    return;
  }
  const int32_t cry = lent_word(q, gc::lent_one_of(k->death, {draw, &q}));
  if (gc::lent_will_rise(*k, l, q.f(me, q.L.f.health))) {
    l.doing = gc::kLentNothing;
    keep(q, me, l);
    if (cry != 0) q.sound(me, kChanVoice, cry, 1, kAttnNorm);
    lies_down(q, *k);
    return;
  }
  q.set_i(me, q.L.f.noise1, cry != 0 ? cry : q.s(s_empty));
  const gc::LentFrames f = gc::lent_frames(
      *k, k->first_death + std::min(k->deaths - 1, int(q.random() * float(k->deaths))));
  q.set_v(me, f_fr_death,
          {static_cast<float>(f.first), static_cast<float>(f.first + f.count - 1), 1});
  monster_die(q);
}

// Lying where it fell, then getting up: solid again as it starts to, once nobody stands there.
void lent_lies(A& q) {
  think_again(q, fn_lent_lies);
  anim_tick(q);
  const int32_t me = q.self();
  const gc::LentMonster* k = kind_of(q, me);
  if (k == nullptr) return;
  const bool rising = q.f(me, q.L.f.takedamage) != 0;
  if (!rising) {
    if (q.time() < q.f(me, f_lent_up) || !room_to_rise(q)) return;
    q.set_f(me, q.L.f.solid, kSolidSlidebox);
    q.set_f(me, q.L.f.takedamage, kDamageAim);
    q.setorigin(me, q.v(me, q.L.f.origin));
    q.set_f(me, f_lent_health, q.f(me, q.L.f.health));
    show_run(q, *k, k->gets_up);
    return;
  }
  if (q.f(me, q.L.f.frame) < q.v(me, f_fr_now).y) return;
  if (q.i(me, q.L.f.enemy) == 0) {
    lost_enemy(q);
    return;
  }
  gc::LentLife l = life_of(q, me);
  gc::lent_wakes(l, q.time(), q.f(me, q.L.f.health));
  keep(q, me, l);
  lent_run(q);
}

}  // namespace shooters_edge::server::rules::campaign
