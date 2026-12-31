// Quake III Arena's own bot brain: doors and buttons (q3_brain.hpp says what it does). A door, a
// gate or a bar in a bot's way is looked up in the map's own entities by its inline model; what
// opens it is found by its name among the others' targets (through relays and delays, a few
// levels deep): a button to press or to shoot, a trigger to walk into, or the door itself when it
// must be shot. The bot pushes that opener on a small stack and walks to it in the `opening` mood
// (q3_brain_moods.cpp); the door's areas are shut to its routing meanwhile, so the walk does not
// lead through the closed door.
//
// ge:summary Quake III Arena's bot brain: doors, gates and buttons opened on the way
// ge:keywords q3 bot-brain activate-goal open-door func-button trigger-multiple shoot-button
// ge:keywords foresee-movers mover-areas opener-stack
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_brain_test.cpp
#include <algorithm>
#include <cstdint>
#include <cstdio>  // std::sscanf
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/q3/server/q3_aas.hpp"
#include "shooters_edge/games/q3/server/q3_brain_mind.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"

namespace shooters_edge::server {

namespace sh = ge::shooter;

namespace {

constexpr size_t kMostOpeners = 8;      // openers on the stack at once
constexpr size_t kMostShut = 32;        // a door's areas shut at once
constexpr size_t kMostLevels = 10;      // relays and delays followed between door and opener
constexpr float kWalkSlack = 5;         // seconds over the walk's time before giving up
constexpr float kNoTimeSeconds = 10;    // an opener reached without a walk's time
constexpr float kRecently = 2;          // seconds an opener given up is not gone for again
constexpr float kForeseeEvery = 6;      // seconds between looks along an unchanged route
constexpr int32_t kForeseeAreas = 100;  // areas looked along at most
constexpr int32_t kForeseeHundredths = 1000;
constexpr float kAboveFloor = 24;  // a spot's areas are looked for down from this high
constexpr float kButtonDrop = 100, kShootDrop = 512;
constexpr size_t kAreasDown = 10;
const sh::Vec3f kPointBox{8, 8, 8};

// THE MAP'S OWN ENTITIES (1 the first after the world), and their keys; the last of a key
// written twice counts.

int32_t map_count(const Q3Brains& br) { return static_cast<int32_t>(br.lib.map_entities.size()); }

bool key_of(const Q3Brains& br, int32_t n, std::string_view key, std::string& value) {
  value.clear();
  if (n <= 0 || n >= map_count(br)) return false;
  const auto& pairs = br.lib.map_entities[static_cast<size_t>(n)].pairs;
  for (auto pair = pairs.rbegin(); pair != pairs.rend(); ++pair)
    if (pair->first == key) {
      value = pair->second;
      return true;
    }
  return false;
}

float number_of(const Q3Brains& br, int32_t n, std::string_view key) {
  std::string v;
  return key_of(br, n, key, v) ? static_cast<float>(std::atof(v.c_str())) : 0.0f;
}

// The inline model a map entity is drawn with ("*3": 3), 0 when none.
int32_t model_of(const Q3Brains& br, int32_t n) {
  std::string v;
  if (!key_of(br, n, "model", v) || v.size() < 2 || v[0] != '*') return 0;
  return std::atoi(v.c_str() + 1);
}

std::string class_of(const Q3Brains& br, int32_t n) {
  std::string v;
  key_of(br, n, "classname", v);
  return v;
}

// THE MATCH'S ENTITY of an inline model: a mover, or a trigger; its box in the world. -1: none.
int32_t thing_of(const Q3Brains& br, int32_t model, bool trigger, sh::Vec3f& lo, sh::Vec3f& hi) {
  lo = hi = {};
  const Q3Game& g = *br.game;
  for (int32_t n = 0; n < g.level.entity_count; ++n) {
    const Q3Ent& e = g.ents[n];
    if (!e.in_use || e.s.model != model) continue;
    if (trigger ? e.r.contents != gc::kQ3Trigger : e.s.type != gc::kQ3KindMover) continue;
    lo = e.r.origin + e.r.mins;
    hi = e.r.origin + e.r.maxs;
    return n;
  }
  return -1;
}

bool has_ways(const Q3Brains& br, int32_t area) {
  const auto& settings = br.lib.aas->settings;
  return area > 0 && area < static_cast<int32_t>(settings.size()) &&
         settings[static_cast<size_t>(area)].way_count > 0;
}

int32_t contents_of(const Q3Brains& br, int32_t area) {
  const auto& settings = br.lib.aas->settings;
  return area > 0 && area < static_cast<int32_t>(settings.size())
             ? settings[static_cast<size_t>(area)].contents
             : 0;
}

// The area with ways out under a spot, looking down `drop` units from just above it: the highest
// one, or with `lowest` the last one met. 0: none.
int32_t floor_area(const Q3Brains& br, sh::Vec3f spot, float drop, bool lowest, sh::Vec3f* at) {
  sh::Vec3f from = spot;
  from.z += kAboveFloor;
  sh::Vec3f to = from;
  to.z -= drop;
  const std::vector<Q3AasCrossing> down =
      ge::gen3::aas_trace_areas(*br.lib.aas, from, to, kAreasDown);
  int32_t found = 0;
  for (const Q3AasCrossing& c : down) {
    if (!has_ways(br, c.area)) continue;
    found = c.area;
    if (at != nullptr) *at = c.at;
    if (!lowest) break;
  }
  return found;
}

// The way a button moves when pressed, from its map angle (-1 up, -2 down).
sh::Vec3f press_way(float angle) {
  if (angle == -1) return {0, 0, 1};
  if (angle == -2) return {0, 0, -1};
  return sh::angle_vectors({0, angle, 0}).forward;
}

// How far from a box's middle its face toward `way` is.
float half_across(sh::Vec3f way, sh::Vec3f size) {
  return 0.5f * (std::abs(way.x) * size.x + std::abs(way.y) * size.y + std::abs(way.z) * size.z);
}

// How far a crouching body's middle stands off a face it faces along `way`.
float body_across(sh::Vec3f way) {
  sh::Vec3f lo, hi;
  ge::gen3::aas_presence_box(kQ3AasPresenceCrouch, lo, hi);
  const float w[3] = {way.x, way.y, way.z};
  const float l[3] = {lo.x, lo.y, lo.z}, h[3] = {hi.x, hi.y, hi.z};
  float d = 0;
  for (int k = 0; k < 3; ++k) d += std::abs(w[k]) * std::abs(w[k] < 0 ? h[k] : l[k]);
  return d;
}

// The goal box moved a unit along `way` on the side the button is pressed from.
void face_box(Q3BotGoal& goal, sh::Vec3f way) {
  float* lo[3] = {&goal.mins.x, &goal.mins.y, &goal.mins.z};
  float* hi[3] = {&goal.maxs.x, &goal.maxs.y, &goal.maxs.z};
  const float w[3] = {way.x, way.y, way.z};
  for (int k = 0; k < 3; ++k) {
    if (w[k] < 0)
      *hi[k] += std::abs(w[k]);
    else
      *lo[k] += std::abs(w[k]);
  }
}

void here_goal(const Q3Mind& m, Q3Opener& o, int32_t thing) {
  o.goal.entity = thing;
  o.goal.origin = m.origin;
  o.goal.area = m.area;
  o.goal.mins = kPointBox * -1.0f;
  o.goal.maxs = kPointBox;
}

bool clear_line(Q3Brains& br, const Q3Mind& m, sh::Vec3f to, int32_t thing) {
  const sh::Vec3f none{};
  const gc::Q3Trace t = q3_brain_trace(br, m.eye, none, none, to, m.client, gc::kQ3MaskShot);
  return t.fraction >= 1 || t.entity == thing;
}

// THE OPENERS.

// A button: pressed by walking into its face, or shot when it has health (from here when in
// sight, else from a spot in front of it).
bool button(Q3Brains& br, const Q3Mind& m, int32_t n, Q3Opener& o) {
  o.shoot = false;
  o.target = {};
  const int32_t model = model_of(br, n);
  if (model == 0) return false;
  sh::Vec3f lo, hi;
  const int32_t thing = thing_of(br, model, false, lo, hi);
  const sh::Vec3f way = press_way(number_of(br, n, "angle"));
  const sh::Vec3f middle = (lo + hi) * 0.5f;
  float off = half_across(way, hi - lo);
  if (number_of(br, n, "health") != 0) {
    o.shoot = true;
    o.target = middle - way * off;
    if (clear_line(br, m, o.target, thing)) {
      here_goal(m, o, thing);
      return true;
    }
    sh::Vec3f spot = middle - way * (off + body_across(way));
    const int32_t area = floor_area(br, spot, kShootDrop, true, &spot);
    if (area == 0) return false;
    o.goal.origin = spot;
    o.goal.area = area;
    o.goal.mins = kPointBox;
    o.goal.maxs = kPointBox * -1.0f;
    face_box(o.goal, way);
    o.goal.entity = thing;
    return true;
  }
  const int32_t area =
      floor_area(br, middle - way * (off + body_across(way)), kButtonDrop, false, nullptr);
  if (area == 0) return false;
  o.goal.origin = middle;
  o.goal.area = area;
  o.goal.mins = lo - middle;
  o.goal.maxs = hi - middle;
  face_box(o.goal, way);
  o.goal.entity = thing;
  return true;
}

// A trigger box walked into.
bool trigger(Q3Brains& br, int32_t n, Q3Opener& o) {
  o.shoot = false;
  o.target = {};
  const int32_t model = model_of(br, n);
  if (model == 0) return false;
  sh::Vec3f lo, hi;
  const int32_t thing = thing_of(br, model, true, lo, hi);
  const sh::Vec3f middle = (lo + hi) * 0.5f;
  const int32_t area = floor_area(br, middle, kButtonDrop, false, nullptr);
  if (area == 0) return false;
  o.goal.origin = middle;
  o.goal.area = area;
  o.goal.mins = lo - middle;
  o.goal.maxs = hi - middle;
  o.goal.entity = thing;
  return true;
}

// A door with health: shot from where the bot stands.
void shot_door(Q3Brains& br, const Q3Mind& m, int32_t n, Q3Opener& o) {
  sh::Vec3f lo, hi;
  const int32_t thing = thing_of(br, model_of(br, n), false, lo, hi);
  o.shoot = true;
  o.target = (lo + hi) * 0.5f;
  here_goal(m, o, thing);
}

// The areas a closed door fills, those with ways out first.
void door_areas(Q3Brains& br, int32_t n, Q3Opener& o) {
  const int32_t model = model_of(br, n);
  if (model == 0) return;
  sh::Vec3f lo, hi;
  thing_of(br, model, false, lo, hi);
  const std::vector<int32_t> in = ge::gen3::aas_box_areas(*br.lib.aas, lo, hi, kMostShut * 2);
  for (const bool with_ways : {true, false})
    for (const int32_t a : in) {
      if (o.shut.size() >= kMostShut) return;
      if (has_ways(br, a) == with_ways && (contents_of(br, a) & kQ3AasMover) != 0)
        o.shut.push_back(a);
    }
}

void set_shut(Q3Brains& br, Q3Opener& o, bool shut) {
  if (o.is_shut == shut) return;
  // Ground a watched door holds shut (`bot_walls`) is not opened with it.
  const std::vector<int32_t>& held = br.tricks.walls.held;
  for (const int32_t a : o.shut)
    if (shut || held.empty() || held[static_cast<size_t>(a)] == 0)
      ge::gen3::aas_open_area(br.lib.lib->routes, a, !shut);
  o.is_shut = shut;
}

bool already_for(const Q3Mind& m, int32_t thing, float now) {
  return !m.openers.empty() && m.openers.back().goal.entity == thing &&
         m.openers.back().give_up_at > now && m.openers.back().set_off_at < now - kRecently;
}

// Whether a found opener can be walked to: the door's areas shut first, so the route does not
// lead through it; the time to give up by.
bool walkable(Q3Brains& br, Q3Mind& m, Q3Opener& o) {
  if (!has_ways(br, m.area)) return true;
  set_shut(br, o, true);
  int32_t time = 0, way = 0;
  const bool ok =
      ge::gen3::aas_route(br.lib.lib->routes, m.area, &m.origin, o.goal.area, m.allowed, time, way);
  if (!ok || time == 0) return false;
  o.give_up_at = q3_brain_now(br) + static_cast<float>(time) * 0.01f + kWalkSlack;
  return true;
}

// The opener of a door or a gate `blocker` (an entity of the match); false when nothing opens it
// (open already, open at the start, a button itself, nothing names it). The first the map names, or
// with `bot_walls` the one it is soonest at.
bool find_opener(Q3Brains& br, Q3Mind& m, int32_t blocker, Q3Opener& o) {
  o = Q3Opener{};
  const Q3BotEntity* seen = q3_brain_entity(br, blocker);
  if (seen == nullptr || blocker < 0 || blocker >= br.game->level.entity_count) return false;
  const int32_t model = br.game->ents[blocker].s.model;
  int32_t door = 0;
  for (int32_t n = 1; n < map_count(br) && door == 0; ++n)
    if (model_of(br, n) == model) door = n;
  if (door == 0) return false;
  const std::string kind = class_of(br, door);
  if (kind == "func_door") {
    if (number_of(br, door, "health") != 0) {
      shot_door(br, m, door, o);
      return true;
    }
    if ((static_cast<int32_t>(number_of(br, door, "spawnflags")) & 1) != 0) return false;
    std::string at;
    sh::Vec3f closed{};
    if (key_of(br, door, "origin", at)) {
      double v[3] = {0, 0, 0};
      std::sscanf(at.c_str(), "%lf %lf %lf", &v[0], &v[1], &v[2]);
      closed = {static_cast<float>(v[0]), static_cast<float>(v[1]), static_cast<float>(v[2])};
    }
    const sh::Vec3f now_at = seen->state.origin;
    if (now_at.x != closed.x || now_at.y != closed.y || now_at.z != closed.z) return false;
    door_areas(br, door, o);
  }
  if (kind == "func_button") return false;
  // Who targets the door's name, a level of relays and delays at a time.
  struct Level {
    std::string name;
    int32_t next = 1;
  };
  std::vector<Level> levels;
  levels.push_back({});
  if (!key_of(br, door, "targetname", levels.back().name)) return false;
  const float now = q3_brain_now(br);
  Q3Opener soonest;
  bool found_any = false;
  while (!levels.empty()) {
    Level& lv = levels.back();
    int32_t n = lv.next;
    std::string target;
    for (; n < map_count(br); ++n)
      if (key_of(br, n, "target", target) && target == lv.name) break;
    if (n >= map_count(br)) {
      levels.pop_back();
      continue;
    }
    lv.next = n + 1;
    const std::string what = class_of(br, n);
    if (what == "func_button" || what == "trigger_multiple") {
      const bool found = what == "func_button" ? button(br, m, n, o) : trigger(br, n, o);
      if (!found || already_for(m, o.goal.entity, now)) continue;
      if (!walkable(br, m, o)) continue;
      if (!br.tricks.on.walls) return true;
      if (!found_any || o.give_up_at < soonest.give_up_at) soonest = o;
      found_any = true;
    }
    if ((what == "target_relay" || what == "target_delay") && levels.size() < kMostLevels) {
      Level deeper;
      if (key_of(br, n, "targetname", deeper.name)) levels.push_back(deeper);
    }
  }
  if (!found_any) return false;
  o = soonest;
  return true;
}

// Whether the mind is already going for (or just gave up on) an opener of `thing`.
bool going_for(const Q3Mind& m, int32_t thing, float now) {
  for (const Q3Opener& o : m.openers)
    if (o.give_up_at >= now && o.goal.entity == thing) return true;
  for (const auto& [entity, at] : m.opened)
    if (entity == thing && at > now - kRecently) return true;
  return false;
}

// Puts `o` on the stack and turns to it; false (its areas opened again) when the stack is full.
bool set_off(Q3Brains& br, Q3Mind& m, Q3Opener& o) {
  const float now = q3_brain_now(br);
  if (m.openers.size() >= kMostOpeners) {
    set_shut(br, o, false);
    return false;
  }
  if (o.give_up_at == 0) o.give_up_at = now + kNoTimeSeconds;
  o.set_off_at = now;
  if (const Q3BotEntity* e = q3_brain_entity(br, o.goal.entity)) o.thing_at = e->state.origin;
  m.openers.push_back(o);
  m.mood = Q3Mood::opening;
  m.entered_at = now;
  return true;
}

// The first area along the route to `goal` holding a mover (its model in the top byte); 0: none.
int32_t mover_on_route(Q3Brains& br, const Q3Mind& m, const Q3BotGoal& goal) {
  int32_t area = m.area;
  sh::Vec3f here = m.origin;
  int32_t spent = 0;
  for (int32_t step = 0; step < kForeseeAreas && area != goal.area; ++step) {
    int32_t time = 0, way_index = 0;
    if (!ge::gen3::aas_route(br.lib.lib->routes, area, &here, goal.area, m.allowed, time,
                             way_index) ||
        way_index <= 0)
      return 0;
    const Q3AasWay& way = br.lib.aas->ways[static_cast<size_t>(way_index)];
    if ((contents_of(br, way.area) & kQ3AasMover) != 0) return contents_of(br, way.area);
    spent += way.time;
    if (spent > kForeseeHundredths) return 0;
    area = way.area;
    here = way.end;
  }
  return 0;
}

}  // namespace

bool q3_brain_open_for(Q3Brains& br, Q3Mind& m, int32_t blocker) {
  Q3Opener o;
  if (!find_opener(br, m, blocker, o)) {
    set_shut(br, o, false);
    return false;
  }
  if (!going_for(m, o.goal.entity, q3_brain_now(br))) {
    set_off(br, m, o);
    return true;
  }
  set_shut(br, o, false);  // the copy on the stack keeps its own areas shut
  return true;
}

bool q3_brain_foresee_doors(Q3Brains& br, Q3Mind& m, const Q3BotGoal& goal) {
  if (!br.foresee_doors) return false;  // bot_predictobstacles 0: a door is met, not foreseen
  const float now = q3_brain_now(br);
  if (m.foreseen_goal_area == goal.area && m.foreseen_at > now - kForeseeEvery) return false;
  m.foreseen_goal_area = goal.area;
  m.foreseen_at = now;
  const int32_t met = mover_on_route(br, m, goal);
  const int32_t model = static_cast<int32_t>(static_cast<uint32_t>(met) >> kQ3AasModelShift);
  if (model == 0) return false;
  sh::Vec3f lo, hi;
  const int32_t blocker = thing_of(br, model, false, lo, hi);
  if (blocker <= 0) return false;
  Q3Opener o;
  if (!find_opener(br, m, blocker, o)) {
    set_shut(br, o, false);
    return false;
  }
  if (going_for(m, o.goal.entity, now)) {
    set_shut(br, o, false);
    return false;
  }
  return set_off(br, m, o);
}

bool q3_brain_find_opening(Q3Brains& br, Q3Mind& m, int32_t blocker, Q3BotGoal& at) {
  Q3Opener o;
  const bool found = find_opener(br, m, blocker, o);
  set_shut(br, o, false);
  at = o.goal;
  return found;
}

void q3_brain_drop_opener(Q3Brains& br, Q3Mind& m) {
  if (m.openers.empty()) return;
  Q3Opener& o = m.openers.back();
  set_shut(br, o, false);
  m.opened.emplace_back(o.goal.entity, q3_brain_now(br));
  if (m.opened.size() > kMostOpeners) m.opened.erase(m.opened.begin());
  m.openers.pop_back();
}

void q3_brain_drop_openers(Q3Brains& br, Q3Mind& m) {
  while (!m.openers.empty()) q3_brain_drop_opener(br, m);
}

bool q3_brain_area_has_ways(const Q3Brains& br, int32_t area) { return has_ways(br, area); }

int32_t q3_brain_opening_weapon(const Q3Brains& br, const Q3Mind& m) {
  int32_t best = 0, best_turn = 0;
  for (size_t n = 0; n < br.known.size(); ++n) {
    const Q3ArmKnown& k = br.known[n];
    if (k.row == nullptr || k.row->opens <= 0) continue;
    if (best_turn != 0 && k.row->opens >= best_turn) continue;
    const bool owned = q3_brain_held(br, m, k.held_slot) > 0;
    const bool loaded = k.ammo_slot < 0 || q3_brain_held(br, m, k.ammo_slot) > 0;
    if (!owned || !loaded) continue;
    best = static_cast<int32_t>(n);
    best_turn = k.row->opens;
  }
  return best;
}

}  // namespace shooters_edge::server
