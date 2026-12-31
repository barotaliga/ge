// Quake III Arena's own bots and the doors something else opens (`bot_walls`; q3_brain_tricks.hpp
// says what it does). A door with a name or with health does not open for a body that walks up to
// it, so it is a wall while it is shut: its ground is shut to the routes until it moves out of the
// way. An item with a shut door on the only way to it is weighed as what lies behind it, against
// the walk to the button and on from there; the button itself is found and gone for as always
// (q3_brain_doors.cpp).
//
// ge:summary Quake III Arena's bots: shut doors watched, opened for the best item behind them
// ge:keywords q3 bot-brain bot_walls shut-doors door-button opener-worth weigh-items barred-item
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_tricks_test.cpp
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "shooters_edge/games/q3/server/q3_aas.hpp"
#include "shooters_edge/games/q3/server/q3_brain_mind.hpp"
#include "shooters_edge/games/q3/server/q3_brain_tricks.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;
namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

namespace {

constexpr float kDoorOpens = 1;    // seconds a door takes to get out of the way
constexpr float kOpenLate = 1.5f;  // times the walk to where it is opened, and seconds more, until
constexpr float kOpenSlack = 5;    // a door is taken not to open for it
constexpr float kLeaveDoor = 30;   // seconds a door it could not open is left alone
constexpr float kShorter = 0.8f;  // a way through a door is weighed when under this of the open one
constexpr float kLongSeconds = 20;  // a long goal is kept this long, the walk to the button more

// The match's mover of inline model `model`, or -1.
int32_t mover_of(const Q3Game& g, int32_t model) {
  for (int32_t n = 0; n < g.level.entity_count; ++n)
    if (g.ents[n].in_use && g.ents[n].s.model == model && g.ents[n].s.type == gc::kQ3KindMover)
      return n;
  return -1;
}

bool trap_floor(const Q3Brains& br, int32_t entity) {
  return std::any_of(br.traps.begin(), br.traps.end(),
                     [&](const Q3TrapFloor& t) { return t.entity == entity; });
}

void find_walls(Q3Brains& br) {
  Q3SharedTricks& t = br.tricks;
  t.walls = g3::bot_walls(*br.lib.aas);
  const Q3Game& g = *br.game;
  for (const ge::bsp::Entity& e : br.lib.map_entities) {
    if (e.get("classname") != "func_door") continue;
    if (e.get("targetname").empty() && std::atof(e.get("health").c_str()) == 0) continue;
    const std::string& named = e.get("model");
    const int32_t model = named.size() > 1 ? std::atoi(named.c_str() + 1) : 0;
    const int32_t n = model > 0 ? mover_of(g, model) : -1;
    if (n < 0 || trap_floor(br, n)) continue;
    const Q3Ent& door = g.ents[n];
    g3::bot_walls_add(t.walls, *br.lib.aas, n, model, door.pos1 + door.r.mins,
                      door.pos1 + door.r.maxs);
  }
}

// How long it is to where wall `w` is opened, by `m`: false when it knows no way to.
bool way_to_open(Q3Brains& br, Q3Mind& m, const g3::BotWall& w, float& seconds) {
  Q3BotGoal at;
  if (!q3_brain_find_opening(br, m, w.entity, at)) return false;
  if (at.area == m.area) {
    seconds = 0;
    return true;
  }
  int32_t time = 0, way = 0;
  if (!g3::aas_route(br.lib.lib->routes, m.area, &m.origin, at.area, m.allowed, time, way))
    return false;
  seconds = static_cast<float>(time) * 0.01f;
  return true;
}

}  // namespace

void q3_brain_watch_walls(Q3Brains& br) {
  if (br.game == nullptr || !br.lib.lib || br.lib.aas == nullptr) return;
  Q3SharedTricks& t = br.tricks;
  if (!t.on.walls) {
    if (t.walls_map != 0) q3_brain_drop_walls(br);
    return;
  }
  if (t.walls_map != br.map_start) {
    q3_brain_drop_walls(br);
    find_walls(br);
    t.walls_map = br.map_start;
  }
  for (size_t n = 0; n < t.walls.all.size(); ++n) {
    const Q3Ent& e = br.game->ents[t.walls.all[n].entity];
    g3::BotWallNow now;
    now.stands = e.in_use && e.r.linked && (e.r.contents & gc::kQ3Solid) != 0;
    now.mins = e.r.origin + e.r.mins;
    now.maxs = e.r.origin + e.r.maxs;
    g3::bot_walls_see(t.walls, *br.lib.aas, br.lib.lib->routes, n, now);
  }
}

void q3_brain_drop_walls(Q3Brains& br) {
  if (br.lib.lib) g3::bot_walls_drop(br.tricks.walls, br.lib.lib->routes);
  br.tricks.walls = {};
  br.tricks.walls_map = 0;
}

bool q3_brain_weigh_items(Q3Brains& br, Q3Mind& m) {
  g3::BotLib& lib = *br.lib.lib;
  g3::BotWalls& walls = br.tricks.walls;
  sb::GoalWeigher& w = m.tricks.goals;
  const float now = q3_brain_now(br);
  const int32_t area = g3::bot_goals_area(m.goals, lib, m.origin);
  if (area == 0) return false;
  w.begin();
  std::vector<uint8_t> bars(walls.all.size(), 0);
  std::vector<float> walk(walls.all.size(), 0);  // to where each is opened
  for (const g3::BotWantedItem& item :
       g3::bot_wanted_items(m.goals, br.lib.items, lib, m.inventory)) {
    int32_t open = 0, time = 0, way = 0;
    sb::GoalOffer offer{.id = item.number, .worth = item.want};
    if (g3::aas_route(lib.routes, area, &m.origin, item.area, m.allowed, open, way) && open > 0 &&
        !g3::bot_item_gone_by(m.goals, lib, item.number, open)) {
      offer.seconds = static_cast<float>(open) * 0.01f;
      w.offer(offer);
    }
    // As if every door stood open: weighed too when that is the only way or a much shorter one.
    if (!g3::aas_route(walls.through, area, &m.origin, item.area, m.allowed, time, way)) continue;
    if (time <= 0 || (open > 0 && static_cast<float>(time) > kShorter * static_cast<float>(open)))
      continue;
    const int32_t wall =
        g3::bot_wall_on_way(walls, *br.lib.aas, area, m.origin, item.area, m.allowed, time);
    if (wall < 0 || g3::bot_item_gone_by(m.goals, lib, item.number, time)) continue;
    // From the wall on: the whole way less the way to it.
    int32_t to_wall = 0;
    const int32_t at = walls.all[static_cast<size_t>(wall)].areas.front();
    if (!g3::aas_route(walls.through, area, &m.origin, at, m.allowed, to_wall, way)) to_wall = 0;
    offer.seconds = static_cast<float>(time) * 0.01f;
    offer.bar = wall;
    offer.past = static_cast<float>(std::max(time - to_wall, 0)) * 0.01f;
    bars[static_cast<size_t>(wall)] = 1;
    w.offer(offer);
  }
  // A door that did not open for it in good time is left alone for a while.
  Q3MindTricks& t = m.tricks;
  if (t.opening >= static_cast<int32_t>(walls.all.size())) t.opening = -1;  // another map's
  if (t.opening >= 0) {
    if (walls.all[static_cast<size_t>(t.opening)].opened != t.opened) {
      t.opening = -1;
    } else if (now > t.open_by) {
      w.leave_opener(t.opening, now + kLeaveDoor);
      t.opening = -1;
    }
  }
  for (size_t n = 0; n < walls.all.size(); ++n) {
    if (bars[n] == 0) continue;
    const g3::BotWall& wall = walls.all[n];
    const auto id = static_cast<int32_t>(n);
    sb::GoalOpener opener{.id = id, .bar = id, .work = kDoorOpens};
    if (w.opener_left(id, now) || !way_to_open(br, m, wall, opener.seconds)) continue;
    walk[n] = opener.seconds;
    w.opener(opener);
  }
  const sb::GoalChoice choice = w.choose(now);
  if (!choice || !g3::bot_go_for_item(m.goals, br.lib.items, lib, choice.goal)) return false;
  m.long_until = now + kLongSeconds;
  if (choice.opener >= 0) {
    const g3::BotWall& wall = walls.all[static_cast<size_t>(choice.opener)];
    if (t.opening != choice.opener) {
      t.opening = choice.opener;
      t.opened = wall.opened;
      t.open_by = now + kOpenLate * walk[static_cast<size_t>(choice.opener)] + kOpenSlack;
    }
    if (q3_brain_open_for(br, m, wall.entity)) {
      ++br.tricks.count.opened_for;
      if (!m.openers.empty())
        m.long_until = std::max(m.long_until, m.openers.back().give_up_at + kLongSeconds);
    }
  }
  return true;
}

}  // namespace shooters_edge::server
