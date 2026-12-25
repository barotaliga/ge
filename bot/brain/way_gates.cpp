// The way through's waking triggers (way_gates.hpp).
//
// ge:summary Triggers a button wakes: the names that wake one, touch doors, the near side's node
// ge:keywords way_gate_names way_wake_gates way_touch_opened way_trigger_sides triggered gate
// ge:keywords deathtarget gate_dead way_shut_trap shut-trap way_prey_trapped held-trap
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_companion_test.cpp
#include "bot/brain/way_gates.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "bot/brain/buttons.hpp"
#include "bot/brain/pilot_parts.hpp"
#include "bot/brain/way_bosses.hpp"
#include "bot/brain/way_parts.hpp"
#include "bot/brain/way_through.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/trace.hpp"
#include "shooterbots/nav.hpp"

namespace ge::shooterbots {

namespace sh = ge::shooter;

bool trigger_waits(const EntityBlock& b) {
  const char* sf = block_value(b, "spawnflags");
  return sf != nullptr && (std::atoi(sf) & kTriggerWaits) != 0;
}

int way_monster_near(const BotView& s, sh::Vec3f at, float within) {
  int best = -1;
  for (int e = s.sv.set.maxclients + 1; e < s.sv.num_edicts; e++) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    const bool monster = (d.flags & sh::kFlagMonster) != 0 || d.solid == sh::kSolidSlidebox;
    if (d.free || !monster || d.health <= 0) continue;
    const float far = way_parts::dist(d.origin, at);
    if (far < within) {
      best = e;
      within = far;
    }
  }
  return best;
}

void way_gate_names(WayStep& st, const char* name, const std::vector<EntityBlock>& blocks,
                    const BotView& s) {
  constexpr size_t kMostNames = 8;  // a chain of wakers is a few names long
  st.gate.emplace_back(name);
  for (size_t k = 0; k < st.gate.size() && st.gate.size() < kMostNames; k++)
    for (const EntityBlock& by : blocks) {
      const char* bt = block_value(by, "target");
      const char* bn = block_value(by, "targetname");
      if (!bt || !bn || st.gate[k] != bt) continue;
      bool known = false;
      for (const std::string& gn : st.gate) known = known || gn == bn;
      if (known) continue;
      st.gate.emplace_back(bn);
      const char* wait = block_value(by, "delay");
      if (wait != nullptr) st.gate_delay_s += static_cast<float>(std::atof(wait));
    }
  // A monster whose death fires one of the names (biggun's boss: its death wakes the strip by the
  // only door north), found by its spot among the monsters standing at the start.
  constexpr float kSpawnNear = 64;  // a monster this near its block's spot is that block's, units
  for (const EntityBlock& by : blocks) {
    const char* dt = block_value(by, "deathtarget");
    const char* org = block_value(by, "origin");
    if (!dt || !org) continue;
    bool gates = false;
    for (const std::string& gn : st.gate) gates = gates || gn == dt;
    if (!gates) continue;
    const sh::Vec3f at = way_parts::origin_of(org);
    const int best = way_monster_near(s, at, kSpawnNear);
    if (best >= 0) st.gate_dead.push_back(best);
  }
  // One a flag of the unit wakes is tried: what was done on another map may have set it, and no
  // sight tells (city3's barrier, down again once he comes back with both of city2's things).
  for (const EntityBlock& by : blocks) {
    const char* cn = block_value(by, "classname");
    const char* bt = block_value(by, "target");
    if (cn != nullptr && bt != nullptr && std::strcmp(cn, "target_crosslevel_target") == 0 &&
        std::find(st.gate.begin(), st.gate.end(), bt) != st.gate.end()) {
      st.gate.clear();
      return;
    }
  }
  st.left_until = kWayForever;
}

void way_wake_gates(WayThrough& w, const BotView& s, double t) {
  for (WayStep& st : w.steps) {
    if (st.gate.empty()) continue;
    bool live = false;
    for (const WayStep& o : w.steps)
      for (const std::string& gn : st.gate) live = live || ((o.done || o.ever) && o.target == gn);
    for (const int e : st.gate_dead) {
      const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
      live = live || d.free || d.health <= 0;
    }
    if (!live) continue;
    // Fired through a relay that waits, it is dead a while yet: city3's laser strip, crossed a
    // second too soon, was never gone back to.
    if (st.gate_live_at < 0) st.gate_live_at = t + static_cast<double>(st.gate_delay_s);
    if (t < st.gate_live_at) continue;
    st.gate.clear();
    st.left_until = -1;
  }
}

// Whether a trigger's box reaches `self`'s side of the upright door `de`: he touches it stood
// against the shut door. One wholly on the far side opens it for whoever is in there alone, and so
// does one that begins inside the door's own box (ware1's behind its warehouse door: he stood
// before the door on the near side for two minutes).
static bool trigger_this_side(const WayStep& st, const sh::Edict& de, sh::Vec3f self) {
  constexpr float kTouch = 1;  // boxes this near touch, units
  const bool thin_x = de.absmax.x - de.absmin.x < de.absmax.y - de.absmin.y;
  const float lo = thin_x ? de.absmin.x : de.absmin.y, hi = thin_x ? de.absmax.x : de.absmax.y;
  const float at = thin_x ? self.x : self.y;
  if (at < lo) return (thin_x ? st.lo.x : st.lo.y) <= lo + kTouch;
  if (at > hi) return (thin_x ? st.hi.x : st.hi.y) >= hi - kTouch;
  return true;
}

// Whether the last plan reached node `to` by a way that passes neither over door `e` nor through
// it.
static bool reached_round(const WayThrough& w, const NavGraph& g, int32_t to, int32_t e) {
  if (!w.search.reached(to)) return false;
  for (int32_t n = to; n >= 0; n = w.search.prev(n)) {
    const auto i = static_cast<size_t>(n);
    if (g.nodes[i].mover == e || (i < w.node_door.size() && w.node_door[i] == e)) return false;
    const int32_t before = w.search.prev(n);
    for (const WayThrough::Crossing& c : w.crossings)
      if (c.door == e && c.from == before && g.links[static_cast<size_t>(c.link)].to == n)
        return false;
  }
  return true;
}

// Whether the last plan comes to node `to`, past door `de` (edict `e`), before it comes to the
// door's other side. Told by the door's being passed alone, a trigger with a way round to it too
// answered no with the door taken as open (the shortest way was through it) and yes with it shut:
// at e2m5's inner door he turned round twice a second for two minutes, a thing he wanted behind it.
static bool reached_first(const WayThrough& w, const NavGraph& g, const sh::Edict& de, int32_t to,
                          int32_t e) {
  if (!reached_round(w, g, to, e)) return false;
  const bool thin_x = de.absmax.x - de.absmin.x < de.absmax.y - de.absmin.y;
  const sh::Vec3f mid = (de.absmin + de.absmax) * 0.5f;
  const auto past = [&](int32_t n) {
    const sh::Vec3f o = g.nodes[static_cast<size_t>(n)].origin;
    return thin_x ? o.x > mid.x : o.y > mid.y;
  };
  for (const WayThrough::Crossing& c : w.crossings)
    if (c.door == e && past(c.from) != past(to) && w.search.reached(c.from) &&
        w.search.cost(c.from) < w.search.cost(to))
      return false;
  return true;
}

static bool no_plan(const WayThrough& w, const NavGraph& g, const WayStep& st) {
  return st.node < 0 || w.search.nodes() != g.nodes.size();
}

// Whether he gets to touch trigger `st`, wholly on one side of door `de`, before the door: the
// last plan reached it some other way. With no plan yet it is told by the side he stands on.
// (The side alone opened power2's door in the hall above to him in the room under it: a trigger
// behind it, a hundred and eighty nodes off, dropped again each time he crossed below the door.)
static bool trigger_reached(const WayThrough& w, const NavGraph& g, const WayStep& st,
                            const sh::Edict& de, int32_t e, sh::Vec3f self) {
  const bool thin_x = de.absmax.x - de.absmin.x < de.absmax.y - de.absmin.y;
  const bool both = trigger_this_side(st, de,
                                      thin_x ? sh::Vec3f{de.absmin.x - 1, self.y, self.z}
                                             : sh::Vec3f{self.x, de.absmin.y - 1, self.z}) &&
                    trigger_this_side(st, de,
                                      thin_x ? sh::Vec3f{de.absmax.x + 1, self.y, self.z}
                                             : sh::Vec3f{self.x, de.absmax.y + 1, self.z});
  if (both) return true;
  if (no_plan(w, g, st)) return trigger_this_side(st, de, self);
  return reached_first(w, g, de, st.node, e);
}

// Whether he is near enough to the door `de` for the side he stands on to be its side.
static bool beside_door(const sh::Edict& de, sh::Vec3f self) {
  constexpr float kNear = 256, kLevel = 96;  // across the floor and up or down, units
  return self.x > de.absmin.x - kNear && self.x < de.absmax.x + kNear &&
         self.y > de.absmin.y - kNear && self.y < de.absmax.y + kNear &&
         self.z > de.absmin.z - kLevel && self.z < de.absmax.z + kLevel;
}

// From afar his side of the door's plane says nothing of the way he will come by (ware1: the plane
// of a door two rooms away ran across the hall he walked, and at each step over it he turned for
// another goal, five minutes long): held open from there till he has seen it shut, and then once
// the last plan reached the trigger with the door shut.
bool way_touch_opened(const WayThrough& w, const NavGraph& g, const sh::Edict& de, int32_t e,
                      sh::Vec3f self) {
  const bool beside = beside_door(de, self);
  const bool was_shut =
      std::find(w.held_shut_was.begin(), w.held_shut_was.end(), e) != w.held_shut_was.end();
  constexpr float kAcross = 32;  // the trigger's box this near the door's counts as on it
  for (const WayStep& st : w.steps) {
    // (Not one a key's lock answers: base3's blue door, walked to before its key and waited at
    // for minutes.)
    if (st.kind != WayKind::trigger || !st.repeats || st.keyed || !st.gate.empty() ||
        st.left_until >= kWayForever)
      continue;
    bool its = false;
    for (const int d : st.doors) its = its || d == e;
    if (its && st.lo.x < de.absmax.x + kAcross && st.hi.x > de.absmin.x - kAcross &&
        st.lo.y < de.absmax.y + kAcross && st.hi.y > de.absmin.y - kAcross &&
        st.lo.z < de.absmax.z + kAcross && st.hi.z > de.absmin.z - kAcross &&
        (beside ? trigger_reached(w, g, st, de, e, self)
                : !was_shut ||
                      (st.reached && (no_plan(w, g, st) || reached_first(w, g, de, st.node, e)))))
      return true;
  }
  return false;
}

// Whether falling from `from` to `to` he passes through live trigger `st` before the door `de`
// under it: he falls straight down where he lands.
static bool falls_through(const WayStep& st, const sh::Edict& de, sh::Vec3f from, sh::Vec3f to) {
  constexpr float kHalf = 16, kFeet = 24, kHead = 32;  // his box about his origin, units
  return st.kind == WayKind::trigger && !st.keyed && st.gate.empty() && st.hi.z >= de.absmax.z &&
         to.z - kFeet < st.lo.z && from.z + kHead > st.hi.z && to.x + kHalf > st.lo.x &&
         to.x - kHalf < st.hi.x && to.y + kHalf > st.lo.y && to.y - kHalf < st.hi.y;
}

void way_fall_opens(WayThrough& w, const NavGraph& g, const BotView& s) {
  std::erase_if(w.crossings, [&](const WayThrough::Crossing& c) {
    const NavLink& l = g.links[static_cast<size_t>(c.link)];
    if (l.kind != NavKind::drop && l.kind != NavKind::jump) return false;
    for (const WayStep& st : w.steps)
      if (std::find(st.doors.begin(), st.doors.end(), c.door) != st.doors.end() &&
          falls_through(st, s.sv.edicts[static_cast<size_t>(c.door)],
                        g.nodes[static_cast<size_t>(c.from)].origin,
                        g.nodes[static_cast<size_t>(l.to)].origin))
        return true;
    return false;
  });
}

void way_trigger_sides(WayThrough& w, const NavGraph& g, const BotView& s) {
  for (WayStep& st : w.steps) {
    st.reached = st.node >= 0 && w.search.reached(st.node);
    if (st.kind != WayKind::trigger || st.done || st.doors.empty() || st.node < 0 || st.reached)
      continue;
    const sh::Vec3f mid = (st.lo + st.hi) * 0.5f;
    int32_t best = -1;
    float best_d = 0;
    for (size_t n = 0; n < g.nodes.size(); n++) {
      const sh::Vec3f o = g.nodes[n].origin;
      // a player's box there meets the trigger's
      if (!w.search.reached(static_cast<int32_t>(n)) || o.x + 16 < st.lo.x || o.x - 16 > st.hi.x ||
          o.y + 16 < st.lo.y || o.y - 16 > st.hi.y || o.z + 32 < st.lo.z || o.z - 24 > st.hi.z)
        continue;
      // Not in the door itself, which the first plan may take for open (waste3's key lock: he kept
      // to a place in its doorway, and had no route there for the rest of the map).
      if (way_parts::in_own_door(st, s, o)) continue;
      const sh::Vec3f d = o - mid;
      const float dd = d.x * d.x + d.y * d.y + d.z * d.z;
      if (best < 0 || dd < best_d) {
        best = static_cast<int32_t>(n);
        best_d = dd;
      }
    }
    if (best < 0) continue;
    st.node = best;
    st.reached = true;
  }
}

void way_shot_sides(WayThrough& w, Fighter& f, const NavGraph& g, const BotView& s, double t) {
  constexpr double kSoughtEvery_s = 5;  // the search traces many lines: not at every plan
  // Each node: 1 when the way to it rides a door the step at hand opens, 0 when not, -1 not known.
  std::vector<int8_t> via;
  for (WayStep& st : w.steps) {
    if (st.kind != WayKind::button || st.done || st.button < 0 || st.node < 0 ||
        t - st.shot_sought < kSoughtEvery_s)
      continue;
    ButtonSpot& bs = f.button_spots[static_cast<size_t>(st.button)];
    if (!bs.shoot) continue;
    // One whose door shuts again soon: from the place in time for it he gets to first, and from
    // elsewhere only once none has been in reach for a long while.
    if (bs.in_time) {
      constexpr double kInTimeWait_s = 90;
      int32_t to = -1;
      for (const int32_t n : bs.press_nodes)
        if (w.search.reached(n) && (to < 0 || w.search.cost(n) < w.search.cost(to))) to = n;
      if (to >= 0) st.node = bs.node = to;
      if (to >= 0 || st.away_since < 0) st.away_since = t;
      if (bs.within || t - st.away_since < kInTimeWait_s) continue;
    }
    // Reached only by riding what the shot opens (hip1m5's pillar, sunk by a shot at the ceiling
    // above its top): no way there, so shot from a place he reaches without it.
    via.assign(g.nodes.size(), -1);
    const auto rides_door = [&](int32_t n) {
      int32_t a = n;
      std::vector<int32_t> walk;
      while (a >= 0 && via[static_cast<size_t>(a)] < 0) {
        walk.push_back(a);
        a = w.search.prev(a);
      }
      int8_t v = a >= 0 ? via[static_cast<size_t>(a)] : 0;
      for (size_t k = walk.size(); k-- > 0;) {
        const int32_t mv = g.nodes[static_cast<size_t>(walk[k])].mover;
        for (const int d : st.doors) v = static_cast<int8_t>(v | (mv >= 0 && mv == d ? 1 : 0));
        via[static_cast<size_t>(walk[k])] = v;
      }
      return v != 0;
    };
    if (w.search.reached(st.node) && !rides_door(st.node)) continue;
    st.shot_sought = t;
    // Seen from level ground, it is shot from no steep place (`button_node`): he slides off one as
    // he aims, and the level place is gone to once the way there is open (e3m3's walk by the lava).
    const auto level = [&](int32_t n) {
      return level_footing(s, g.nodes[static_cast<size_t>(n)].origin, bs.doors);
    };
    const bool level_only = !bs.press_nodes.empty() && level(bs.press_nodes.front());
    int32_t best = -1;
    float best_d = kShotFrom * kShotFrom;
    for (size_t n = 0; n < g.nodes.size(); n++) {
      // Nor from a mover's top (hip1m1's exit button, seen only from a lift's floor at its foot:
      // with the lift up he stood over its shaft for good).
      if (!w.search.reached(static_cast<int32_t>(n)) || g.nodes[n].mover >= 0 ||
          rides_door(static_cast<int32_t>(n)))
        continue;
      const sh::Vec3f o = g.nodes[n].origin;
      const sh::Vec3f d = o - bs.at;
      const float dd = d.x * d.x + d.y * d.y + d.z * d.z;
      if (dd >= best_d || (level_only && !level(static_cast<int32_t>(n)))) continue;
      // The eye and the muzzle either side of it see it, with room to spare: a line that grazes
      // the door it is shot through misses (the shot leaves the gun, not the eye).
      constexpr float kOffsets[5][3] = {
          {0, 0, 22}, {8, 0, 14}, {-8, 0, 14}, {0, 8, 14}, {0, -8, 14}};
      bool clear = true;
      for (const auto& off : kOffsets) {
        const sh::Vec3f from{o.x + off[0], o.y + off[1], o.z + off[2]};
        const sh::HullTrace tr =
            sh::trace_move(s.sv, from, {}, {}, bs.at, sh::kTraceNoMonsters, -1);
        clear = clear && way_shot_sees(tr, bs.ent);  // nor from inside a mover
        if (!clear) break;
      }
      if (!clear) continue;
      best = static_cast<int32_t>(n);
      best_d = dd;
    }
    if (best >= 0) st.node = bs.node = best;
  }
}

void way_door_opened(WayThrough& w, const Fighter& f, const BotView& s, size_t k, bool moved,
                     double t) {
  constexpr float kBeside = 64;  // a step this near the door's box is behind it, or by it
  w.locked_opened.resize(w.locked.size(), 0);
  const bool was = w.locked_opened[k] != 0;
  w.locked_opened[k] = moved ? 1 : 0;
  if (!moved || was) return;
  const sh::WorldEntity& door = s.world.entities[static_cast<size_t>(w.locked[k])];
  for (WayStep& st : w.steps) {
    if (st.done || st.left_until <= t || st.left_until >= kWayForever) continue;
    // A button's step keeps no box: it is where the button is.
    const bool button = st.button >= 0;
    const sh::Vec3f lo = button ? f.button_spots[static_cast<size_t>(st.button)].at : st.lo;
    const sh::Vec3f hi = button ? lo : st.hi;
    if (lo.x > door.absmax.x + kBeside || hi.x < door.absmin.x - kBeside ||
        lo.y > door.absmax.y + kBeside || hi.y < door.absmin.y - kBeside ||
        lo.z > door.absmax.z + kBeside || hi.z < door.absmin.z - kBeside)
      continue;
    st.left_until = -1;
    st.tries = 0;
  }
}

bool way_tough_wall(const EntityBlock& b) {
  const char* cn = sb::block_value(b, "classname");
  const char* health = sb::block_value(b, "health");
  return cn != nullptr && health != nullptr && std::strcmp(cn, "func_explosive") == 0 &&
         std::atof(health) >= kToughWall;
}

bool way_laser_opens(const BotView& s, const std::vector<EntityBlock>& blocks, const char* name,
                     std::vector<int>& out) {
  constexpr double kBeam = 2048;  // how far a beam reaches, units
  bool any = false;
  for (const EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    const char* named = sb::block_value(b, "targetname");
    const char* org = sb::block_value(b, "origin");
    if (cn == nullptr || named == nullptr || org == nullptr ||
        std::strcmp(cn, "target_laser") != 0 || std::strcmp(named, name) != 0)
      continue;
    const char* angle = sb::block_value(b, "angle");
    const double yaw = angle != nullptr ? std::atof(angle) : 0;
    if (yaw < 0) continue;  // straight up or down
    const double turn = yaw * (core::kPi / 180.0);
    const sh::Vec3f from = way_parts::origin_of(org);
    const sh::Vec3f to{from.x + static_cast<float>(core::libm::cos(turn) * kBeam),
                       from.y + static_cast<float>(core::libm::sin(turn) * kBeam), from.z};
    for (const EntityBlock& wall : blocks) {
      const char* model = sb::block_value(wall, "model");
      const int e = model != nullptr && way_tough_wall(wall) ? way_parts::edict_of(s, model) : -1;
      if (e < 0) continue;
      const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
      if (!way_parts::crosses(from, to, d.absmin, d.absmax)) continue;
      any = true;
      if (std::find(out.begin(), out.end(), e) == out.end()) out.push_back(e);
    }
  }
  return any;
}

bool way_train_opens(WayThrough& w, const BotView& s, const std::vector<EntityBlock>& blocks,
                     const EntityBlock& train,
                     const std::function<bool(const std::string&, std::vector<int>&)>& names_door,
                     std::vector<int>& out) {
  constexpr int kMostCorners = 32;
  const char* model = sb::block_value(train, "model");
  const int e = model ? way_parts::edict_of(s, model) : -1;
  if (e < 0) return false;
  WayThrough::Passing p;
  p.train = e;
  std::vector<int> doors;
  const char* first = sb::block_value(train, "target");
  bool stops = false;
  const char* next = first;
  for (int guard = 0; next != nullptr && guard < kMostCorners; guard++) {
    if (guard > 0 && std::strcmp(next, first) == 0) break;  // round the chain
    const EntityBlock* corner = nullptr;
    for (const EntityBlock& c : blocks) {
      const char* cn = sb::block_value(c, "classname");
      const char* name = sb::block_value(c, "targetname");
      if (cn != nullptr && name != nullptr && std::strcmp(cn, "path_corner") == 0 &&
          std::strcmp(name, next) == 0)
        corner = &c;
    }
    if (corner == nullptr || sb::block_value(*corner, "origin") == nullptr) break;
    const sh::Vec3f at = way_parts::origin_of(sb::block_value(*corner, "origin"));
    if (guard == 0) p.rest = p.end = at;
    const char* wait = sb::block_value(*corner, "wait");
    if (!stops && wait != nullptr && std::atof(wait) < 0) {
      stops = true;
      p.end = at;
    }
    if (const char* names = sb::block_value(*corner, "pathtarget")) names_door(names, doors);
    next = sb::block_value(*corner, "target");
  }
  for (const int d : doors) {
    if (d == e || std::find(out.begin(), out.end(), d) != out.end()) continue;
    out.push_back(d);
    p.door = d;
    const auto same = [&](const WayThrough::Passing& q) { return q.door == d && q.train == e; };
    if (std::none_of(w.passing.begin(), w.passing.end(), same)) w.passing.push_back(p);
  }
  return !doors.empty();
}

// What he went in for past a door open for a while still comes first this long after.
constexpr double kBriefKept_s = 20;

int way_brief_step(WayThrough& w, const Fighter& f, const MapNav& nav, const BotView& s,
                   int32_t from, double t, const std::function<bool(int32_t)>& reach,
                   const std::function<bool(size_t)>& no_place, int32_t& look) {
  look = -1;
  std::vector<int32_t> without = w.barred;
  for (size_t k = 0; k < w.locked.size() && k < w.locked_back.size(); k++)
    if (w.locked_back[k] > 0 && way_parts::locked_moved(w, s, k)) without.push_back(w.locked[k]);
  const int was = std::exchange(w.brief, -1);
  const int32_t was_look = std::exchange(w.brief_look, -1);
  if (without.size() == w.barred.size()) return -1;
  // What he came through for, kept to: with one side's button and the other side's rooms each
  // only past the doors (bunk1's two lifts, held open by the party), he turned back at every
  // crossing for what the other side had, for minutes.
  const auto open_step = [&](size_t k) {
    const WayStep& st = w.steps[k];
    return !st.done && !st.ever && t >= st.left_until && reach(st.node);
  };
  const auto unseen_place = [&](int32_t n) {
    const auto i = static_cast<size_t>(n);
    return !w.seen[i] && w.search.reached(n) && !no_place(i);
  };
  if (was >= 0 && static_cast<size_t>(was) < w.steps.size() &&
      open_step(static_cast<size_t>(was))) {
    w.brief_to_at = t;
    return w.brief = was;
  }
  if (was_look >= 0 && unseen_place(was_look)) {
    w.brief_to_at = t;
    look = w.brief_look = was_look;
    return -1;
  }
  ge::ai::Search kept;
  way_parts::reach_past(nav.graph, from, without, w.node_door, f.bot.pilot.pilot.set.jumper, kept,
                        &w);
  way_parts::shut_crossings(w, w.barred, nav.graph.links.size());  // the plan's own again
  // Inside, past the door: what he went in for comes first, and the side he came from is no place
  // to go back to in haste (biggun's door, open for good: each step past it made the other side the
  // one to hurry to, and he walked to and fro through it for three minutes).
  // Not one he turned from long since (e4m5's shot button, the length of the map behind him: each
  // time a door ahead stood open it called him back from the way out).
  if (t - w.brief_to_at > kBriefKept_s) w.brief_to = -1;
  if (w.brief_to >= 0 && kept.reached(w.brief_to)) {
    for (size_t k = 0; k < w.steps.size(); k++) {
      const WayStep& st = w.steps[k];
      if (st.node == w.brief_to && !st.done && !st.ever && t >= st.left_until)
        return w.brief_to_at = t, static_cast<int>(k);
    }
    if (!w.seen[static_cast<size_t>(w.brief_to)] && !no_place(static_cast<size_t>(w.brief_to))) {
      look = w.brief_to;
      w.brief_to_at = t;
    }
    return -1;
  }
  int best = -1;
  for (size_t k = 0; k < w.steps.size(); k++) {
    const WayStep& st = w.steps[k];
    // Not a way out of the map: it is taken once all else is done, whatever stands open (fact2's
    // way back to fact1 past a door of its own: he turned to it at every crossing and back to the
    // monster he was after, for eight minutes).
    if (way_exit(st) || !open_step(k) || kept.reached(st.node)) continue;
    if (best < 0 || w.search.cost(st.node) < w.search.cost(w.steps[static_cast<size_t>(best)].node))
      best = static_cast<int>(k);
  }
  if (best >= 0) {
    w.brief_to = w.steps[static_cast<size_t>(best)].node;
    w.brief_to_at = t;
    return w.brief = best;
  }
  const auto unseen = [&](int32_t n) { return unseen_place(n) && !kept.reached(n); };
  if (w.explore >= 0 && unseen(w.explore)) {  // the one he is on, kept to
    look = w.brief_look = w.explore;
    return -1;
  }
  for (size_t i = 0; i < nav.graph.nodes.size(); i++) {
    const auto n = static_cast<int32_t>(i);
    if (unseen(n) && (look < 0 || w.search.cost(n) < w.search.cost(look))) look = n;
  }
  w.brief_look = w.brief_to = look;
  w.brief_to_at = t;
  return -1;
}

void way_key_monsters(WayThrough& w, const BotView& s, const std::vector<EntityBlock>& blocks) {
  w.key_monsters.clear();
  // Whether name `t` names a door of `locked`.
  const auto locked_door = [&](const char* t) {
    for (const EntityBlock& d : blocks) {
      const char* dn = block_value(d, "targetname");
      const char* model = block_value(d, "model");
      if (!dn || !model || std::strcmp(dn, t) != 0) continue;
      const int e = way_parts::edict_of(s, model);
      for (const int l : w.locked)
        if (e >= 0 && l == e) return true;
    }
    return false;
  };
  for (const EntityBlock& m : blocks) {
    const char* cn = block_value(m, "classname");
    const char* target = block_value(m, "target");
    const char* org = block_value(m, "origin");
    if (!cn || !target || !org || std::strncmp(cn, "monster_", 8) != 0) continue;
    bool opens = locked_door(target);
    for (const EntityBlock& r : blocks) {  // or through a counter or a relay
      const char* rc = block_value(r, "classname");
      const char* rn = block_value(r, "targetname");
      const char* rt = block_value(r, "target");
      if (opens || !rc || !rn || !rt || std::strcmp(rn, target) != 0) continue;
      if (std::strcmp(rc, "trigger_counter") == 0 || std::strcmp(rc, "trigger_relay") == 0)
        opens = locked_door(rt);
    }
    if (!opens) continue;
    // Its edict: the monster standing nearest where the map puts it.
    sh::Vec3f o;
    if (std::sscanf(org, "%f %f %f", &o.x, &o.y, &o.z) != 3) continue;
    int best = -1;
    float best_d = 64;
    for (int e = s.sv.set.maxclients + 1; e < s.sv.num_edicts; e++) {
      const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
      if (d.free || (d.flags & sh::kFlagMonster) == 0) continue;
      const float dd = way_parts::dist(d.origin, o);
      if (dd < best_d) {
        best = e;
        best_d = dd;
      }
    }
    if (best >= 0) w.key_monsters.push_back(best);
  }
}

int way_key_prey(const WayThrough& w, const BotView& s, const NavGraph& g, int32_t& node,
                 double& cost) {
  int prey = -1;
  for (const int e : w.key_monsters) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    if (d.free || d.health <= 0 || d.solid == sh::kSolidNot) continue;
    const int32_t n = nav_nearest(g, d.origin);
    if (n < 0 || !w.search.reached(n)) continue;
    if (prey < 0 || w.search.cost(n) < cost) {
      prey = e;
      node = n;
      cost = w.search.cost(n);
    }
  }
  return prey;
}

bool way_lit_bridge(WayThrough& w, const MapNav& nav, int e) {
  for (const NavBridge& br : nav.bridges)
    if (br.lit && br.ent == e) {
      w.locked.push_back(e);
      w.locked_at.push_back(br.spawn);
      w.locked_turns.push_back(kLockedLit);
      for (const int32_t n : br.nodes) w.node_door[static_cast<size_t>(n)] = e;
      return true;
    }
  return false;
}

int way_wall_floor(WayThrough& w, const MapNav& nav, const char* model) {
  for (const NavBridge& br : nav.bridges)
    if (br.wall > 0 && br.wall == std::atoi(model + 1)) {
      w.locked.push_back(br.ent);
      w.locked_at.push_back(br.spawn);
      w.locked_turns.push_back(kLockedUnmet);
      w.locked_back.push_back(0);
      for (const int32_t n : br.nodes) w.node_door[static_cast<size_t>(n)] = br.ent;
      return br.ent;
    }
  return -1;
}

std::vector<uint8_t> way_shut_trap(const NavGraph& g, const std::vector<uint8_t>& core,
                                   const std::vector<int32_t>& barred) {
  const size_t nn = g.nodes.size();
  std::vector<uint8_t> out(nn, 0);
  if (barred.empty() || core.size() != nn) return out;
  const auto open = [&](const NavLink& l) {
    if (nav_blast(l.kind)) return false;
    for (const int32_t b : barred)
      if (l.mover == b) return false;
    return true;
  };
  // Each node's links in, then a walk backward from the core over the open ones.
  std::vector<int32_t> start(nn + 1, 0);
  for (const NavLink& l : g.links)
    if (open(l)) start[static_cast<size_t>(l.to) + 1]++;
  for (size_t n = 0; n < nn; n++) start[n + 1] += start[n];
  std::vector<int32_t> from(static_cast<size_t>(start.back())),
      fill(start.begin(), start.end() - 1);
  for (size_t a = 0; a < nn; a++) {
    const NavNode& n = g.nodes[a];
    for (int32_t k = 0; k < n.links; k++) {
      const NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
      if (open(l))
        from[static_cast<size_t>(fill[static_cast<size_t>(l.to)]++)] = static_cast<int32_t>(a);
    }
  }
  std::vector<uint8_t> back = core;
  std::vector<int32_t> queue;
  for (size_t n = 0; n < nn; n++)
    if (back[n]) queue.push_back(static_cast<int32_t>(n));
  for (size_t q = 0; q < queue.size(); q++) {
    const auto n = static_cast<size_t>(queue[q]);
    for (int32_t x = start[n]; x < start[n + 1]; x++) {
      const int32_t a = from[static_cast<size_t>(x)];
      if (back[static_cast<size_t>(a)]) continue;
      back[static_cast<size_t>(a)] = 1;
      queue.push_back(a);
    }
  }
  for (size_t n = 0; n < nn; n++) out[n] = back[n] ? 0 : 1;
  return out;
}

namespace {

bool named(const EntityBlock& b, const char* key, const char* name) {
  const char* v = block_value(b, key);
  return v != nullptr && std::strcmp(v, name) == 0;
}

// Whether a train that starts on passes path corner `corner` on its way round. One no name calls
// starts on whatever its flags say (fact1's two rams, each opening the slab over its pit as it
// comes up: taken for gates, the way out over a slab came and went every six seconds and he turned
// back from it for seven minutes).
bool on_a_running_path(const std::vector<EntityBlock>& blocks, const EntityBlock& corner) {
  constexpr int kPathCorners = 64;  // followed no further: a path goes round
  const char* at = block_value(corner, "targetname");
  if (at == nullptr) return false;
  for (const EntityBlock& b : blocks) {
    const char* sf = block_value(b, "spawnflags");
    const bool on =
        block_value(b, "targetname") == nullptr || (sf != nullptr && (std::atoi(sf) & 1) != 0);
    if (!named(b, "classname", "func_train") || !on) continue;
    const char* next = block_value(b, "target");
    for (int n = 0; n < kPathCorners && next != nullptr; n++) {
      if (std::strcmp(next, at) == 0) return true;
      const char* here = next;
      next = nullptr;
      for (const EntityBlock& c : blocks)
        if (named(c, "classname", "path_corner") && named(c, "targetname", here))
          next = block_value(c, "target");
    }
  }
  return false;
}

bool on_clock(const std::vector<EntityBlock>& blocks, const char* name, int deep) {
  if (name == nullptr || deep <= 0) return false;
  bool clock = false;
  for (const EntityBlock& b : blocks) {
    if (named(b, "pathtarget", name)) {
      if (!on_a_running_path(blocks, b)) return false;
      clock = true;
    }
    if (!named(b, "target", name)) continue;
    const char* sf = block_value(b, "spawnflags");
    const bool runs = named(b, "classname", "func_timer") && sf != nullptr && (std::atoi(sf) & 1);
    if (!runs && !(named(b, "classname", "trigger_relay") &&
                   on_clock(blocks, block_value(b, "targetname"), deep - 1)))
      return false;
    clock = true;
  }
  return clock;
}

}  // namespace

bool way_on_clock(const std::vector<EntityBlock>& blocks, const char* name) {
  constexpr int kRelays = 4;  // relays in a row it is followed through
  return on_clock(blocks, name, kRelays);
}

bool way_prey_trapped(const std::vector<uint8_t>& trap, const std::vector<uint8_t>& held, int32_t n,
                      int32_t from) {
  const auto at = [&](int32_t x) {
    if (x < 0) return false;
    const auto i = static_cast<size_t>(x);
    return (i < trap.size() && trap[i] != 0) || (i < held.size() && held[i] != 0);
  };
  return at(n) && !at(from);
}

void way_raised_walls(WayThrough& w, Fighter& f, const NavGraph& g, const BotView& s) {
  std::erase_if(w.raised, [&](const WayThrough::RaisedWall& r) {
    const int e = way_parts::edict_of(s, r.model.c_str());
    if (r.floor >= 0) {
      const bool put_up = std::any_of(r.steps.begin(), r.steps.end(),
                                      [&](int k) { return w.steps[static_cast<size_t>(k)].done; });
      if (e >= 0 || put_up) w.met.push_back(r.floor);
      return e >= 0 || put_up;
    }
    if (e < 0) return false;
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    w.locked.push_back(e);
    w.locked_at.push_back(d.origin);
    w.locked_turns.push_back(kLockedShown);
    w.locked_back.push_back(0);
    w.walls.push_back(e);
    // A player's box overlapping the wall's, a hair inside (as `way_init`'s gates).
    const sh::Vec3f lo = d.absmin + sh::Vec3f{-15, -15, -31}, hi = d.absmax + sh::Vec3f{15, 15, 23};
    for (size_t a = 0; a < g.nodes.size(); a++) {
      const sb::NavNode& n = g.nodes[a];
      for (int32_t li = n.first_link; li < n.first_link + n.links; li++) {
        const sh::Vec3f to =
            g.nodes[static_cast<size_t>(g.links[static_cast<size_t>(li)].to)].origin;
        if (way_link_in_box(n.origin, to, lo, hi, false))
          w.crossings.push_back({li, static_cast<int32_t>(a), e});
      }
    }
    for (const int k : r.steps) {
      WayStep& st = w.steps[static_cast<size_t>(k)];
      st.doors.push_back(e);
      if (st.button >= 0) f.button_spots[static_cast<size_t>(st.button)].doors.push_back(e);
    }
    return true;
  });
}

bool way_call_blocked(const NavMover::Call& c, sh::Vec3f lo, sh::Vec3f hi) {
  constexpr float kIn = 2;  // a box that only brushes him is no wall (an edict's is a unit wider)
  constexpr float kHalf = 16;  // half a player's width
  const sh::Vec3f mid = (c.lo + c.hi) * 0.5f, half = (c.hi - c.lo) * 0.5f;
  const float deep = std::fabs(c.into.x) * half.x + std::fabs(c.into.y) * half.y;
  const sh::Vec3f stood = mid - c.into * (deep + kHalf);
  const sh::Vec3f along{c.into.y, -c.into.x, 0};
  const float wide = std::fabs(along.x) * half.x + std::fabs(along.y) * half.y;
  // Before its middle and before either end of it.
  return std::ranges::all_of(std::array{-wide, 0.f, wide}, [&](float side) {
    const sh::Vec3f at = stood + along * side;
    return at.x + kHalf > lo.x + kIn && at.x - kHalf < hi.x - kIn && at.y + kHalf > lo.y + kIn &&
           at.y - kHalf < hi.y - kIn && mid.z > lo.z - kHalf && mid.z < hi.z + kHalf;
  });
}

void way_parked_calls(WayThrough& w, const NavGraph& g, const BotView& s) {
  w.parked.clear();
  for (const NavMover& m : g.movers) {
    for (const NavMover::Call& c : m.calls) {
      if (!c.beside) continue;
      // Another button that sends the car the same way from there will do.
      if (std::ranges::any_of(m.calls, [&](const NavMover::Call& o) {
            return &o != &c && o.stop == c.stop && o.up == c.up;
          }))
        continue;
      for (size_t k = 0; k < w.locked.size(); k++) {
        const int32_t e = w.locked[k];
        const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
        if (e == m.ent || d.free || d.modelindex <= 0 || way_parts::locked_moved(w, s, k) ||
            !way_call_blocked(c, d.absmin, d.absmax))
          continue;
        w.parked.push_back(e);
        for (size_t a = 0; a < g.nodes.size(); a++) {
          const NavNode& n = g.nodes[a];
          if (n.mover != m.ent || n.stop != c.stop) continue;
          for (int32_t li = n.first_link; li < n.first_link + n.links; li++) {
            const NavLink& l = g.links[static_cast<size_t>(li)];
            const NavNode& to = g.nodes[static_cast<size_t>(l.to)];
            if (to.mover != m.ent || to.stop < 0 || to.stop == c.stop || c.up != (to.stop > c.stop))
              continue;
            const bool known = std::ranges::any_of(w.crossings, [&](const WayThrough::Crossing& x) {
              return x.link == li && x.door == e;
            });
            if (!known) w.crossings.push_back({li, static_cast<int32_t>(a), e});
          }
        }
      }
    }
  }
}

bool way_unparks(const WayThrough& w, const WayStep& st) {
  return std::ranges::any_of(st.doors, [&](int d) {
    return std::ranges::find(w.parked, static_cast<int32_t>(d)) != w.parked.end();
  });
}

bool way_leaps_harm(const WayThrough& w, const NavGraph& g, int32_t n) {
  for (int32_t p = n < 0 ? -1 : w.search.prev(n); p >= 0; n = p, p = w.search.prev(n))
    if (const NavLink* l = pilot_parts::link_of(g, p, n); l != nullptr && l->deadly) return true;
  return false;
}

}  // namespace ge::shooterbots
