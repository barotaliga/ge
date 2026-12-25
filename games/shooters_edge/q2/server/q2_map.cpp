// Quake II's movers and triggers, the map's side the server calls: the spawn pass, the frame,
// a touch, a monster's touch, damage to a mover (q2_map.hpp states the rules; the movers, the
// triggers and the spawn are in q2_map_movers.cpp, q2_map_triggers.cpp and q2_map_spawn.cpp).
//
// ge:summary Quake II's movers and triggers: the map's spawn pass, frame, touches and damage
// ge:keywords q2 map-frame map-spawn map-touch mover-damage light-styles split-push
// ge:skill shooter
// ge:test tests/shooters_edge_q2_map_test.cpp
#include "shooters_edge/q2/server/q2_map.hpp"

#include "shooters_edge/q2/server/q2_map_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q2_map;

std::string map_text(std::string text) {
  for (size_t i = text.find("\\n"); i != std::string::npos; i = text.find("\\n", i))
    text.replace(i, 2, "\n");
  return text;
}

int map_row(int e) { return 1 + sh::kMaxClients + e; }

int map_entity_of_row(const Q2Server& s, int row) {
  const int e = row - 1 - sh::kMaxClients;
  return e >= 0 && size_t(e) < s.entities.size() ? e : -1;
}

void map_precache(Q2Server& s) {
  for (const Q2Entity& e : s.entities)
    if ((e.classname == "misc_teleporter" && !e.target.empty()) ||
        e.classname == "misc_teleporter_dest" ||
        (deathmatch(s) && e.classname == "info_player_deathmatch")) {
      disc_model(s);
      return;
    }
}

namespace detail::q2_map {

// The world's own light patterns, by style number from 0: a letter a tenth of a second, `a` dark
// and `z` double bright. The steady light comes first (a client that is sent no style 0 lights
// the map at nothing; measured: a stock client draws it dark), then the ones that move.
constexpr const char* kWorldPatterns[] = {
    "m",  // steady
    "mmnmmommommnonmmonqnmmo",
    "abcdefghijklmnopqrstuvwxyzyxwvutsrqponmlkjihgfedcba",
    "mmmmmaaaaammmmmaaaaaabcdefgabcdefg",          // candle
    "mamamamamama",                                // fast strobe
    "jklmnopqrstuvwxyzyxwvutsrqponmlkj",           // gentle pulse
    "nmonqnmomnmomomno",                           // flicker 2
    "mmmaaaabcdefgmmmmaaaammmaamm",                // candle 2
    "mmmaaammmaaammmabcdefaaaammmmabcdefmmmaaaa",  // candle 3
    "aaaaaaaazzzzzzzz",                            // slow strobe
    "mmamammmmammamamaaamammma",                   // fluorescent flicker
    "abcdefghijklmnopqrrqponmlkjihgfedcba",        // slow pulse, never black
};
constexpr int kFirstSwitchable = 32, kTestStyle = 63;

void world_patterns(Q2Server& s) {
  auto& styles = s.world.lightstyles;
  for (int style = kFirstSwitchable; style < kWorldLightStyles; style++) styles[style].clear();
  std::copy(std::begin(kWorldPatterns), std::end(kWorldPatterns), std::begin(styles));
  styles[kTestStyle] = "a";
}

}  // namespace detail::q2_map

void map_spawn(Q2Server& s) {
  s.delayed.clear();
  s.portals.clear();
  world_patterns(s);
  s.secrets = s.secrets_found = s.goals = s.goals_found = 0;
  campaign_coop_spots(s);
  campaign_unnamed_starts(s);
  const size_t count = s.entities.size();
  for (size_t i = 0; i < count; i++) {
    Q2Entity& e = s.entities[i];
    if (e.gone || e.item >= 0) continue;
    const Class c = class_of(e);
    if (c != kNone)
      spawn_one(s, s.entities[i], c);
    else
      targets_spawn(s, static_cast<int>(i));
  }
  // Every teleporter exit, and in deathmatch every spawn spot, is a plain disc a player stands
  // on and a shot strikes, whether or not a teleporter leads there.
  for (Q2Entity& e : s.entities)
    if (!e.gone && e.pad == 0 &&
        (e.classname == "misc_teleporter_dest" ||
         (deathmatch(s) && e.classname == "info_player_deathmatch"))) {
      e.pad = 2;
      e.modelindex = disc_model(s);
    }
  link_doors(s);
  gz_train_teams(s);
  map_loops(s);
}

void map_use_targets(Q2Server& s, int e, int activator) {
  if (e < 0 || size_t(e) >= s.entities.size()) return;
  const Q2Entity& ent = s.entities[size_t(e)];
  const bool none = activator == kNoActivator;
  if (none) activator = -1;
  if (ent.delay > 0) {
    if (none) s.console.push_back("Think_Delay with no activator");  // said as it is put off
    s.delayed.push_back({e, s.level_time + double(ent.delay), activator});
    return;
  }
  fire_targets(s, e, activator, 0);
}

// Whether a mover stops against a body in its way instead of pushing it: a button, and a turning
// mover told to (32). On one of Quake's maps a button pushes, as it does there: some slide toward
// the player who touches them.
bool stops_at_bodies(const Q2Server& s, const Q2Entity& e) {
  if (class_of(e) == kButton)
    return s.map->family != ge::brush::Family::v29 && s.map->family != ge::brush::Family::bsp2;
  return class_of(e) == kRotating && (e.spawnflags & 32) != 0;
}

// A mover's share of its tenth's push when the rules run past 10 frames a second (`sv_fps`):
// the move a 10 Hz frame makes (`left`, rounded to eighths as that frame's is) is spread over the
// tenth's frames, the last one taking what is left, and the step and a blocked push's harm come at
// the tenth alone; so at every tenth a mover stands where it would at 10, and its plan holds.
// Returns the push's blocker (as `push`), or -1; `step` says whether the tenth's step is due.
int split_push(Q2Server& s, Q2Entity& e, bool& step) {
  step = false;
  if (e.gone) return -1;
  const bool still = e.velocity.x == 0 && e.velocity.y == 0 && e.velocity.z == 0 &&
                     e.avelocity.x == 0 && e.avelocity.y == 0 && e.avelocity.z == 0;
  if (still || (!e.solid && e.arrive == kNoAct)) {
    step = s.tenth && e.arrive != kNoAct;
    e.split = false;
    return -1;
  }
  if (!e.split) {  // the tenth's move, as one 10 Hz frame makes it
    e.left = e.solid ? eighths(e.velocity * kStep) : e.velocity * kStep;
    e.left_turn = e.avelocity * kStep;
    e.split = true;
  }
  const int frames = s.tenth ? 1 : s.fps / 10 - s.sub + 1;  // this one and the tenth's after it
  const float share = 1.0f / float(frames);
  const sh::Vec3f move = s.tenth ? e.left : e.solid ? eighths(e.left * share) : e.left * share;
  const sh::Vec3f turn = s.tenth ? e.left_turn : e.left_turn * share;
  if (!e.solid) {  // a passable mover (a ship) goes through everything
    e.origin = e.origin + move;
    e.angles = e.angles + turn;
  } else {
    const bool stop_type = stops_at_bodies(s, e);
    const int by = push(s, e, move, turn, stop_type);
    if (by != -1) return by;
  }
  e.left = e.left - move;
  e.left_turn = e.left_turn - turn;
  if (!s.tenth) return -1;
  e.split = false;
  step = true;
  return -1;
}

void map_frame(Q2Server& s) {
  // The uses whose delay is up.
  for (size_t i = 0; i < s.delayed.size();) {
    if (s.level_time + 0.001 < s.delayed[i].at) {
      i++;
      continue;
    }
    const Q2Server::Delayed d = s.delayed[i];
    s.delayed.erase(s.delayed.begin() + static_cast<long>(i));
    if (d.burst)
      explosion(s, d.entity, d.activator, 0);
    else
      fire_targets(s, d.entity, d.activator, 0, true);
  }
  gz_movers_frame(s);  // Ground Zero: a train's riders, the fans that ramp
  // Each mover pushes, then steps; a blocked push skips the step (its schedule slides).
  std::vector<TeamFrame> teams;
  for (size_t i = 0; i < s.entities.size(); i++) {
    Q2Entity& e = s.entities[i];
    TeamFrame* team = nullptr;
    if (!e.gone && e.team_master >= 0 && !e.team.empty()) {
      if (e.team_master == int(i)) team_begin(s, teams.emplace_back(), int(i));
      for (TeamFrame& t : teams)
        if (t.master == e.team_master) team = &t;
      if (team != nullptr && team->blocked) continue;  // the parts after a blocked one: not tried
    }
    const auto held = [&](int by) {
      if (team != nullptr)
        team_undo(s, *team);
      else if (s.entities[i].think_at > 0)
        s.entities[i].think_at += kStep;
      blocked(s, s.entities[i], by);
    };
    const auto step = [&] {
      if (team != nullptr)
        team->steps.push_back(i);
      else
        step_move(s, s.entities[i]);
    };
    if (s.fps != 10) {
      bool due = false;
      const int by = split_push(s, e, due);
      if (by != -1 && s.tenth) held(by);
      if (by == -1 && due) step();
      continue;
    }
    const bool still = e.velocity.x == 0 && e.velocity.y == 0 && e.velocity.z == 0 &&
                       e.avelocity.x == 0 && e.avelocity.y == 0 && e.avelocity.z == 0;
    if (e.gone || !e.solid || still) {
      if (!e.gone && e.arrive != kNoAct) {
        if (!e.solid) {  // a passable mover (a ship) goes through everything
          e.origin = e.origin + e.velocity * kStep;
          e.angles = e.angles + e.avelocity * kStep;
        }
        step();
      }
      continue;
    }
    const bool stop_type = stops_at_bodies(s, e);
    const int by = push(s, e, eighths(e.velocity * kStep), e.avelocity * kStep, stop_type);
    if (by != -1)
      held(by);
    else
      step();
  }
  for (const TeamFrame& t : teams)  // a team none of whose parts was blocked steps
    if (!t.blocked)
      for (size_t j : t.steps) step_move(s, s.entities[j]);
  for (size_t i = 0; i < s.entities.size(); i++) {
    Q2Entity& e = s.entities[i];
    if (e.think_at > 0 && s.level_time + 0.001 >= e.think_at) think(s, e);
  }
  if (s.tenth) targets_frame(s);  // the specials step with the 10 Hz world
}

namespace {

// How far a brush trigger's field reaches past its brush, units: its bounds are kept a unit wide,
// and both it and whoever comes by are linked a unit wider again, so a player pressed flat against
// a case with a trigger let into it sets it off (strike's receptacle for the airstrike marker, a
// thirty-second of a unit out of his reach before). One of Quake's teleporters is as its own.
float field_past(const Q2Entity& e) {
  constexpr float kPast = 3;
  return e.trigger && e.modelindex > 0 && class_of(e) != kQuakeTeleporter ? kPast : 0;
}

bool in_trigger(const Q2Entity& e, sh::Vec3f lo, sh::Vec3f hi) {
  const float r = field_past(e);
  const sh::Vec3f wide{r, r, r};
  return r > 0 ? meets(lo, hi, abs_min(e) - wide, abs_max(e) + wide)
               : overlap(lo, hi, abs_min(e), abs_max(e));
}

}  // namespace

void map_touch(Q2Server& s, int slot) {
  const Q2Player& p = s.players[slot];
  if (!p.alive) return;
  const sh::Vec3f at = unpack(p.move.origin);
  const sh::Vec3f lo = at + p.mins, hi = at + p.maxs;
  const sh::Vec3f lean{1, 1, 1};  // a brush counts as touched within a unit
  for (size_t i = 0; i < s.entities.size(); i++) {
    Q2Entity& e = s.entities[i];
    if (e.gone) continue;
    const bool in_field =
        e.trigger &&
        (class_of(e) == kDoorField ? meets(lo, hi, abs_min(e), abs_max(e)) : in_trigger(e, lo, hi));
    const bool saw = class_of(e) == kRotating && (e.spawnflags & 16) != 0;
    // (A saw's box is as wide every way as it turns: only the blade itself cuts. lab's killed him
    // walking past it, a stride off.)
    const bool leaning = !e.trigger && e.solid &&
                         (is_door(class_of(e)) || class_of(e) == kButton || saw) &&
                         overlap(lo - lean, hi + lean, abs_min(e), abs_max(e)) &&
                         (!saw || in_mover(s, e, at, p.mins - lean, p.maxs + lean));
    if (in_field || leaning) touch(s, e, slot);
    if (!s.players[slot].alive) return;
  }
}

void map_monster_touch(Q2Server& s, int entity) {
  const Q2Entity& b = s.entities[size_t(entity)];
  if (b.gone || b.health <= 0) return;
  const sh::Vec3f lo = b.origin + b.mins, hi = b.origin + b.maxs;
  const sh::Vec3f facing = sh::angle_vectors({0, b.angles.y, 0}).forward;
  // One entity it may set off; true once the monster is done (dead, or teleported away).
  const auto one = [&](Q2Entity& f) -> bool {
    if (f.gone) return false;
    const Class c = class_of(f);
    // The triggers a monster sets off: a trigger_multiple with MONSTER (1), facing its way when
    // it has one; a hurt; a push.
    if (f.trigger && (c == kTriggerMultiple || c == kHurt || c == kPush || c == kPlat2Field)) {
      if (!in_trigger(f, lo, hi)) return false;
      if (c == kPlat2Field) {
        gz_plat2_touch(s, f, b.origin.z);
      } else if (c == kTriggerMultiple) {
        if ((f.spawnflags & 1) == 0) return false;
        if ((f.dir.x != 0 || f.dir.y != 0 || f.dir.z != 0) && sh::dot(facing, f.dir) < 0)
          return false;
        trigger_fire(s, f, -1);
      } else if (c == kHurt) {
        const double hold = (f.spawnflags & 16) != 0 ? 1 : kStep;
        if (s.level_time + 0.001 < f.touched_at + hold) return false;
        f.touched_at = s.level_time;
        monster_damage(s, entity, -1, f.dmg, {});
      } else if (const int m = monster_index(s, entity); m >= 0) {
        s.monsters[size_t(m)].velocity = f.dir * (f.speed * 10);
        s.monsters[size_t(m)].on_ground = false;
        if ((f.spawnflags & 1) != 0) {  // pushes once
          f.trigger = false;
          f.gone = true;
        }
      }
      if (s.entities[size_t(entity)].health <= 0) return true;
      return false;
    }
    if (f.trigger && c == kQuakeTeleporter) {
      if (!overlap(lo, hi, abs_min(f), abs_max(f))) return false;
      const int m = monster_index(s, entity);
      const int dest = m >= 0 ? quake_teleport_dest(s, f) : -1;
      if (dest < 0) return false;
      const Q2Entity& d = s.entities[size_t(dest)];
      const sh::Vec3f ahead = sh::angle_vectors(d.angles).forward;
      Q2Entity& mover = s.entities[size_t(entity)];
      effect(s, "te_teleport", mover.origin);
      mover.origin = d.origin + sh::Vec3f{0, 0, ge::classic::kQ1TeleportRise};
      mover.angles = {0, d.angles.y, 0};
      effect(s, "te_teleport", mover.origin + ahead * 32);
      s.monsters[size_t(m)].ideal_yaw = d.angles.y;
      s.monsters[size_t(m)].velocity = ahead * ge::classic::kQ1TeleportSpeed;
      s.monsters[size_t(m)].on_ground = false;
      return true;  // its box is elsewhere now
    }
    if (c != kDoorField || f.owner < 0) return false;
    if (!meets(lo, hi, abs_min(f), abs_max(f))) return false;
    Q2Entity& door = s.entities[size_t(f.owner)];
    if ((door.spawnflags & 8) != 0) return false;  // NOMONSTER
    if (s.level_time + 0.001 < f.touched_at + 1) return false;
    f.touched_at = s.level_time;
    door_use(s, door, -1);
    return false;
  };
  if (!s.touch_listed) {
    for (Q2Entity& f : s.entities)
      if (one(f)) return;
    return;
  }
  const size_t n = s.entities.size();  // as the scan over every entity would end
  for (const int i : s.touch_triggers)
    if (one(s.entities[size_t(i)])) return;
  for (size_t i = s.touch_upto; i < n; i++)
    if (one(s.entities[i])) return;
}

void map_list_touch(Q2Server& s) {
  s.touch_triggers.clear();
  for (size_t i = 0; i < s.entities.size(); i++) {
    const Class c = class_of(s.entities[i]);
    if (c == kTriggerMultiple || c == kHurt || c == kPush || c == kPlat2Field ||
        c == kQuakeTeleporter || c == kDoorField)
      s.touch_triggers.push_back(static_cast<int>(i));
  }
}

bool map_damage(Q2Server& s, int e, int attacker, int damage, sh::Vec3f dir, bool splash,
                const sh::Vec3f* point) {
  if (e < 0 || size_t(e) >= s.entities.size()) return false;
  if (class_of(s.entities[size_t(e)]) == kNone && targets_damage(s, e, attacker, damage))
    return true;
  if (s.entities[size_t(e)].box || monster_index(s, e) >= 0)
    return monster_damage(s, e, attacker, damage, dir, splash, point);
  Q2Entity& d = s.entities[size_t(e)];
  const Class c = class_of(d);
  if (c == kSecretDoor && d.on && !d.gone && damage > 0) {
    secret_use(s, d);
    return true;
  }
  if (d.gone || d.health <= 0 || damage <= 0) return false;
  if ((!is_door(c) && c != kButton) || gz_inactive(s, d)) return false;
  d.health -= damage;
  if (d.health > 0) return true;
  if (c == kButton) {
    d.health = 0;
    button_press(s, d, attacker);
    return true;
  }
  const int master = d.team_master >= 0 ? d.team_master : e;
  for (Q2Entity& m : s.entities)  // the team's health back, and no more damage until it closes
    if (&m == &d || m.team_master == master) m.health = 0;
  door_use(s, s.entities[size_t(master)], attacker);
  return true;
}

void map_revisit(Q2Server& s) {
  for (Q2Entity& e : s.entities)
    if (class_of(e) == kCrossTarget && !e.gone && e.think != kRemove) {
      e.think_at = s.level_time + double(e.delay);
      e.think = kCrossCheck;
    }
}

namespace {

// The effect bits that turn a mover's animated textures (a viewer steps them by the bits, else by
// its frame): ANIM_ALL (0x1000, twice a second) or ANIM_ALLFAST (0x2000, ten times) by each
// class's spawn flags; a button ANIM01 (0x400) at rest and ANIM23 (0x800) from the moment it is
// pressed in until it is all the way back out.
int texture_effects(const Q2Entity& e) {
  constexpr int kAll = 0x1000, kFast = 0x2000;
  const int f = e.spawnflags;
  switch (class_of(e)) {
    case kDoor:
      if (e.classname != "func_door") return 0;
      return (f & 16) != 0 ? kAll : (f & 64) != 0 ? kFast : 0;
    case kDoorRotating:
      return (f & 16) != 0 ? kAll : 0;
    case kRotating:
      return (f & 64) != 0 ? kAll : (f & 128) != 0 ? kFast : 0;
    case kWall:
      return (f & 8) != 0 ? kAll : (f & 16) != 0 ? kFast : 0;
    case kButton:
      return e.state == kAtSecond || e.state == kComing ? 0x800 : 0x400;
    default:
      return 0;
  }
}

}  // namespace

void map_rows(Q2Server& s) {
  RulesWorld& w = s.world;
  for (size_t i = 0; i < s.entities.size(); i++) {
    const Q2Entity& e = s.entities[i];
    const size_t row = size_t(map_row(static_cast<int>(i)));
    if (row >= w.entities.size() || e.item >= 0) continue;
    WorldEntity& r = w.entities[row];
    r.loop = loop_now(e, static_cast<int>(i));
    const Class c = class_of(e);
    if (is_door(c) || c == kRotating || c == kWall || c == kButton) r.effects = texture_effects(e);
    if (e.solid || e.gone || c == kWall) {
      r.free = e.gone;
      r.origin = e.origin;
      r.angles = e.angles;
      r.velocity = e.velocity;
      if (brush(e)) {  // a mover's box where it stands, which the bots' plans read
        r.absmin = e.origin + e.mins;
        r.absmax = e.origin + e.maxs;
      }
    }
  }
}

void map_place_player(Q2Server& s, int slot, sh::Vec3f origin, sh::Vec3f angles) {
  place_player(s, slot, origin, angles);
}

}  // namespace shooters_edge::server
