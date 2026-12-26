// THE LAUNCHERS FIRED OUT OF SIGHT (launcher_fire.hpp): the rocket after one lost, at a sound, the
// lob's flight through the world and its throw, the finger's ledger by range.
//
// ge:summary A rocket after one lost, a rocket at a sound, the lob round a corner, the ledger
// ge:keywords afterfire earfire earlob lob_impact lob_lands lob_look lob_fire finger_band
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_team_test.cpp
#include "bot/brain/launcher_fire.hpp"

#include "bot/brain/fighter_parts.hpp"

#include <algorithm>
#include <cmath>

#include "ai/memory.hpp"
#include "bot/brain/intercept.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/trace.hpp"

namespace ge::shooterbots {

namespace sh = ge::shooter;

namespace sb = ge::shooterbots;
namespace ai = ge::ai;

namespace {

constexpr float kGunUnder = 8;        // the gun under his eye, units
constexpr float kOverChest = 14;      // over a sill he aims at the chest,
constexpr float kOverHead = 26;       // or the head: so far over the middle, units
constexpr int32_t kItQuad = 4194304;  // the quad's IT_ bit
constexpr float kMuzzleSway = 12;     // how far beside his line a shot may leave on the run, units
constexpr float kBlastLast = 100;     // the nearest one with no other gun loaded, units
constexpr float kBlastOut = 240;      // a blast hurts nobody this far from it, units
constexpr float kLeapRoom = 80;  // a blast bursts this far past a leaping monster's reach, units

float dist(sh::Vec3f a, sh::Vec3f b) {
  const sh::Vec3f d = a - b;
  return std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
}

sh::Vec3f at_of(const ai::Memory& m) {
  return {static_cast<float>(m.x), static_cast<float>(m.y), static_cast<float>(m.z)};
}

// Where a grenade thrown from `from` under `angles` first meets the world or a player, flown in
// steps of kLobStep_s for its fuse at most (the classic throw: `speed` along the view, `up` along
// its up, the server's gravity).
constexpr double kLobStep_s = 0.05;
constexpr int kLobSteps = 50;  // the fuse's 2.5 s in steps
// The finger clicks while the view is within this many times the trigger's tolerance of him.
constexpr float kClickWide = 2.5f;
// A rocket's: the tolerance reaches as wide as the blast does, over 20 degrees at 250 units, and a
// second goes by till the next round. A rocket let go on the way onto him burst beside him.
constexpr float kClickRocket = 0.5f;
constexpr float kSlowGun_s = 0.5f;     // a gun slower than this between shots is aimed shot by shot
constexpr float kBody = 12;            // half a body's width, units
constexpr double kClimbOver_s = 0.25;  // a gun not fired for this long is level again
sh::Vec3f lob_impact(const ge::shooterbots::BotView& s, int me, sh::Vec3f from, sh::Vec3f angles) {
  const sh::ViewAxes ax = sh::angle_vectors(angles);
  const sb::Shot shot{600, true, 200, sb::kServerGravity};
  const sh::Vec3f v = ax.forward * shot.speed + ax.up * shot.up;
  sh::Vec3f at = from;
  for (int k = 1; k <= kLobSteps; k++) {
    const auto tf = static_cast<float>(k * kLobStep_s);
    const sh::Vec3f next{from.x + v.x * tf, from.y + v.y * tf,
                         from.z + v.z * tf - 0.5f * shot.gravity * tf * tf};
    const sh::HullTrace tr = sh::trace_move(s.sv, at, {}, {}, next, sh::kTraceMissile, me);
    if (tr.fraction < 1 || tr.startsolid) return tr.endpos;
    at = next;
  }
  return at;
}

// Whether a throw under `angles` from `from` bursts by `spot` and safely: its first impact within
// kLobReach of it, no nearer the shooter than the blast's reach, no mate by it.
bool lob_lands(const Fighter& f, const ge::shooterbots::BotView& s, int me, sh::Vec3f from,
               sh::Vec3f angles, sh::Vec3f spot) {
  const sh::Vec3f hit = lob_impact(s, me, from, angles);
  return dist(hit, spot) <= kLobReach && dist(hit, from) >= f.blast_near &&
         !mate_near(f, s, hit, kBlastClear);
}

// Whether he has a loaded gun that is neither a blast's nor a blade.
bool other_gun(const Stats& st) {
  return std::any_of(st.arsenal->weapons.begin(), st.arsenal->weapons.end(),
                     [&](const BotWeapon& o) {
                       return !o.blast && o.curve != WeaponCurve::blade &&
                              (st.items & o.bit) != 0 && o.ammo >= 0 && st.ammo[o.ammo] >= o.cost;
                     });
}

}  // namespace

bool blast_bursts_near(const Fighter& f, const ge::shooterbots::BotView& s, int me,
                       sh::Vec3f angles, float reach) {
  if (!f.features[sb::Feature::blastsafe]) return false;
  const ge::shooter::WorldEntity& self = s.world.entities[static_cast<size_t>(me)];
  const sh::ViewAxes ax = sh::angle_vectors(angles);
  const sh::Vec3f fwd = ax.forward;
  const sh::Vec3f mid{self.origin.x, self.origin.y, self.origin.z + 4};
  const sh::Vec3f eye{self.origin.x, self.origin.y, self.origin.z + 22};
  // From where the shot leaves too (16 over the origin, 8 ahead): a lip the eye clears may
  // still take the rocket.
  const sh::Vec3f muzzle{self.origin.x + fwd.x * 8, self.origin.y + fwd.y * 8,
                         self.origin.z + 16 + fwd.z * 8};
  // And a hand's breadth to each side: running, his shot leaves from beside where he looked, and
  // a corner the eye just clears takes it (e2m5: a rocket at an ogre far off, 66 units out).
  for (const sh::Vec3f from :
       {eye, muzzle, muzzle + ax.right * kMuzzleSway, muzzle - ax.right * kMuzzleSway}) {
    const sh::HullTrace tr =
        sh::trace_move(s.sv, from, {}, {}, from + fwd * reach, sh::kTraceMissile, me);
    if (dist(tr.endpos, mid) < f.blast_near) return true;
  }
  // A lob leaves from his waist and up: a step or a sill the eye clears throws it back at him
  // (e2m2's stair: his own grenade came back down it at him).
  return f.bot.lob && dist(lob_impact(s, me, self.origin, angles), mid) < f.blast_near;
}

bool launcher_up(const Fighter& f, const Stats& st, double t) {
  if (st.weapon != f.arsenal->launcher) return false;
  if (!f.features[Feature::rjready]) return true;
  // Come to hand since the last command: its raising is not counted yet (hangar2's flips were all
  // pressed with the launcher on its way up, and no rocket left it).
  const BotWeapon* held = weapon_row(*f.arsenal, st.weapon);
  if (held != nullptr && held->raise_s > 0 && st.weapon != f.shot_weapon) return false;
  return t >= f.ready_at;
}

bool weapon_rhythm(Fighter& f, const Stats& st, const BotWeapon& held, double t) {
  const float ammo = ammo_of(st, held.ammo);
  const bool same = st.weapon == f.shot_weapon;
  const bool shot = same && ammo < f.shot_ammo;
  if (shot) f.ready_at = t + held.refire_s;
  if (!same && held.raise_s > 0) f.ready_at = t + held.raise_s;
  f.shot_weapon = st.weapon;
  f.shot_ammo = ammo;
  return shot;
}

// THE ROCKET AFTER HIM (`afterfire`): the one aimed at gone from sight within kAfter_s, the
// aim holding where he is carried, the launcher up and its refire over: fired once the
// crosshair's burst lands within kAfterReach of where he is now believed, the burst no nearer the
// shooter than kBlastNear (`blastsafe`'s rule) and no mate by it; kAfterShots a loss.
void after_fire(Fighter& f, const ge::shooterbots::BotView& s, int me, const Stats& st,
                const BotWeapon* held, double t, sh::MoveCmd& cmd) {
  if (held == nullptr || held->bit != f.arsenal->launcher || !f.bot.aiming || f.after_left <= 0 ||
      t < f.ready_at || launcher_rounds(st) < 1)
    return;
  const sb::Contact* k = nullptr;
  for (const sb::Contact& q : f.bot.senses.contacts)
    if (q.ent == f.bot.target && !q.visible && ai::known(q.seen)) k = &q;
  if (k == nullptr) return;
  const double age = ai::age(k->seen, t);
  if (age > kAfter_s) return;
  const float a = static_cast<float>(age);
  const sh::Vec3f him{static_cast<float>(k->seen.x) + k->course.x * a,
                      static_cast<float>(k->seen.y) + k->course.y * a,
                      static_cast<float>(k->seen.z)};
  const ge::shooter::WorldEntity& self = s.world.entities[static_cast<size_t>(me)];
  const sh::Vec3f eye{self.origin.x, self.origin.y, self.origin.z + f.bot.senses.set.view_height};
  const sh::Vec3f fwd = sh::angle_vectors(cmd.angles).forward;
  const sh::HullTrace tr =
      sh::trace_move(s.sv, eye, {}, {}, eye + fwd * held->range, sh::kTraceMissile, me);
  const sh::Vec3f burst = tr.endpos;
  if (dist(burst, him) > kAfterReach || dist(burst, self.origin) < f.blast_near ||
      blast_bursts_near(f, s, me, cmd.angles, held->range) || mate_near(f, s, burst, kBlastClear))
    return;
  cmd.buttons = static_cast<uint8_t>(cmd.buttons | sh::kButtonAttack);
  f.after_left--;
  f.stats.after_shots++;
}

// THE ROCKET AT A SOUND (`earfire`): an enemy heard within kEar_s and not in sight, the launcher
// up and its refire over: fired once the crosshair's burst lands within kEarReach of where he was
// heard with a clear line to it, no nearer the shooter than kBlastNear nor by a mate; one a sound.
void ear_fire(Fighter& f, const ge::shooterbots::BotView& s, int me, const Stats& st,
              const BotWeapon* held, double t, sh::MoveCmd& cmd) {
  if (held == nullptr || held->bit != f.arsenal->launcher || t < f.ready_at ||
      launcher_rounds(st) < 1)
    return;
  const ge::shooter::WorldEntity& self = s.world.entities[static_cast<size_t>(me)];
  const sh::Vec3f eye{self.origin.x, self.origin.y, self.origin.z + f.bot.senses.set.view_height};
  const sh::Vec3f fwd = sh::angle_vectors(cmd.angles).forward;
  bool traced = false;
  sh::Vec3f burst{}, back{};
  for (const sb::Contact& k : f.bot.senses.contacts) {
    if (k.visible || !ai::known(k.heard) || ai::age(k.heard, t) > kEar_s ||
        k.heard.at <= f.ear_fired)
      continue;
    if (!traced) {
      burst =
          sh::trace_move(s.sv, eye, {}, {}, eye + fwd * held->range, sh::kTraceMissile, me).endpos;
      back = burst - fwd * 8.f;
      traced = true;
      if (dist(burst, self.origin) < f.blast_near || mate_near(f, s, burst, kBlastClear) ||
          blast_bursts_near(f, s, me, cmd.angles, held->range))
        return;
    }
    const sh::Vec3f heard = at_of(k.heard);
    if (dist(burst, heard) > kEarReach ||
        sh::trace_move(s.sv, back, {}, {}, heard, sh::kTraceNoMonsters, -1).fraction < 1)
      continue;
    cmd.buttons = static_cast<uint8_t>(cmd.buttons | sh::kButtonAttack);
    f.ear_fired = k.heard.at;
    f.stats.ear_shots++;
    return;
  }
}

// 18b's ledger by range: with the one aimed at in sight, the finger pressing (or between its
// clicks), held for the burst, or another weapon up, in the band of his range (kFingerBands).
void finger_band(Fighter& f, const ge::shooterbots::BotView& s, int me, const sb::Contact* c,
                 FingerWhy why) {
  if (c == nullptr) return;
  const int k = why == FingerWhy::down || why == FingerWhy::rhythm ? 0
                : why == FingerWhy::burst                          ? 1
                : why == FingerWhy::weapon_fight                   ? 2
                                                                   : -1;
  if (k < 0) return;
  const sh::Vec3f at = s.world.entities[static_cast<size_t>(me)].origin;
  const float d = dist(at, at_of(c->seen));
  f.stats.finger_band[d < kFingerBands[0] ? 0 : d < kFingerBands[1] ? 1 : 2][k]++;
}

void lob_look(Fighter& f, const ge::shooterbots::BotView& s, int me, const Stats& st, double t) {
  const BotArsenal& a = *f.arsenal;
  const BotWeapon* gl = a.lob != 0 ? weapon_row(a, a.lob) : nullptr;
  const ge::shooter::WorldEntity& self = s.world.entities[static_cast<size_t>(me)];
  if (f.lob_on && (t > f.lob_until || f.bot.aiming || gl == nullptr || !loaded(st, *gl) ||
                   self.health <= 0 || self.waterlevel >= 2))
    f.lob_on = false;
  if (!f.features[sb::Feature::earlob] || gl == nullptr) return;
  if (!f.lob_on) {
    if (t < f.lob_next || f.bot.aiming || f.news_on || !loaded(st, *gl) || self.health <= 0 ||
        self.waterlevel >= 2)
      return;
    f.lob_next = t + kThink_s;
    const sh::Vec3f eye{self.origin.x, self.origin.y, self.origin.z + f.bot.senses.set.view_height};
    for (const sb::Contact& k : f.bot.senses.contacts) {
      if (k.visible) continue;
      // The newer of where he was heard and where he was last seen.
      const bool by_ear = ai::known(k.heard) && (!ai::known(k.seen) || k.heard.at > k.seen.at);
      const ai::Memory& m = by_ear ? k.heard : k.seen;
      if (!ai::known(m) || ai::age(m, t) > kLob_s || m.at <= f.lob_heard) continue;
      const sh::Vec3f spot = at_of(m);
      const float d = dist(eye, spot);
      if (d < kLobNear || d > kLobFar) continue;
      // A straight line there is a rocket's (`afterfire`, `earfire`).
      if (sh::trace_move(s.sv, eye, {}, {}, spot, sh::kTraceNoMonsters, -1).fraction >= 1) continue;
      float pitch = 0;
      double flight = 0;
      if (!sb::lob_pitch(self.origin, spot, sb::Shot{600, true, 200, sb::kServerGravity}, pitch,
                         flight))
        continue;
      const float yaw =
          static_cast<float>(ge::core::libm::atan2(static_cast<double>(spot.y - self.origin.y),
                                                   static_cast<double>(spot.x - self.origin.x)) *
                             (180.0 / ge::core::kPi));
      const sh::Vec3f view{pitch, yaw, 0};
      if (!lob_lands(f, s, me, self.origin, view, spot)) continue;
      f.lob_on = true;
      f.lob_spot = spot;
      f.lob_view = view;
      f.lob_until = t + kLobHold_s;
      f.lob_heard = m.at;
      f.lob_asked = false;
      break;
    }
    if (!f.lob_on) return;
  }
  // The view there on the hand, the lob taken up.
  const sh::Vec3f eye{self.origin.x, self.origin.y, self.origin.z + f.bot.senses.set.view_height};
  f.bot.look = true;
  f.bot.look_at = eye + sh::angle_vectors(f.lob_view).forward * 256.f;
  f.bot.look_by = "lob";
  if (st.weapon != gl->bit && !f.lob_asked && f.want_weapon == 0) {
    f.want_weapon = gl->number;
    f.lob_asked = true;
  }
}

void lob_fire(Fighter& f, const ge::shooterbots::BotView& s, int me, const Stats& st, double t,
              ge::shooter::MoveCmd& cmd) {
  const BotArsenal& a = *f.arsenal;
  if (!f.lob_on || a.lob == 0 || st.weapon != a.lob || t < f.ready_at) return;
  float dy = cmd.angles.y - f.lob_view.y;
  while (dy > 180) dy -= 360;
  while (dy < -180) dy += 360;
  dy = std::fabs(dy);
  if (dy > kLobOn || std::fabs(cmd.angles.x - f.lob_view.x) > kLobOn) return;
  // Flown again from where it stands now, under the view it has.
  const sh::Vec3f from = s.world.entities[static_cast<size_t>(me)].origin;
  if (!lob_lands(f, s, me, from, cmd.angles, f.lob_spot)) return;
  cmd.buttons = static_cast<uint8_t>(cmd.buttons | sh::kButtonAttack);
  f.lob_on = false;
  f.stats.lob_shots++;
}

void blast_ask_held(const Fighter& f, const ge::shooterbots::BotView& s, int me, const Stats& st,
                    double t, sh::MoveCmd& cmd) {
  if ((cmd.buttons & sh::kButtonAttack) == 0) return;
  const int asked = cmd.impulse != 0              ? cmd.impulse
                    : t - f.impulse_at < kThink_s ? f.asked_weapon
                                                  : 0;
  for (const BotWeapon& w : f.arsenal->weapons)
    if (w.number == asked && w.blast && w.bit != st.weapon &&
        blast_bursts_near(f, s, me, cmd.angles, w.range))
      cmd.buttons = static_cast<uint8_t>(cmd.buttons & ~sh::kButtonAttack);
}

float blast_room(const Fighter& f, const ge::shooterbots::BotView& s, const sb::Contact* c) {
  if (!f.range_fall || c == nullptr) return f.blast_near;
  const auto model = static_cast<size_t>(s.world.entities[static_cast<size_t>(c->ent)].modelindex);
  const bool blast_only = f.arsenal->blast_only != nullptr && model < s.models.size() &&
                          f.arsenal->blast_only(s.models[model]);
  if (blast_only) return f.blast_near;
  // One that leaps is on him before the shot is: past its reach and a stride more (e1m5: grenades
  // at a fiend 291 away burst at his own feet).
  const float reach = f.arsenal->keep_off != nullptr && model < s.models.size()
                          ? f.arsenal->keep_off(s.models[model]) + kLeapRoom
                          : 0;
  return std::fmax(std::fmax(kLobClosing, f.blast_near), reach);
}

// The quad: his own blast hurts him fourfold (e1m6, e2m5: a rocket at an ogre running at him burst
// 120 from him and killed him from 69 health), so he keeps it further off.
void blast_rooms(Fighter& f, const ge::shooterbots::BotView& s, const Stats& st,
                 const sb::Contact* c) {
  f.blast_near = (st.items & kItQuad) != 0 ? kBlastNearQuad : kBlastNear;
  // Nothing else loaded: a rocket into one nearly on him costs him less than its claws would while
  // he knocked at it with the axe (e2m6: a fiend from 144 away, rockets in hand and never fired).
  if (f.range_fall && c != nullptr && (st.items & kItQuad) == 0 && !other_gun(st))
    f.blast_near = kBlastLast;
  // Low on health he keeps it as far off as costs him half of what he has left at the most (half a
  // blast's 120 less a quarter a unit): e4m3 twice, 27 health of his own grenade with 20 left.
  if (f.range_fall && st.health > 0)
    f.blast_near = std::fmax(f.blast_near, kBlastOut - 2 * static_cast<float>(st.health));
  f.lob_room = blast_room(f, s, c);
  f.foe_undead = false;
  if (f.range_fall && c != nullptr && f.arsenal->blast_only != nullptr) {
    const int m = s.world.entities[static_cast<size_t>(c->ent)].modelindex;
    f.foe_undead = m > 0 && static_cast<size_t>(m) < s.models.size() &&
                   f.arsenal->blast_only(s.models[static_cast<size_t>(m)]);
  }
}

float blast_margin(const Fighter& f, const Stats& st, const BotWeapon& w) {
  // Against one only a blast puts down no other gun will do meanwhile: taken up as soon as it may
  // be fired (e3m2: on top of a lift, two zombies 170 off in its doorway, he knocked at the air
  // with the axe for half a minute, twelve grenades in his pockets, until they had killed him).
  if (!f.range_fall || w.bit == st.weapon || f.foe_undead) return 0;
  return other_gun(st) ? kBlastTakeUp : 0;
}

float weapon_range(Fighter& f, const sb::Contact* c, float range, double t) {
  if (c != nullptr) {
    f.foe_range = range;
    f.foe_range_t = t;
    return range;
  }
  return t - f.foe_range_t < kRangeKept_s ? f.foe_range : range;
}

// THE GUN FOR IT: one blow heavy enough lays it down, a stream of light ones takes seconds while
// the rest of its pack throws at him (e4m3: 70 health lost nailing one zombie in a passage). The
// double barrel, else the single; -1 none loaded, or the one in hand is as good.
int one_blow_gun(const Stats& st) {
  int best = -1;
  bool wide = false;
  for (const BotWeapon& w : st.arsenal->weapons) {
    const bool two = w.curve == WeaponCurve::double_;
    if ((!two && w.curve != WeaponCurve::scatter) || (st.items & w.bit) == 0 || w.ammo < 0 ||
        st.ammo[w.ammo] < w.cost || (best >= 0 && (wide || !two)))
      continue;
    best = w.bit == st.weapon ? 0 : w.number;
    wide = two;
  }
  return best > 0 ? best : -1;
}

double undead_score(const BotWeapon& w) {
  if (w.blast) return w.curve == WeaponCurve::lob ? 4 : 5;
  if (w.curve == WeaponCurve::double_) return 3;
  return w.curve == WeaponCurve::scatter ? 2 : 1;
}

int close_gun(const Stats& st) {
  if (const int gun = one_blow_gun(st); gun > 0) return gun;
  int blade = -1;
  for (const BotWeapon& w : st.arsenal->weapons) {
    if (w.blast || (st.items & w.bit) == 0) continue;
    if (w.curve == WeaponCurve::blade)
      blade = w.number;
    else if (w.ammo >= 0 && st.ammo[w.ammo] >= w.cost)
      return w.number;
  }
  return blade;
}

void close_blow(Fighter& f, const ge::shooterbots::BotView& s, int me, double t,
                ge::shooter::MoveCmd& cmd) {
  if (f.arsenal == nullptr) return;
  const Stats st = read_stats(s, me, *f.arsenal);
  // His fight's own ask is dropped: with no one to fight it takes up a lob for a room's range,
  // and thrown here it bursts at his feet (e1m3: 40 health a grenade, zombie after zombie).
  if (cmd.impulse != 0) f.impulse_at = -1e9;
  cmd.impulse = 0;
  int gun = one_blow_gun(st);
  if (blast_in_hand(f, st, t)) {
    cmd.buttons = static_cast<uint8_t>(cmd.buttons & ~sh::kButtonAttack);
    if (gun < 0) gun = close_gun(st);
  }
  if (gun > 0 && t - f.impulse_at >= kCloseAsk_s) {
    cmd.impulse = static_cast<uint8_t>(gun);
    f.asked_weapon = gun;
    f.impulse_at = t;
  }
}

float click_wide(const BotWeapon& w, float d, double slack, float tol) {
  if (w.blast && w.curve == WeaponCurve::rocket) return tol * kClickRocket;
  if (w.shot_speed > 0 || w.stream || w.blast || w.ammo < 0 || w.refire_s < kSlowGun_s)
    return tol * kClickWide;
  const double body = ge::core::libm::atan2(std::fmin(w.width, kBody), std::fmax(d, 1.f));
  return static_cast<float>(body * (180.0 / ge::core::kPi) + slack * 0.5);
}

float foe_middle(const Fighter& f, const sb::BotView& s) {
  const int e = f.bot.target;
  if (f.arsenal->middle == nullptr || e <= s.sv.set.maxclients || e >= s.sv.num_edicts) return 0;
  const auto mi = static_cast<size_t>(s.sv.edicts[static_cast<size_t>(e)].modelindex);
  return mi > 0 && mi < s.models.size() ? f.arsenal->middle(s.models[mi]) : 0;
}

float over_sill(const Fighter& f, const sb::BotView& s, int me, float dz) {
  for (const sb::Contact& k : f.bot.senses.contacts) {
    if (k.ent != f.bot.target || !k.visible) continue;
    const sh::Vec3f o = s.world.entities[static_cast<size_t>(me)].origin;
    const sh::Vec3f gun{o.x, o.y, o.z + f.bot.senses.set.view_height - kGunUnder};
    const sh::Vec3f him = at_of(k.seen);
    // (The shot flies along his view, so as far under where he aims as the gun is under his eye.)
    for (const float up : {0.f, kOverChest, kOverHead})
      if (fighter_parts::clear_line(s, gun,
                                    {him.x, him.y, him.z + f.bot.aim_up + dz + up - kGunUnder}))
        return up;
    break;
  }
  return 0;
}

float gun_climb(Fighter& f, const BotWeapon* held, const Stats& st, double t) {
  if (!f.range_fall || held == nullptr || held->climb <= 0 || held->ammo < 0) {
    f.climb_rounds = 0;
    f.climb_ammo = 0;
    return 0;
  }
  const float now = st.ammo[held->ammo];
  if (now < f.climb_ammo) {
    f.climb_rounds = std::min(held->climb_most,
                              f.climb_rounds + static_cast<int>((f.climb_ammo - now) / held->cost));
    f.climb_at = t;
  } else if (t - f.climb_at > kClimbOver_s) {
    f.climb_rounds = 0;
  }
  f.climb_ammo = now;
  return held->climb * static_cast<float>(f.climb_rounds);
}

bool blast_in_hand(const Fighter& f, const Stats& st, double t) {
  for (const BotWeapon& w : st.arsenal->weapons)
    if (w.blast &&
        (w.bit == st.weapon || (w.number == f.asked_weapon && t - f.impulse_at < kCloseAsk_s)))
      return true;
  return false;
}

}  // namespace ge::shooterbots
