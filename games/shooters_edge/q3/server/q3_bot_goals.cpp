// Quake III Arena's bot goals (q3_bot_goals.hpp): the item list read, the level's items placed and
// kept up to date, goal stacks and avoided goals, the next item weighed by want over time.
//
// ge:summary Quake III Arena's bot goals: item list, level items, jump-pad items, choosing goals
// ge:keywords q3 bot-goals level-items choose-goal avoid-goal travel-time jump-pad-item
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_aas_test.cpp
#include "shooters_edge/q3/server/q3_bot_goals.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <optional>

#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/server/q3_bot_record.hpp"

namespace shooters_edge::server {
namespace {

namespace gc = ge::classic;

constexpr float kAvoidLeast = 10, kAvoidUnset = 30, kAvoidDropped = 10;
constexpr float kDroppedLife = 30;   // seconds a dropped item stays a goal
constexpr float kTimeScale = 0.01f;  // travel time (hundredths) to the divisor of a weight
constexpr float kSameSpot = 30;      // an entity this near a level item is that item
constexpr int32_t kPadFrames = 30;   // frames a throw from a jump pad is followed
const sh::Vec3f kSpotMins{-8, -8, -8}, kSpotMaxs{8, 8, 8};

constexpr Q3BotField kKindFields[] = {
    {"name", Q3BotFieldKind::text},        {"model", Q3BotFieldKind::text},
    {"modelindex", Q3BotFieldKind::whole}, {"type", Q3BotFieldKind::whole},
    {"index", Q3BotFieldKind::whole},      {"respawntime", Q3BotFieldKind::number},
    {"mins", Q3BotFieldKind::number, 3},   {"maxs", Q3BotFieldKind::number, 3},
};

// A map entity's value of `key`, or nothing when it has no such key.
std::optional<std::string> value(const ge::brush::Entity& e, std::string_view key) {
  for (const auto& [k, v] : e.pairs)
    if (k == key) return v;
  return std::nullopt;
}
float number(const ge::brush::Entity& e, std::string_view key) {
  const auto v = value(e, key);
  return v ? std::strtof(v->c_str(), nullptr) : 0.0f;
}
int32_t whole(const ge::brush::Entity& e, std::string_view key) {
  const auto v = value(e, key);
  return v ? static_cast<int32_t>(std::strtol(v->c_str(), nullptr, 10)) : 0;
}
std::optional<sh::Vec3f> point(const ge::brush::Entity& e, std::string_view key) {
  const auto v = value(e, key);
  if (!v) return std::nullopt;
  sh::Vec3f p{};
  const char* s = v->c_str();
  char* end = nullptr;
  p.x = std::strtof(s, &end);
  p.y = std::strtof(end, &end);
  p.z = std::strtof(end, &end);
  return p;
}

bool same_name(std::string_view a, std::string_view b) {
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
           auto low = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
           return low(x) == low(y);
         });
}

const Q3AasAreaSettings* settings(const Q3Aas& aas, int32_t area) {
  return area > 0 && static_cast<size_t>(area) < aas.settings.size()
             ? &aas.settings[static_cast<size_t>(area)]
             : nullptr;
}
bool has_ways(const Q3Aas& aas, int32_t area) {
  const Q3AasAreaSettings* s = settings(aas, area);
  return s != nullptr && s->way_count > 0;
}
bool jump_pad(const Q3Aas& aas, int32_t area) {
  const Q3AasAreaSettings* s = settings(aas, area);
  return s != nullptr && (s->contents & kQ3AasJumpPad) != 0;
}

// Whether level item `li` is open to the game type.
bool open_to(const Q3BotItems& items, const Q3BotLevelItem& li) {
  if (items.game_type == kQ3BotSingleGame) return (li.flags & q3ifl::kNotSingle) == 0;
  if (items.game_type >= kQ3BotTeamGames) return (li.flags & q3ifl::kNotTeam) == 0;
  return (li.flags & q3ifl::kNotFree) == 0;
}

// The areas a crouching body could touch inside `mins`..`maxs` (absolute).
std::vector<int32_t> crouch_areas(const Q3Aas& aas, sh::Vec3f mins, sh::Vec3f maxs) {
  sh::Vec3f bmins, bmaxs;
  ge::gen3::aas_presence_box(aas, kQ3AasPresenceCrouch, bmins, bmaxs);
  return ge::gen3::aas_box_areas(aas, mins - bmaxs, maxs - bmins, 128);
}

float face_area(const Q3Aas& aas, const Q3AasFace& f) {
  auto corner = [&](int32_t i, bool other) {
    const int32_t e = aas.edge_index[static_cast<size_t>(f.first_edge) + static_cast<size_t>(i)];
    const Q3AasEdge& edge = aas.edges[static_cast<size_t>(std::abs(e))];
    return aas.corners[static_cast<size_t>(edge.v[(e < 0) != other ? 1 : 0])];
  };
  const sh::Vec3f base = corner(0, false);
  float total = 0;
  for (int32_t i = 1; i < f.edge_count - 1; ++i)
    total += 0.5f * sh::length(sh::cross(corner(i, false) - base, corner(i, true) - base));
  return total;
}

// An area's volume: cones from one of its corners to every face.
float area_volume(const Q3Aas& aas, int32_t n) {
  const Q3AasArea& a = aas.areas[static_cast<size_t>(n)];
  if (a.face_count <= 0) return 0;
  const Q3AasFace& first =
      aas.faces[static_cast<size_t>(std::abs(aas.face_index[static_cast<size_t>(a.first_face)]))];
  const Q3AasEdge& edge = aas.edges[static_cast<size_t>(
      std::abs(aas.edge_index[static_cast<size_t>(first.first_edge)]))];
  const sh::Vec3f apex = aas.corners[static_cast<size_t>(edge.v[0])];
  float volume = 0;
  for (int32_t i = 0; i < a.face_count; ++i) {
    const Q3AasFace& f = aas.faces[static_cast<size_t>(
        std::abs(aas.face_index[static_cast<size_t>(a.first_face) + static_cast<size_t>(i)]))];
    const Q3AasPlane& p = aas.planes[static_cast<size_t>(f.plane ^ (f.back != n ? 1 : 0))];
    volume += (p.dist - sh::dot(apex, p.normal)) * face_area(aas, f);
  }
  return volume / 3;
}

// The area a goal at `origin` with box `mins`..`maxs` is reached in, and where in it.
int32_t goal_area(const Q3BotLib& lib, sh::Vec3f origin, sh::Vec3f mins, sh::Vec3f maxs,
                  sh::Vec3f& goal_origin) {
  const Q3Aas& aas = *lib.aas;
  sh::Vec3f at = origin;
  int32_t area = ge::gen3::aas_area_at(aas, at);
  // Feel about a little for an area.
  for (int up = 0; up < 5 && !area; ++up)
    for (int reach = 0; reach < 5 && !area; ++reach)
      for (int dx = -1; dx <= 1 && !area; ++dx)
        for (int dy = -1; dy <= 1 && !area; ++dy) {
          at = {origin.x + static_cast<float>(reach * 4 * dx),
                origin.y + static_cast<float>(reach * 4 * dy),
                origin.z + static_cast<float>(up * 4)};
          area = ge::gen3::aas_area_at(aas, at);
        }
  if (area) {
    const sh::Vec3f from{at.x, at.y, at.z + 0.25f};
    const Q3AasHit down =
        ge::gen3::aas_trace(aas, from, {at.x, at.y, at.z - 50}, kQ3AasPresenceCrouch, nullptr, -1);
    if (down.start_solid) {
      goal_origin = from;
      return area;
    }
    goal_origin = down.end;
    if (const int32_t floor = ge::gen3::aas_area_at(aas, down.end)) return floor;
  }
  // The goal need not be in its area: the bot walks to the item itself at the end.
  goal_origin = origin;
  const std::vector<int32_t> areas = crouch_areas(aas, origin + mins, origin + maxs);
  for (int32_t a : areas) {
    const Q3AasAreaSettings* s = settings(aas, a);
    if (s != nullptr && (s->flags & (kQ3AasGrounded | kQ3AasLiquid)) != 0) return a;
  }
  for (int32_t a : areas)
    if (a) return a;
  return 0;
}

// The jump pad area a throw from passes through the box at `origin`, 0 when none does.
int32_t pad_area(const Q3BotLib& lib, std::span<const ge::brush::Entity> map, sh::Vec3f origin,
                 sh::Vec3f mins, sh::Vec3f maxs) {
  const Q3Aas& aas = *lib.aas;
  for (size_t n = 1; n < map.size(); ++n) {
    const ge::brush::Entity& pad = map[n];
    if (pad.get("classname") != "trigger_push") continue;
    // The pad's box, the spot a body starts from on it, and the speed it throws at.
    const std::string& model = pad.get("model");
    const int32_t m = model.size() > 1 ? std::atoi(model.c_str() + 1) : 0;
    sh::Vec3f pmins, pmaxs;
    q3_bot_model_box(lib.entities.models, m, {}, pmins, pmaxs);
    const sh::Vec3f middle = (pmins + pmaxs) * 0.5f;
    const Q3AasHit down = ge::gen3::aas_trace(aas, {middle.x, middle.y, middle.z + 64}, middle,
                                              kQ3AasPresenceCrouch, nullptr, -1);
    sh::Vec3f start = down.start_solid ? middle : down.end;
    start.z += 0.125f;
    const ge::brush::Entity* aim = nullptr;
    const std::optional<std::string> target = value(pad, "target");
    for (size_t k = 1; k < map.size() && aim == nullptr; ++k) {
      const std::optional<std::string> name = value(map[k], "targetname");
      if (name && *name == target.value_or("")) aim = &map[k];
    }
    if (aim == nullptr) {
      continue;
    }
    const sh::Vec3f to = point(*aim, "origin").value_or(sh::Vec3f{});
    const float rise = to.z - middle.z;
    const float flight = sh::root_of(rise / (0.5f * lib.gravity));
    if (flight == 0) continue;
    sh::Vec3f throw_dir = to - middle;
    const float far = sh::normalize(throw_dir);
    sh::Vec3f velocity = throw_dir * (far / flight * 1.1f);
    velocity.z = flight * lib.gravity;
    // The pad's areas: one must be a jump pad's.
    const std::vector<int32_t> areas = crouch_areas(aas, pmins, pmaxs);
    if (std::none_of(areas.begin(), areas.end(), [&](int32_t a) { return jump_pad(aas, a); }))
      continue;
    Q3AasMoveAsk ask;
    ask.entity = -1;
    ask.origin = start;
    ask.velocity = velocity;
    ask.on_ground = false;
    ask.wish_frames = 0;
    ask.frames = kPadFrames;
    ask.frame_time = 0.1f;
    ask.stop = q3se::kHitBox;
    ask.box_mins = origin + mins;
    ask.box_maxs = origin + maxs;
    Q3AasMove flown;
    ge::gen3::aas_predict(aas, nullptr, lib.world, lib.physics, ask, flown);
    if (flown.frames >= kPadFrames) continue;
    int32_t best = 0;
    float best_volume = 0;
    for (int32_t a : areas) {
      if (!jump_pad(aas, a)) continue;
      const float v = area_volume(aas, a);
      if (v >= best_volume) {
        best = a;
        best_volume = v;
      }
    }
    return best;
  }
  return 0;
}

// The bot's area, or the last one with ways when it is in none.
int32_t bot_area(Q3BotGoalState& gs, const Q3BotLib& lib, sh::Vec3f origin) {
  int32_t area = q3_bot_standing_area(lib, origin, gs.client);
  if (!area || !has_ways(*lib.aas, area)) area = gs.last_area;
  gs.last_area = area;
  return area;
}

void fill_goal(const Q3BotItems& items, const Q3BotLevelItem& li, Q3BotGoal& goal) {
  const Q3BotItemKind& k = items.kinds[static_cast<size_t>(li.kind)];
  goal.origin = li.goal_origin;
  goal.mins = k.mins;
  goal.maxs = k.maxs;
  goal.area = li.goal_area;
  goal.entity = li.entity;
  goal.number = li.number;
  goal.flags = q3gfl::kItem | (li.timeout != 0 ? q3gfl::kDropped : 0);
}

void avoid_for(Q3BotGoalState& gs, int32_t number, float seconds, float now) {
  for (size_t i = 0; i < kQ3BotAvoidGoals; ++i) {
    if (gs.avoid[i] == number) {
      gs.avoid_until[i] = now + seconds;
      return;
    }
  }
  for (size_t i = 0; i < kQ3BotAvoidGoals; ++i) {
    if (gs.avoid_until[i] < now) {
      gs.avoid[i] = number;
      gs.avoid_until[i] = now + seconds;
      return;
    }
  }
}

float respawn_avoid(const Q3BotItemKind& k) {
  const float t = k.respawn != 0 ? k.respawn : kAvoidUnset;
  return std::max(t, kAvoidLeast);
}

// The shared choice: a near goal when `near` is set.
struct NearTo {
  const Q3BotGoal* long_goal;
  float max_time;
};
bool choose(Q3BotGoalState& gs, const Q3BotItems& items, Q3BotLib& lib, sh::Vec3f origin,
            std::span<const int32_t> inventory, int32_t allowed, const NearTo* near) {
  if (!gs.weights) return false;
  const int32_t area = bot_area(gs, lib, origin);
  if (!area) return false;
  auto travel = [&](int32_t from, const sh::Vec3f* at, int32_t to) {
    int32_t time = 0, way = 0;
    return ge::gen3::aas_route(lib.routes, from, at, to, allowed, time, way) ? time : 0;
  };
  const int32_t long_time = near != nullptr && near->long_goal != nullptr
                                ? travel(area, &origin, near->long_goal->area)
                                : 99999;
  const Q3BotLevelItem* best = nullptr;
  float best_weight = 0;
  for (const Q3BotLevelItem& li : items.level) {
    if (!open_to(items, li) || (li.flags & q3ifl::kNotBot) || !li.goal_area) continue;
    // An item that never came into the game (no entity) is no goal unless it is a roaming one.
    if (!li.entity && !(li.flags & q3ifl::kRoam)) continue;
    const int32_t w = gs.weight_of_kind[static_cast<size_t>(li.kind)];
    if (w < 0) continue;
    float weight = ge::gen3::bot_weight_undecided(*gs.weights, w, inventory, lib.rng);
    if (li.timeout != 0) weight += items.dropped_weight;
    if (li.flags & q3ifl::kRoam) weight *= li.roam;
    if (weight <= 0) continue;
    const int32_t t = travel(area, &origin, li.goal_area);
    if (t <= 0 || (near != nullptr && static_cast<float>(t) >= near->max_time)) continue;
    // Still gone when the bot would get there.
    if (static_cast<double>(q3_bot_avoid_goal_time(gs, li.number, lib.time)) - t * 0.009 > 0)
      continue;
    weight /= static_cast<float>(t) * kTimeScale;
    if (weight <= best_weight) continue;
    if (near != nullptr) {
      const int32_t back = near->long_goal != nullptr && li.timeout == 0
                               ? travel(li.goal_area, &li.goal_origin, near->long_goal->area)
                               : 0;
      if (back > long_time) continue;
    }
    best_weight = weight;
    best = &li;
  }
  if (best == nullptr) return false;
  Q3BotGoal goal;
  fill_goal(items, *best, goal);
  if (best->flags & q3ifl::kRoam) goal.flags |= q3gfl::kRoam;
  goal.item = best->kind;
  const Q3BotItemKind& k = items.kinds[static_cast<size_t>(best->kind)];
  avoid_for(gs, best->number, best->timeout != 0 ? kAvoidDropped : respawn_avoid(k), lib.time);
  std::vector<std::string> unused;
  q3_bot_push_goal(gs, goal, unused);
  return true;
}

}  // namespace

bool q3_bot_read_item_kinds(const ge::gen3::ScriptOpen& open, const std::string& file,
                            std::vector<Q3BotItemKind>& out, std::vector<std::string>& notes,
                            int32_t most) {
  ge::gen3::ScriptReader r(open);
  if (!r.start(file)) {
    notes.push_back("can't open the item list " + file);
    return false;
  }
  out.clear();
  ge::gen3::ScriptToken t;
  while (r.next(t)) {
    if (t.kind != ge::gen3::ScriptKind::name || t.text != "iteminfo") {
      r.fail("only iteminfo belongs in an item list, found " + t.text);
      break;
    }
    if (static_cast<int32_t>(out.size()) >= most) {
      r.fail("more than " + std::to_string(most) + " item kinds");
      break;
    }
    Q3BotItemKind k;
    if (!r.next(t) || t.kind != ge::gen3::ScriptKind::text) {
      r.fail("an iteminfo wants its classname");
      break;
    }
    k.classname = t.text;
    Q3BotRecord rec;
    if (!ge::gen3::bot_read_record(r, kKindFields, rec)) break;
    k.name = rec.text("name");
    k.model = rec.text("model");
    k.model_index = rec.whole("modelindex");
    k.type = rec.whole("type");
    k.slot = rec.whole("index");
    k.respawn = rec.fraction("respawntime");
    k.mins = rec.vec("mins");
    k.maxs = rec.vec("maxs");
    out.push_back(std::move(k));
  }
  if (!r.fault().empty()) {
    notes.push_back(r.fault());
    out.clear();
    return false;
  }
  if (out.empty()) notes.push_back("the item list " + file + " holds no items");
  return true;
}

void q3_bot_items_for_level(Q3BotItems& items, const Q3BotLib& lib,
                            std::span<const ge::brush::Entity> map) {
  const Q3Aas& aas = *lib.aas;
  items.level.clear();
  items.places.clear();
  items.camps.clear();
  items.from_map = 0;
  // Places and camp spots: the last in the map first.
  for (size_t n = 1; n < map.size(); ++n) {
    const ge::brush::Entity& e = map[n];
    const std::string& cls = e.get("classname");
    if (cls != "target_location" && cls != "info_camp") continue;
    Q3BotSpot s;
    s.origin = point(e, "origin").value_or(sh::Vec3f{});
    s.name = e.get("message");
    s.area = ge::gen3::aas_area_at(aas, s.origin);
    if (cls == "target_location") {
      items.places.insert(items.places.begin(), std::move(s));
      continue;
    }
    s.range = number(e, "range");
    s.weight = number(e, "weight");
    s.wait = number(e, "wait");
    s.random = number(e, "random");
    if (!s.area) {
      items.notes.push_back("a camp spot in solid at " + std::to_string(s.origin.x) + " " +
                            std::to_string(s.origin.y) + " " + std::to_string(s.origin.z));
      continue;
    }
    items.camps.insert(items.camps.begin(), std::move(s));
  }
  if (items.kinds.empty()) return;
  for (size_t n = 1; n < map.size(); ++n) {
    const ge::brush::Entity& e = map[n];
    if (value(e, "classname") == std::nullopt) continue;
    const std::string& cls = e.get("classname");
    const auto kind = std::find_if(items.kinds.begin(), items.kinds.end(),
                                   [&](const Q3BotItemKind& k) { return k.classname == cls; });
    if (kind == items.kinds.end()) continue;
    std::optional<sh::Vec3f> at = point(e, "origin");
    if (!at) {
      items.notes.push_back("the item " + cls + " has no origin");
      continue;
    }
    sh::Vec3f origin = *at;
    const int32_t spawn = whole(e, "spawnflags");
    const bool suspended = (spawn & 1) != 0;
    int32_t pad = 0;
    // A suspended item off the ground, out of water: only a jump pad's throw reaches it.
    if (suspended && lib.world.contents != nullptr &&
        !(lib.world.contents(lib.world.context, origin) & gc::kQ3Water)) {
      Q3AasWorldHit below;
      lib.world.trace(lib.world.context, origin, kind->mins, kind->maxs,
                      {origin.x, origin.y, origin.z - 32}, -1, gc::kQ3Solid | gc::kQ3PlayerClip,
                      below);
      if (below.fraction >= 1) {
        pad = pad_area(lib, map, origin, kind->mins, kind->maxs);
        if (!pad) continue;
      }
    }
    if (static_cast<int32_t>(items.level.size()) >= items.most_level) {
      items.notes.push_back("more level items than " + std::to_string(items.most_level));
      return;
    }
    Q3BotLevelItem li;
    li.number = ++items.from_map;
    li.kind = static_cast<int32_t>(kind - items.kinds.begin());
    if (whole(e, "notfree")) li.flags |= q3ifl::kNotFree;
    if (whole(e, "notteam")) li.flags |= q3ifl::kNotTeam;
    if (whole(e, "notsingle")) li.flags |= q3ifl::kNotSingle;
    if (whole(e, "notbot")) li.flags |= q3ifl::kNotBot;
    if (cls == "item_botroam") {
      li.flags |= q3ifl::kRoam;
      li.roam = number(e, "weight");
    }
    if (!suspended && !ge::gen3::aas_drop_to_floor(lib.world, origin, kind->mins, kind->maxs))
      items.notes.push_back(cls + " in solid");
    li.origin = origin;
    if (pad) {
      li.goal_area = pad;
      li.goal_origin = origin;
    } else {
      li.goal_area = goal_area(lib, origin, kind->mins, kind->maxs, li.goal_origin);
      if (!li.goal_area) items.notes.push_back(cls + " is out of the bots' reach");
    }
    items.level.insert(items.level.begin(), li);
  }
}

void q3_bot_update_items(Q3BotItems& items, const Q3BotLib& lib) {
  std::erase_if(items.level,
                [&](const Q3BotLevelItem& li) { return li.timeout != 0 && li.timeout < lib.time; });
  if (items.kinds.empty()) return;
  const Q3BotEntities& w = lib.entities;
  auto kind_of = [&](const Q3BotLevelItem& li) -> const Q3BotItemKind& {
    return items.kinds[static_cast<size_t>(li.kind)];
  };
  auto move_to = [&](Q3BotLevelItem& li, sh::Vec3f at) {
    if (at == li.origin) return;
    li.origin = at;
    li.goal_area = goal_area(lib, at, kind_of(li).mins, kind_of(li).maxs, li.goal_origin);
  };
  for (int32_t n = q3_bot_next_entity(w, 0); n; n = q3_bot_next_entity(w, n)) {
    const Q3BotEntity& ent = w.entities[static_cast<size_t>(n)];
    if (ent.state.kind != items.item_entity) continue;
    const int32_t model = ent.state.model;
    // Still moving (thrown or falling): not yet.
    if (!model || ent.state.origin != ent.before) continue;
    const sh::Vec3f at = ent.state.origin;
    // Already tied: the entity may have become another item.
    const auto tied = std::find_if(items.level.begin(), items.level.end(),
                                   [&](const Q3BotLevelItem& li) { return li.entity == n; });
    if (tied != items.level.end()) {
      if (kind_of(*tied).model_index == model) {
        move_to(*tied, at);
        continue;
      }
      // The entity became another item: it looks for its level item again below.
      items.level.erase(tied);
    }
    bool placed = false;
    for (Q3BotLevelItem& li : items.level) {
      if (li.entity || !open_to(items, li) || kind_of(li).model_index != model) continue;
      if (sh::length(li.origin - at) >= kSameSpot) continue;
      li.entity = n;
      move_to(li, at);
      placed = true;
      break;
    }
    if (placed) continue;
    // A known kind lying anywhere else: dropped.
    const auto kind = std::find_if(items.kinds.begin(), items.kinds.end(),
                                   [&](const Q3BotItemKind& k) { return k.model_index == model; });
    if (kind == items.kinds.end()) continue;
    if (static_cast<int32_t>(items.level.size()) >= items.most_level) continue;
    Q3BotLevelItem li;
    li.entity = n;
    li.number = items.from_map + n;
    li.kind = static_cast<int32_t>(kind - items.kinds.begin());
    li.origin = at;
    li.goal_area = goal_area(lib, at, kind->mins, kind->maxs, li.goal_origin);
    if (jump_pad(*lib.aas, li.goal_area)) continue;
    li.timeout = lib.time + kDroppedLife;
    items.level.insert(items.level.begin(), li);
  }
}

std::string q3_bot_goal_name(const Q3BotItems& items, int32_t number) {
  for (const Q3BotLevelItem& li : items.level)
    if (li.number == number) return items.kinds[static_cast<size_t>(li.kind)].name;
  return {};
}

int32_t q3_bot_level_item_goal(const Q3BotItems& items, int32_t after, std::string_view name,
                               Q3BotGoal& goal) {
  if (items.kinds.empty()) return -1;
  auto it = items.level.begin();
  if (after >= 0) {
    it = std::find_if(items.level.begin(), items.level.end(),
                      [&](const Q3BotLevelItem& li) { return li.number == after; });
    if (it != items.level.end()) ++it;
  }
  for (; it != items.level.end(); ++it) {
    if (!open_to(items, *it) || (it->flags & q3ifl::kNotBot)) continue;
    if (!same_name(name, items.kinds[static_cast<size_t>(it->kind)].name)) continue;
    fill_goal(items, *it, goal);
    return it->number;
  }
  return -1;
}

bool q3_bot_place_goal(const Q3BotItems& items, std::string_view name, Q3BotGoal& goal) {
  for (const Q3BotSpot& s : items.places) {
    if (!same_name(s.name, name)) continue;
    goal.area = s.area;
    goal.origin = s.origin;
    goal.entity = 0;
    goal.mins = kSpotMins;
    goal.maxs = kSpotMaxs;
    return true;
  }
  return false;
}

int32_t q3_bot_camp_goal(const Q3BotItems& items, int32_t n, Q3BotGoal& goal) {
  n = std::max(n, 0);
  if (static_cast<size_t>(n) >= items.camps.size()) return 0;
  const Q3BotSpot& s = items.camps[static_cast<size_t>(n)];
  goal.area = s.area;
  goal.origin = s.origin;
  goal.entity = 0;
  goal.mins = kSpotMins;
  goal.maxs = kSpotMaxs;
  return n + 1;
}

bool q3_bot_goal_weights(Q3BotGoalState& gs, Q3BotWeightBook& book, const Q3BotItems& items,
                         const std::string& file) {
  gs.weights = ge::gen3::bot_read_weights(book, file);
  gs.weight_of_kind.clear();
  if (!gs.weights || items.kinds.empty()) return false;
  for (const Q3BotItemKind& k : items.kinds)
    gs.weight_of_kind.push_back(ge::gen3::bot_weight_index(*gs.weights, k.classname));
  return true;
}

void q3_bot_reset_goals(Q3BotGoalState& gs) {
  gs.stack.clear();
  q3_bot_reset_avoid_goals(gs);
}

void q3_bot_push_goal(Q3BotGoalState& gs, const Q3BotGoal& goal, std::vector<std::string>& notes) {
  if (gs.stack.size() >= kQ3BotGoalStack - 1) {
    notes.push_back("a bot's goal stack is full");
    return;
  }
  gs.stack.push_back(goal);
}

void q3_bot_pop_goal(Q3BotGoalState& gs) {
  if (!gs.stack.empty()) gs.stack.pop_back();
}

bool q3_bot_top_goal(const Q3BotGoalState& gs, Q3BotGoal& goal) {
  if (gs.stack.empty()) return false;
  goal = gs.stack.back();
  return true;
}

bool q3_bot_second_goal(const Q3BotGoalState& gs, Q3BotGoal& goal) {
  if (gs.stack.size() < 2) return false;
  goal = gs.stack[gs.stack.size() - 2];
  return true;
}

void q3_bot_avoid_goal(Q3BotGoalState& gs, const Q3BotItems& items, int32_t number, float seconds,
                       float now) {
  if (seconds >= 0) {
    avoid_for(gs, number, seconds, now);
    return;
  }
  for (const Q3BotLevelItem& li : items.level) {
    if (li.number != number) continue;
    avoid_for(gs, number, respawn_avoid(items.kinds[static_cast<size_t>(li.kind)]), now);
    return;
  }
}

float q3_bot_avoid_goal_time(const Q3BotGoalState& gs, int32_t number, float now) {
  for (size_t i = 0; i < kQ3BotAvoidGoals; ++i)
    if (gs.avoid[i] == number && gs.avoid_until[i] >= now) return gs.avoid_until[i] - now;
  return 0;
}

void q3_bot_forget_avoid_goal(Q3BotGoalState& gs, int32_t number, float now) {
  for (size_t i = 0; i < kQ3BotAvoidGoals; ++i) {
    if (gs.avoid[i] == number && gs.avoid_until[i] >= now) {
      gs.avoid_until[i] = 0;
      return;
    }
  }
}

void q3_bot_reset_avoid_goals(Q3BotGoalState& gs) {
  gs.avoid.fill(0);
  gs.avoid_until.fill(0);
}

bool q3_bot_choose_long_goal(Q3BotGoalState& gs, const Q3BotItems& items, Q3BotLib& lib,
                             sh::Vec3f origin, std::span<const int32_t> inventory,
                             int32_t allowed) {
  return choose(gs, items, lib, origin, inventory, allowed, nullptr);
}

bool q3_bot_choose_near_goal(Q3BotGoalState& gs, const Q3BotItems& items, Q3BotLib& lib,
                             sh::Vec3f origin, std::span<const int32_t> inventory, int32_t allowed,
                             const Q3BotGoal* long_goal, float max_time) {
  const NearTo near{long_goal, max_time};
  return choose(gs, items, lib, origin, inventory, allowed, &near);
}

bool q3_bot_touching_goal(sh::Vec3f origin, const Q3BotGoal& goal) {
  sh::Vec3f bmins, bmaxs;
  ge::gen3::aas_presence_box(kQ3AasPresenceStand, bmins, bmaxs);
  const sh::Vec3f lo = goal.origin + goal.mins - bmaxs, hi = goal.origin + goal.maxs - bmins;
  return origin.x >= lo.x && origin.x <= hi.x && origin.y >= lo.y && origin.y <= hi.y &&
         origin.z >= lo.z && origin.z <= hi.z;
}

bool q3_bot_goal_seen_gone(const Q3BotLib& lib, int32_t viewer, sh::Vec3f eye,
                           const Q3BotGoal& goal) {
  if (!(goal.flags & q3gfl::kItem) || lib.world.trace == nullptr) return false;
  // The goal's low corner stands for its middle, as the bots have always looked.
  const sh::Vec3f middle = goal.origin + goal.mins;
  Q3AasWorldHit sight;
  lib.world.trace(lib.world.context, eye, {}, {}, middle, viewer, gc::kQ3Solid, sight);
  if (sight.fraction < 1 || goal.entity <= 0) return false;
  const std::vector<Q3BotEntity>& ents = lib.entities.entities;
  if (static_cast<size_t>(goal.entity) >= ents.size()) return false;
  return ents[static_cast<size_t>(goal.entity)].at < lib.time - 0.5f;
}

}  // namespace shooters_edge::server
