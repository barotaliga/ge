// Quake II's map entities set up: each mover's and trigger's keys read at spawn, and doors
// linked into teams (q2_map.hpp states the rules).
//
// ge:summary Quake II's map entities spawned: a mover's or trigger's keys read, doors linked
// ge:keywords q2 spawn-entity map-keys door-teams spawnflags
// ge:skill shooter
// ge:test tests/shooters_edge_q2_map_test.cpp
#include "shooters_edge/q2/server/q2_map_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q2_map;

namespace detail::q2_map {

// Sets up one entity of class `c` from its keys.
// The disc a teleporter's pad, every exit and a deathmatch spawn spot show, in the model list.
int disc_model(Q2Server& s) {
  const char* disc = "models/objects/dmspot/tris.md2";
  const auto found = std::find(s.models.begin(), s.models.end(), disc);
  const int index = static_cast<int>(found - s.models.begin());
  if (found == s.models.end()) s.models.emplace_back(disc);
  return index;
}

void spawn_one(Q2Server& s, Q2Entity& e, Class c) {
  e.message = map_text(key(s, e, "message"));
  e.killtarget = key(s, e, "killtarget");
  e.team = key(s, e, "team");
  e.noise = key(s, e, "noise");
  e.map = key(s, e, "map");
  e.delay = number(s, e, "delay", 0);
  e.sounds = static_cast<int>(number(s, e, "sounds", 0));
  e.dmg = static_cast<int>(number(s, e, "dmg", 0));
  e.wait = number(s, e, "wait", 0);
  e.health = e.max_health = static_cast<int>(number(s, e, "health", 0));
  if (brush(e) && e.modelindex > 0 && size_t(e.modelindex) < s.map->models.size()) {
    const ge::brush::Model& m = s.map->models[size_t(e.modelindex)];
    e.mins = sh::Vec3f{m.mins[0], m.mins[1], m.mins[2]};
    e.maxs = sh::Vec3f{m.maxs[0], m.maxs[1], m.maxs[2]};
  }
  // A brush model's size as its movers measure their travel: a unit wider on every side than the
  // map's bounds (Quake II holds a map's models by bounds spread so), so a door slides 2 units
  // further than its brushes are wide. On one of Quake's maps a door slides by its brushes' own
  // size, as it does there.
  const float spread =
      s.map->family == ge::brush::Family::v29 || s.map->family == ge::brush::Family::bsp2 ? 0.0f
                                                                                          : 2.0f;
  const sh::Vec3f size = e.maxs - e.mins + sh::Vec3f{spread, spread, spread};
  const auto span = [&](sh::Vec3f d) {
    return (d.x < 0 ? -d.x : d.x) * size.x + (d.y < 0 ? -d.y : d.y) * size.y +
           (d.z < 0 ? -d.z : d.z) * size.z;
  };
  switch (c) {
    case kDoor: {
      e.solid = true;
      if (e.classname == "func_water") {  // slow, toggled, flush, never doubled, never harms
        e.speed = number(s, e, "speed", 25);
        e.accel = number(s, e, "accel", e.speed);
        e.decel = number(s, e, "decel", e.speed);
        if (key(s, e, "wait").empty()) e.wait = -1;
        if (e.wait < 0) e.spawnflags |= 32;
        e.lip = number(s, e, "lip", 0);
        e.dir = way_of(s, e);
        e.angles = {};
        e.closed = e.origin;
        e.open = e.origin + e.dir * (span(e.dir) - e.lip);
        if ((e.spawnflags & 1) != 0) {
          std::swap(e.closed, e.open);
          e.origin = e.closed;
        }
        return;
      }
      e.speed = number(s, e, "speed", 100);
      if (deathmatch(s)) e.speed *= 2;
      e.accel = number(s, e, "accel", e.speed);
      e.decel = number(s, e, "decel", e.speed);
      if (e.wait == 0) e.wait = 3;
      e.lip = number(s, e, "lip", 8);
      if (key(s, e, "dmg").empty()) e.dmg = 2;
      e.dir = way_of(s, e);
      e.angles = {};
      e.closed = e.origin;
      e.open = e.origin + e.dir * (span(e.dir) - e.lip);
      if ((e.spawnflags & 1) != 0) {  // start open: the places swap
        std::swap(e.closed, e.open);
        e.origin = e.closed;
      }
      return;
    }
    case kSecretDoor: {  // aside (left, right or down) by its width, then along its arrow
      e.solid = true;
      e.speed = e.accel = e.decel = 50;  // even, no ramp
      if (key(s, e, "dmg").empty()) e.dmg = 2;
      if (e.wait == 0) e.wait = 5;
      const sh::ViewAxes a = sh::angle_vectors(e.angles);
      e.angles = {};
      const auto across = [&](sh::Vec3f d) { return std::abs(sh::dot(d, size)); };
      const float side = (e.spawnflags & 2) != 0 ? -1.0f : 1.0f;
      e.closed = e.origin;
      e.open = (e.spawnflags & 4) != 0 ? e.origin - a.up * across(a.up)
                                       : e.origin + a.right * (side * across(a.right));
      // Its far place, kept where a turning door keeps its open angles (the move takes `dir`).
      e.open_angles = e.open + a.forward * across(a.forward);
      e.on = e.targetname.empty() || (e.spawnflags & 1) != 0;  // shot open by any damage
      return;
    }
    case kDoorRotating: {
      e.solid = true;
      e.turns = true;
      e.speed = number(s, e, "speed", 100);  // degrees/s, never doubled
      e.accel = e.decel = e.speed;
      if (e.wait == 0) e.wait = 3;
      if (key(s, e, "dmg").empty()) e.dmg = 2;
      float distance = number(s, e, "distance", 0);
      if (distance == 0) {
        distance = 90;
        s.console.push_back(e.classname + " at " + q2_pos(e.origin) + " with no distance set");
      }
      e.axis = (e.spawnflags & 64) != 0    ? sh::Vec3f{0, 0, 1}
               : (e.spawnflags & 128) != 0 ? sh::Vec3f{1, 0, 0}
                                           : sh::Vec3f{0, 1, 0};
      if ((e.spawnflags & 2) != 0) e.axis = e.axis * -1;
      e.angles = {};
      e.closed = e.open = e.origin;
      e.closed_angles = {};
      e.open_angles = e.axis * distance;
      if ((e.spawnflags & 1) != 0) {  // start open: the angles swap
        std::swap(e.closed_angles, e.open_angles);
        e.angles = e.closed_angles;
      }
      return;
    }
    case kRotating:
      e.solid = true;
      e.turns = true;
      e.speed = number(s, e, "speed", 100);
      if (e.dmg == 0) e.dmg = 2;  // never harmless, "dmg" "0" included
      e.axis = (e.spawnflags & 4) != 0   ? sh::Vec3f{0, 0, 1}
               : (e.spawnflags & 8) != 0 ? sh::Vec3f{1, 0, 0}
                                         : sh::Vec3f{0, 1, 0};
      if ((e.spawnflags & 2) != 0) e.axis = e.axis * -1;
      e.angles = {};
      if ((e.spawnflags & 1) != 0) e.avelocity = e.axis * e.speed;
      gz_fan_spawn(s, e);
      return;
    case kAreaPortal: {
      e.hidden = true;  // never drawn, never solid
      const int n = static_cast<int>(number(s, e, "style", 0));
      e.state = n;
      if (n >= 0 && n < 1024 && size_t(n) >= s.portals.size()) s.portals.resize(size_t(n) + 1, 0);
      return;
    }
    case kLight: {
      // Only a named light with a style of 32 or more switches; the rest are the compiler's.
      const int style = static_cast<int>(number(s, e, "style", 0));
      if (e.targetname.empty() || style < 32 || style >= kWorldLightStyles) {
        e.gone = true;
        return;
      }
      e.state = style;
      s.world.lightstyles[style] = (e.spawnflags & 1) != 0 ? "a" : "m";
      return;
    }
    case kButton:
      e.solid = true;
      e.speed = number(s, e, "speed", 40);
      e.accel = number(s, e, "accel", e.speed);
      e.decel = number(s, e, "decel", e.speed);
      if (e.wait == 0) e.wait = 3;
      e.lip = number(s, e, "lip", 4);
      e.dir = way_of(s, e);
      e.angles = {};
      e.closed = e.origin;
      e.open = e.origin + e.dir * (span(e.dir) - e.lip);
      return;
    case kPlat2:
      return gz_plat2_spawn(s, e);
    case kPlat: {
      e.solid = true;
      e.speed = number(s, e, "speed", 200) * 0.1f;
      e.accel = number(s, e, "accel", 50) * 0.1f;
      e.decel = number(s, e, "decel", 50) * 0.1f;
      e.lip = number(s, e, "lip", 8);
      if (key(s, e, "dmg").empty()) e.dmg = 2;
      e.angles = {};
      e.closed = e.origin;  // the top
      const std::string& height = key(s, e, "height");
      const float travel = height.empty() ? size.z - e.lip : std::strtof(height.c_str(), nullptr);
      e.open = e.origin - sh::Vec3f{0, 0, travel};  // the bottom
      // The field above it, fixed in the world, in the raised plat's place.
      Q2Entity f;
      f.classname = "plat_field";
      f.trigger = true;
      sh::Vec3f lo = abs_min(e) + sh::Vec3f{25, 25, 0}, hi = abs_max(e) - sh::Vec3f{25, 25, 0};
      if (hi.x <= lo.x) lo.x = hi.x = (abs_min(e).x + abs_max(e).x) / 2, hi.x += 1;
      if (hi.y <= lo.y) lo.y = hi.y = (abs_min(e).y + abs_max(e).y) / 2, hi.y += 1;
      hi.z = abs_max(e).z + 8;
      lo.z = hi.z - (travel + e.lip);
      if ((e.spawnflags & 1) != 0) hi.z = lo.z + 8;  // the low trigger
      f.origin = {};
      f.mins = lo;
      f.maxs = hi;
      f.owner = index_of(s, e);
      if (e.targetname.empty()) {
        e.origin = e.open;  // rests at the bottom
        e.state = kAtFirst;
      } else {
        e.state = kGoing;  // up, its field idle, until a use sends it down
      }
      s.entities.push_back(std::move(f));  // `e` may move: nothing after this reads it
      return;
    }
    case kTrain:
      if (is_ship(e)) {  // hidden and passable until used, then off along its path
        if (e.target.empty()) {
          // Said by its lower corner, which is not yet placed: all zeros.
          s.console.push_back(e.classname + " without a target at (0 0 0)");
          e.gone = true;
          return;
        }
        const char* model = e.classname == "misc_viper"        ? "models/ships/viper/tris.md2"
                            : e.classname == "misc_crashviper" ? "models/ships/bigviper/tris.md2"
                            : is_transport(e)                  ? "models/objects/ship/tris.md2"
                                                               : "models/ships/strogg1/tris.md2";
        if (is_transport(e)) e.spawnflags |= 1;
        const auto found = std::find(s.models.begin(), s.models.end(), model);
        e.modelindex = static_cast<int>(found - s.models.begin());
        if (found == s.models.end()) s.models.emplace_back(model);
        e.hidden = true;
        e.mins = {-16, -16, 0};
        e.maxs = {16, 16, 32};
        e.speed = number(s, e, "speed", 300);
        e.accel = e.decel = e.speed;
        e.dmg = 0;
        e.think_at = s.level_time + kStep;
        e.think = kTrainFind;
        return;
      }
      e.solid = true;
      e.speed = number(s, e, "speed", 100);
      e.accel = e.decel = e.speed;
      if (key(s, e, "dmg").empty()) e.dmg = 100;
      if ((e.spawnflags & 4) != 0) e.dmg = 0;
      e.angles = {};
      e.think_at = s.level_time + kStep;
      e.think = kTrainFind;
      return;
    case kWall:
      if ((e.spawnflags & 7) != 0) {
        e.spawnflags |= 1;
        if ((e.spawnflags & 4) != 0) e.spawnflags |= 2;
      }
      e.solid = (e.spawnflags & 7) == 0 || (e.spawnflags & 4) != 0;
      e.gone = !e.solid;
      return;
    case kTimer:
      if (e.wait == 0) e.wait = 1;
      e.random = number(s, e, "random", 0);
      if (e.random >= e.wait) e.random = e.wait - 0.1f;
      if ((e.spawnflags & 1) != 0) {
        e.think_at = s.level_time + 1 + number(s, e, "pausetime", 0) + e.delay + e.wait +
                     double(e.random) * (2 * ge::core::next(s.rng) - 1);
        e.think = kTimerFire;
      }
      return;
    case kTriggerOnce:
    case kTriggerMultiple:
      if (c == kTriggerOnce && (e.spawnflags & 1) != 0) e.spawnflags = (e.spawnflags & ~1) | 4;
      if (c == kTriggerMultiple && e.wait == 0) e.wait = 0.2f;
      e.trigger = (e.spawnflags & 4) == 0 && !gz_toggled(s, e);  // a toggled one starts off
      e.state = e.trigger ? 1 : 0;
      e.dir = has_angle(s, e) ? way_of(s, e) : sh::Vec3f{};
      e.angles = {};
      return;
    case kAlways:
      e.think_at = s.level_time + 0.2;
      e.think = kAlwaysFire;
      return;
    case kPush:
      e.trigger = true;
      e.speed = number(s, e, "speed", 1000);
      e.dir = has_angle(s, e) ? way_of(s, e) : sh::Vec3f{};
      e.angles = {};
      gz_push_spawn(s, e);
      return;
    case kHurt:
      e.trigger = (e.spawnflags & 1) == 0;
      if (key(s, e, "dmg").empty()) e.dmg = 5;
      return;
    case kTeleporter: {
      if (e.target.empty()) {
        e.gone = true;
        return;
      }
      e.trigger = true;
      e.mins = {-8, -8, 8};
      e.maxs = {8, 8, 24};
      // The pad is drawn as the disc a player sees and walks to, with its specks rising.
      e.pad = 1;
      e.modelindex = disc_model(s);
      return;
    }
    case kQuakeTeleporter:
      if (e.target.empty()) {
        s.console.push_back("teleporter doesn't have a target at " + q2_pos(e.origin));
        e.gone = true;
        return;
      }
      e.trigger = true;
      e.touched_at = 0;
      e.mins = e.mins - sh::Vec3f{1, 1, 1};  // as its own game links a trigger
      e.maxs = e.maxs + sh::Vec3f{1, 1, 1};
      return;
    case kChangeLevel:
      if (e.map.empty()) e.gone = true;
      return;
    case kSpeaker:
      if (!e.noise.empty() && e.noise.find(".wav") == std::string::npos) e.noise += ".wav";
      return;
    case kHelp:
      if (deathmatch(s)) {
        e.gone = true;
        return;
      }
      if (e.message.empty()) {
        s.console.push_back(e.classname + " with no message at " + q2_pos(e.origin));
        e.gone = true;
      }
      return;
    case kCrossTarget:
      if (e.delay <= 0) e.delay = 1;
      e.think_at = s.level_time + double(e.delay);
      e.think = kCrossCheck;
      return;
    case kSecret:
    case kGoal:
      if (deathmatch(s)) {
        e.gone = true;
        return;
      }
      if (e.noise.empty()) e.noise = "misc/secret.wav";
      if (c == kSecret && s.map_name == "mine3" && e.message.empty() && e.origin.x == 280 &&
          e.origin.y == -2048 && e.origin.z == -624)  // the one secret the map left unsaid
        e.message = "You have found a secret area.";
      (c == kSecret ? s.secrets : s.goals)++;
      return;
    default:
      return;
  }
}

// Each door team's master gathers its members and, for a door that opens by touch, the field.
void link_doors(Q2Server& s) {
  const size_t count = s.entities.size();
  for (size_t i = 0; i < count; i++) {
    Q2Entity& e = s.entities[i];
    if (!e.gone && class_of(e) == kTrain && !e.team.empty() && e.team_master < 0)
      for (size_t j = i; j < count; j++)  // a team of trains: one moves them, one sounds
        if (class_of(s.entities[j]) == kTrain && s.entities[j].team == e.team)
          s.entities[j].team_master = static_cast<int>(i);
    if (e.gone || !is_door(class_of(e)) || e.team_master >= 0) continue;
    e.team_master = static_cast<int>(i);
    sh::Vec3f lo = abs_min(e), hi = abs_max(e);
    bool field = (e.targetname.empty() || gz_inactive(s, e)) && e.max_health == 0 &&
                 e.classname != "func_water";
    if (!e.team.empty())
      for (size_t j = i + 1; j < count; j++) {
        Q2Entity& m = s.entities[j];
        if (m.gone || !is_door(class_of(m)) || m.team != e.team) continue;
        m.team_master = static_cast<int>(i);
        const sh::Vec3f mlo = abs_min(m), mhi = abs_max(m);
        lo = {std::min(lo.x, mlo.x), std::min(lo.y, mlo.y), std::min(lo.z, mlo.z)};
        hi = {std::max(hi.x, mhi.x), std::max(hi.y, mhi.y), std::max(hi.z, mhi.z)};
      }
    // The team finishes together: each member's speed (and its accel and decel where they were
    // its speed) scaled by its travel over the shortest member's.
    if (!e.team.empty()) {
      const auto travel = [](const Q2Entity& d) {
        const sh::Vec3f m =
            class_of(d) == kDoorRotating ? d.open_angles - d.closed_angles : d.open - d.closed;
        return sh::length(m);
      };
      float least = travel(e);
      for (size_t j = i + 1; j < count; j++)
        if (s.entities[j].team_master == int(i)) least = std::min(least, travel(s.entities[j]));
      for (size_t j = i; j < count && least > 0; j++) {
        Q2Entity& m = s.entities[j];
        if (m.team_master != int(i)) continue;
        const float speed = m.speed * (travel(m) / least);
        if (m.accel == m.speed) m.accel = speed;
        if (m.decel == m.speed) m.decel = speed;
        m.speed = speed;
      }
    }
    if (!field) continue;
    if ((e.spawnflags & 1) != 0) door_portals(s, e, true);  // a door that starts open
    Q2Entity f;
    f.classname = "door_field";
    f.trigger = !gz_inactive(s, e);  // a sleeping door's wakes with it
    // The field reaches 64 units out from the team's box across the floor, and a box that just
    // meets its face opens the door (held by tests/shooters_edge_q2_map_test.cpp).
    f.mins = lo - sh::Vec3f{kDoorReach, kDoorReach, 0};
    f.maxs = hi + sh::Vec3f{kDoorReach, kDoorReach, 0};
    f.owner = static_cast<int>(i);
    s.entities.push_back(std::move(f));
  }
}

}  // namespace detail::q2_map

}  // namespace shooters_edge::server
