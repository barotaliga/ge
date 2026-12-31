// Quake II's movers: the moves, the push and what blocks it, doors, buttons, plats and trains,
// an arrival and a mover's think (q2_map.hpp states the rules).
//
// ge:summary Quake II's movers: plain and accelerated moves, the push, doors, buttons, plats,
// ge:summary trains
// ge:keywords q2 func-door func-button func-plat func-train plain-move accelerated-move mover-push
// ge:keywords crush
// ge:skill shooter
// ge:test tests/shooters_edge_q2_map_test.cpp
#include "shooters_edge/games/q2/server/q2_map_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q2_map;

namespace detail::q2_map {

// ---- The moves ----

// Sets mover `e` going to `dest`; `arrive` runs when it gets there (q2-movers.md § The plain
// move, § The accelerated move).
void begin_move(Q2Entity& e, sh::Vec3f dest, int arrive) {
  e.arrive = arrive;
  e.moved = true;
  e.split = false;
  sh::begin_move(e, dest, kFrame);
}

// Sets turning mover `e` turning to `dest` (q2-movers.md § The angular plain move).
void begin_turn(Q2Entity& e, sh::Vec3f dest, int arrive) {
  e.arrive = arrive;
  e.moved = true;
  e.split = false;
  sh::begin_turn(e, dest, kFrame);
}

// A mover's step after a frame's push: the shooter plugin's motion (shooter/mover_motion.hpp).
void step_move(Q2Server& s, Q2Entity& e) {
  if (e.arrive == kNoAct) return;
  if (sh::step_motion(e, e.turns, kFrame) == sh::MotionStep::arrived) arrived(s, e);
}

// ---- The push ----

// Whether a box at `at` is inside mover `e`'s own brushes where it now stands (its box alone is far
// larger than a turned or an L-shaped mover: a thing beside a fan is not in the fan). `mask` is
// what stops the box: a mover's front may be a clip brush only players meet (mine4's drill), and
// one that misses it runs into him and holds him there for good.
bool in_mover(const Q2Server& s, const Q2Entity& e, sh::Vec3f at, sh::Vec3f mins, sh::Vec3f maxs,
              int32_t mask) {
  if (!brush(e) || e.modelindex <= 0) return true;  // a model's box is all it has
  sh::Vec3f p = at - e.origin;
  if (sh::turned(e.angles)) p = to_local(p, e.angles);
  const float a[3] = {p.x, p.y, p.z};
  const float lo[3] = {mins.x, mins.y, mins.z}, hi[3] = {maxs.x, maxs.y, maxs.z};
  const ge::bsp::Trace t = s.tracer->trace(a, a, lo, hi, mask, uint32_t(e.modelindex));
  return t.start_solid || t.all_solid;
}

// What is not alive in mover `e`'s way after its push by `move` (from `from`, `from_angles`): the
// items, the dropped items, the bodies and the pieces lying on its top ride it, and those its box
// now holds are pushed along; one with no room there is crushed and blows apart.
void push_things(Q2Server& s, const Q2Entity& e, sh::Vec3f move, sh::Vec3f from,
                 sh::Vec3f from_angles) {
  const sh::Vec3f lo = abs_min(e), hi = abs_max(e);
  const float top = hi.z - move.z;  // the mover's top before the push
  const bool turning =
      e.angles.x != from_angles.x || e.angles.y != from_angles.y || e.angles.z != from_angles.z;
  const auto shove = [&](sh::Vec3f& at, sh::Vec3f mins, sh::Vec3f maxs) {
    const sh::Vec3f blo = at + mins, bhi = at + maxs;
    const bool rider =
        std::abs(blo.z - top) <= 1 && blo.x < hi.x && bhi.x > lo.x && blo.y < hi.y && bhi.y > lo.y;
    if (!rider && (!overlap(blo, bhi, lo, hi) || !in_mover(s, e, at, mins, maxs))) return true;
    const sh::Vec3f to =
        turning ? e.origin + to_world(to_local(at - from, from_angles), e.angles) : at + move;
    const sh::Vec3f probe = to + sh::Vec3f{0, 0, 0.25f};  // a rider rests on the top it touches
    const ge::classic::Q2Trace t =
        map_trace(s, probe, mins, maxs, probe, sh::kSqSolid | sh::kSqWindow, -1);
    if (t.start_solid || t.all_solid) {
      effect(s, "te_explosion1", at);
      return false;
    }
    at = to;
    return true;
  };
  const sh::Vec3f item_lo{-15, -15, -15}, item_hi{15, 15, 15};
  for (Q2Entity& it : s.entities)
    if (it.item >= 0 && !it.gone && !it.hidden && !shove(it.origin, item_lo, item_hi))
      it.gone = true;
  for (Q2Drop& d : s.drops)
    if (d.live && !shove(d.origin, item_lo, item_hi)) d.live = false;
  for (Q2Body& b : s.bodies)
    if (b.live && !shove(b.origin, {-16, -16, -24}, {16, 16, -8})) b.live = false;
  for (Q2Gib& g : s.gibs)
    if (g.live && g.resting && !shove(g.origin, {}, {})) g.live = false;
}

// Pushes mover `e` by `move`: its riders and the players and monsters (and corpses) in its way
// move with it. Returns the slot that blocked it (the push undone), a monster that did as -2 - its
// entity, or -1.
int push(Q2Server& s, Q2Entity& e, sh::Vec3f move, sh::Vec3f turn, bool stop_type) {
  const sh::Vec3f from = e.origin, from_angles = e.angles;
  const bool turning = turn.x != 0 || turn.y != 0 || turn.z != 0;
  e.origin = from + move;
  e.angles = from_angles + turn;
  const sh::Vec3f lo = abs_min(e), hi = abs_max(e);
  const int row = map_row(index_of(s, e));
  int32_t before[sh::kMaxClients][3];
  bool moved[sh::kMaxClients] = {}, turned[sh::kMaxClients] = {};
  int16_t was_yaw[sh::kMaxClients] = {};
  const float yaw = turn.y;  // a rider's yaw delta gains the turn's degrees as its own units
  for (int i = 0; i < sh::kMaxClients; i++) {
    if (!s.clients[i].active || s.clients[i].spectator) continue;
    Q2Player& p = s.players[i];
    const sh::Vec3f at = unpack(p.move.origin);
    const bool rider = p.ground == row;
    // One beside it is pushed only from inside its brushes (its box holds a turned mover's sweep).
    if (!rider && (!overlap(at + p.mins, at + p.maxs, lo, hi) ||
                   !in_mover(s, e, at, p.mins, p.maxs, player_mask(p))))
      continue;
    const bool fit_after = !stop_type || rider;
    sh::Vec3f to = at + move;
    if (turning)  // carried round the origin
      to = e.origin + to_world(to_local(at - from, from_angles), e.angles);
    if (fit_after && fits(s, p, to)) {
      for (int k = 0; k < 3; k++) before[i][k] = p.move.origin[k];
      pack(p.move.origin, to);
      moved[i] = true;
      if (!rider) p.ground = -1;
      if (turn.y != 0) {  // barely turns: degrees counted as 65536ths of a turn, truncated
        was_yaw[i] = p.move.delta_angles[1];
        const float sum = float(p.move.delta_angles[1]) + yaw;
        p.move.delta_angles[1] = static_cast<int16_t>(static_cast<int>(sum));
        p.view_angles.y += float(p.move.delta_angles[1] - was_yaw[i]) * (360.0f / 65536);
        turned[i] = true;
      }
      continue;
    }
    if (fits(s, p, at)) continue;              // fits where he was: left there
    for (int j = 0; j < sh::kMaxClients; j++)  // blocked: everything back
      if (moved[j])
        for (int k = 0; k < 3; k++) s.players[j].move.origin[k] = before[j][k];
    for (int j = 0; j < sh::kMaxClients; j++)
      if (turned[j]) {
        s.players[j].view_angles.y -=
            float(s.players[j].move.delta_angles[1] - was_yaw[j]) * (360.0f / 65536);
        s.players[j].move.delta_angles[1] = was_yaw[j];
      }
    e.origin = from;
    e.angles = from_angles;
    return i;
  }
  // The monsters and corpses: a rider standing on its top, or a box in its way.
  std::vector<std::pair<int, sh::Vec3f>> carried;
  for (const Q2Monster& m : s.monsters) {
    Q2Entity& b = s.entities[size_t(m.entity)];
    if (b.gone || !b.box) continue;
    const sh::Vec3f blo = b.origin + b.mins, bhi = b.origin + b.maxs;
    const float top = hi.z - move.z;  // the mover's top before the push
    const bool rider = m.on_ground && std::abs(blo.z - top) <= 1 && blo.x < hi.x && bhi.x > lo.x &&
                       blo.y < hi.y && bhi.y > lo.y;
    if (!rider &&
        (!overlap(blo, bhi, lo, hi) || !in_mover(s, e, b.origin, b.mins, b.maxs, kBodyMask)))
      continue;  // beside it, as a player is (biggun's guards by the turning gun)
    sh::Vec3f to = b.origin + move;
    if (turning) to = e.origin + to_world(to_local(b.origin - from, from_angles), e.angles);
    if ((!stop_type || rider) && fits_body(s, b, m.entity, to)) {
      carried.emplace_back(m.entity, b.origin);
      b.origin = to;  // swung round, never turned
      continue;
    }
    if (fits_body(s, b, m.entity, b.origin)) continue;  // fits where it was: left there
    for (const auto& [n, was] : carried) s.entities[size_t(n)].origin = was;
    for (int j = 0; j < sh::kMaxClients; j++)  // blocked: everything back
      if (moved[j])
        for (int k = 0; k < 3; k++) s.players[j].move.origin[k] = before[j][k];
    for (int j = 0; j < sh::kMaxClients; j++)
      if (turned[j]) {
        s.players[j].view_angles.y -=
            float(s.players[j].move.delta_angles[1] - was_yaw[j]) * (360.0f / 65536);
        s.players[j].move.delta_angles[1] = was_yaw[j];
      }
    e.origin = from;
    e.angles = from_angles;
    return -2 - m.entity;
  }
  for (int i = 0; i < sh::kMaxClients; i++) {
    if (!moved[i]) continue;
    Q2Player& p = s.players[i];
    p.pushed = p.pushed + (unpack(p.move.origin) - unpack(before[i]));
    // The wire's eighths may leave him a hair inside the brush that swung him: his next move
    // starts by finding the nearest eighth that is clear.
    p.changed = true;
  }
  push_things(s, e, move, from, from_angles);
  return -1;
}

// Entity `target` used by `activator` (a slot, or -1), `other` the entity whose targets it is
// among (-1: none), `depth` uses deep.

// What a mover does when a player (or a monster: -2 - its entity) blocks it: crush, then a door
// or plat turns back.
void blocked(Q2Server& s, Q2Entity& e, int slot) {
  const Class c = class_of(e);
  const auto crush = [&] {
    if (slot >= 0)
      fight_hurt(s, slot, -1, {}, e.dmg, 1, kSqByCrush);
    else
      monster_damage(s, -2 - slot, -1, e.dmg, {});
  };
  if (e.classname == "func_water") {  // never blocked: it waits where it is (smart water burns)
    gz_smart_water_blocked(s, e, slot);
    return;
  }
  if (c == kRotating) {  // crushes every blocked frame and never turns back
    if (e.dmg > 0) crush();
    return;
  }
  if (c == kTrain || c == kSecretDoor) {  // harms twice a second at most, and keeps on
    if (e.dmg > 0 && s.level_time + 0.001 >= e.touched_at + 0.5) {
      e.touched_at = s.level_time;
      crush();
    }
    return;
  }
  gz_plat_blocked(s, e, slot);  // Ground Zero's: a dead body crushed first
  if (c == kPlat2) return gz_plat2_blocked(s, e, slot);
  crush();
  if (c == kPlat) {
    if (e.state == kGoing)
      plat_go_down(s, e);
    else if (e.state == kComing)
      plat_go_up(s, e);
    return;
  }
  if (!is_door(c) || e.wait < 0 || (e.spawnflags & 4) != 0) return;  // a crusher keeps pressing
  const bool up = e.state == kComing;  // the blocked door's way turns the whole team back
  for (Q2Entity& m : s.entities)
    if (&m == &e || (e.team_master >= 0 && m.team_master == e.team_master)) {
      if (up)
        door_go_up(s, m, kNoActivator);  // a door keeps no user for the way back
      else
        door_go_down(s, m);
    }
}

// ---- Doors, buttons, plats, trains ----

// The area portals door `e`'s target names, opened or shut.
void door_portals(Q2Server& s, const Q2Entity& e, bool open) {
  if (e.target.empty()) return;
  for (const Q2Entity& p : s.entities) {
    if (p.targetname != e.target || class_of(p) != kAreaPortal) continue;
    const int n = p.state;
    if (n >= 0 && size_t(n) < s.portals.size()) s.portals[size_t(n)] = open ? 1 : 0;
  }
}

void door_go_up(Q2Server& s, Q2Entity& e, int activator) {
  if (e.state == kGoing) return;
  if (e.state == kAtSecond) {  // open: the close put off
    if (e.wait >= 0) e.think_at = s.level_time + e.wait;
    return;
  }
  e.activator = activator == kNoActivator ? -1 : activator;
  if (door_sample(s, e, true) != nullptr)
    sound_at(s, map_row(index_of(s, e)), e.origin, door_sample(s, e, true), 1, kStatic);
  e.state = kGoing;
  e.think_at = 0;
  if (e.turns)
    begin_turn(e, e.open_angles, kDoorTop);
  else
    begin_move(e, e.open, kDoorTop);
  door_portals(s, e, true);
  map_use_targets(s, index_of(s, e), activator);
}

void door_go_down(Q2Server& s, Q2Entity& e) {
  if (e.max_health > 0) e.health = e.max_health;  // it can be shot again
  if (door_sample(s, e, true) != nullptr)
    sound_at(s, map_row(index_of(s, e)), e.origin, door_sample(s, e, true), 1, kStatic);
  e.state = kComing;
  e.think_at = 0;
  if (e.turns)
    begin_turn(e, e.closed_angles, kDoorBottom);
  else
    begin_move(e, e.closed, kDoorBottom);
}

// A use of a door: the team opens (or, a toggle, closes when open or opening).
void door_use(Q2Server& s, Q2Entity& e, int activator) {
  if (gz_smart_water_use(s, e, activator)) return;  // Ground Zero's rising lava
  const int master = e.team_master >= 0 ? int(e.team_master) : index_of(s, e);
  if (index_of(s, e) != master) return;  // a use on a slave does nothing
  const bool toggle = (e.spawnflags & 32) != 0;
  const bool close = toggle && (e.state == kGoing || e.state == kAtSecond);
  for (Q2Entity& m : s.entities) {
    if (index_of(s, m) != master && m.team_master != master) continue;
    // Once used, a door's message and touch are gone for good.
    m.message.clear();
    if (close)
      door_go_down(s, m);
    else
      door_go_up(s, m, activator);
  }
}

void button_press(Q2Server& s, Q2Entity& e, int activator) {
  if (e.state == kGoing || e.state == kAtSecond) return;
  e.activator = activator;
  if (e.sounds != 1) sound_at(s, map_row(index_of(s, e)), e.origin, kButtonSound, 1, kStatic);
  e.state = kGoing;
  begin_move(e, e.open, kButtonIn);
}

// A secret door used (or shot) at rest: its portals open and it slides aside, silently.
void secret_use(Q2Server& s, Q2Entity& e) {
  if (e.origin.x != e.closed.x || e.origin.y != e.closed.y || e.origin.z != e.closed.z) return;
  e.on = false;  // not shootable until it is home
  door_portals(s, e, true);
  begin_move(e, e.open, kSecretAside);
}

void plat_go_up(Q2Server& s, Q2Entity& e) {
  sound_at(s, map_row(index_of(s, e)), e.origin, kPlatStart, 1, kStatic);
  e.state = kGoing;
  e.think_at = 0;
  begin_move(e, e.closed, kPlatTop);
}

void plat_go_down(Q2Server& s, Q2Entity& e) {
  sound_at(s, map_row(index_of(s, e)), e.origin, kPlatStart, 1, kStatic);
  e.state = kComing;
  e.think_at = 0;
  e.moved = true;
  begin_move(e, e.open, kPlatBottom);
}

// The corner named `name` (one of several sharing it, picked at random), or -1.
int corner_named(Q2Server& s, const std::string& name) {
  if (name.empty()) return -1;
  int first = -1, count = 0;
  for (size_t i = 0; i < s.entities.size(); i++)
    if (s.entities[i].targetname == name && s.entities[i].classname == "path_corner") {
      if (count++ == 0) first = static_cast<int>(i);
    }
  if (count <= 1) return first;
  size_t pick = ge::core::pick_index(s.rng, size_t(count));
  for (size_t i = 0; i < s.entities.size(); i++)
    if (s.entities[i].targetname == name && s.entities[i].classname == "path_corner" && pick-- == 0)
      return static_cast<int>(i);
  return first;
}

// A train heads for the corner its target names: a teleport corner is jumped to at once.
void train_next(Q2Server& s, Q2Entity& e) {
  for (int hops = 0; hops < 2; hops++) {
    const int c = corner_named(s, e.target);
    if (c < 0) {
      q2_pick_missing(s, e.target, "train_next: bad target " + e.target);  // none: the path's end
      e.velocity = {};
      e.arrive = kNoAct;
      return;
    }
    Q2Entity& corner = s.entities[size_t(c)];
    gz_train_corner(s, e, e.owner);  // Ground Zero: the speeds of the corner it leaves
    e.wait = number(s, corner, "wait", 0);
    e.target = corner.target;
    e.pathtarget = key(s, corner, "pathtarget");
    e.owner = c;
    if ((corner.spawnflags & 1) != 0) {  // a teleport corner: there at once
      e.origin = corner.origin - e.mins;
      continue;
    }
    e.state = kGoing;
    begin_move(e, corner.origin - e.mins, kTrainCorner);
    return;
  }
  const Q2Entity& second = s.entities[size_t(e.owner)];  // two teleport corners in a row: it stops
  s.console.push_back("connected teleport path_corners, see " + second.classname + " at " +
                      q2_pos(second.origin));
  e.velocity = {};
  e.arrive = kNoAct;
}

void arrived(Q2Server& s, Q2Entity& e) {
  const int act = e.arrive;
  e.arrive = kNoAct;
  const int row = map_row(index_of(s, e));
  switch (act) {
    case kDoorTop:
      if (door_sample(s, e, false) != nullptr)
        sound_at(s, row, e.origin, door_sample(s, e, false), 1, kStatic);
      e.state = kAtSecond;
      if ((e.spawnflags & 32) == 0 && e.wait >= 0) {
        e.think_at = s.level_time + e.wait;
        e.think = kDoorClose;
      }
      return;
    case kDoorBottom:
      if (door_sample(s, e, false) != nullptr)
        sound_at(s, row, e.origin, door_sample(s, e, false), 1, kStatic);
      e.state = kAtFirst;
      door_portals(s, e, false);
      return;
    case kSecretAside:  // a second's pause beside, then back along its arrow
    case kSecretBeside:
      e.think_at = s.level_time + 1;
      e.think = act == kSecretAside ? kSecretOut : kSecretHome;
      return;
    case kSecretOpen:  // open: for good at wait -1, else for its wait
      if (e.wait >= 0) {
        e.think_at = s.level_time + e.wait;
        e.think = kSecretIn;
      }
      return;
    case kSecretShut:  // home: shootable again when it may be, the portals shut
      e.on = e.targetname.empty() || (e.spawnflags & 1) != 0;
      door_portals(s, e, false);
      return;
    case kButtonIn:
      e.state = kAtSecond;
      map_use_targets(s, index_of(s, e), e.activator);
      if (e.wait >= 0) {
        e.think_at = s.level_time + e.wait;
        e.think = kButtonReturn;
      }
      return;
    case kButtonOut:
      e.state = kAtFirst;
      if (e.max_health > 0) e.health = e.max_health;
      return;
    case kPlatTop:
      sound_at(s, row, e.origin, kPlatEnd, 1, kStatic);
      e.state = kAtSecond;
      e.think_at = s.level_time + 3;
      e.think = kPlatDown;
      return;
    case kPlatBottom:
      sound_at(s, row, e.origin, kPlatEnd, 1, kStatic);
      e.state = kAtFirst;
      return;
    case kPlat2Arrive:
      return gz_plat2_arrived(s, e);
    case kTrainCorner: {
      e.state = kAtSecond;
      if (!e.pathtarget.empty()) {
        const std::string saved = e.target;
        e.target = e.pathtarget;  // the corner's path target, with the train's activator
        map_use_targets(s, index_of(s, e), e.activator);
        e.target = saved;
        if (e.gone) return;
      }
      if (e.wait < 0) {
        e.think_at = 0;
        if ((e.spawnflags & 2) != 0) {  // a toggle train: on to its next corner's aim, stopped
          train_next(s, e);
          e.velocity = {};
          e.arrive = kNoAct;
          e.spawnflags &= ~1;
        }
        return;
      }
      if (e.wait == 0) {
        train_next(s, e);
        return;
      }
      e.think_at = s.level_time + e.wait;
      e.think = kTrainNext;
      return;
    }
    default:
      return;
  }
}

void think(Q2Server& s, Q2Entity& e) {
  const int act = e.think;
  e.think_at = 0;
  e.think = kNoAct;
  switch (act) {
    case kDoorClose:
      for (Q2Entity& m : s.entities)
        if (&m == &e || (e.team_master >= 0 && m.team_master == e.team_master &&
                         index_of(s, e) == e.team_master))
          if (m.state == kAtSecond) door_go_down(s, m);
      return;
    case kSecretOut:
      begin_move(e, e.open_angles, kSecretOpen);
      return;
    case kSecretIn:
      begin_move(e, e.open, kSecretBeside);
      return;
    case kSecretHome:
      begin_move(e, e.closed, kSecretShut);
      return;
    case kButtonReturn:
      e.state = kComing;
      begin_move(e, e.closed, kButtonOut);
      return;
    case kPlatDown:
      if (e.state == kAtSecond) plat_go_down(s, e);
      return;
    case kPlatUp:
      if (e.state == kAtFirst) plat_go_up(s, e);
      return;
    case kPlat2Go:
      return gz_plat2_go(s, e);
    case kTrainFind: {
      const int c = corner_named(s, e.target);
      if (c < 0) {
        q2_pick_missing(s, e.target, "train_find: target " + e.target + " not found");
        return;
      }
      Q2Entity& corner = s.entities[size_t(c)];
      e.origin = corner.origin - e.mins;
      e.target = corner.target;
      e.owner = c;
      if ((!is_ship(e) || is_transport(e)) && ((e.spawnflags & 1) != 0 || e.targetname.empty())) {
        e.spawnflags |= 1;  // running
        e.think_at = s.level_time + kStep;
        e.think = kTrainNext;
        e.activator = -1;
      }
      return;
    }
    case kTrainNext:
      train_next(s, e);
      return;
    case kTimerFire:
      map_use_targets(s, index_of(s, e), e.activator);
      e.think_at = s.level_time + e.wait + double(e.random) * (2 * ge::core::next(s.rng) - 1);
      e.think = kTimerFire;
      return;
    case kAlwaysFire:
      map_use_targets(s, index_of(s, e), -1);
      return;
    case kRemove:
      e.gone = true;
      e.trigger = false;
      return;
    case kCrossCheck:  // once: every one of its bits set, its targets fire and it goes
      if ((uint32_t(e.spawnflags) & 255u & ~s.cross_bits) != 0) return;
      map_use_targets(s, index_of(s, e), -1);
      e.think_at = s.level_time + double(e.delay) + kStep;
      e.think = kRemove;
      return;
    default:
      return;
  }
}

}  // namespace detail::q2_map

}  // namespace shooters_edge::server
