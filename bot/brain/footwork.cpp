// ge:summary A fighter's footwork: the dodge's side key in a fight, the walk onto an exit node
// ge:keywords footwork fighter_dodge fighter_landing dodge_step dodge_clear landing exit-node
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_footwork_test.cpp
#include "bot/brain/footwork.hpp"
#include "bot/brain/foe_cover.hpp"
#include "bot/brain/foe_dance.hpp"

#include "bot/brain/dodge.hpp"
#include "bot/brain/launcher_fire.hpp"
#include "bot/brain/way_through.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "core/prng.hpp"
#include "shooter/trace.hpp"

namespace sb = ge::shooterbots;

namespace ge::shooterbots {

namespace {

constexpr double kLandingNear = 12;  // the exit node walked onto until this near it, units
// THE PRESS (`press`): the forward key's draw in a fight, on at him or back off, by whether a
// loaded rocket launcher is in hand (its splash keeps people back). People's e1m2 recordings, an
// enemy faced: across the line 174 units/s, toward him +76 without the launcher and +37 with it,
// the fight's ground keys forward 55 %, back 20 % (se-people `fight.*`, `keys.fight.*`).
constexpr double kPressOn = 0.8, kPressBack = 0.1;
constexpr double kPressOnRl = 0.4, kPressBackRl = 0.3;
// (`presspair`) the odds on and back by (his own launcher, the one faced's): none-none, none-rl,
// rl-none, rl-rl (people's closing 55, 111, 24, 49 units/s)
constexpr double kPairOn[4] = {0.7, 0.95, 0.15, 0.5};
constexpr double kPairBack[4] = {0.1, 0.0, 0.35, 0.2};
constexpr float kPressNear = 96;  // nearer than this, never on at him (the bodies would meet)
// (`fightway`) He is chasing when coming on faster than this, units/s.
constexpr float kStandChasing = 100;
// (`goalfeet`) The route's side key this share of its forward or more: the route runs across the
// line to him (past about 35 degrees off it), and the side key is the route's.
constexpr float kGoalAcross = 0.7f;
// (`ledge_guard`) A heading is looked down this far ahead, and this much of the run more (the
// box goes on that far before the keys turn it), units and s; a floor more than kLedgeDrop below
// the box there is a ledge.
constexpr float kLedgeLook = 40;
constexpr float kLedgeRun_s = 0.2f;
constexpr float kLedgeDrop = 40;
constexpr float kLedgeSide = 64;  // a ledge this near on a side of him stops the side steps, units
constexpr float kBlastStop = 80;  // the room he stops a run at a foe in, past his blast's, units
constexpr float kRampClimb = 40;  // a run that rises faster than this is up a ramp, units/s
constexpr float kRampStep = 18;   // a stair's step, units
constexpr float kLedgeSlow = 60;  // a run slower than this carries him off no ledge, units/s

}  // namespace

bool ledge_ahead(const sh::Server& sv, sh::Vec3f origin, float heading, float look, int me,
                 float rise, float run) {
  const double h = static_cast<double>(heading) * (ge::core::kPi / 180.0);
  const sh::Vec3f from{origin.x, origin.y, origin.z + rise};
  const sh::Vec3f to{from.x + static_cast<float>(ge::core::libm::cos(h)) * look,
                     from.y + static_cast<float>(ge::core::libm::sin(h)) * look, from.z};
  const sh::HullTrace go =
      sh::trace_move(sv, from, sh::kPlayerMins, sh::kPlayerMaxs, to, sh::kTraceNoMonsters, me);
  if (go.startsolid) return false;
  const sh::Vec3f end = go.endpos;
  const sh::HullTrace down =
      sh::trace_move(sv, end, sh::kPlayerMins, sh::kPlayerMaxs,
                     {end.x, end.y, end.z - rise - kLedgeDrop}, sh::kTraceNoMonsters, me);
  if (down.fraction >= 1) return true;
  const float drop = origin.z - down.endpos.z;
  if (drop <= kRampStep) return false;
  const float fly = kLedgeLook + run * std::sqrt(2 * drop / sv.set.move.gravity);
  return ledge_ahead(sv, down.endpos, heading, fly, me, 0, 0);
}

bool ledge_beside(const sh::Server& sv, sh::Vec3f origin, int me) {
  bool any = false;
  for (int k = 0; k < 4 && !any; k++)
    any = ledge_ahead(sv, origin, static_cast<float>(90 * k), kLedgeSide, me, 0, 0);
  return any;
}

namespace {

// How far a run `v` rises over `look` units of a ramp, with a stair's step to spare; 0 on the flat.
float ramp_rise(sh::Vec3f v, float run, float look) {
  if (v.z < kRampClimb || run < kLedgeSlow) return 0;
  return v.z / run * look + kRampStep;
}

// A fight's side steps while a lift or a door is waited for: this far about the place he waits at,
// and looked this far ahead, units.
constexpr float kWaitRoam = 72, kWaitStep = 24;

// (`range_fall`) A fight stood in this long with not a shot that told is one to leave, seconds of
// a foe in sight; one out of sight this long is a new fight.
constexpr double kNowhere_s = 10, kNowhereGone_s = 10;

// Whether the fight with monster `ent`, in sight, gets nowhere: none of his foes hurt or dead for
// kNowhere_s of having one in sight (e2m7: zombies on the floor below, seen through the hole he was
// to drop down, held him at its rim for ten minutes with grenades that never got a line). One that
// only a blast puts down heals as it rises: only its death tells.
bool fight_nowhere(Fighter& f, const sh::Server& sv, int32_t ent, double t) {
  const sh::Edict& foe = sv.edicts[static_cast<size_t>(ent)];
  bool told = t - f.nowhere_seen > kNowhereGone_s;
  if (f.nowhere_foe >= 0 && f.nowhere_foe < sv.num_edicts) {
    const sh::Edict& last = sv.edicts[static_cast<size_t>(f.nowhere_foe)];
    told |= last.free || last.health <= 0 ||
            (f.nowhere_foe == ent && !f.foe_undead && foe.health < f.nowhere_health);
  }
  const double step = t - f.nowhere_seen;
  f.nowhere_s = told ? 0 : f.nowhere_s + (step < 0.1 ? step : 0);
  f.nowhere_seen = t;
  f.nowhere_foe = ent;
  f.nowhere_health = foe.health;
  return f.nowhere_s > kNowhere_s;
}

// Waist deep or under, one only a blast puts down is backed off from until he may fire at it: it
// wades no faster than he swims (e1m3's flooded passage: eighteen grenades in his pockets and the
// axe in his hands, they had him in half a minute).
void wet_keep_off(Fighter& f, const ge::shooterbots::BotView& s, int me, sh::MoveCmd& cmd) {
  constexpr float kStroke = 48;  // units
  if (!f.range_fall || !f.foe_undead || f.arsenal == nullptr ||
      f.bot.target <= s.sv.set.maxclients ||
      s.world.entities[static_cast<size_t>(me)].waterlevel < 2 ||
      f.bot.aim_dist >= f.blast_near + kBlastStop || !sb::can_blast(read_stats(s, me, *f.arsenal)))
    return;
  const sh::Vec3f at = s.world.entities[static_cast<size_t>(me)].origin;
  for (const float w : {180.f, 135.f, -135.f, 90.f, -90.f}) {  // degrees to his right of the view
    const double h = static_cast<double>(f.bot.yaw - w) * (ge::core::kPi / 180.0);
    const sh::Vec3f to{at.x + static_cast<float>(ge::core::libm::cos(h)) * kStroke,
                       at.y + static_cast<float>(ge::core::libm::sin(h)) * kStroke, at.z};
    if (sh::trace_move(s.sv, at, sh::kPlayerMins, sh::kPlayerMaxs, to, sh::kTraceNormal, me)
            .fraction < 1)
      continue;
    cmd.forward = sh::quantize_axis(std::fabs(w) > 90 ? -400.0f : 0.0f);
    cmd.side = sh::quantize_axis(w == 180 ? 0.0f : w > 0 ? 400.0f : -400.0f);
    f.backing = true;
    f.press_note = "wet-off";
    return;
  }
}

}  // namespace

void fighter_dodge(Fighter& f, const ge::shooterbots::BotView& s, int me, double t,
                   ge::ai::Why* why, sh::MoveCmd& cmd) {
  // In a fight, the side key across the line to him (the view is on him, so the side is across):
  // the dodge (shooterbots/dodge.hpp), not on a jump the route proved, a lift, a door, or in water.
  // With `press`, whenever the one aimed at is in sight (a chase that sees him, a roam that has
  // not turned to the fight yet): people's feet are measured with an enemy faced, whatever the
  // mind calls it.
  const bool pressing = f.features[sb::Feature::press];
  f.press_note = "-";
  if (f.bot.aiming) {
    const sb::PilotMode pm = f.bot.pilot.pilot.mode;
    bool seen = false;
    for (const sb::Contact& k : f.bot.senses.contacts)
      if (k.ent == f.bot.target && k.visible) seen = true;
    f.press_note =
        f.unlocking || f.lost_to >= 0 || f.escort.leader >= 0       ? "errand"
        : s.world.entities[static_cast<size_t>(me)].waterlevel >= 2 ? "wet"
        : !seen && !pressing                                        ? "unseen"
        : !(pm == sb::PilotMode::walk || pm == sb::PilotMode::strafe || pm == sb::PilotMode::hop ||
            pm == sb::PilotMode::idle || pm == sb::PilotMode::arrived)
            ? "feet"
        : f.mode == FightMode::retreat ? "retreat"
                                       : "route";
  }
  if (f.bot.aiming && !f.unlocking && f.lost_to < 0 && f.escort.leader < 0 &&
      (pressing || f.mode == FightMode::fight || f.mode == FightMode::retreat) &&
      s.world.entities[static_cast<size_t>(me)].waterlevel < 2) {
    const sb::PilotMode pm = f.bot.pilot.pilot.mode;
    // (`aimstrafe`) In a hop's air the side key is the aim's turn's (shooter/bot.cpp): the dodge
    // never presses the other one, a strafe against the turn.
    const bool hop_air = f.features[sb::Feature::aimstrafe] && pm == sb::PilotMode::hop &&
                         (s.world.entities[static_cast<size_t>(me)].flags & sh::kFlagOnGround) == 0;
    const bool free_feet = !hop_air && (pm == sb::PilotMode::walk || pm == sb::PilotMode::strafe ||
                                        pm == sb::PilotMode::hop || pm == sb::PilotMode::idle ||
                                        pm == sb::PilotMode::arrived);
    bool in_sight = false;
    for (const sb::Contact& k : f.bot.senses.contacts)
      if (k.ent == f.bot.target && k.visible) in_sight = true;
    // With `press` the feet go on while the aim holds where he was (a peek, a corner): people's
    // do not stop for an enemy out of sight a moment.
    // WAITING FOR A LIFT OR A DOOR under fire he side-steps too, near where he waits (bunk1: stood
    // still at a lift's top, a guard's machine gun emptied into him from two steps off).
    const sb::Pilot& wp = f.bot.pilot.pilot;
    const bool waiting = f.range_fall && pm == sb::PilotMode::wait && in_sight &&
                         f.bot.target > s.sv.set.maxclients && wp.g != nullptr &&
                         wp.k < wp.route.size() && wp.route[wp.k] >= 0 &&
                         (s.world.entities[static_cast<size_t>(me)].flags & sh::kFlagOnGround) != 0;
    if ((free_feet && (in_sight || pressing)) || waiting) {
      // (`goalfeet`) The route's keys under the aimed view, before the dodge has them.
      const int16_t route_f = cmd.forward, route_s = cmd.side;
      const bool routing =
          pm == sb::PilotMode::walk || pm == sb::PilotMode::strafe || pm == sb::PilotMode::hop;
      const sh::Vec3f me_at = s.world.entities[static_cast<size_t>(me)].origin;
      const float yaw = f.bot.yaw;
      const int was = f.dodge.dir;
      const auto side_free = [&](int side) {
        if (!sb::dodge_clear(s.sv, me_at, yaw, side, me)) return false;
        if (!waiting) return true;
        const double a = yaw * (ge::core::kPi / 180.0);
        const float step = kWaitStep * static_cast<float>(side);
        const sh::Vec3f post = wp.g->nodes[static_cast<size_t>(wp.route[wp.k])].origin;
        const float dx = me_at.x + step * static_cast<float>(ge::core::libm::sin(a)) - post.x;
        const float dy = me_at.y - step * static_cast<float>(ge::core::libm::cos(a)) - post.y;
        return dx * dx + dy * dy < kWaitRoam * kWaitRoam;
      };
      const int dir = sb::dodge_step(f.dodge, f.dodge_k, t, side_free(-1), side_free(1));
      if (dir != was && was != 0 && dir != 0) f.stats.dodge_turns++;
      if (dir != 0) {
        cmd.side = sh::quantize_axis(static_cast<float>(dir) * 320 * f.dodge_k.press);
        f.stats.dodging++;
      }
      // The press: the forward key drawn for a stretch with the side (`press`), in a fight only.
      int32_t press = 0;
      if (pressing && f.mode != FightMode::retreat && !f.item_first && !waiting) {
        if (t >= f.press_until) {
          const Stats st = read_stats(s, me, *f.arsenal);
          const bool rl = st.weapon != 0 && st.weapon == f.arsenal->launcher &&
                          ammo_of(st, f.arsenal->launcher_ammo) > 0;
          const double u = ge::core::next(f.press_rng);
          double on = rl ? kPressOnRl : kPressOn, back = rl ? kPressBackRl : kPressBack;
          // (`presspair`) By both launchers, his believed: people close in hardest on a launcher
          // without one (111 units/s), keep their range with one against none (24).
          if (f.features[sb::Feature::presspair]) {
            const bool his = foe_has_key(f, f.bot.target, t);
            const int k = (rl ? 2 : 0) + (his ? 1 : 0);
            on = kPairOn[k];
            back = kPairBack[k];
          }
          f.press = u < on ? 1 : u < on + back ? -1 : 0;
          f.press_until = t + f.dodge_k.hold_s * ge::core::range(f.press_rng, 0.5, 1.5);
        }
        press = f.press;
        f.stats.press_weighed++;
        if (press > 0 && f.bot.aim_dist < kPressNear) {
          press = 0;
          f.stats.press_near++;
          f.press_note = "near";
        }
        // Forward is the right of a view a quarter turn left of it: the dodge's own check.
        if (press != 0 && !sb::dodge_clear(s.sv, me_at, yaw + 90, press, me)) {
          press = 0;
          f.stats.press_blocked++;
          f.press_note = "blocked";
        }
        if (press != 0) cmd.forward = sh::quantize_axis(static_cast<float>(press) * 320);
        if (press != 0) f.press_note = press > 0 ? "on" : "back";
        f.stats.press_on += press > 0;
        f.stats.press_back += press < 0;
      }
      // (`fightway`, M18r.md 0w) A person walks backwards only when chased, firing at the
      // chaser: in a fight with him in sight and not coming on, the route's back key is let go
      // and he stands and dodges (the side key alone) until the fight is over.
      if (f.features[sb::Feature::fightway] && f.mode == FightMode::fight && in_sight &&
          !f.item_first && press >= 0 && cmd.forward < 0) {
        float coming = 0;
        for (const sb::Contact& k : f.bot.senses.contacts) {
          if (k.ent != f.bot.target) continue;
          const float dx = me_at.x - static_cast<float>(k.seen.x);
          const float dy = me_at.y - static_cast<float>(k.seen.y);
          const float d = std::sqrt(dx * dx + dy * dy);
          if (d > 1) coming = (k.course.x * dx + k.course.y * dy) / d;
        }
        if (coming < kStandChasing) {
          cmd.forward = 0;
          f.stats.stood++;
          f.press_note = "stand";
        }
      }
      // (`goalfeet`, M18r.md 6f) THE FIGHT ON THE WAY: the aim on him, the feet still tend along
      // the route to the goal. Across the line to him the side key is the route's and the jinks are
      // the press's (toward and away); along it toward him the forward key is the route's and the
      // jinks the dodge's side; a goal behind the line keeps the fight's feet (no back key unless
      // chased), counted. (Out of sight the bot does not aim, and the route has the feet already.)
      int goal_feet = 0;  // 0 the fight's feet, 1 across, 2 ahead, 3 behind
      if (f.features[sb::Feature::goalfeet] && f.mode != FightMode::retreat && routing &&
          (route_f != 0 || route_s != 0)) {
        const float af = std::fabs(static_cast<float>(route_f));
        const float as = std::fabs(static_cast<float>(route_s));
        if (as >= af * kGoalAcross) {
          goal_feet = 1;
          cmd.side = route_s;
          if (press == 0)
            cmd.forward = f.features[sb::Feature::fightway] && route_f < 0 ? int16_t{0} : route_f;
          f.stats.goal_across++;
          f.press_note = "goal-across";
        } else if (route_f > 0) {
          goal_feet = 2;
          cmd.forward = route_f;
          f.stats.goal_ahead++;
          f.press_note = "goal-ahead";
        } else {
          goal_feet = 3;
          f.stats.goal_behind++;
        }
      }
      // ON THE WAY TO HIS FIRST GUN he runs, firing as he goes: the route has the feet.
      if (f.arming && routing && f.mode != FightMode::retreat) {
        cmd.forward = route_f;
        cmd.side = route_s;
        f.press_note = "arming";
      }
      // RUNNING FOR A BOX (heal_run.hpp), weak: the same.
      const bool healing = f.heal_item >= 0 && f.mode == FightMode::retreat && routing;
      if (healing) {
        cmd.forward = route_f;
        cmd.side = route_s;
        f.press_note = "heal-run";
      }
      // THE MONSTER'S REACH (BotArsenal::keep_off): one that bites or leaps (a dog, a fiend, a
      // knight's sword) is fought backing off while it is nearer than its reach, as a person
      // keeps a dog off with the shotgun, whatever the route or the press says.
      bool off_head = false;  // stepping down off a monster's head: that ledge is no ledge
      const bool axing = f.axes_down >= 0 && f.axes_down == f.bot.target && !f.foe_undead;
      if (axing && in_sight && !healing) {
        cmd.forward = 400;
        cmd.side = 0;
        f.press_note = "axe";
      }
      if (!axing && !healing && in_sight && f.arsenal->keep_off != nullptr &&
          f.bot.target > s.sv.set.maxclients && f.bot.target < s.sv.num_edicts) {
        const sh::Edict& foe = s.sv.edicts[static_cast<size_t>(f.bot.target)];
        float keep = foe.modelindex > 0 && static_cast<size_t>(foe.modelindex) < s.models.size()
                         ? f.arsenal->keep_off(s.models[static_cast<size_t>(foe.modelindex)])
                         : 0;
        // And no nearer than his own blast lets him fire: he ran on at ogres behind his grenades.
        const Stats st = read_stats(s, me, *f.arsenal);
        const bool blast =
            sb::blast_in_hand(f, st, s.sv.time) || (f.foe_undead && sb::can_blast(st));
        if (blast) keep = std::fmax(keep, f.blast_near + kBlastStop);
        if (sb::foe_dance(f, s, me, yaw, blast, cmd)) keep = 0;
        off_head = sb::off_its_head(f, s, me, yaw, cmd);
        if (off_head) {
          f.press_note = "off-its-head";
          keep = 0;
        }
        if (keep > 0 && f.bot.aim_dist < keep &&
            back_off_keys(s.sv, me_at, yaw, cmd.side < 0 ? -1 : 1, me, cmd)) {
          f.stats.kept_off++;
          f.backing = true;
          f.press_note = "keep-off";
        }
      }
      // ONE HE CANNOT PUT DOWN (BotArsenal::blast_only without a blast in hand: a zombie he only
      // knocks down to rise again; or any with nothing left but the axe): no fight to stand in, the
      // feet keep the route. Standing to it held him in e1m3's corridors for minutes, and round
      // e2m2's shambler, his guns empty, until it had killed him.
      if (in_sight && routing && f.bot.target > s.sv.set.maxclients &&
          f.bot.target < s.sv.num_edicts) {
        const sh::Edict& foe = s.sv.edicts[static_cast<size_t>(f.bot.target)];
        const Stats st = read_stats(s, me, *f.arsenal);
        const bool only_knocked =
            f.arsenal->blast_only != nullptr && foe.modelindex > 0 &&
            static_cast<size_t>(foe.modelindex) < s.models.size() &&
            f.arsenal->blast_only(s.models[static_cast<size_t>(foe.modelindex)]) &&
            !sb::can_blast(st);
        if (only_knocked || (f.range_fall && !axing && sb::way_dry(f, st))) {
          cmd.forward = route_f;
          cmd.side = route_s;
          f.press_note = "past";
        }
      }
      // A FIGHT THAT GETS NOWHERE is walked out of, the shots still his when they come.
      if (f.range_fall && in_sight && f.bot.target > s.sv.set.maxclients &&
          f.bot.target < s.sv.num_edicts && fight_nowhere(f, s.sv, f.bot.target, t) && routing) {
        cmd.forward = route_f;
        cmd.side = route_s;
        f.press_note = "nowhere";
      }
      // (`ledge_guard`) The fight's keys with the route's under them, and the run he has: one that
      // takes him off a ledge gives way to the route's own (e2m5's walkway over its pool, left by
      // a dodge to the right at a run and fallen into a pit with no way out).
      // On a walkway, a ledge close on a side of him, nobody side-steps at all: the route's keys,
      // or none (mine4's plank over the train's shaft, danced off seven seconds into the map).
      const bool steps =
          f.ledge_guard && !off_head && (cmd.forward != route_f || cmd.side != route_s);
      if (steps && ledge_beside(s.sv, me_at, me)) {
        cmd.forward = route_f;
        cmd.side = route_s;
        f.stats.ledge_kept++;
        f.press_note = "ledge-side";
      } else if (steps && (cmd.forward != 0 || cmd.side != 0)) {
        const sh::Vec3f v = s.world.entities[static_cast<size_t>(me)].velocity;
        const float run = std::sqrt(v.x * v.x + v.y * v.y);
        const double keys =
            ge::core::libm::atan2(static_cast<double>(cmd.side), static_cast<double>(cmd.forward));
        const float heading = yaw - static_cast<float>(keys * (180.0 / ge::core::kPi));
        const float look = kLedgeLook + run * kLedgeRun_s;
        if (ledge_ahead(s.sv, me_at, heading, look, me, ramp_rise(v, run, look), run)) {
          cmd.forward = route_f;
          cmd.side = route_s;
          f.stats.ledge_kept++;
          f.press_note = "ledge";
        }
      }
      // And the run he has toward a ledge the route does not drop off (the route's keys under a
      // view held on a monster are eight ways at best: at a wall they slid him along it and off
      // the walkway's end): the keys straight at the route's next node instead.
      const sb::Pilot& pl = f.bot.pilot.pilot;
      if (f.ledge_guard && !off_head && routing && pl.g != nullptr && pl.k + 1 < pl.route.size()) {
        const sh::Vec3f v = s.world.entities[static_cast<size_t>(me)].velocity;
        const float run = std::sqrt(v.x * v.x + v.y * v.y);
        const sh::Vec3f next = pl.g->nodes[static_cast<size_t>(pl.route[pl.k + 1])].origin;
        if (run > kLedgeSlow && next.z > me_at.z - kLedgeDrop) {
          const double vh =
              ge::core::libm::atan2(static_cast<double>(v.y), static_cast<double>(v.x));
          const float vdeg = static_cast<float>(vh * (180.0 / ge::core::kPi));
          const float look = kLedgeLook + run * kLedgeRun_s;
          if (ledge_ahead(s.sv, me_at, vdeg, look, me, ramp_rise(v, run, look), run)) {
            const double to = ge::core::libm::atan2(static_cast<double>(next.y - me_at.y),
                                                    static_cast<double>(next.x - me_at.x));
            const double rel = to - static_cast<double>(yaw) * (ge::core::kPi / 180.0);
            cmd.forward = sh::quantize_axis(static_cast<float>(ge::core::libm::cos(rel)) * 400);
            cmd.side = sh::quantize_axis(static_cast<float>(-ge::core::libm::sin(rel)) * 400);
            f.stats.ledge_kept++;
            f.press_note = "ledge-run";
          }
        }
      }
      if (why) {
        why->decide("dodge");
        why->fact("goal_feet", goal_feet);
        why->fact("dir", dir);
        why->fact("press", press);
        why->choose(dir < 0 ? "left" : dir > 0 ? "right" : "straight", "across his line");
      }
    }
  }
  if (f.bot.aiming) wet_keep_off(f, s, me, cmd);
  // Behind a corner from a bolt that cannot be stepped out of, in its sight or out of it.
  const sb::PilotMode mode = f.bot.pilot.pilot.mode;
  if (f.range_fall && (f.axes_down < 0 || f.axes_down != f.bot.target) &&
      s.world.entities[static_cast<size_t>(me)].waterlevel < 2 &&
      (mode == sb::PilotMode::walk || mode == sb::PilotMode::strafe ||
       mode == sb::PilotMode::idle || mode == sb::PilotMode::arrived))
    sb::foe_cover(f, s, me, cmd.angles.y, cmd);
}

bool back_off_keys(const sh::Server& sv, sh::Vec3f at, float yaw, int side, int me,
                   sh::MoveCmd& cmd) {
  // The turn off the way back, degrees to his right (`dodge_clear`'s right of a yaw is yaw - 90).
  const float turn = static_cast<float>(side);
  const float ways[] = {0, 45 * turn, -45 * turn, 90 * turn, -90 * turn};
  for (const float w : ways) {
    if (!sb::dodge_clear(sv, at, yaw - 90 + w, 1, me)) continue;
    cmd.forward = sh::quantize_axis(std::fabs(w) < 90 ? -320.0f : 0.0f);
    if (w != 0)
      cmd.side = sh::quantize_axis(w > 0 ? 320.0f : -320.0f);  // straight back he still dodges
    return true;
  }
  return false;
}

bool fighter_landing(Fighter& f, const ge::shooterbots::BotView& s, int me, double t,
                     sh::MoveCmd& cmd) {
  if (f.landing < 0 || t >= f.landing_until ||
      s.world.entities[static_cast<size_t>(me)].waterlevel != 0)
    return false;
  // Just climbed out: straight onto the exit node, the edge of the water behind it, before the
  // route from the nearest node (which may stand in the water) takes over.
  // Done as soon as the route's own leg starts dry, on the ground: he is up already, and the
  // exit node may lie behind him down the bank (base1's river: walked back onto it, he slid off
  // the slope into the water again).
  const sb::NavGraph& g = *f.bot.pilot.pilot.g;
  const sb::Pilot& p = f.bot.pilot.pilot;
  const bool route_dry = p.k < p.route.size() && p.route[p.k] >= 0 &&
                         !g.nodes[static_cast<size_t>(p.route[p.k])].wet &&
                         (s.world.entities[static_cast<size_t>(me)].flags & sh::kFlagOnGround) != 0;
  const sh::Vec3f to = g.nodes[static_cast<size_t>(f.landing)].origin;
  const sh::Vec3f me_at = s.world.entities[static_cast<size_t>(me)].origin;
  const double dx = to.x - me_at.x, dy = to.y - me_at.y;
  if (route_dry || dx * dx + dy * dy < kLandingNear * kLandingNear) {
    f.landing = -1;
  } else {
    const double rel = ge::core::libm::atan2(dy, dx) - cmd.angles.y * (ge::core::kPi / 180.0);
    cmd.forward = sh::quantize_axis(static_cast<float>(ge::core::libm::cos(rel) * 320));
    cmd.side = sh::quantize_axis(static_cast<float>(-ge::core::libm::sin(rel) * 320));
    cmd.buttons = static_cast<uint8_t>(cmd.buttons & ~sh::kButtonJump);
    f.stats.landings++;
  }
  return true;
}

void fighter_keys(Fighter& f, sh::MoveCmd& cmd) {
  const int8_t sign = static_cast<int8_t>((cmd.side > 0) - (cmd.side < 0));
  const sb::PilotMode mode = f.bot.pilot.pilot.mode;
  const bool proven = mode == sb::PilotMode::run_up || mode == sb::PilotMode::jump ||
                      mode == sb::PilotMode::air || mode == sb::PilotMode::grenade;
  const bool turned = !proven && sign != 0 && f.side_was == -sign;
  if (turned) {
    // Turned round this command: the old key let go, the other pressed 1 to 3 commands later,
    // unless this change is a clean one.
    const bool clean = static_cast<float>(ge::core::next(f.keys_rng)) < f.clean_keys;
    f.side_gap =
        clean ? 0 : static_cast<int8_t>(1 + static_cast<int>(ge::core::next(f.keys_rng) * 3));
  } else if (proven || sign != f.side_was) {
    f.side_gap = 0;  // a proven jump's keys, or one let go or pressed from none: no change
  }
  f.side_was = sign;
  if (f.side_gap > 0) {
    f.side_gap--;
    cmd.side = 0;
  }
}

int32_t rise_to(const Fighter& f, const ge::shooterbots::BotView& s, int me, sh::Vec3f at) {
  constexpr float kRise = 240, kAcross = 256;  // as far up as the lost look for a node, units
  const NavGraph& g = *f.bot.pilot.pilot.g;
  const auto clear = [&](sh::Vec3f a, sh::Vec3f b) {
    return sh::trace_move(s.sv, a, {-16, -16, -24}, {16, 16, 32}, b, sh::kTraceNoMonsters, me)
               .fraction >= 1;
  };
  int32_t best = -1;
  float best_d = kRise * kRise + kAcross * kAcross;
  for (size_t n = 0; n < g.nodes.size(); n++) {
    const sh::Vec3f to = g.nodes[n].origin, d = to - at;
    const float dd = d.x * d.x + d.y * d.y + d.z * d.z;
    if (d.z < 0 || d.z > kRise || dd >= best_d || f.reach.reached(static_cast<int32_t>(n)))
      continue;
    const sh::Vec3f over{at.x, at.y, to.z};
    if (!clear(at, over) || !clear(over, to)) continue;
    best = static_cast<int32_t>(n);
    best_d = dd;
  }
  return best;
}

}  // namespace ge::shooterbots
