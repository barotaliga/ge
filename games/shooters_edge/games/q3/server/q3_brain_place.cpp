// Quake III Arena's own bot brain: what the place asks of a bot (q3_brain.hpp says what it does).
// Under water for six seconds, a bot looks straight up for the surface and swims to it; when the
// water has a lid it goes for a near item out of the water instead. A map may carry rules of its
// own for its bots, as rows below: a way they never take (a bobbing platform they keep falling
// off), and a crusher they set off by shooting its button while an enemy stands under it. A door
// lying flat over lava or slime that something else opens (a button, a shot) is a trap floor: the
// bot map walks on it while it is shut, and the areas on it are shut to routing while it is
// away, or while anyone is a short walk from a button that opens it, so no bot runs onto the
// pit, open or about to be.
//
// ge:summary Quake III Arena's bot brain: air under water and the maps' own rules for bots
// ge:keywords q3 bot-brain air-goal go-for-air under-water map-script crusher-button
// ge:keywords no-bobbing-platform trap-floor trap-door-over-lava
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_brain_test.cpp
#include <algorithm>
#include <array>
#include <cmath>  // std::abs
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/q3/server/q3_aas.hpp"
#include "shooters_edge/games/q3/server/q3_brain_mind.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"

namespace shooters_edge::server {

namespace sh = ge::shooter;

namespace {

constexpr float kAirAfter = 6;       // seconds without air before it goes for some
constexpr float kAirLook = 1000;     // how far up it looks for the surface
constexpr float kCrusherAim = 20;    // degrees off the button it fires within
constexpr float kCrusherSpread = 8;  // degrees its aim wanders, times (1 - accuracy)
constexpr float kTrapThick = 16;     // a trap floor is at most this thick
constexpr float kTrapBroad = 32;     // and at least this wide each way
constexpr float kTrapStand = 40;     // the areas standing on it reach this far above it
constexpr float kTrapInset = 2;      // and lie this far inside its edges
constexpr float kTrapMoved = 1;      // its door is away once this far from where it rests
constexpr float kPitStep = 8;        // the pit under it is looked down into in these steps
constexpr int32_t kPitSteps = 128;
constexpr size_t kTrapAreas = 64;
constexpr int32_t kButtonWalk = 200;  // hundredths of a second: a body this near may press it
constexpr float kButtonReach = 48;    // a button is pressed from areas this far about it
constexpr size_t kButtonAreas = 16;

// The maps' own rules.
constexpr Q3MapScript kScripts[] = {
    {"q3tourney6", true, true},
    {"mpq3tourney6", true, false},
};

bool same_name(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) return false;
  for (size_t k = 0; k < a.size(); ++k) {
    const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
    if (lower(a[k]) != lower(b[k])) return false;
  }
  return true;
}

bool under(const Q3Crusher& c, sh::Vec3f p) {
  return p.x > c.lo.x && p.x < c.hi.x && p.y > c.lo.y && p.y < c.hi.y && p.z < c.lo.z;
}

// A mover that crushes: sent down, hurting what it meets.
bool crushes(const Q3Ent& e) {
  return e.in_use && e.s.type == gc::kQ3KindMover && e.damage > 0 && e.move_dir.z < 0;
}

// The map's crusher: a button that is shot, the movers it sends down that hurt what they meet and
// those moving with them (their team); their box at rest, the button's middle.
Q3Crusher find_crusher(const Q3Game& g) {
  Q3Crusher c;
  const auto take = [&c](const Q3Ent& e) {
    const sh::Vec3f lo = e.pos1 + e.r.mins, hi = e.pos1 + e.r.maxs;
    if (!c.found) {
      c.lo = lo;
      c.hi = hi;
      c.found = true;
    }
    c.lo = {std::min(c.lo.x, lo.x), std::min(c.lo.y, lo.y), std::min(c.lo.z, lo.z)};
    c.hi = {std::max(c.hi.x, hi.x), std::max(c.hi.y, hi.y), std::max(c.hi.z, hi.z)};
  };
  for (int32_t b = 0; b < g.level.entity_count && !c.found; ++b) {
    const Q3Ent& button = g.ents[b];
    if (!button.in_use || button.class_name != "func_button" || !button.take_damage ||
        button.target.empty())
      continue;
    for (int32_t n = 0; n < g.level.entity_count; ++n) {
      const Q3Ent& door = g.ents[n];
      if (!crushes(door) || door.target_name != button.target) continue;
      take(door);
      if (door.team.empty()) continue;
      for (int32_t k = 0; k < g.level.entity_count; ++k)
        if (k != n && crushes(g.ents[k]) && g.ents[k].team == door.team) take(g.ents[k]);
    }
    if (c.found) c.button = button.r.origin + (button.r.mins + button.r.maxs) * 0.5f;
  }
  return c;
}

// Whether lava or slime comes before anything solid straight down from `top`.
bool over_pit(Q3Brains& br, sh::Vec3f top) {
  for (int32_t k = 1; k <= kPitSteps; ++k) {
    const int32_t c =
        q3_brain_contents(br, {top.x, top.y, top.z - kPitStep * static_cast<float>(k)});
    if ((c & (gc::kQ3Lava | gc::kQ3Slime)) != 0) return true;
    if ((c & gc::kQ3Solid) != 0) return false;
  }
  return false;
}

// The first area with ways out beside a button, where a body stands to press it.
void add_button(Q3Brains& br, const Q3Ent& button, Q3TrapFloor& t) {
  const sh::Vec3f mid = button.pos1 + (button.r.mins + button.r.maxs) * 0.5f;
  const sh::Vec3f reach{kButtonReach, kButtonReach, kButtonReach};
  for (const int32_t a :
       ge::gen3::aas_box_areas(*br.lib.aas, mid - reach, mid + reach, kButtonAreas))
    if (q3_brain_area_has_ways(br, a)) {
      t.buttons.push_back(a);
      return;
    }
}

// Who (by client bit) is alive and within a short walk of a button that opens `t`.
uint64_t near_button(Q3Brains& br, const Q3TrapFloor& t) {
  uint64_t near = 0;
  for (int32_t n = 0; n < gc::kQ3MaxClients && !t.buttons.empty(); ++n) {
    if (!br.game->ents[n].in_use || q3_brain_is_dead(br, n)) continue;
    const sh::Vec3f at = br.game->ents[n].r.origin;
    const int32_t area = q3_brain_area(br, at);
    if (area <= 0) continue;
    const auto walk = [&](int32_t button) {
      int32_t time = 0, way = 0;
      return area == button || (ge::gen3::aas_route(br.lib.lib->routes, area, &at, button,
                                                    q3tfl::kDefault, time, way) &&
                                time <= kButtonWalk);
    };
    if (std::any_of(t.buttons.begin(), t.buttons.end(), walk)) near |= uint64_t{1} << n;
  }
  return near;
}

void find_traps(Q3Brains& br) {
  const Q3Game& g = *br.game;
  for (int32_t n = gc::kQ3MaxClients; n < g.level.entity_count; ++n) {
    const Q3Ent& e = g.ents[n];
    if (!e.in_use || e.s.type != gc::kQ3KindMover || e.class_name != "func_door") continue;
    const sh::Vec3f lo = e.pos1 + e.r.mins, hi = e.pos1 + e.r.maxs;
    if (!q3_trap_shape(lo, hi, !e.target_name.empty() || e.health > 0)) continue;
    if (!over_pit(br, {(lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f, lo.z})) continue;
    Q3TrapFloor t;
    t.entity = n;
    t.areas = ge::gen3::aas_box_areas(*br.lib.aas, {lo.x + kTrapInset, lo.y + kTrapInset, hi.z + 1},
                                      {hi.x - kTrapInset, hi.y - kTrapInset, hi.z + kTrapStand},
                                      kTrapAreas);
    if (t.areas.empty()) continue;
    for (int32_t k = gc::kQ3MaxClients; k < g.level.entity_count; ++k)
      if (g.ents[k].in_use && g.ents[k].class_name == "func_button" &&
          g.ents[k].target == e.target_name && !e.target_name.empty())
        add_button(br, g.ents[k], t);
    br.traps.push_back(std::move(t));
  }
}

void shut_trap(Q3Brains& br, Q3TrapFloor& t, bool shut) {
  if (t.shut == shut) return;
  for (const int32_t a : t.areas) ge::gen3::aas_open_area(br.lib.lib->routes, a, !shut);
  t.shut = shut;
  br.trap_shuts += shut ? 1 : 0;
}

// Looking up from where it is: the water's surface above, as a goal (false: solid comes first, or
// the place above has no area).
bool air_goal(Q3Brains& br, const Q3Mind& m, Q3BotGoal& goal) {
  const sh::Vec3f lo{-15, -15, -2}, hi{15, 15, 2};
  sh::Vec3f top = m.origin;
  top.z += kAirLook;
  const gc::Q3Trace up =
      q3_brain_trace(br, m.origin, lo, hi, top, m.client, gc::kQ3Solid | gc::kQ3PlayerClip);
  const gc::Q3Trace down = q3_brain_trace(br, up.end, lo, hi, m.origin, m.client, gc::kQ3MaskWater);
  if (down.fraction <= 0) return false;
  const int32_t area = q3_brain_area(br, down.end);
  if (area == 0) return false;
  goal = Q3BotGoal{};
  goal.origin = down.end;
  goal.origin.z -= 2;
  goal.area = area;
  goal.mins = {-15, -15, -1};
  goal.maxs = {15, 15, 1};
  goal.flags = q3gfl::kAir;
  return true;
}

}  // namespace

const Q3MapScript* q3_map_script(std::string_view map) {
  for (const Q3MapScript& s : kScripts)
    if (same_name(s.map, map)) return &s;
  return nullptr;
}

bool q3_map_crusher_wanted(const Q3Crusher& c, sh::Vec3f self, std::span<const Q3Body> others) {
  if (!c.found || under(c, self)) return false;
  bool wanted = false;
  for (const Q3Body& b : others) {
    if (!under(c, b.origin)) continue;
    if (b.mate) return false;  // never with a team mate down there
    wanted = true;
  }
  return wanted;
}

bool q3_brain_go_for_air(Q3Brains& br, Q3Mind& m, const Q3BotGoal* keep, float range) {
  if (m.air_at >= q3_brain_now(br) - kAirAfter) return false;
  std::vector<std::string> notes;
  Q3BotGoal goal;
  if (air_goal(br, m, goal)) {
    ge::gen3::bot_push_goal(m.goals, goal, notes);
    ++br.air_goals;
    return true;
  }
  // No way straight up: a near item out of the water, each one in it set aside.
  while (ge::gen3::bot_choose_near_goal(m.goals, br.lib.items, *br.lib.lib, m.origin, m.inventory,
                                        m.allowed, keep, range)) {
    ge::gen3::bot_top_goal(m.goals, goal);
    if ((q3_brain_contents(br, goal.origin) & gc::kQ3MaskWater) == 0) return true;
    ge::gen3::bot_pop_goal(m.goals);
  }
  ge::gen3::bot_reset_avoid_goals(m.goals);
  return false;
}

bool q3_brain_got_air(const Q3Brains& br, const Q3Mind& m) {
  return m.air_at > q3_brain_now(br) - 1;
}

void q3_brain_map_script(Q3Brains& br, Q3Mind& m) {
  const Q3MapScript* s = q3_map_script(br.game->set.map_name);
  if (s == nullptr) return;
  if (s->no_bobbing) m.allowed &= ~q3tfl::kFuncBob;
  if (!s->crusher) return;
  if (br.crusher_map != br.map_start) {
    br.crusher = find_crusher(*br.game);
    br.crusher_map = br.map_start;
  }
  const Q3Crusher& c = br.crusher;
  if (!c.found || under(c, m.origin)) return;
  std::array<Q3Body, gc::kQ3MaxClients> bodies{};
  size_t count = 0;
  for (int32_t n = 0; n < gc::kQ3MaxClients; ++n) {
    if (n == m.client || q3_brain_is_dead(br, n)) continue;
    const Q3BotEntity* e = q3_brain_entity(br, n);
    if (e == nullptr) continue;
    bodies[count++] = {e->state.origin, q3_brain_same_team(br, m, n)};
  }
  if (!q3_map_crusher_wanted(c, m.origin, std::span<const Q3Body>(bodies.data(), count))) return;
  m.bits |= q3mind::kViewSet;
  const float miss = kCrusherSpread * (1 - q3_brain_trait(br, m, kTraitAccuracy));
  m.ideal = gc::q3_to_angles(c.button - m.eye);
  m.ideal.x += miss * q3_brain_spread(br);
  m.ideal.y += miss * q3_brain_spread(br);
  if (!q3_brain_in_view(m.view, kCrusherAim, m.ideal)) return;
  ge::gen3::bot_act(br.lib.lib->hands[static_cast<size_t>(m.client)], q3act::kAttack);
  ++br.crusher_shots;
}

bool q3_trap_shape(sh::Vec3f lo, sh::Vec3f hi, bool sprung) {
  return sprung && hi.z - lo.z <= kTrapThick && hi.x - lo.x >= kTrapBroad &&
         hi.y - lo.y >= kTrapBroad;
}

void q3_brain_watch_traps(Q3Brains& br) {
  if (br.game == nullptr || !br.lib.lib || br.lib.aas == nullptr) return;
  if (br.traps_map != br.map_start) {
    q3_brain_drop_traps(br);
    find_traps(br);
    br.traps_map = br.map_start;
  }
  for (Q3TrapFloor& t : br.traps) {
    const Q3Ent& e = br.game->ents[t.entity];
    const sh::Vec3f off = e.r.origin - e.pos1;
    const bool away = std::abs(off.x) + std::abs(off.y) + std::abs(off.z) > kTrapMoved;
    t.away = away;
    t.near = near_button(br, t);
    shut_trap(br, t, away || t.near != 0);
  }
}

void q3_brain_traps_for(Q3Brains& br, int32_t client, bool own) {
  const uint64_t self = uint64_t{1} << client;
  for (Q3TrapFloor& t : br.traps)
    if (!t.away && t.near == self) shut_trap(br, t, !own);
}

void q3_brain_drop_traps(Q3Brains& br) {
  for (Q3TrapFloor& t : br.traps) shut_trap(br, t, false);
  br.traps.clear();
  br.traps_map = 0;
}

}  // namespace shooters_edge::server
