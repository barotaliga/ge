// The way through a campaign map (way_through.hpp): the plan twice a second, over the steps
// `way_init` read (way_init.cpp).
//
// ge:summary The way through a map: the plan of its next step, twice a second
// ge:keywords way_plan exit button key trigger explore barred door reach
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_companion_test.cpp
#include "bot/brain/way_through.hpp"

#include "bot/brain/beams.hpp"
#include "bot/brain/fighter_parts.hpp"
#include "bot/brain/jam.hpp"
#include "bot/brain/pilot_movers.hpp"
#include "bot/brain/pilot_parts.hpp"
#include "bot/brain/pilot_rim.hpp"
#include "bot/brain/way_bosses.hpp"
#include "bot/brain/way_charge.hpp"
#include "bot/brain/way_chart.hpp"
#include "bot/brain/way_exits.hpp"
#include "bot/brain/way_fallback.hpp"
#include "bot/brain/way_gates.hpp"
#include "bot/brain/way_keys.hpp"
#include "bot/brain/way_parts.hpp"
#include "bot/brain/way_refuge.hpp"
#include "bot/brain/way_shots.hpp"
#include "bot/brain/way_tend.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <utility>

#include "bot/brain/buttons.hpp"
#include "bot/brain/entities.hpp"
#include "brush/map.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/map_spec.hpp"
#include "shooter/trace.hpp"
#include "shooter/usercmd.hpp"

namespace sb = ge::shooterbots;

namespace ge::shooterbots {

namespace {

constexpr float kInTimeAt = 48;      // at a place in time for the button's door this near, units
constexpr float kButtonClose = 320;  // at a button's spot this near, he presses it, units
constexpr double kPressFor_s = 4;    // and gives the press this long
constexpr float kHallDeep = 384;     // a secret this far below him is a hall's climb back, units
constexpr float kWayShotFrom = 600;  // (`complete`) a secret wall is shot from this near, units
constexpr double kOtherFloor_s =
    1000;  // a lift's button on another floor, only for want of one here
constexpr double kWayWaitGap_s = 1.5;  // two waits for one lift this close are the same wait
constexpr double kWayStands_s = 1.5;  // a lift stood on this long without starting wants its button
constexpr double kWayAir_s = 3;       // a plan is held this long in the air
constexpr double kWayRide_s = 12;     // the longest ride a plan holds through, s
constexpr float kWayAfloat = 768;     // how far the plan looks for a node to start from in the air

}  // namespace

using namespace way_parts;

const char* way_kind_name(WayKind k) {
  switch (k) {
    case WayKind::exit:
      return "exit";
    case WayKind::button:
      return "button";
    case WayKind::key:
      return "key";
    case WayKind::trigger:
      return "trigger";
    case WayKind::explore:
      return "explore";
    case WayKind::monster:
      return "monster";
    case WayKind::secret:
      return "secret";
    case WayKind::tend:
      return "tend";
    case WayKind::arm:
      return "arm";
  }
  return "?";
}

void way_complete_init(Fighter& f, const MapNav& nav, const ge::shooterbots::BotView& s,
                       const ge::shooter::MapSpec& spec) {
  std::vector<sb::EntityBlock> blocks;
  std::string error;
  if (!sb::parse_entity_text(spec.entities.c_str(), blocks, error)) return;
  name_linked_doors(s, spec, blocks);
  const sb::NavGraph& g = nav.graph;
  way_face_shot_buttons(f, nav, s);
  way_shot_teleports(f, nav, s, spec, blocks);
  for (const sb::EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    const char* model = sb::block_value(b, "model");
    const char* name = sb::block_value(b, "targetname");
    const char* health = sb::block_value(b, "health");
    const char* sf = sb::block_value(b, "spawnflags");
    if (!cn || !model || model[0] != '*') continue;
    // Quake's secret wall opens to a shot unless it has a name (then its button or trigger opens
    // it) and is not marked to answer a shot anyway (spawnflag 16); a plain door does when it has
    // health and no name.
    const int flags = sf ? std::atoi(sf) : 0;
    const bool secret = std::strcmp(cn, "func_door_secret") == 0 && (!name || (flags & 16) != 0);
    const bool shot_door =
        std::strcmp(cn, "func_door") == 0 && !name && health && std::atof(health) > 0;
    if (!secret && !shot_door) continue;
    const int e = edict_of(s, model);
    if (e < 0) continue;
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    ButtonSpot bs;
    bs.ent = e;
    bs.at = (d.absmin + d.absmax) * 0.5f;
    bs.shoot = true;
    bs.doors = {e};
    if (shot_door) bs.open_s = door_open_s(b, s.world.entities[static_cast<size_t>(e)]);
    // Shot from the nearest node within kWayShotFrom whose eye line meets the wall itself.
    float best_d = kWayShotFrom;
    for (size_t n = 0; n < g.nodes.size(); n++) {
      const sh::Vec3f o = g.nodes[n].origin;
      const float dd = dist(o, bs.at);
      if (dd >= best_d) continue;
      const sh::HullTrace tr = sh::trace_move(s.sv, {o.x, o.y, o.z + 22 - kShotUnder}, {}, {},
                                              bs.at, sh::kTraceNoMonsters, -1);
      if (!way_shot_sees(tr, e)) continue;  // not from inside a shut door
      bs.node = static_cast<int32_t>(n);
      best_d = dd;
    }
    if (bs.node < 0) continue;  // seen from nowhere he stands
    f.button_spots.push_back(bs);
  }
  way_shot_spans(f, nav, s, blocks);
  way_shot_in_time(f, nav, s);  // the doors shot themselves too
  way_shot_triggers(f, nav, s, spec, blocks);
  way_shot_currents(f, nav, s, spec, blocks);
}

constexpr size_t kShutNamed = 12;  // this few doors shut are named in the plan's log

void way_plan(WayThrough& w, Fighter& f, const MapNav& nav, const ge::shooterbots::BotView& s,
              int me, double t) {
  const sb::NavGraph& g = nav.graph;
  const sh::Vec3f self = s.sv.edicts[static_cast<size_t>(me)].origin;
  find_jam(w, f, s, me, t);
  way_tend_fall(w, s.sv.edicts[static_cast<size_t>(me)].velocity.z, t);
  // At a button of the plan: pressed (or shot) by the fighter's own hands, while a gun he goes
  // for has the plan's say too (hangar1's secret wall, beside him, held his way to the gun past it
  // shut for six minutes: the hands only ever pressed a button the plan was going to).
  if (w.step >= 0 && w.steps[static_cast<size_t>(w.step)].kind == WayKind::button &&
      (w.kind == WayKind::button || w.kind == WayKind::arm)) {
    const WayStep& st = w.steps[static_cast<size_t>(w.step)];
    const ButtonSpot& bs = f.button_spots[static_cast<size_t>(st.button)];
    // One shot in time for its door only once he stands there: shot on the way past below, e4m2's
    // was shut again each time he came up to it.
    const auto near = [&](int32_t n, float reach) {
      return n >= 0 && dist(g.nodes[static_cast<size_t>(n)].origin, self) < reach;
    };
    const bool there =
        bs.in_time && !bs.within
            ? near(bs.node, kInTimeAt) || std::any_of(bs.press_nodes.begin(), bs.press_nodes.end(),
                                                      [&](int32_t n) { return near(n, kInTimeAt); })
            : near(bs.node, kButtonClose);
    if (there && (f.poke != st.button || t >= f.poke_until)) {
      f.poke = st.button;
      f.poke_until = t + kPressFor_s;
    }
  }
  // Met on the move, between two looks at the plan: fallen through at a thousand units a second,
  // e3m5's over its pit was gone back up for, time after time, to the end. (One not live yet does
  // nothing for whoever is in it.)
  for (WayStep& st : w.steps)
    if (!st.done && st.gate.empty() && (st.kind == WayKind::trigger || st.kind == WayKind::secret))
      // (The games' boxes meet a unit wide: pressed into the corner beside strike's receptacle he
      // set it off a thirtieth of a unit short of its brush, and came back to it for ten minutes.)
      if (const sh::Vec3f unit{1, 1, 1}; touches(self, st.lo - unit, st.hi + unit)) {
        st.passed = true;
        // A lock takes its key once. Its doors may be a good while in coming (strike's bomber, half
        // a minute after the marker is set: he went back to set it again, under the bomb).
        st.spent = st.spent || (st.keyed && way_key_in_hand(w, st.lock));
      }
  if (way_fall_back(w, f, nav, s, me, t)) return;
  if (way_rift_turned(w, s)) w.plan_at = -1;
  if (w.plan_at >= 0 && t - w.plan_at < kWayPlan_s) return;
  // Riding a mover the plan holds (on its way up, the nearest node is the plat's own, whose links
  // reach nothing: e1m3's plat, planned away from at every half second, walked him off mid-ride
  // for minutes), at most kWayRide_s. So does one climbing a ladder: no node is near halfway up
  // it either, and he let go of fact1's long one each time a new plan came, falling 400 units.
  const sh::Edict& me_e = s.sv.edicts[static_cast<size_t>(me)];
  const sb::Pilot& mine = f.bot.pilot.pilot;
  // (Quake II's view does not say what he stands on: asked of the world then.)
  const int on = mine.mode != sb::PilotMode::ride || (me_e.flags & sh::kFlagOnGround) == 0 ? -1
                 : me_e.groundentity > 0 ? me_e.groundentity
                                         : way_ground_mover(s, me);
  const bool carried = on > 0;
  const bool riding = (carried || mine.climbing) && f.objective >= 0;
  // On a lift that stands under him he plans again soon: it may want its button (below).
  const Vec3f borne = carried ? s.sv.edicts[static_cast<size_t>(on)].velocity : Vec3f{};
  const bool stands = carried && dot(borne, borne) == 0;
  // Counted anew when it stops, starts or turns: a train stands for a moment at each of its
  // corners, and long after he got on that was a lift that stood (e3m4's, just where he was to step
  // off).
  const int leg = !riding ? -1 : stands ? 0 : borne.x != 0 || borne.y != 0 ? 1 : 2;
  if (leg != w.ride_leg) w.ride_since = t;
  w.ride_leg = leg;
  if (riding && !way_ride_replans(borne, carried, t - w.ride_since)) return;
  // Nor in the air: thrown off a fast plat at e1m8's low pull he planned from over its shaft, back
  // down it, and landed on its top with that plan, to and fro for minutes.
  if (f.objective >= 0 && (me_e.flags & sh::kFlagOnGround) == 0 &&
      s.world.entities[static_cast<size_t>(me)].waterlevel < 2 && w.plan_at >= 0 &&
      t - w.plan_at < kWayAir_s)
    return;
  w.plan_at = t;
  w.stats.plans++;
  // Where he stands now is explored.
  for (size_t n = 0; n < g.nodes.size(); n++)
    if (!w.seen[n] && dist(g.nodes[n].origin, self) < kWaySeen) w.seen[n] = 1;

  way_keys_follow(w, g, s);

  // What is done.
  const sb::Stats stats_now = read_stats(s, me, *f.arsenal);
  const int items = stats_now.items;
  const bool blasts = sb::can_blast(stats_now);
  const auto door_open = [&](int ent) {
    // A ramp that is a way over while it is swung up: open then.
    for (const MapNav::Hatch& h : nav.hatches)
      if (h.span && h.door == ent) return span_up(s, h);
    for (size_t k = 0; k < w.locked.size(); k++)
      if (w.locked[k] == ent) return locked_moved(w, s, k);
    for (size_t k = 0; k < w.cars.size(); k++)
      if (w.cars[k] == ent)
        return dist(s.sv.edicts[static_cast<size_t>(ent)].origin, w.cars_at[k]) >= 1 ||
               way_car_called(w, s, ent);
    for (size_t k = 0; k < w.turners.size(); k++)
      if (w.turners[k] == ent)
        return dist(s.sv.edicts[static_cast<size_t>(ent)].angles, w.turners_at[k]) >= 1;
    for (size_t k = 0; k < w.sinks.size(); k++)
      if (w.sinks[k] == ent)
        return dist(s.sv.edicts[static_cast<size_t>(ent)].origin, w.sinks_at[k]) >= 1;
    // A door that starts open is open where it spawned (hip2m2's arena, shut by its trigger and
    // opened again by a button beyond it: taken as done while shut, he stayed shut in for good).
    for (const WayThrough::Closer& c : w.closers)
      if (c.door == ent) return dist(s.sv.edicts[static_cast<size_t>(ent)].origin, c.spawn) < 1;
    return true;  // no door of the plan's
  };
  for (WayStep& st : w.steps) {
    if (st.kind == WayKind::button) {
      // A button that opens doors is done while they stand open (one that shuts again, a lift
      // called, is pressed again); one that opens none (a counter's) once it is pressed.
      ButtonSpot& bs = f.button_spots[static_cast<size_t>(st.button)];
      const sh::Edict& be = s.sv.edicts[static_cast<size_t>(bs.ent)];
      // A shot trigger (`model` kept) never moves: answered, it is removed or touches nothing.
      const bool pressed = dist(be.origin, st.lo) > 0.5f || button_looks_pressed(bs, s) ||
                           (bs.lever && dist(be.angles, bs.rest_angles) > 0.5f) ||
                           (!bs.model.empty() && (be.free || be.solid == sh::kSolidNot));
      // One a counter counts is done by its own press alone: its doors may stand open by another's
      // (e2m2's two over the pool and the trigger behind them: walked through, both passed for
      // pressed, and the bridge that waits for two never came out).
      bool all = !bs.doors.empty() && !bs.counted;
      for (const int d : bs.doors) all = all && (door_open(d) || train_passing(w, s, d));
      // Doors none of which the plan waits for (one that starts open, hangar2's in the water that
      // the same button shuts) say nothing: its step's own do, the platform it starts.
      const auto planned = [&](int d) {
        return std::find(st.doors.begin(), st.doors.end(), d) != st.doors.end();
      };
      if (all && std::none_of(bs.doors.begin(), bs.doors.end(), planned))
        for (const int d : st.doors) all = all && (door_open(d) || train_passing(w, s, d));
      // A breakable that calms a current or lids a way (`way_shot_currents`) is done once it is
      // gone.
      const bool calms = bs.calm_lo.x != bs.calm_hi.x || bs.lid || bs.bursts;
      const sh::WorldEntity& bw = s.world.entities[static_cast<size_t>(bs.ent)];
      // One that turns on the teleporter he stands in for a moment is open again whenever he is
      // back in it (e3m7's pit: a stray shot had pressed it once, and it was never his way out),
      // however often it has been pressed and whatever the chart names (the same pit, fallen into
      // again on the way to the exit with the chart done: he stood in it for ten minutes).
      const bool in_pad = bs.within && !pressed && touches(self, bs.in_lo, bs.in_hi);
      if (in_pad) st.presses = 0;
      if (in_pad) st.ever = false;
      st.in_pad = in_pad;
      // A card reader's press without its card opens nothing (jail4's, pressed on the way in: with
      // the card in his hand he never went back to it): done while its doors stand open.
      // So is one that turns a field off and on by turns: on again, it is to be pressed again.
      const bool by_doors = st.keyed || st.flips;
      const bool read = by_doors && std::all_of(st.doors.begin(), st.doors.end(), door_open);
      // One whose turning door shut again is to be pressed again (train's panel, 4 s open: he
      // turned back in its doorway and stood shut in with its button, pressed once, to the end).
      const bool swung_shut =
          w.complete && bs.doors.empty() && !st.doors.empty() &&
          std::all_of(st.doors.begin(), st.doors.end(), [&](int d) {
            return std::find(w.turners.begin(), w.turners.end(), d) != w.turners.end() &&
                   !door_open(d);
          });
      const bool now =
          calms      ? bw.free || bw.modelindex <= 0
          : by_doors ? read
                     : pressed || all ||
                           ((bs.doors.empty() || bs.counted) && st.done && !in_pad && !swung_shut);
      if (now && !st.done) {
        w.stats.steps_done++;
        st.pressed_at = t;
      }
      st.done = now;
      // Its door stands open from the start and nobody has shut it yet: not a button pressed once
      // and let go of (city1's gate, shut behind him by the trigger before it: the button that
      // opens it again was never gone to).
      st.unshut = now && !pressed && std::any_of(bs.doors.begin(), bs.doors.end(), [&](int d) {
                    return std::any_of(w.closers.begin(), w.closers.end(),
                                       [&](const WayThrough::Closer& c) { return c.door == d; });
                  });
      // One that blows the place up, pressed, is let go of at once: the poke's hold on it kept him
      // at biggun's for 3 s of the 22 he has to get out. So is one shot open: the hold kept him
      // still before hangar1's secret wall through the 3 s it stood open, and it shut on him.
      // And so is one pressed whose door is on its way: held to e4m5's for 1.5 s of its door's 3.
      // And one that opens none, pressed: stood on for 4 s, e1m7's plates left him in Chthon's
      // sight.
      if ((st.dooms || bs.lid || all || bs.doors.empty()) && st.done && f.poke == st.button)
        f.poke_until = t;
      continue;
    }
    // Not one that fires once, met (e3m5's over its pit, a door of its already open or shut again
    // by another: gone back up for to the end).
    const bool again = st.kind == WayKind::trigger && w.complete && st.opens && !st.doors.empty() &&
                       !(st.once && st.passed);
    if (st.done && !again) continue;
    const bool was_done = st.done;
    switch (st.kind) {
      case WayKind::key:
        if (st.comes) {  // one a death brings: taken once it has come and gone
          const sh::WorldEntity* k =
              st.ent >= 0 ? &s.world.entities[static_cast<size_t>(st.ent)] : nullptr;
          st.done =
              st.done || (k != nullptr && (k->free || k->modelindex <= 0 ||
                                           (!way_is_charge(st) && touches(self, st.lo, st.hi))));
        } else if (st.ent >= 0) {
          // Once gone, taken for good: its slot is free for the next thing spawned (a shot, a
          // gib), which would bring the key back as one not taken. In a co-op game a key stays
          // where it lies for the next player and is theirs once touched, where it lies now
          // (base3's rides a lift up out of the floor: a party member stood on it to the end).
          const sh::Edict& k = s.sv.edicts[static_cast<size_t>(st.ent)];
          // (Its box from its origin, the view of an item gives no bounds: 15 units each way and
          // the unit more that a touch is felt at, his own box's as well.)
          constexpr sh::Vec3f kItem{17, 17, 17};
          st.done = st.done || k.free || k.modelindex <= 0 ||
                    touches(self, k.origin - kItem, k.origin + kItem);
        } else {
          // One of no such bit that lay nowhere as he came in was taken the last time he was here
          // (jail2's blue key, stood on for minutes the second time through).
          st.done = st.key_bit == 0 || (items & st.key_bit) != 0;
        }
        break;
      case WayKind::secret:
        st.done = st.passed;
        break;
      case WayKind::trigger:
        // Walked through with the key held, or one that opens a secret wall (shut again after a
        // while: e1m1's hidden plat's, the way out of its pit): done while its doors stand open.
        if ((st.keyed || again) && !st.doors.empty()) {
          bool open = true;
          for (const int d : st.doors) open = open && door_open(d);
          st.done = open || st.spent;
        } else {
          st.done = st.passed && (!st.keyed || st.lock.empty() || st.spent);
          // A thing lying there may be taken from further off than its step's box (e2m6's rune, in
          // passing, whose gate opened as he turned back for it): its doors on their way say so.
          for (const int d : st.doors) st.done = st.done || (st.taken && door_open(d));
        }
        break;
      default:
        break;
    }
    if (st.done && !was_done) w.stats.steps_done++;
    if (st.done && !was_done && !st.crawl.empty() && !st.fall) {  // back the way he crawled in
      w.crawl_out.assign(st.crawl.rbegin(), st.crawl.rend());
      if (st.node >= 0) w.crawl_out.push_back(g.nodes[static_cast<size_t>(st.node)].origin);
      w.crawl_out_at = t;
    }
  }
  way_wake_gates(w, s, t);
  // A waiting plat, or a train on its round, once on its way runs for good: never locked again
  // (where it stood is put out of reach). A train may not stand at its first corner yet when the
  // map starts: not in the first plans.
  for (size_t k = 0; k < w.locked.size(); k++) {
    bool plat = false;
    for (const int p : w.plats) plat = plat || p == w.locked[k];
    if (plat && w.stats.plans > 2 && locked_moved(w, s, k)) w.locked_at[k] = {1e9f, 1e9f, 1e9f};
  }
  w.hatch_shut.clear();  // the drops through a floor door still resting over its hole
  for (const MapNav::Hatch& h : nav.hatches)  // (a trap door opens under him: never shut)
    if (h.span   ? !span_up(s, h)
        : h.leaf ? dist(s.sv.edicts[static_cast<size_t>(h.door)].angles, h.rest) < 1
                 : !h.trap && dist(s.sv.edicts[static_cast<size_t>(h.door)].origin, h.rest) < 1)
      w.hatch_shut.push_back(h.link);
  std::vector<uint8_t> pressed(f.button_spots.size(), 0);
  for (const WayStep& st : w.steps)
    if (st.kind == WayKind::button && st.done) pressed[static_cast<size_t>(st.button)] = 1;
  for (const WayThrough::DraftRide& r : w.draft_rides)
    if (pressed[static_cast<size_t>(r.button)] != 0) w.hatch_shut.push_back(r.link);
  way_car_shut(w, f.bot.pilot.pilot);  // and an elevator's, away
  // And what leads through a laser he knows of, the links put in since among it.
  if (w.beams_known != f.beams.changes || w.beams_links != g.links.size()) {
    w.beams_known = f.beams.changes;
    w.beams_links = g.links.size();
    w.beam_shut = beam_links(g, f.beams.beams);
  }
  w.hatch_shut.insert(w.hatch_shut.end(), w.beam_shut.begin(), w.beam_shut.end());
  way_raised_walls(w, f, g, s);
  way_parked_calls(w, g, s);
  const bool closed_now = way_closed_floors(w, nav, s);
  // The doors shut now that only something else opens.
  w.barred.clear();
  w.held_shut.clear();
  w.found_shut.resize(w.locked.size(), -1);
  for (size_t k = 0; k < w.locked.size(); k++) {
    const bool moved = locked_moved(w, s, k);
    for (size_t q = 0; q < w.fields.size(); q++)  // (the lip guard's box with it)
      if (w.fields[q] == w.locked[k] && w.field_boxes[q] >= 0 && g.hurt_off != nullptr)
        (*g.hurt_off)[static_cast<size_t>(w.field_boxes[q])].store(moved ? 1 : 0,
                                                                   std::memory_order_relaxed);
    way_door_opened(w, f, s, k, moved, t);
    // One a train on its way opens is waited for beside it.
    if (train_passing(w, s, w.locked[k])) continue;
    if (!shuts_first(w, s, k, moved, static_cast<float>(t), self) && moved) continue;
    if (t < w.hopeful_until && way_waits_at(f.bot.pilot.pilot, w.locked[k]))
      w.found_shut[k] = t + kWayFoundShut_s;
    // A key door with its key held opens to his touch; without it never, hopeful or not (e4m5's
    // gold doors stood him at them for minutes).
    bool held = false, keyed = false;
    for (const WayThrough::KeyDoor& kd : w.key_doors)
      if (kd.door == w.locked[k]) {
        keyed = true;
        held = held || (items & kd.bit) != 0;
      }
    held =
        held ||
        way_touch_opened(w, g, s.sv.edicts[static_cast<size_t>(w.locked[k])], w.locked[k], self) ||
        way_door_coming(w.steps, nav.movers, w.locked[k], t);
    // A killing field is never hoped open (boss1's before its wall button: walked into, he died).
    const bool field = std::find(w.fields.begin(), w.fields.end(), w.locked[k]) != w.fields.end();
    // Alive in it, it does him no harm: out of it by the way he finds (ware1's live rails: fallen
    // onto them, every step of the pit was shut to him for the rest of the map).
    if (field) {
      const sh::Edict& fe = s.sv.edicts[static_cast<size_t>(w.locked[k])];
      const sh::Edict& he = s.sv.edicts[static_cast<size_t>(me)];
      const sh::Vec3f lo = he.origin + he.mins, hi = he.origin + he.maxs;
      if (lo.x < fe.absmax.x && hi.x > fe.absmin.x && lo.y < fe.absmax.y && hi.y > fe.absmin.y &&
          lo.z < fe.absmax.z && hi.z > fe.absmin.z)
        continue;
    }
    // Nor, at first, one a button not yet pressed opens (`way_button_opens`): unless he has had
    // nothing to do for kWayPressIdle_s, when it is hoped open like the rest (e1m6's doors whose
    // buttons he cannot reach: kept shut, he had nothing to do from 204 s).
    const bool pressed_open = way_button_opens(w.steps, w.locked[k]) &&
                              !(w.idle_since >= 0 && t - w.idle_since > kWayPressIdle_s);
    // Nor a bridge or a stair seen in: his feet are never let onto it (`watch_bridges`), and he
    // stood at the foot of e3m3's stair, gone back into the lava, with a goal up it for minutes.
    bool gone_in = k < w.locked_turns.size() && w.locked_turns[k] == kLockedOut;
    // Nor a crate parked before a lift's button: it leaves for its own button alone.
    gone_in = gone_in || std::ranges::find(w.parked, w.locked[k]) != w.parked.end();
    for (const NavBridge& br : nav.bridges)
      gone_in = gone_in || (br.ent == w.locked[k] && !br.floor);
    if (!held &&
        (t >= w.hopeful_until || t < w.found_shut[k] || keyed || field || pressed_open || gone_in))
      w.barred.push_back(w.locked[k]);
    if (!held) w.held_shut.push_back(w.locked[k]);
  }
  if (w.held_shut != w.held_shut_was) {
    w.held_trap = way_shut_trap(g, nav.core, w.held_shut);
    w.held_shut_was = w.held_shut;
  }
  // A current a breakable still standing calms, and a lid over a way (`way_shot_currents`):
  // barred till it is shot.
  for (const WayStep& st : w.steps)
    if (st.kind == WayKind::button && !st.done) {
      const ButtonSpot& bs = f.button_spots[static_cast<size_t>(st.button)];
      if (bs.calm_lo.x != bs.calm_hi.x || bs.lid) w.barred.push_back(bs.ent);
    }
  // His own routes never through them either (a secret wall by its crossings, below: its sweep's
  // movers stood him still in front of it).
  f.bot.pilot.pilot.shut.clear();
  for (const int32_t b : w.barred)
    if (!is_wall(w, b) && !is_lift(w, f, b)) f.bot.pilot.pilot.shut.push_back(b);
  f.bot.pilot.pilot.hollow = w.cars;  // and a car at rest is walked through
  if (w.barred != w.barred_was || w.hatch_shut != w.hatch_shut_was || closed_now ||
      (!w.exit_links.empty() && w.step != w.exit_step_was)) {  // nor onto a bridge still in
    if (w.barred != w.barred_was) w.shut_trap = way_shut_trap(g, nav.core, w.barred);
    w.barred_was = w.barred;
    w.hatch_shut_was = w.hatch_shut;
    w.exit_step_was = w.step;
    std::vector<sb::NavExtraLink>& sl = f.bot.pilot.pilot.shut_links;
    sl.clear();
    for (size_t a = 0; a < g.nodes.size(); a++) {
      const sb::NavNode& n = g.nodes[a];
      for (int32_t k = 0; k < n.links; k++) {
        const sb::NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
        const int32_t d = w.node_door[static_cast<size_t>(l.to)];
        if (d < 0) continue;
        for (const int32_t b : w.barred)
          if (b == d) sl.push_back({static_cast<int32_t>(a), l.to, l.kind, l.time_s});
      }
    }
    for (const WayThrough::Crossing& c : w.crossings)  // nor past a secret wall still shut
      for (const int32_t b : w.barred)
        if (b == c.door) {
          const sb::NavLink& l = g.links[static_cast<size_t>(c.link)];
          sl.push_back({c.from, l.to, l.kind, l.time_s});
        }
    for (size_t k = 0; k < w.closed_shut.size(); k++) {  // nor through one closed now
      const sb::NavLink& l = g.links[static_cast<size_t>(w.closed_shut[k])];
      sl.push_back({w.closed_from[k], l.to, l.kind, l.time_s});
    }
    for (const MapNav::Hatch& h : nav.hatches)  // nor through a floor door still resting
      for (const int32_t li : w.hatch_shut)
        if (li == h.link) {
          const sb::NavLink& l = g.links[static_cast<size_t>(li)];
          sl.push_back({h.from, l.to, l.kind, l.time_s});
        }
    for (const WayThrough::DraftRide& r : w.draft_rides)  // nor up a draught that blows no more
      if (std::find(w.hatch_shut.begin(), w.hatch_shut.end(), r.link) != w.hatch_shut.end()) {
        const sb::NavLink& l = g.links[static_cast<size_t>(r.link)];
        sl.push_back({r.from, l.to, l.kind, l.time_s});
      }
    way_shut_exits(w, g, sl);  // nor into an exit but the one he is on
    way_shut_body(w.body, g, t, sl);
  }
  int32_t from = sb::nav_nearest(g, self);
  const bool grounded = (me_e.flags & sh::kFlagOnGround) != 0;
  if (!grounded && me_e.waterlevel >= 2)
    from =
        sb::pilot_parts::beside_shut(g, from, self, w.barred, f.bot.pilot.pilot.shut_links, true);
  if (grounded) {
    from = sb::pilot_parts::beside_shut(g, from, self, w.barred, f.bot.pilot.pilot.shut_links);
    const sb::pilot_parts::ClearWay clear = [&](sh::Vec3f a, sh::Vec3f b) {
      const sh::HullTrace tr =
          sh::trace_move(s.sv, a, {-16, -16, -24}, {16, 16, 32}, b, sh::kTraceNoMonsters, me);
      return !tr.startsolid && tr.fraction >= 1;
    };
    from = sb::pilot_parts::off_lid(g, from, self, clear);
    // On a slab sunk under him: from the floor beside it, or the button that raises it is on no
    // way.
    constexpr float kRimStep = 18;  // the move's step: a rim this far over him is walked onto
    int32_t below = sb::pilot_parts::off_ledge(g, from, self, clear);
    if (below < 0) below = sb::pilot_parts::off_ledge(g, from, self, clear, kRimStep, kRimStep);
    if (below >= 0) from = below;
  }
  // None near (in the air, falling: `end` starts him high over its water): the nearest node at all
  // within kWayAfloat, the one below him first, so the plan has somewhere to start.
  if (from < 0) {
    float best = kWayAfloat;
    for (size_t n = 0; n < g.nodes.size(); n++) {
      const sh::Vec3f o = g.nodes[n].origin;
      const float d = dist(o, self) + (o.z > self.z ? kWayAfloat * 0.5f : 0.0f);
      if (d < best) {
        best = d;
        from = static_cast<int32_t>(n);
      }
    }
  }
  // A place to look at is dry ground he can walk back from: the water is seen from its banks
  // (exploring it cell by cell took him down a flooded tunnel in base1 until he stopped at its end
  // under water), and a trap (map_nav.hpp) only from above (base1's east pool, dropped into at 94
  // s, held him to the end). `no_place`: a node that is neither.
  const auto no_place = [&](size_t n) {
    return (n < nav.wet.size() && nav.wet[n] != 0) || (n < nav.trap.size() && nav.trap[n] != 0);
  };
  // What each shut door would open up: the places not yet seen, or an exit, that only its opening
  // reaches (worked out with it open and the rest as they are).
  w.gain.assign(w.locked.size(), 0);
  w.gain_back.assign(w.locked.size(), 0);
  {
    reach_past(g, from, w.barred, w.node_door, f.bot.pilot.pilot.set.jumper, w.search, &w);
    std::vector<uint8_t> now(g.nodes.size(), 0);
    for (size_t n = 0; n < g.nodes.size(); n++) now[n] = w.search.reached(static_cast<int32_t>(n));
    std::vector<int32_t> others;
    for (size_t k = 0; k < w.locked.size(); k++) {
      bool shut_now = false;
      others.clear();
      for (const int32_t b : w.barred) {
        if (b == w.locked[k])
          shut_now = true;
        else
          others.push_back(b);
      }
      if (!shut_now) continue;
      reach_past(g, from, others, w.node_door, f.bot.pilot.pilot.set.jumper, w.search, &w);
      int64_t more = 0, back = 0;
      for (size_t n = 0; n < g.nodes.size(); n++) {
        if (now[n] || !w.search.reached(static_cast<int32_t>(n))) continue;
        back++;
        if (!w.seen[n] && !no_place(n)) more++;
      }
      w.gain_back[k] = back;
      for (const WayStep& st : w.steps)
        if (way_exit(st) && !st.revisit && st.node >= 0 && !now[static_cast<size_t>(st.node)] &&
            w.search.reached(st.node))
          more += 1000000;  // the way out
      w.gain[k] = more;
    }
  }
  // A car at rest that every way to an exit rides (base1's: the exit lies under its shaft, the
  // only links down are over its top as it goes down): its button first, then the exit.
  std::vector<int> needed;
  {
    reach_past(g, from, w.barred, w.node_door, f.bot.pilot.pilot.set.jumper, w.search, &w);
    std::vector<int32_t> exits;
    for (const WayStep& st : w.steps)
      if (way_exit(st) && !st.revisit && st.node >= 0 && w.search.reached(st.node))
        exits.push_back(st.node);
    std::vector<int32_t> with;
    for (size_t k = 0; k < w.cars.size() && !exits.empty(); k++) {
      if (dist(s.sv.edicts[static_cast<size_t>(w.cars[k])].origin, w.cars_at[k]) >= 1) continue;
      with = w.barred;
      with.push_back(w.cars[k]);
      reach_past(g, from, with, w.node_door, f.bot.pilot.pilot.set.jumper, w.search, &w);
      bool any = false;
      for (const int32_t x : exits) any = any || w.search.reached(x);
      if (!any) needed.push_back(w.cars[k]);
    }
    // The search (and the crossings shut) back to the doors as they are: a car's test left them
    // with the car shut, and base2's lift down to bunk1, its button on it, was never reached.
    if (!w.cars.empty() && !exits.empty())
      reach_past(g, from, w.barred, w.node_door, f.bot.pilot.pilot.set.jumper, w.search, &w);
    // A hatch shut over an exit (base2's first: a fall down a shaft under two turning leaves): its
    // button first, then the exit.
    for (const int h : w.hatches)
      for (size_t k = 0; k < w.turners.size(); k++)
        if (w.turners[k] == h &&
            dist(s.sv.edicts[static_cast<size_t>(h)].angles, w.turners_at[k]) < 1)
          needed.push_back(h);
  }
  const auto worth = [&](const WayStep& st) {
    if (st.kind == WayKind::key) return true;
    for (const int d : st.doors) {
      for (size_t k = 0; k < w.locked.size(); k++)
        if (w.locked[k] == d && w.gain[k] > 0) return true;
      for (const int c : needed)
        if (c == d) return true;
      // Or it uncovers a key not yet taken.
      for (const WayStep& kst : w.steps)
        if (kst.kind == WayKind::key && !kst.done)
          for (const int k : kst.covers)
            if (w.locked[static_cast<size_t>(k)] == d) return true;
    }
    return false;
  };
  reach_past(g, from, w.barred, w.node_door, f.bot.pilot.pilot.set.jumper, w.search, &w);
  way_button_nodes(w, f, t);
  way_trigger_sides(w, g, s);
  if (f.features[sb::Feature::shotplace]) way_shot_sides(w, f, g, s, t);
  // A place is gone to while he can come back from it, or go on from it to an exit: a one-way drop
  // into a pit held him there for the rest of the map (e1m6's pit, from 13 s; e1m1's flooded
  // secret; r1m7's ground under an elevator left upstairs). With nothing else to do, one is too.
  way_car_back(w, g, from, f.bot.pilot.pilot.set.jumper);
  reach_back(g, from, w.barred, w.node_door, f.bot.pilot.pilot.set.jumper, w);
  w.back_here.swap(w.returns);
  std::fill(w.back_exit.begin(), w.back_exit.end(), uint8_t{0});
  w.back_exit.resize(g.nodes.size(), 0);
  for (const WayStep& st : w.steps)
    if (st.kind == WayKind::exit && st.node >= 0) {
      reach_back(g, st.node, w.barred, w.node_door, f.bot.pilot.pilot.set.jumper, w);
      for (size_t n = 0; n < g.nodes.size(); n++) w.back_exit[n] |= w.returns[n];
    }
  const auto round_trip = [&](int32_t n) {
    return n >= 0 && (w.back_here[static_cast<size_t>(n)] || w.back_exit[static_cast<size_t>(n)]);
  };
  // A button pressed that blows the place up (`dooms`, pressed last): nothing is left but the exit
  // (below), and no work holds a one-way way to it back: biggun's exit lies past a drop, and the
  // strips the countdown arms, left as work, kept it out of reach until the base blew.
  bool doomed = false;
  for (const WayStep& st : w.steps) doomed = doomed || (st.dooms && st.done);
  bool key_held = w.keys_carried;  // (ware2's first lock takes the cube ware1 gave him)
  for (const WayStep& st : w.steps) key_held = key_held || (st.kind == WayKind::key && st.done);
  // Whether step `st` waits for a key he does not hold yet: no work of his till then (e4m5's
  // silver lock kept him from the one-way drop to the keys while it counted).
  const auto no_key = [&](const WayStep& st) {
    if (st.keyed && (!key_held || way_key_waits(w, st.lock))) return true;
    if (st.need_bit == 0) return false;
    for (const WayStep& k : w.steps)
      if (k.kind == WayKind::key && k.key_bit == st.need_bit && k.done) return false;
    return true;
  };
  bool strict_work = false;
  for (size_t n = 0; n < g.nodes.size() && !strict_work && !w.complete && !doomed; n++)
    strict_work = !w.seen[n] && w.search.reached(static_cast<int32_t>(n)) && !no_place(n) &&
                  round_trip(static_cast<int32_t>(n));
  // A car's button (base1's: the car drops him to the exit) is a way out like the exit itself.
  const auto carries = [&](const WayStep& st) {
    if (st.kind != WayKind::button) return false;
    for (const int d : st.doors)
      for (const int c : w.cars)
        if (c == d) return true;
    return false;
  };
  for (const WayStep& st : w.steps)
    strict_work =
        strict_work || (!doomed && !st.done && !st.ever && st.kind != WayKind::exit &&
                        !(w.complete && carries(st)) && t >= st.left_until && !no_key(st) &&
                        st.node >= 0 && w.search.reached(st.node) && round_trip(st.node));
  // (`complete`) With a way out open, nothing is worth a drop he does not come back to it from:
  // with all 36 of mintro's monsters down he stood at its exit, went back for a trigger on a shelf
  // in the lava, and never got off it.
  bool way_out = false;
  for (const WayStep& st : w.steps)
    way_out = way_out || (w.complete && way_exit(st) && !st.revisit && t >= st.left_until &&
                          st.node >= 0 && w.search.reached(st.node));
  // Nor a trigger that opens nothing past a drop he cannot jump back up, though a way round leads
  // back: cool1's below its floor grate wakes two floaters, and he had the whole hall to climb
  // again, with the way back to the reactor open, its coolant drained.
  const bool sent = way_sent_back(w.steps);
  const bool leaves =
      way_out || (w.complete && sent && std::any_of(w.steps.begin(), w.steps.end(), [&](auto& st) {
                    return st.revisit && t >= st.left_until && w.search.reached(st.node);
                  }));
  // Nor a secret at the foot of a whole hall, the chart's stops all behind him: cool1's below its
  // pumps, dropped to from the offices over them, cost him the five minutes up the pistons again.
  const bool past_chart = leaves || (w.complete && !w.chart.empty() && way_chart_over(w));
  for (WayStep& st : w.steps) {
    if (st.done || way_exit(st) || t < st.left_until || !w.search.reached(st.node)) continue;
    const bool idle = leaves && st.kind == WayKind::trigger && !st.opens && !st.first;
    const bool hall = past_chart && st.kind == WayKind::secret && from >= 0 && st.node >= 0 &&
                      g.nodes[static_cast<size_t>(from)].origin.z -
                              g.nodes[static_cast<size_t>(st.node)].origin.z >
                          kHallDeep;
    if ((idle || hall) && way_down_a_drop(g, w.search, st.node)) st.left_until = t + kWayRetry_s;
  }
  // Shut a moment ago as well (ware1's, over its crane's hook: the hook elsewhere, he went through
  // the door that opens from one side only, and stood behind it till the time was out).
  if (way_out) w.on_open_at = t;
  if (way_out || w.kind == WayKind::exit) w.out_open_at = t;  // (`kind`: the last plan's)
  way_out = way_out || (w.complete && t - w.out_open_at < kOutHeld_s);
  const auto reach = [&](int32_t n) {
    return w.search.reached(n) && (!(strict_work || way_out) || round_trip(n));
  };

  // A car's button to press before the exit it carries him to (one that is the way out itself, on
  // the lift it sends up, comes before nothing: mine3's, held back for itself till the end).
  bool car_first = false;
  for (const WayStep& st : w.steps)
    if (st.kind == WayKind::button && !way_exit(st) && !st.done && t >= st.left_until &&
        st.node >= 0 && reach(st.node))
      for (const int d : st.doors)
        for (const int c : needed) car_first = car_first || c == d;

  bool unseen = false;
  for (size_t n = 0; n < g.nodes.size() && !unseen; n++)
    unseen = !w.seen[n] && reach(static_cast<int32_t>(n)) && !no_place(n);
  // (`complete`) He knows the map as a player who has learned it does: where every monster, secret
  // and button is, so no place has to be seen before the work or the exit (Niclas, 2026-11-21:
  // "it's learnable"). Places unseen are walked to only when nothing he knows of is left.
  const bool roam = unseen && !w.complete;
  // (`complete`) A step is open while not done once, not left and reached; the nearest monster
  // alive whose place is reached; the exit waits for all of them.
  for (WayStep& st : w.steps) {
    // A thing on the way, done: said as a chart's line (a chart is written from the runs that got
    // out).
    if (w.log && st.done && !st.ever && !st.unshut &&
        (st.opens || st.kind == WayKind::key || way_exit(st)))
      w.log->push_back("  way: " + way_chart_line(f, st));
    if (st.done && !st.was_done) st.presses++;
    st.was_done = st.done;
    st.ever = st.ever || (st.done && !st.unshut);
  }
  // (A party: party.hpp) what a mate holds is not his while he has work of his own.
  const auto mate_has = [&](const WayStep& st) {
    const size_t k = static_cast<size_t>(&st - w.steps.data());
    return k < w.mates_steps.size() && w.mates_steps[k] != 0;
  };
  const auto mate_has_prey = [&](int e) {
    return static_cast<size_t>(e) < w.mates_prey.size() &&
           w.mates_prey[static_cast<size_t>(e)] != 0;
  };
  // 1 a mate's (his to help with once he has none of his own), 2 no one's (too far from the
  // people playing: never his).
  // (`complete`) With the chart's stops done and its way out open, a button or a trigger it does
  // not name is left alone: the chart names all it takes. Command's last lift, called for want of
  // anything else to press, took him down to the way back with the core's door standing open.
  const bool charted_out = w.complete && way_out && way_chart_over(w);
  const auto spare = [&](const WayStep& st) {
    return charted_out && !st.in_pad &&
           (st.kind == WayKind::button || st.kind == WayKind::trigger) &&
           st.name != "secret wall" &&
           std::find(w.chart.begin(), w.chart.end(), static_cast<int>(&st - w.steps.data())) ==
               w.chart.end();
  };
  const auto held_step = [&](const WayStep& st) {
    if (spare(st)) return true;
    const size_t k = static_cast<size_t>(&st - w.steps.data());
    return mate_has(st) && (!w.mates_help || w.mates_steps[k] > 1);
  };
  bool held_left = false, own_left = false;  // something open a mate holds; and of his own
  const auto open_step = [&](const WayStep& st) {
    if (way_exit(st) || carries(st) || st.ever || t < st.left_until || st.node < 0 ||
        !reach(st.node) || no_key(st) || spare(st))
      return false;
    if (!mate_has(st)) {
      own_left = true;
      return true;
    }
    held_left = true;
    return !held_step(st);
  };
  f.eyes_on = way_eyes_on(w, s);
  const auto wet_at = [&](int32_t n) {
    return n >= 0 && static_cast<size_t>(n) < nav.wet.size() && nav.wet[static_cast<size_t>(n)];
  };
  way_wet_kill(w, s);
  int prey = -1;
  std::vector<std::pair<int, int32_t>> preys;  // (`complete`) every monster reached: its node
  int32_t prey_node = -1;
  double prey_c = 0;
  int wounded = -1;  // of `preys`: the nearest one he has hurt already, close by
  double wounded_c = 0;
  bool left_to_do = false;
  bool only_held = false;  // nothing is, but there was a moment ago (`busy_at`)
  bool dry_left = false;   // a monster is left alone for want of anything to shoot
  w.dry = way_dry(f, stats_now);
  if (w.complete && t < w.complete_until) {
    for (const WayStep& st : w.steps) left_to_do = open_step(st) || left_to_do;
    for (int e = s.sv.set.maxclients + 1; e < s.sv.num_edicts; e++) {
      const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
      // A monster: Quake's by its flag, Quake II's (no such flag in its view) by its live box.
      const bool monster = (d.flags & sh::kFlagMonster) != 0 || d.solid == sh::kSolidSlidebox;
      if (d.free || !monster || d.health <= 0 || d.solid == sh::kSolidNot || e == f.eyes_on ||
          static_cast<size_t>(e) >= w.prey_left.size() || t < w.prey_left[static_cast<size_t>(e)])
        continue;
      // A prisoner is no foe (jail2's in their cells: hunted for eight minutes of fifteen).
      // Unless his death brings a key (jail4's, hung up over the pass).
      const bool bears = way_bears(w, e);
      if (!bears && f.arsenal->harmless != nullptr && d.modelindex > 0 &&
          static_cast<size_t>(d.modelindex) < s.models.size() &&
          f.arsenal->harmless(s.models[static_cast<size_t>(d.modelindex)]))
        continue;
      // One only a blast puts down (a zombie) waits until he carries one: before that he stood
      // knocking e1m3's down again and again for the rest of the map.
      const bool undead = f.arsenal->blast_only != nullptr && d.modelindex > 0 &&
                          static_cast<size_t>(d.modelindex) < s.models.size() &&
                          f.arsenal->blast_only(s.models[static_cast<size_t>(d.modelindex)]);
      if (!blasts && undead) continue;
      // In the water: shot from a dry place (`way_dry_node`). On no node he reaches (a ledge,
      // behind bars): shot from a reached node that sees it.
      const int32_t its = sb::nav_nearest(g, d.origin);
      if (w.wet_spent > kWayWetSpent_s && wet_at(its)) continue;
      int32_t n = way_dry_node(g, nav.wet, its, d.origin, reach);
      // Never from a moving platform's top: it carries him off meanwhile (e2m5: over a scrag he
      // stood on the train and shot, and it left him in the slime).
      if (n >= 0 && g.nodes[static_cast<size_t>(n)].stop >= 0) n = -1;
      // One only a blast puts down is shot from a blast's room off it, not from among the pack
      // (e2m4: 19 grenades in his pockets and too near to throw one, 60 health lost there).
      const int32_t off =
          undead ? way_shot_spot(w, g, s, e, reach, t, f.blast_near + kWayBlastOff) : -1;
      // With no such spot it is left alone (e1m3: two in a flooded passage no wider than a man, too
      // near for a throw from anywhere in it; he swam round them for the rest of the map).
      if (undead && off < 0) continue;
      if (undead)
        n = off;
      else if (n < 0 || !reach(n))
        n = w.spots_on ? way_shot_spot(w, g, s, e, reach, t) : -1;
      if (n < 0) continue;
      // One in a trap (a pool he cannot climb out of, a pit whose door out is still shut) waits,
      // as a step there does, until he is in it himself.
      if (way_prey_trapped(nav.trap, w.held_trap, n, from)) continue;
      if (mate_has_prey(e)) {
        held_left = true;
        if (!w.mates_help || w.mates_prey[static_cast<size_t>(e)] > 1) continue;
      } else {
        own_left = true;
      }
      const double c = w.search.cost(n);
      // With nothing but the axe he fetches a gun or its shells first (`way_arm`) and goes for no
      // monster further off than this (e4m8: three minutes at an ogre over a gap, axe in hand, off
      // its ledge and round the whole cellar each time).
      if (w.dry && c > kWayFinish_s) {
        dry_left = true;
        continue;
      }
      preys.push_back({e, n});
      if (way_note_wound(w, e, d.health) && c < kWayFinish_s && (wounded < 0 || c < wounded_c)) {
        wounded = static_cast<int>(preys.size()) - 1;
        wounded_c = c;
      }
      if (prey < 0 || c < prey_c) {
        prey = e;
        prey_node = n;
        prey_c = c;
      }
    }
    left_to_do = left_to_do || prey >= 0;
    // None of his own and some a mate holds: the exit waits, and the next plan helps with it.
    if (held_left) w.mates_skipped++;
    w.mates_help = !own_left && held_left;
    left_to_do = left_to_do || held_left;
    // Nothing reached for a moment (a door the last trigger opens still on its way) is not yet
    // the end: the exit waits kWayDone_s past the last thing left to do.
    if (left_to_do) w.busy_at = t;
    only_held = !left_to_do && t - w.busy_at < kWayDone_s;
    left_to_do = left_to_do || only_held;
  }
  // A door's own monsters: also once his time for the rest is up and no way out is open (e4m8: the
  // shambler that keeps its key, left with half its health at 675 s; round it till 900).
  if (!w.complete || (t >= w.complete_until && !way_out))
    prey = way_key_prey(w, s, g, prey_node, prey_c);
  // Its last health goes by the axe when that is all he has (e4m8: he ducked behind the pillars
  // from the shambler with an empty gun for four minutes, 300 health of it left).
  int32_t axe_node = -1;
  double axe_c = 0;
  f.axes_down = w.dry ? way_key_prey(w, s, g, axe_node, axe_c) : -1;
  // A button pressed that blows the place up (`dooms`, pressed last): nothing is left but the exit,
  // the monsters too (biggun's base: he went after one and then a trigger, and was in it at 22 s).
  // Nor a step that opens no door: the triggers its countdown arms (biggun's two strips, armed by
  // the button, drop crates and set off blasts) took him away from the way out until it blew.
  if (doomed) {
    left_to_do = false;
    prey = -1;
  }
  // The exit; else the nearest step not done; else the nearest place not seen.
  int pick = -1;
  double best = 0;
  // A lift he waits for that only its button calls (bunk1's floor that sinks into the pit
  // under it, back up after its wait): its nearest button pressed again, first.
  {
    const sb::Pilot& pp = f.bot.pilot.pilot;
    int32_t lift = -1;
    if (pp.mode == sb::PilotMode::wait && pp.k + 1 < pp.route.size()) {
      // (Or the fall past it that he waits for: jail4's pillar, sunk by the button beside it.)
      int32_t m = g.nodes[static_cast<size_t>(pp.route[pp.k + 1])].mover;
      if (m < 0) m = way_link_mover(g, pp.route[pp.k], pp.route[pp.k + 1]);
      if (m != w.wait_lift || t - w.wait_lift_at > kWayWaitGap_s) w.wait_lift_since = t;
      w.wait_lift = m;
      const sb::NavMover* cart = sb::pilot_parts::mover_of(g.movers, m);
      w.wait_cart = cart != nullptr && sb::moving_platform(*cart);
      w.wait_lift_at = t;
      if (pp.wait_s > kWayCall_s) lift = m;
    }
    // His plans turn to another goal over the same lift before one wait is that long: the waits
    // count as one (e2m1's lift, stood beside from 465 s to the end).
    if (w.wait_lift >= 0 && t - w.wait_lift_at <= kWayWaitGap_s &&
        t - w.wait_lift_since > 2 * kWayCall_s)
      lift = w.wait_lift;
    // Or one he stands on, waiting to be carried, whose button is aboard (e3m4's lift to its upper
    // floor stood under him for minutes, its button on the wall beside him).
    // So does one under the strip it carries him up to, at whose foot he has arrived (hangar2's
    // way out, 280 over its last lift: pressed once and left, he stood on it for five minutes), or
    // over the one it sinks to (jail3's way out to security, under the slab its button lowers).
    const bool under = way_lift_to_strip(w, s, me, f.objective);
    if (!under) w.under_since = -1;
    if (under && w.under_since < 0) w.under_since = t;
    const bool on_it = (stands && riding && t - w.ride_since >= kWayStands_s) ||
                       (under && t - w.under_since >= kWayStands_s);
    if (on_it) lift = under ? way_ground_mover(s, me) : on;
    // Only one standing still at the top of its travel (a plat on its way down is waited for).
    const sb::NavMover* lm = nullptr;
    for (const sb::NavMover& mv : g.movers)
      if (mv.ent == lift && sb::ridden(mv) && !sb::moving_platform(mv)) lm = &mv;
    if (lm != nullptr) {
      const sh::Edict& le = s.sv.edicts[static_cast<size_t>(lift)];
      const float up = le.absmin.z - lm->absmin.z;
      const bool top = up >= lm->travel.z - 2 && up <= lm->travel.z + 2;
      if ((!top && !on_it) || le.velocity.z != 0) lm = nullptr;
    }
    if (lm == nullptr) lift = -1;
    for (size_t k = 0; lift >= 0 && k < w.steps.size(); k++) {
      const WayStep& st = w.steps[k];
      bool calls = false;
      for (const int d : st.doors) calls = calls || d == lift;
      // (A car that waits below, called up: no door of its button's.)
      for (const WayThrough::CarCall& c : w.car_calls)
        calls = calls || (c.car == lift && st.button >= 0 &&
                          c.button == f.button_spots[static_cast<size_t>(st.button)].ent);
      if (st.kind != WayKind::button || !calls || way_exit(st) || st.node < 0 ||
          !w.search.reached(st.node))
        continue;
      // One on his own floor first: the way to one at the shaft's other end waits for the same lift
      // (e2m1's, pressed from below, nearer down the shaft than the one beside him).
      const float off = g.nodes[static_cast<size_t>(st.node)].origin.z - self.z;
      const double c = w.search.cost(st.node) + (off > 64 || off < -64 ? kOtherFloor_s : 0);
      if (pick < 0 || c < best) {
        pick = static_cast<int>(k);
        best = c;
      }
    }
    if (pick >= 0) {
      w.steps[static_cast<size_t>(pick)].done = false;
      w.calling = pick;
    } else if (w.calling >= 0 && !w.steps[static_cast<size_t>(w.calling)].done &&
               t >= w.steps[static_cast<size_t>(w.calling)].left_until) {
      pick = w.calling;  // on his way to it
    } else {
      w.calling = -1;
    }
  }
  // (Not the way out he stands under, nearer than the button of the lift up to it: hangar2's last.)
  const bool called_first = pick >= 0 && pick == w.calling;
  for (size_t k = 0; k < w.steps.size() && !called_first; k++) {
    const WayStep& st = w.steps[k];
    // (A party beside people: party.hpp) the exit held for no one is the people's to take.
    if (left_to_do || car_first || !way_exit(st) || st.revisit || st.node < 0 || !reach(st.node) ||
        t < st.left_until || (w.complete && held_step(st)))
      continue;
    const double c = w.search.cost(st.node);
    if (pick < 0 || c < best) {
      pick = static_cast<int>(k);
      best = c;
    }
  }
  // What opens a door worth opening first; the rest only once nothing is left to explore.
  // (`complete`) Then, with nothing else to do, what opens the way back (a pit's hidden plat whose
  // trigger opens the wall at its top, shut again since he came down).
  const auto way_back = [&](const WayStep& st) {
    for (const int d : st.doors)
      for (size_t k = 0; k < w.locked.size(); k++)
        if (w.locked[k] == d && w.gain_back[k] > 0) return true;
    return false;
  };
  // A step in a trap (map_nav.hpp: a pool dropped into with no way back) is taken last, once
  // nothing else is left: base2's trigger in its south pool held him there for good, though the
  // lever the exit needed lay on the ledge above. So is a button that drains a pool.
  const auto trapped_in = [&](int32_t n) {
    if (n < 0) return false;
    const auto i = static_cast<size_t>(n);
    return (i < nav.trap.size() && nav.trap[i]) || (i < w.shut_trap.size() && w.shut_trap[i]);
  };
  const bool me_trapped = trapped_in(from);
  // A key's lock is walked to with a key in hand: none taken yet, it opens nothing.
  // (`complete`) A step taken last still open (past a drop with no way back) comes before the way
  // back to a map he has played: xsewer2's way on is a drop into a flooded pit from the room he
  // starts in, and he went back the way he came at 25 s with 51 of 53 monsters left.
  bool last_open = false;
  for (const WayStep& st : w.steps)
    last_open = last_open || (w.complete && !way_exit(st) && st.kind != WayKind::secret &&
                              !st.done && st.node >= 0 && t >= st.left_until && reach(st.node) &&
                              ((!me_trapped && trapped_in(st.node)) || st.drains || st.dooms));
  // What he has done here opens something on another map: the one he came from sent him for it.
  const int back_to = sent ? static_cast<int>(w.been.size()) - 1 : -1;
  // Nor back with a door's button only left for a while and tried again soon (ware1's, a stair to
  // it missed twice: he was back at bunk1 at 114 s with 36 of 46 monsters left).
  for (const WayStep& st : w.steps)
    last_open = last_open || (w.complete && !sent && !way_exit(st) && !st.done && st.opens &&
                              st.left_until > t && st.left_until < kWayForever && st.node >= 0 &&
                              reach(st.node) && !no_key(st));
  const bool out_waited = way_out_waited(w, t);
  for (int pass = 0; pass < (w.complete ? 4 : 3) && pick < 0; pass++) {
    // Nothing left but the steps taken last: a way back to a map he has played comes first, before
    // any place not yet seen (he knows the map: the steps are all he needs to find).
    // Never with the way on open, which is only held for the moment after the last thing done
    // (`busy_at`; strike: its last monster dead, he left for the map he had come from). The way
    // back itself taken is no way on (mine4's, its only one: taken and dropped again till time was
    // out).
    const bool on_open = w.complete && t - w.on_open_at < kOutHeld_s && !sent;
    for (size_t k = 0; pass == 2 && !last_open && !out_waited && !on_open && k < w.steps.size();
         k++) {
      const WayStep& st = w.steps[k];
      if (!st.revisit || st.node < 0 || !reach(st.node) || t < st.left_until) continue;
      const double c = w.search.cost(st.node);
      if (pick < 0 || way_back_first(st, c, w.steps[static_cast<size_t>(pick)], best, back_to)) {
        pick = static_cast<int>(k);
        best = c;
      }
    }
    if (pick >= 0) break;
    for (size_t k = 0; k < w.steps.size(); k++) {
      const WayStep& st = w.steps[k];
      if (way_exit(st) || st.done || t < st.left_until || st.node < 0 || !reach(st.node) ||
          no_key(st) || (left_to_do && carries(st)) || (w.complete && held_step(st)) ||
          (doomed && !st.opens))
        continue;
      bool covered = false;
      for (const int c : st.covers)
        covered = covered || !locked_moved(w, s, static_cast<size_t>(c));
      if (covered) continue;
      const bool last = (!me_trapped && trapped_in(st.node)) || st.drains || st.dooms;
      if (pass == 3) {
        if (roam || prey >= 0 || !way_back(st)) continue;
      } else if (pass < 2 ? last : !last || roam) {
        continue;
      }
      if (pass == 0 ? !worth(st) : pass == 1 && roam) continue;
      if (w.complete && st.kind == WayKind::button && st.presses >= kWayPresses &&
          !way_unparks(w, st))
        continue;
      if (pass == 1 && w.complete && st.ever && !way_unparks(w, st))
        continue;  // a lift's button: pressed once is enough
      if (st.kind == WayKind::secret && !w.complete) continue;
      // Nor one he does not come back from: no secret is worth the rest of the unit (city3's
      // island in the cellar's lava, out of the upper palace to look and there for good).
      if (st.kind == WayKind::secret && !me_trapped && trapped_in(st.node)) continue;
      if (st.kind == WayKind::secret && way_leaps_harm(w, g, st.node)) continue;
      const double c = w.search.cost(st.node);
      if (pick < 0 || c < best) {
        pick = static_cast<int>(k);
        best = c;
      }
    }
  }
  // The wait's last moment is spent on the way to the way out, when it is further off than that:
  // strike's, all done, was given up for a place not seen each time he came through the door on the
  // way to it, and he went to and fro between the two till the time was out.
  for (size_t k = 0; only_held && pick < 0 && k < w.steps.size(); k++) {
    const WayStep& st = w.steps[k];
    if (way_exit(st) && !st.revisit && st.node >= 0 && reach(st.node) && t >= st.left_until &&
        !held_step(st) && w.search.cost(st.node) > kWayDone_s - (t - w.busy_at))
      pick = static_cast<int>(k);
  }
  // (`complete`) THE TOUR (tour.hpp): every step open and every monster reached, taken in the
  // order quickest through them all and out by the exit, not the nearest each time (which leaves a
  // straggler at the far end of the map for last). Steps taken last (in a trap, a pool's drain) and
  // the way back are left to the passes above.
  int toured = 0;  // 1 a step, 2 a monster, from the tour
  // A lift he waits for being called by its button (above) is not toured past nor left for a
  // monster: bunk1's sinking floor, waited for in its pit while the tour sent him after one
  // across the map, called again only seven seconds later.
  const bool calling = pick >= 0 && pick == w.calling;
  // A step taken first (a blast weapon, while monsters only a blast puts down wait): the nearest.
  int first = -1;
  for (size_t k = 0; w.complete && pick < 0 && k < w.steps.size(); k++) {
    const WayStep& st = w.steps[k];
    if (!st.first || st.done || st.node < 0 || !reach(st.node) || t < st.left_until) continue;
    if (first < 0 ||
        w.search.cost(st.node) < w.search.cost(w.steps[static_cast<size_t>(first)].node))
      first = static_cast<int>(k);
  }
  int32_t brief_look = -1;
  // (`doomed`) Not with the place about to blow up: biggun's last door, open for good, was looked
  // into again from every step past it, seven seconds from the way out.
  // Nor with all he knows of done and the way out open: strike's door on the way to it opens as he
  // comes, and he turned back each time for a look at what lies behind it, till the time was out.
  const bool goes_out = w.complete && (!left_to_do || only_held) && pick >= 0 &&
                        way_exit(w.steps[static_cast<size_t>(pick)]) &&
                        !w.steps[static_cast<size_t>(pick)].revisit;
  const int brief =
      doomed || goes_out ? -1 : way_brief_step(w, f, nav, s, from, t, reach, no_place, brief_look);
  if (brief >= 0) first = brief;
  // The map's chart: its next stop before anything else.
  // Whether the doors of the chart's button `step` lead to `node`, every other door that shuts
  // again in time taken as open (e4m2: two of them on the way to one button).
  const auto leads = [&](int step, int32_t node) {
    std::vector<int32_t> rest = w.barred;
    for (size_t k = 0; k < w.steps.size(); k++) {
      const WayStep& st = w.steps[k];
      if (static_cast<int>(k) != step &&
          (st.button < 0 || !f.button_spots[static_cast<size_t>(st.button)].in_time))
        continue;
      for (const int d : st.doors) std::erase(rest, d);
    }
    ge::ai::Search opened;
    reach_past(g, from, rest, w.node_door, f.bot.pilot.pilot.set.jumper, opened, &w);
    shut_crossings(w, w.barred, g.links.size());  // the plan's own again
    return opened.reached(node);
  };
  // Whether the route to `node` goes through none of the doors of the chart's button `step` (e3m2's
  // by the button he had pressed: taken for open, he stood at it shut instead of pressing again).
  const auto past_it = [&](int step, int32_t node) {
    const std::vector<int>& doors = w.steps[static_cast<size_t>(step)].doors;
    for (int32_t n = node, p = w.search.prev(n); p >= 0; n = p, p = w.search.prev(n)) {
      const sb::NavLink* l = sb::pilot_parts::link_of(g, p, n);
      if (l != nullptr && std::find(doors.begin(), doors.end(), l->mover) != doors.end())
        return false;
    }
    return true;
  };
  if (const int stop = brief < 0 && brief_look < 0 ? way_chart_step(w, f, t, leads, past_it) : -1;
      stop >= 0)
    first = stop;
  if (way_chart_wades(w, f, nav, from, t)) {
    w.boxed = true;
    w.boxed_at = t;
  }
  // The lift on the way to it called first (city3's to the upper hall, stood on for five minutes
  // with its button unpressed beside it: the data CD up there was the chart's next stop).
  if (first >= 0 && !calling) pick = first;
  if (brief_look >= 0) pick = -1;  // looked into while it stands open
  if (w.complete && w.toured && left_to_do && !me_trapped && w.out < 0 && !calling && first < 0 &&
      brief_look < 0) {
    const auto open_now = [&](int32_t stop) {
      // A monster in a trap (map_nav.hpp: a pool dropped into with no way back) is no stop of the
      // tour while he is out of it.
      if (stop < 0) {
        for (const auto& [e, n] : preys)
          if (e == -1 - stop) return !me_trapped && trapped_in(n) ? -1 : n;
        return -1;
      }
      const WayStep& st = w.steps[static_cast<size_t>(stop)];
      if (way_exit(st)) return st.node >= 0 && reach(st.node) ? st.node : -1;
      // A car's button is the way out (pressed on the way to the exit, after the rest): a tour
      // that took it with monsters left rode him out of base2 on his way back through it.
      if (st.done || st.ever || t < st.left_until || st.node < 0 || !reach(st.node) || no_key(st) ||
          st.drains || st.dooms || (!me_trapped && trapped_in(st.node)) || carries(st) ||
          held_step(st) || (st.kind == WayKind::secret && way_leaps_harm(w, g, st.node)))
        return -1;
      for (const int c : st.covers)
        if (!locked_moved(w, s, static_cast<size_t>(c))) return -1;
      return st.node;
    };
    bool first_gone = w.tour.order.empty();
    if (!first_gone) {
      const int32_t s0 = w.tour_stops[static_cast<size_t>(w.tour.order.front() - 1)];
      first_gone = open_now(s0) < 0 || (s0 >= 0 && way_exit(w.steps[static_cast<size_t>(s0)]));
    }
    if (t >= w.tour_at || first_gone) {
      w.tour_at = t + kWayTour_s;
      w.tours++;
      // The stops: the nearest kWayTourMax open, then the nearest exit last.
      std::vector<std::pair<double, int32_t>> near;
      for (size_t k = 0; k < w.steps.size(); k++) {
        if (way_exit(w.steps[k])) continue;
        const int32_t n = open_now(static_cast<int32_t>(k));
        if (n >= 0) near.push_back({w.search.cost(n), static_cast<int32_t>(k)});
      }
      for (const auto& [e, n] : preys) near.push_back({w.search.cost(n), -1 - e});
      std::sort(near.begin(), near.end());
      if (near.size() > static_cast<size_t>(kWayTourMax)) near.resize(kWayTourMax);
      w.tour_stops.clear();
      w.tour_nodes.clear();
      for (const auto& [c, stop] : near) {
        w.tour_stops.push_back(stop);
        w.tour_nodes.push_back(open_now(stop));
      }
      int32_t out = -1;
      for (size_t k = 0; k < w.steps.size(); k++) {
        const WayStep& st = w.steps[k];
        if (!way_exit(st) || st.revisit || st.node < 0 || !reach(st.node) || t < st.left_until)
          continue;
        if (out < 0 ||
            w.search.cost(st.node) < w.search.cost(w.steps[static_cast<size_t>(out)].node))
          out = static_cast<int32_t>(k);
      }
      if (out >= 0) {
        w.tour_stops.push_back(out);
        w.tour_nodes.push_back(w.steps[static_cast<size_t>(out)].node);
      }
      const int32_t n = static_cast<int32_t>(w.tour_stops.size());
      const size_t row = static_cast<size_t>(n) + 1;
      w.tour_cost.assign(row * row, ge::ai::kUnreached);
      w.tour_cost[0] = 0;
      for (int32_t j = 0; j < n; j++)
        w.tour_cost[static_cast<size_t>(j) + 1] =
            w.search.cost(w.tour_nodes[static_cast<size_t>(j)]);
      for (int32_t i = 0; i < n; i++) {
        reach_past(g, w.tour_nodes[static_cast<size_t>(i)], w.barred, w.node_door,
                   f.bot.pilot.pilot.set.jumper, w.tour_search, &w);
        for (int32_t j = 0; j < n; j++) {
          const int32_t to = w.tour_nodes[static_cast<size_t>(j)];
          if (w.tour_search.reached(to))
            w.tour_cost[(static_cast<size_t>(i) + 1) * row + static_cast<size_t>(j) + 1] =
                w.tour_search.cost(to);
        }
      }
      tour_plan(w.tour, w.tour_cost, n, {}, out >= 0 ? n : 0);
      // The monster he is on stays first: a tour worked out again mid-fight sent him to the next
      // nearest with the last one's health half gone.
      if (w.prey >= 0)
        for (size_t k = 0; k < w.tour.order.size(); k++)
          if (w.tour_stops[static_cast<size_t>(w.tour.order[k] - 1)] == -1 - w.prey) {
            std::rotate(w.tour.order.begin(), w.tour.order.begin() + static_cast<std::ptrdiff_t>(k),
                        w.tour.order.begin() + static_cast<std::ptrdiff_t>(k) + 1);
            break;
          }
    }
    for (const int32_t k : w.tour.order) {
      const int32_t stop = w.tour_stops[static_cast<size_t>(k - 1)];
      if (stop >= 0 && way_exit(w.steps[static_cast<size_t>(stop)])) break;
      const int32_t n = open_now(stop);
      if (n < 0) continue;
      if (stop >= 0) {
        pick = stop;
        toured = 1;
      } else {
        prey = -1 - stop;
        prey_node = n;
        prey_c = w.search.cost(n);
        toured = 2;
      }
      break;
    }
  }
  // One he has hurt and that is still close is finished before anything else is gone for.
  if (wounded >= 0 && first < 0 && brief_look < 0 && !calling) {
    prey = preys[static_cast<size_t>(wounded)].first;
    prey_node = preys[static_cast<size_t>(wounded)].second;
    prey_c = wounded_c;
    toured = 2;
  }
  // (`complete`) The nearest monster alive when it is nearer than the step (or the tour's next).
  const bool chase =
      calling || brief >= 0 || brief_look >= 0 ? false
      : toured                                 ? toured == 2
                                               : (w.complete || pick < 0) && prey >= 0 &&
                     (pick < 0 || way_exit(w.steps[static_cast<size_t>(pick)]) || prey_c < best);
  if (chase) pick = -1;
  way_waits_ride(w, f.bot.pilot.pilot, self, t);
  // Its time in all, over every spell he chased it: one he keeps turning to between others (e2m6's
  // monster past the pool's bridges, the plat out of the water between) restarts the clock below
  // each time and was chased for the whole map.
  // ONE HE IS HURTING is no waste of time: a hell knight's 250 or a fiend's 300 take a shotgun
  // half a minute, and both clocks stopped it at 16 left and went to the next (e4m5: 8 of 75 in
  // the whole map). Each plan its health fell since the last, the clocks start again.
  bool hurting = false;
  if (chase && prey >= 0 && prey < s.sv.num_edicts) {
    const float hp = s.sv.edicts[static_cast<size_t>(prey)].health;
    hurting = prey == w.prey && hp < w.prey_hp;
    w.prey_hp = hp;
  }
  bool spent = false;
  if (chase && prey >= 0 && static_cast<size_t>(prey) < w.prey_spent.size()) {
    double& sp = w.prey_spent[static_cast<size_t>(prey)];
    if (hurting) sp = 0;
    // The time since it was last chased, when that was this one a moment ago: one he turns to and
    // from every plan (jail1's infantry behind the bars, an explore between) is chased all along.
    sp += way_prey_run(w.prey_tick, w.prey_last, prey, t);
    spent = sp > kWayPreySpent_s;
    if (spent) sp = 0;
  }
  if (chase) {
    // The fish share one clock, whichever he turns to: none of them seen from the shore.
    if (wet_at(sb::nav_nearest(g, s.sv.edicts[static_cast<size_t>(prey)].origin)))
      w.wet_spent = hurting ? 0 : w.wet_spent + way_prey_run(w.prey_tick, prey, prey, t);
    w.prey_tick = t;
    w.prey_last = prey;
  }
  const auto leave_prey = [&](int left) { way_leave_prey(w, preys, left, t); };
  if (!spent && (!chase || prey != w.prey || hurting)) {
    w.prey = chase ? prey : -1;
    w.prey_since = t;
  } else if (spent || t - w.prey_since > kWayGiveUp_s) {
    w.prey = prey;
    // Gone for this long and still alive: left for a while, and for good after kWayTries.
    leave_prey(prey);
    w.stats.left++;
    w.prey = -1;
    w.plan_at = -1;
  }
  // (`complete`) STOOD STILL: no further than kWayStill in kWayStill_s with a step or a monster to
  // go to (a ledge his route cannot leave, a pack of monsters behind bars he keeps switching
  // between, each new one restarting its own clock): what he is on is left like any step, and
  // the tour is worked out again without it.
  // The clock runs on through a plan with nothing chosen (a fish out of reach of every node a
  // moment, then back): only moving off sets it again.
  // At the end of his route with nothing coming of it, he waits for nothing: a third of the time.
  const double still_s =
      f.bot.pilot.pilot.mode == sb::PilotMode::arrived ? kWayStillThere_s : kWayStill_s;
  if (w.complete && (w.still_since < 0 || hurting || dist(self, w.still_at) > kWayStill)) {
    w.still_at = self;
    w.still_since = t;
  } else if (w.complete &&
             (chase || (pick >= 0 && !way_exit(w.steps[static_cast<size_t>(pick)])))) {
    // One picked only now has not kept him standing (e1m2's key, 90 units off, was left the moment
    // it was picked for the time he had stood at the trigger before it): its own time, once.
    WayStep* fresh = !chase && pick != w.step ? &w.steps[static_cast<size_t>(pick)] : nullptr;
    if (t - w.still_since > still_s && fresh != nullptr && !fresh->stood_for) {
      fresh->stood_for = true;
      w.still_since = t;
    } else if (t - w.still_since > still_s) {
      w.still_since = t;
      w.stats.left++;
      w.stats.stood++;
      if (chase) {
        leave_prey(prey);
        w.prey = -1;
      } else if (w.arm_ent >= 0 && static_cast<size_t>(w.arm_ent) < w.arm_left.size() &&
                 w.arm_left[static_cast<size_t>(w.arm_ent)] == 0) {
        // Off to a gun or a box first, and stopped on the way there: the box is what he cannot
        // come to, not the step (bunk1: one in a pit under a floor left him without the button by
        // the pit's rim, the way on, for two minutes).
        w.arm_left[static_cast<size_t>(w.arm_ent)] = 1;
        w.arm_ent = -1;
      } else if (w.tend_ent >= 0 && static_cast<size_t>(w.tend_ent) < w.arm_left.size()) {
        // The same for what he went to take before walking on (command's dropped rockets, stood on
        // and not his: the chart's next stop was left for them, and he went back the way he came).
        w.arm_left[static_cast<size_t>(w.tend_ent)] = 1;
        w.tend_ent = -1;
      } else {
        WayStep& st = w.steps[static_cast<size_t>(pick)];
        st.left_until = ++st.tries >= kWayTries ? kWayForever : t + kWayRetry_s;
        if (st.tries >= kWayTries) {
          w.stats.given_up++;
          st.given_from = from;
        }
        if (w.log) say_way(w, f, g, s, me, self, st.node, "stood still: left");
        pick = -1;
      }
      w.tour.order.clear();
      w.plan_at = -1;
    }
  }
  // A jump missed twice is never planned again by the pilot, but the way search
  // still counts on it: on e3m5 the one jump up to the top floor's far side, missed twice early,
  // left every place there a goal with no route and him standing still for minutes. With no
  // route to what he is on for kWayForgive_s, the jumps he gave up on are given another try. So
  // are the doors he waited at too long: they are planned round until his next goal, and with his
  // goal the same one all along they were for good (e3m3: 12 minutes beside an open door).
  // Tried again and missed again he waits kWayNoRoute_s: sooner, a stand no jump gets him out of
  // held him all map long (e3m3's step by the shot door, waited out till a partner shoots it).
  {
    sb::Pilot& pp = f.bot.pilot.pilot;
    const bool no_route = pp.mode == sb::PilotMode::idle && pp.route.size() < 2;
    const bool kept = !pp.failed.empty() || !pp.cut.empty() || pp.barred[0] >= 0;
    if (!no_route || !kept) {
      w.stuck_since = -1;
    } else if (w.stuck_since < 0) {
      w.stuck_since = t;
    } else if (t - w.stuck_since >
               (t - w.forgiven_at < kWayForgiveAgain_s ? kWayNoRoute_s : kWayForgive_s)) {
      w.forgiven_at = t;
      sb::pilot_forgive(pp, from, pp.goal);
      f.goal_node = -1;  // given to the pilot again, though it is the goal he already has
      w.stats.forgiven++;
      w.stuck_since = -1;
    }
  }
  // An exit the pilot finds no way to (one his way search takes that his routes do not) is left
  // like any other step, but after kWayNoRoute_s with no route rather than kWayGiveUp_s: the walk
  // to an exit is often longer than that.
  if (pick >= 0 && pick == w.step && way_exit(w.steps[static_cast<size_t>(pick)])) {
    const sb::Pilot& pp = f.bot.pilot.pilot;
    const bool no_route = pp.mode == sb::PilotMode::idle && pp.route.size() < 2;
    if (!no_route) {
      w.no_route_since = -1;
    } else if (w.no_route_since < 0) {
      w.no_route_since = t;
    } else if (t - w.no_route_since > kWayNoRoute_s) {
      w.steps[static_cast<size_t>(pick)].left_until = t + kWayRetry_s;
      if (w.log) say_way(w, f, g, s, me, self, w.steps[static_cast<size_t>(pick)].node, "left");
      w.stats.left++;
      w.no_route_since = -1;
      pick = -1;
    }
  }
  // (`complete`) The lightning boss's buttons before anything else while he lives.
  if (w.complete && t < w.complete_until)
    for (const int b : {way_bolt_pick(w, s), way_rift_pick(w, s)})
      if (b >= 0) {
        pick = b;
        w.steps[static_cast<size_t>(b)].done = false;
      }
  if (pick != w.step) {
    w.step = pick;
    w.step_since = t;
    // A step is given kWayGiveUp_s past twice the walk to it: base3's key lock, 40 s across the
    // map, was left 25 s into the walk a few seconds short of it.
    const int32_t at = pick >= 0 ? w.steps[static_cast<size_t>(pick)].node : -1;
    w.step_for = kWayGiveUp_s + (at >= 0 && w.search.reached(at) ? 2 * w.search.cost(at) : 0);
  } else if (w.log && pick >= 0 && way_exit(w.steps[static_cast<size_t>(pick)]) &&
             t - w.step_since > kWayGiveUp_s && w.stats.plans % 40 == 0) {
    say_way(w, f, g, s, me, self, w.steps[static_cast<size_t>(pick)].node, "on the exit");
  } else if (pick >= 0 && !way_exit(w.steps[static_cast<size_t>(pick)]) &&
             t - w.step_since > w.step_for) {
    WayStep& st = w.steps[static_cast<size_t>(pick)];
    st.left_until = t + kWayRetry_s;  // left for a while
    if (w.complete && ++st.tries >= kWayTries) {
      st.left_until = kWayForever;  // and for good
      st.given_from = from;
      w.stats.given_up++;
    }
    if (w.log) say_way(w, f, g, s, me, self, st.node, "left");
    w.stats.left++;
    w.step = -1;
    w.plan_at = -1;
  }
  // (`complete`) No shot left with monsters to kill: the nearest gun or ammunition he can fire,
  // unless a step to take first (a blast weapon on a zombie map) is already his.
  const bool takes_first = w.step >= 0 && w.steps[static_cast<size_t>(w.step)].first;
  const auto shot_at = [&](int step) {
    if (step < 0) return false;
    const WayStep& st = w.steps[static_cast<size_t>(step)];
    return st.kind == WayKind::button && f.button_spots[static_cast<size_t>(st.button)].shoot;
  };
  const bool to_shoot = shot_at(w.step);
  // What a button is shot with is not spent on the way to it (e4m8: he came into the pit under the
  // sinking floor with his last shell gone at a knight, and no more to be had; e2m2: shut in with
  // the shambler, whose hall only a shot at the wall opens, he spent it all on him).
  f.keep_shots = way_shoots_ahead(w, shot_at);
  // Fetched before the chart's stop ahead of one to shoot: past it there may be none (e4m8's floor
  // sinks into a pit that only the shot at a button opens: ten minutes there with empty guns).
  const bool shoots_next = !to_shoot && way_chart_shoots_next(w, shot_at);
  // (Nothing is fetched with the place about to blow up: biggun's health box took six seconds of
  // the twenty-two.)
  int32_t arm = takes_first || doomed ? -1
                                      : way_arm(w, f, s, stats_now, dry_left || !preys.empty(),
                                                to_shoot || shoots_next, t, reach);
  // Nor fetched for a button behind a door that shuts again: it is shut before he is back with the
  // shells (e4m5: past the door's trigger on his way out he turned round for them each time, ten
  // times over, to where the door was shut again and the way out came first).
  const bool gone_by_then = to_shoot && arm >= 0 && brief >= 0 && w.step == brief;
  if (gone_by_then) arm = -1;
  // Nothing in hand that hits it from where he would stand, nor any such gun or ammunition in
  // reach: left for a while and the rest of the map done first (a gate over a gap: he stood there
  // with an empty shotgun, swinging the axe at it).
  if (to_shoot && arm < 0) way_axe_place(w, f, g, stats_now, w.steps[static_cast<size_t>(w.step)]);
  if (to_shoot && arm < 0 &&
      (gone_by_then || way_out_of_shot(f, stats_now, w.steps[static_cast<size_t>(w.step)]))) {
    w.steps[static_cast<size_t>(w.step)].left_until = t + kWayRetry_s;
    w.stats.left++;
    w.step = -1;
    w.plan_at = -1;
  }
  // Hurt or short of something with nobody about: what lies near is taken before he walks on.
  // Not with a wounded one still close, unless he is weak himself.
  const bool finishing =
      wounded >= 0 && w.prey >= 0 && fighter_parts::strength(stats_now) >= kWayFinishFit;
  // Nor while he goes to call the lift he waits for: bunk1's, up to a health box, was waited for by
  // its unpressed button for fourteen seconds a box, one box after another.
  const bool calls = w.calling >= 0 && w.step == w.calling;
  const int32_t tend = arm >= 0 || takes_first || finishing || doomed || calls
                           ? -1
                           : way_tend(w, f, s, stats_now, t, reach);
  const int32_t was = f.objective;
  f.bearer = way_bears(w, w.prey) ? w.prey : -1;
  // Something to do is no idle time (`way_idle`).
  if (arm >= 0 || tend >= 0 || w.step >= 0 || w.prey >= 0)
    w.idle_since = way_idle(w.idle_since, true, t);
  if (arm >= 0) {
    w.kind = WayKind::arm;
    f.objective = arm;
  } else if (tend >= 0) {
    w.kind = WayKind::tend;
    f.objective = tend;
  } else if (w.step >= 0) {
    const WayStep& st = w.steps[static_cast<size_t>(w.step)];
    w.kind = st.kind;
    f.objective = st.node;
  } else if (w.prey >= 0) {
    w.kind = WayKind::monster;
    f.objective = prey_node;
  } else {
    w.kind = WayKind::explore;
    // The nearest place not seen by the way there; one he spends kWayGiveUp_s on without
    // seeing it (and what lies about it) counts as seen.
    if (w.explore >= 0 && f.objective == w.explore && !w.seen[static_cast<size_t>(w.explore)] &&
        t - w.explore_since > kWayGiveUp_s) {
      const sh::Vec3f there = g.nodes[static_cast<size_t>(w.explore)].origin;
      if (w.log) say_way(w, f, g, s, me, self, w.explore, "given up");
      for (size_t n = 0; n < g.nodes.size(); n++)
        if (dist(g.nodes[n].origin, there) < kWaySeen) w.seen[n] = 1;
      w.stats.left++;
    }
    // He keeps to the place he chose while it is unseen and still reached: the nearest by the
    // way there changes as he moves (a river's swim nodes and its banks' floor nodes take turns),
    // and choosing again each plan swapped two places for minutes, the give-up's clock started
    // again at every swap so that neither was ever given up.
    int32_t far = -1;
    double far_c = 0;
    if (brief_look >= 0 && brief_look != w.explore) {
      w.explore = brief_look;
      w.explore_since = t;
    }
    const bool keep = w.explore >= 0 && !w.seen[static_cast<size_t>(w.explore)] &&
                      reach(w.explore) && !no_place(static_cast<size_t>(w.explore));
    if (keep) far = w.explore;
    for (size_t n = 0; !keep && n < g.nodes.size(); n++) {
      if (w.seen[n] || !reach(static_cast<int32_t>(n))) continue;
      if (no_place(n)) continue;
      const double c = w.search.cost(static_cast<int32_t>(n));
      if (far < 0 || c < far_c) {
        far = static_cast<int32_t>(n);
        far_c = c;
      }
    }
    // A plan that finds nothing to reach keeps the place he chose and its clock: a door shutting
    // and opening (jail1's) took the place in and out of reach each plan, and choosing it again
    // after every gap started the clock again, so it was never given up.
    if (far != w.explore && far >= 0) {
      w.explore = far;
      w.explore_since = t;
    }
    f.objective = far;
    // Nothing left to do from where he stands for kWayIdle_s (out of a pool onto a ledge whose
    // doors only open from the other side): back into the water, where the swim field leads him
    // out to the map's main part.
    w.idle_since = way_idle(w.idle_since, far >= 0, t);
    // The map walked (nothing to explore for kWayIdle_s, not only the first plan's empty search,
    // which on hipend sent him at its boss from a spot in the first second): the monsters off the
    // graph are shot from spots.
    if (far < 0 && w.idle_since >= 0 && t - w.idle_since > kWayIdle_s) w.spots_on = true;
    // Nothing to reach for as long with the map not done: boxed in by the graph (its jumps reach
    // only 224 across), and the runner looks for longer ways out (`way_break_out`).
    if (far < 0 && w.idle_since >= 0 && t - w.idle_since > kWayBoxedIdle_s &&
        t - w.boxed_at > kWayBoxed_s) {
      w.boxed = true;
      w.boxed_at = t;
    }
    // (`complete`) Nothing at all to do for kWayIdle_s: what was left for a while is tried again
    // now rather than at its time (e1m1's lift button, pressed once, left while its car stood at
    // the top: the rest of the map lay below it, and he stood up there for a minute and a half).
    if (w.complete && far < 0 && w.idle_since >= 0 && t - w.idle_since > kWayIdle_s &&
        t >= w.hopeful_until + kWayIdle_s) {
      bool any = false;
      for (WayStep& st : w.steps)
        if (st.left_until > t && st.left_until < kWayForever) {
          st.left_until = -1;
          any = true;
        } else if (way_forgive(st, g, from)) {
          any = true;
          w.stats.forgiven_steps++;
        }
      for (double& until : w.prey_left)
        if (until > t && until < kWayForever) {
          until = -1;
          any = true;
        }
      for (WayStep& st : w.steps)  // and a lift's button, pressed once, again
        if (st.kind == WayKind::button && st.ever && !st.done) {
          st.ever = false;
          st.presses = 0;
          st.again = true;
          any = true;
        }
      // And for a while the doors are taken as open (a plat or a lift he rode that the plan holds
      // shut at rest, the way back down past it): his routes find out whether they are.
      // (The idle clock runs on: the swim back out of a pool below still comes at its time.)
      w.hopeful_until = t + kWayHopeful_s;
      w.plan_at = -1;
      w.stats.retried += any ? 1 : 0;
      w.stats.hopeful++;
      // Boxed in as much: the hope's routes keep the idle clock from ever reaching kWayBoxedIdle_s
      // (e1m8's floor under the bars, hoped open every 25 s for eleven minutes), so the longer ways
      // out are looked for now too.
      if (t - w.boxed_at > kWayBoxed_s) {
        w.boxed = true;
        w.boxed_at = t;
      }
    }
    // Out of the water on the far side: the swim back is over.
    if (w.out >= 0 && !w.trapped[static_cast<size_t>(from >= 0 ? from : 0)] &&
        s.world.entities[static_cast<size_t>(me)].waterlevel == 0) {
      w.out = w.dive = -1;
      w.idle_since = -1;
    }
    // Swimming with nothing reached (a pool whose way out his graph does not hold: `end`'s
    // start, chasing a fish into it): to the nearest bank there is, straight across the water.
    if (w.out < 0 && far < 0 && t - w.idle_since > kWayIdle_s &&
        s.world.entities[static_cast<size_t>(me)].waterlevel >= 2 && !nav.entries.empty()) {
      float best_d = 0;
      for (size_t k = 0; k < nav.entries.size(); k++) {
        const float d = dist(g.nodes[static_cast<size_t>(nav.entries[k].to)].origin, self);
        if (w.out < 0 || d < best_d) {
          w.out = static_cast<int>(k);
          best_d = d;
        }
      }
      w.dive = w.out;
      w.trapped.assign(g.nodes.size(), 0);
    }
    if (w.out < 0 && far < 0 && from >= 0 && t - w.idle_since > kWayIdle_s) {
      // The way in: the entry nearest by the way there; the way out: the entry on the far side
      // (one whose land he cannot walk to) nearest the way in.
      w.trapped.assign(g.nodes.size(), 0);
      for (size_t n = 0; n < g.nodes.size(); n++)
        w.trapped[n] = w.search.reached(static_cast<int32_t>(n)) ? 1 : 0;
      double best_c = 0;
      for (size_t k = 0; k < nav.entries.size(); k++) {
        const int32_t a = nav.entries[k].from;
        if (!w.search.reached(a)) continue;
        if (w.dive < 0 || w.search.cost(a) < best_c) {
          w.dive = static_cast<int>(k);
          best_c = w.search.cost(a);
        }
      }
      if (w.dive >= 0) {
        const sh::Vec3f in =
            g.nodes[static_cast<size_t>(nav.entries[static_cast<size_t>(w.dive)].to)].origin;
        float best_d = 0;
        for (size_t k = 0; k < nav.entries.size(); k++) {
          if (w.trapped[static_cast<size_t>(nav.entries[k].from)]) continue;
          const float d = dist(g.nodes[static_cast<size_t>(nav.entries[k].to)].origin, in);
          if (w.out < 0 || d < best_d) {
            w.out = static_cast<int>(k);
            best_d = d;
          }
        }
        if (w.out < 0) w.dive = -1;
      }
    }
    if (w.out >= 0) f.objective = nav.entries[static_cast<size_t>(w.dive)].from;
  }
  // Nor over a pit that kills with a monster shooting at him: that one first.
  if (const int32_t stand = way_shoot_first(w, f, g, s, me, t); stand >= 0) f.objective = stand;
  // A wall that kills coming down his hall: out of it first, whatever he was on.
  if (const int32_t beside = way_refuge(
          g, s, me, [&](int32_t n) { return w.search.cost(n); },
          [&](int32_t n) { return w.search.prev(n); });
      beside >= 0)
    f.objective = beside;
  if (w.log && (f.objective != was || w.stats.plans % 40 == 0)) {
    char line[256];
    const sh::Vec3f at =
        f.objective >= 0 ? g.nodes[static_cast<size_t>(f.objective)].origin : sh::Vec3f{};
    std::snprintf(line, sizeof line,
                  "%7.1f s at %5.0f %5.0f %4.0f w%d: %s %s to %5.0f %5.0f %4.0f "
                  "(%zu shut",
                  t, self.x, self.y, self.z,
                  static_cast<int>(s.world.entities[static_cast<size_t>(me)].waterlevel),
                  way_kind_name(w.kind),
                  w.step >= 0 ? w.steps[static_cast<size_t>(w.step)].name.c_str() : "", at.x, at.y,
                  at.z, w.barred.size());
    std::string said = line;
    if (w.barred.size() <= kShutNamed)
      for (const int b : w.barred) said += " #" + std::to_string(b);
    said += ")";
    if (w.kind == WayKind::button && w.step >= 0) said += way_doors_note(w, s);
    if (w.kind == WayKind::monster) said += way_prey_note(w, f, s, me);
    w.log->push_back(said);
  }
  w.stats.by_kind[static_cast<int>(w.kind)]++;
}

double way_prey_run(double tick, int last, int prey, double t) {
  return tick >= 0 && prey == last && t - tick < kWayPreyGap_s ? t - tick : 0;
}

bool way_ride_replans(Vec3f borne, bool carried, double since) {
  if (borne.x != 0 || borne.y != 0) return false;
  return since >= (carried && borne.z == 0 ? kWayStands_s : kWayRide_s);
}

void way_wet_kill(WayThrough& w, const ge::shooterbots::BotView& s) {
  if (w.prey_last > 0 && w.prey_last < s.sv.num_edicts &&
      s.sv.edicts[static_cast<size_t>(w.prey_last)].health <= 0)
    w.wet_spent = 0;
}

bool way_note_wound(WayThrough& w, int e, float health) {
  if (static_cast<size_t>(e) >= w.prey_full.size()) return false;
  float& full = w.prey_full[static_cast<size_t>(e)];
  full = std::max(full, health);
  return health < full;
}

}  // namespace ge::shooterbots
