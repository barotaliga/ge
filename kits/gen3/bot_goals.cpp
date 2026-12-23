// The bot library's goals (bot_goals.hpp): the item list read, the level's items placed and
// kept up to date, goal stacks and avoided goals, the next item weighed by want over time.
//
// ge:summary The bot library's goals: item list, level items, jump-pad items, choosing goals
// ge:keywords bot-goals level-items choose-goal avoid-goal travel-time jump-pad-item
// ge:skill gen3 bots
// ge:test tests/shooters_edge_q3_aas_test.cpp
#include "gen3/bot_goals.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <optional>

#include "gen3/bot_record.hpp"
#include "gen3/contents.hpp"

namespace ge::gen3 {
namespace {

constexpr float kAvoidLeast = 10, kAvoidUnset = 30, kAvoidDropped = 10;
constexpr float kDroppedLife = 30;   // seconds a dropped item stays a goal
constexpr float kTimeScale = 0.01f;  // travel time (hundredths) to the divisor of a weight
constexpr float kSameSpot = 30;      // an entity this near a level item is that item
constexpr int32_t kPadFrames = 30;   // frames a throw from a jump pad is followed
const sh::Vec3f kSpotMins{-8, -8, -8}, kSpotMaxs{8, 8, 8};

constexpr BotField kKindFields[] = {
    {"name", BotFieldKind::text},        {"model", BotFieldKind::text},
    {"modelindex", BotFieldKind::whole}, {"type", BotFieldKind::whole},
    {"index", BotFieldKind::whole},      {"respawntime", BotFieldKind::number},
    {"mins", BotFieldKind::number, 3},   {"maxs", BotFieldKind::number, 3},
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

const AasAreaSettings* settings(const Aas& aas, int32_t area) {
  return area > 0 && static_cast<size_t>(area) < aas.settings.size()
             ? &aas.settings[static_cast<size_t>(area)]
             : nullptr;
}
bool has_ways(const Aas& aas, int32_t area) {
  const AasAreaSettings* s = settings(aas, area);
  return s != nullptr && s->way_count > 0;
}
bool jump_pad(const Aas& aas, int32_t area) {
  const AasAreaSettings* s = settings(aas, area);
  return s != nullptr && (s->contents & kAasJumpPad) != 0;
}

// Whether level item `li` is open to the game type.
bool open_to(const BotItems& items, const BotLevelItem& li) {
  if (items.game_type == kBotSingleGame) return (li.flags & botifl::kNotSingle) == 0;
  if (items.game_type >= kBotTeamGames) return (li.flags & botifl::kNotTeam) == 0;
  return (li.flags & botifl::kNotFree) == 0;
}

// The areas a crouching body could touch inside `mins`..`maxs` (absolute).
std::vector<int32_t> crouch_areas(const Aas& aas, sh::Vec3f mins, sh::Vec3f maxs) {
  sh::Vec3f bmins, bmaxs;
  aas_presence_box(aas, kAasPresenceCrouch, bmins, bmaxs);
  return aas_box_areas(aas, mins - bmaxs, maxs - bmins, 128);
}

float face_area(const Aas& aas, const AasFace& f) {
  auto corner = [&](int32_t i, bool other) {
    const int32_t e = aas.edge_index[static_cast<size_t>(f.first_edge) + static_cast<size_t>(i)];
    const AasEdge& edge = aas.edges[static_cast<size_t>(std::abs(e))];
    return aas.corners[static_cast<size_t>(edge.v[(e < 0) != other ? 1 : 0])];
  };
  const sh::Vec3f base = corner(0, false);
  float total = 0;
  for (int32_t i = 1; i < f.edge_count - 1; ++i)
    total += 0.5f * sh::length(sh::cross(corner(i, false) - base, corner(i, true) - base));
  return total;
}

// An area's volume: cones from one of its corners to every face.
float area_volume(const Aas& aas, int32_t n) {
  const AasArea& a = aas.areas[static_cast<size_t>(n)];
  if (a.face_count <= 0) return 0;
  const AasFace& first =
      aas.faces[static_cast<size_t>(std::abs(aas.face_index[static_cast<size_t>(a.first_face)]))];
  const AasEdge& edge = aas.edges[static_cast<size_t>(
      std::abs(aas.edge_index[static_cast<size_t>(first.first_edge)]))];
  const sh::Vec3f apex = aas.corners[static_cast<size_t>(edge.v[0])];
  float volume = 0;
  for (int32_t i = 0; i < a.face_count; ++i) {
    const AasFace& f = aas.faces[static_cast<size_t>(
        std::abs(aas.face_index[static_cast<size_t>(a.first_face) + static_cast<size_t>(i)]))];
    const AasPlane& p = aas.planes[static_cast<size_t>(f.plane ^ (f.back != n ? 1 : 0))];
    volume += (p.dist - sh::dot(apex, p.normal)) * face_area(aas, f);
  }
  return volume / 3;
}

// The area a goal at `origin` with box `mins`..`maxs` is reached in, and where in it.
int32_t goal_area(const BotLib& lib, sh::Vec3f origin, sh::Vec3f mins, sh::Vec3f maxs,
                  sh::Vec3f& goal_origin) {
  const Aas& aas = *lib.aas;
  sh::Vec3f at = origin;
  int32_t area = aas_area_at(aas, at);
  // Feel about a little for an area.
  for (int up = 0; up < 5 && !area; ++up)
    for (int reach = 0; reach < 5 && !area; ++reach)
      for (int dx = -1; dx <= 1 && !area; ++dx)
        for (int dy = -1; dy <= 1 && !area; ++dy) {
          at = {origin.x + static_cast<float>(reach * 4 * dx),
                origin.y + static_cast<float>(reach * 4 * dy),
                origin.z + static_cast<float>(up * 4)};
          area = aas_area_at(aas, at);
        }
  if (area) {
    const sh::Vec3f from{at.x, at.y, at.z + 0.25f};
    const AasHit down =
        aas_trace(aas, from, {at.x, at.y, at.z - 50}, kAasPresenceCrouch, nullptr, -1);
    if (down.start_solid) {
      goal_origin = from;
      return area;
    }
    goal_origin = down.end;
    if (const int32_t floor = aas_area_at(aas, down.end)) return floor;
  }
  // The goal need not be in its area: the bot walks to the item itself at the end.
  goal_origin = origin;
  const std::vector<int32_t> areas = crouch_areas(aas, origin + mins, origin + maxs);
  for (int32_t a : areas) {
    const AasAreaSettings* s = settings(aas, a);
    if (s != nullptr && (s->flags & (kAasGrounded | kAasLiquid)) != 0) return a;
  }
  for (int32_t a : areas)
    if (a) return a;
  return 0;
}

// The jump pad area a throw from passes through the box at `origin`, 0 when none does.
int32_t pad_area(const BotLib& lib, std::span<const ge::brush::Entity> map, sh::Vec3f origin,
                 sh::Vec3f mins, sh::Vec3f maxs) {
  const Aas& aas = *lib.aas;
  for (size_t n = 1; n < map.size(); ++n) {
    const ge::brush::Entity& pad = map[n];
    if (pad.get("classname") != "trigger_push") continue;
    // The pad's box, the spot a body starts from on it, and the speed it throws at.
    const std::string& model = pad.get("model");
    const int32_t m = model.size() > 1 ? std::atoi(model.c_str() + 1) : 0;
    sh::Vec3f pmins, pmaxs;
    bot_model_box(lib.entities.models, m, {}, pmins, pmaxs);
    const sh::Vec3f middle = (pmins + pmaxs) * 0.5f;
    const AasHit down = aas_trace(aas, {middle.x, middle.y, middle.z + 64}, middle,
                                  kAasPresenceCrouch, nullptr, -1);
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
    AasMoveAsk ask;
    ask.entity = -1;
    ask.origin = start;
    ask.velocity = velocity;
    ask.on_ground = false;
    ask.wish_frames = 0;
    ask.frames = kPadFrames;
    ask.frame_time = 0.1f;
    ask.stop = aas_stop::kHitBox;
    ask.box_mins = origin + mins;
    ask.box_maxs = origin + maxs;
    AasMove flown;
    aas_predict(aas, nullptr, lib.world, lib.physics, ask, flown);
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
int32_t bot_area(BotGoalState& gs, const BotLib& lib, sh::Vec3f origin) {
  int32_t area = bot_standing_area(lib, origin, gs.client);
  if (!area || !has_ways(*lib.aas, area)) area = gs.last_area;
  gs.last_area = area;
  return area;
}

void fill_goal(const BotItems& items, const BotLevelItem& li, BotGoal& goal) {
  const BotItemKind& k = items.kinds[static_cast<size_t>(li.kind)];
  goal.origin = li.goal_origin;
  goal.mins = k.mins;
  goal.maxs = k.maxs;
  goal.area = li.goal_area;
  goal.entity = li.entity;
  goal.number = li.number;
  goal.flags = botgfl::kItem | (li.timeout != 0 ? botgfl::kDropped : 0);
}

void avoid_for(BotGoalState& gs, int32_t number, float seconds, float now) {
  for (size_t i = 0; i < kBotAvoidGoals; ++i) {
    if (gs.avoid[i] == number) {
      gs.avoid_until[i] = now + seconds;
      return;
    }
  }
  for (size_t i = 0; i < kBotAvoidGoals; ++i) {
    if (gs.avoid_until[i] < now) {
      gs.avoid[i] = number;
      gs.avoid_until[i] = now + seconds;
      return;
    }
  }
}

float respawn_avoid(const BotItemKind& k) {
  const float t = k.respawn != 0 ? k.respawn : kAvoidUnset;
  return std::max(t, kAvoidLeast);
}

// What the bot wants level item `li` for `inventory`, before the way there counts; 0: not at all.
float want_of(const BotGoalState& gs, const BotItems& items, BotLib& lib, const BotLevelItem& li,
              std::span<const int32_t> inventory) {
  if (!open_to(items, li) || (li.flags & botifl::kNotBot) || !li.goal_area) return 0;
  // An item that never came into the game (no entity) is no goal unless it is a roaming one.
  if (!li.entity && !(li.flags & botifl::kRoam)) return 0;
  const int32_t w = gs.weight_of_kind[static_cast<size_t>(li.kind)];
  if (w < 0) return 0;
  float weight = bot_weight_undecided(*gs.weights, w, inventory, lib.rng);
  if (li.timeout != 0) weight += items.dropped_weight;
  if (li.flags & botifl::kRoam) weight *= li.roam;
  return std::max(weight, 0.0f);
}

// Whether `li`, still avoided, will be gone when the bot gets there in `t` hundredths.
bool gone_by_then(const BotGoalState& gs, const BotLib& lib, const BotLevelItem& li, int32_t t) {
  return static_cast<double>(bot_avoid_goal_time(gs, li.number, lib.time)) - t * 0.009 > 0;
}

// `li` on top of the stack, and avoided until it is back.
void go_for(BotGoalState& gs, const BotItems& items, const BotLib& lib, const BotLevelItem& li) {
  BotGoal goal;
  fill_goal(items, li, goal);
  if (li.flags & botifl::kRoam) goal.flags |= botgfl::kRoam;
  goal.item = li.kind;
  const BotItemKind& k = items.kinds[static_cast<size_t>(li.kind)];
  avoid_for(gs, li.number, li.timeout != 0 ? kAvoidDropped : respawn_avoid(k), lib.time);
  std::vector<std::string> unused;
  bot_push_goal(gs, goal, unused);
}

// The shared choice: a near goal when `near` is set.
struct NearTo {
  const BotGoal* long_goal;
  float max_time;
};
bool choose(BotGoalState& gs, const BotItems& items, BotLib& lib, sh::Vec3f origin,
            std::span<const int32_t> inventory, int32_t allowed, const NearTo* near) {
  if (!gs.weights) return false;
  const int32_t area = bot_area(gs, lib, origin);
  if (!area) return false;
  auto travel = [&](int32_t from, const sh::Vec3f* at, int32_t to) {
    int32_t time = 0, way = 0;
    return aas_route(lib.routes, from, at, to, allowed, time, way) ? time : 0;
  };
  const int32_t long_time = near != nullptr && near->long_goal != nullptr
                                ? travel(area, &origin, near->long_goal->area)
                                : 99999;
  const BotLevelItem* best = nullptr;
  float best_weight = 0;
  for (const BotLevelItem& li : items.level) {
    float weight = want_of(gs, items, lib, li, inventory);
    if (weight <= 0) continue;
    const int32_t t = travel(area, &origin, li.goal_area);
    if (t <= 0 || (near != nullptr && static_cast<float>(t) >= near->max_time)) continue;
    if (gone_by_then(gs, lib, li, t)) continue;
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
  go_for(gs, items, lib, *best);
  return true;
}

}  // namespace

bool bot_read_item_kinds(const ScriptOpen& open, const std::string& file,
                         std::vector<BotItemKind>& out, std::vector<std::string>& notes,
                         int32_t most) {
  ScriptReader r(open);
  if (!r.start(file)) {
    notes.push_back("can't open the item list " + file);
    return false;
  }
  out.clear();
  ScriptToken t;
  while (r.next(t)) {
    if (t.kind != ScriptKind::name || t.text != "iteminfo") {
      r.fail("only iteminfo belongs in an item list, found " + t.text);
      break;
    }
    if (static_cast<int32_t>(out.size()) >= most) {
      r.fail("more than " + std::to_string(most) + " item kinds");
      break;
    }
    BotItemKind k;
    if (!r.next(t) || t.kind != ScriptKind::text) {
      r.fail("an iteminfo wants its classname");
      break;
    }
    k.classname = t.text;
    BotRecord rec;
    if (!bot_read_record(r, kKindFields, rec)) break;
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

void bot_items_for_level(BotItems& items, const BotLib& lib,
                         std::span<const ge::brush::Entity> map) {
  const Aas& aas = *lib.aas;
  items.level.clear();
  items.places.clear();
  items.camps.clear();
  items.from_map = 0;
  // Places and camp spots: the last in the map first.
  for (size_t n = 1; n < map.size(); ++n) {
    const ge::brush::Entity& e = map[n];
    const std::string& cls = e.get("classname");
    if (cls != "target_location" && cls != "info_camp") continue;
    BotSpot s;
    s.origin = point(e, "origin").value_or(sh::Vec3f{});
    s.name = e.get("message");
    s.area = aas_area_at(aas, s.origin);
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
                                   [&](const BotItemKind& k) { return k.classname == cls; });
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
        !(lib.world.contents(lib.world.context, origin) & kContentsWater)) {
      AasWorldHit below;
      lib.world.trace(lib.world.context, origin, kind->mins, kind->maxs,
                      {origin.x, origin.y, origin.z - 32}, -1, kContentsSolid | kContentsPlayerClip,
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
    BotLevelItem li;
    li.number = ++items.from_map;
    li.kind = static_cast<int32_t>(kind - items.kinds.begin());
    if (whole(e, "notfree")) li.flags |= botifl::kNotFree;
    if (whole(e, "notteam")) li.flags |= botifl::kNotTeam;
    if (whole(e, "notsingle")) li.flags |= botifl::kNotSingle;
    if (whole(e, "notbot")) li.flags |= botifl::kNotBot;
    if (cls == "item_botroam") {
      li.flags |= botifl::kRoam;
      li.roam = number(e, "weight");
    }
    if (!suspended && !aas_drop_to_floor(lib.world, origin, kind->mins, kind->maxs))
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

void bot_update_items(BotItems& items, const BotLib& lib) {
  std::erase_if(items.level,
                [&](const BotLevelItem& li) { return li.timeout != 0 && li.timeout < lib.time; });
  if (items.kinds.empty()) return;
  const BotEntities& w = lib.entities;
  auto kind_of = [&](const BotLevelItem& li) -> const BotItemKind& {
    return items.kinds[static_cast<size_t>(li.kind)];
  };
  auto move_to = [&](BotLevelItem& li, sh::Vec3f at) {
    if (at == li.origin) return;
    li.origin = at;
    li.goal_area = goal_area(lib, at, kind_of(li).mins, kind_of(li).maxs, li.goal_origin);
  };
  for (int32_t n = bot_next_entity(w, 0); n; n = bot_next_entity(w, n)) {
    const BotEntity& ent = w.entities[static_cast<size_t>(n)];
    if (ent.state.kind != items.item_entity) continue;
    const int32_t model = ent.state.model;
    // Still moving (thrown or falling): not yet.
    if (!model || ent.state.origin != ent.before) continue;
    const sh::Vec3f at = ent.state.origin;
    // Already tied: the entity may have become another item.
    const auto tied = std::find_if(items.level.begin(), items.level.end(),
                                   [&](const BotLevelItem& li) { return li.entity == n; });
    if (tied != items.level.end()) {
      if (kind_of(*tied).model_index == model) {
        move_to(*tied, at);
        continue;
      }
      // The entity became another item: it looks for its level item again below.
      items.level.erase(tied);
    }
    bool placed = false;
    for (BotLevelItem& li : items.level) {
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
                                   [&](const BotItemKind& k) { return k.model_index == model; });
    if (kind == items.kinds.end()) continue;
    if (static_cast<int32_t>(items.level.size()) >= items.most_level) continue;
    BotLevelItem li;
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

std::string bot_goal_name(const BotItems& items, int32_t number) {
  for (const BotLevelItem& li : items.level)
    if (li.number == number) return items.kinds[static_cast<size_t>(li.kind)].name;
  return {};
}

int32_t bot_level_item_goal(const BotItems& items, int32_t after, std::string_view name,
                            BotGoal& goal) {
  if (items.kinds.empty()) return -1;
  auto it = items.level.begin();
  if (after >= 0) {
    it = std::find_if(items.level.begin(), items.level.end(),
                      [&](const BotLevelItem& li) { return li.number == after; });
    if (it != items.level.end()) ++it;
  }
  for (; it != items.level.end(); ++it) {
    if (!open_to(items, *it) || (it->flags & botifl::kNotBot)) continue;
    if (!same_name(name, items.kinds[static_cast<size_t>(it->kind)].name)) continue;
    fill_goal(items, *it, goal);
    return it->number;
  }
  return -1;
}

bool bot_place_goal(const BotItems& items, std::string_view name, BotGoal& goal) {
  for (const BotSpot& s : items.places) {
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

int32_t bot_camp_goal(const BotItems& items, int32_t n, BotGoal& goal) {
  n = std::max(n, 0);
  if (static_cast<size_t>(n) >= items.camps.size()) return 0;
  const BotSpot& s = items.camps[static_cast<size_t>(n)];
  goal.area = s.area;
  goal.origin = s.origin;
  goal.entity = 0;
  goal.mins = kSpotMins;
  goal.maxs = kSpotMaxs;
  return n + 1;
}

bool bot_goal_weights(BotGoalState& gs, BotWeightBook& book, const BotItems& items,
                      const std::string& file) {
  gs.weights = bot_read_weights(book, file);
  gs.weight_of_kind.clear();
  if (!gs.weights || items.kinds.empty()) return false;
  for (const BotItemKind& k : items.kinds)
    gs.weight_of_kind.push_back(bot_weight_index(*gs.weights, k.classname));
  return true;
}

void bot_reset_goals(BotGoalState& gs) {
  gs.stack.clear();
  bot_reset_avoid_goals(gs);
}

void bot_push_goal(BotGoalState& gs, const BotGoal& goal, std::vector<std::string>& notes) {
  if (gs.stack.size() >= kBotGoalStack - 1) {
    notes.push_back("a bot's goal stack is full");
    return;
  }
  gs.stack.push_back(goal);
}

void bot_pop_goal(BotGoalState& gs) {
  if (!gs.stack.empty()) gs.stack.pop_back();
}

bool bot_top_goal(const BotGoalState& gs, BotGoal& goal) {
  if (gs.stack.empty()) return false;
  goal = gs.stack.back();
  return true;
}

bool bot_second_goal(const BotGoalState& gs, BotGoal& goal) {
  if (gs.stack.size() < 2) return false;
  goal = gs.stack[gs.stack.size() - 2];
  return true;
}

void bot_avoid_goal(BotGoalState& gs, const BotItems& items, int32_t number, float seconds,
                    float now) {
  if (seconds >= 0) {
    avoid_for(gs, number, seconds, now);
    return;
  }
  for (const BotLevelItem& li : items.level) {
    if (li.number != number) continue;
    avoid_for(gs, number, respawn_avoid(items.kinds[static_cast<size_t>(li.kind)]), now);
    return;
  }
}

float bot_avoid_goal_time(const BotGoalState& gs, int32_t number, float now) {
  for (size_t i = 0; i < kBotAvoidGoals; ++i)
    if (gs.avoid[i] == number && gs.avoid_until[i] >= now) return gs.avoid_until[i] - now;
  return 0;
}

void bot_forget_avoid_goal(BotGoalState& gs, int32_t number, float now) {
  for (size_t i = 0; i < kBotAvoidGoals; ++i) {
    if (gs.avoid[i] == number && gs.avoid_until[i] >= now) {
      gs.avoid_until[i] = 0;
      return;
    }
  }
}

void bot_reset_avoid_goals(BotGoalState& gs) {
  gs.avoid.fill(0);
  gs.avoid_until.fill(0);
}

bool bot_choose_long_goal(BotGoalState& gs, const BotItems& items, BotLib& lib, sh::Vec3f origin,
                          std::span<const int32_t> inventory, int32_t allowed) {
  return choose(gs, items, lib, origin, inventory, allowed, nullptr);
}

std::vector<BotWantedItem> bot_wanted_items(BotGoalState& gs, const BotItems& items, BotLib& lib,
                                            std::span<const int32_t> inventory) {
  std::vector<BotWantedItem> wanted;
  if (!gs.weights) return wanted;
  for (const BotLevelItem& li : items.level)
    if (const float want = want_of(gs, items, lib, li, inventory); want > 0)
      wanted.push_back({li.number, li.goal_area, want});
  return wanted;
}

bool bot_item_gone_by(const BotGoalState& gs, const BotLib& lib, int32_t number, int32_t time) {
  BotLevelItem li;
  li.number = number;
  return gone_by_then(gs, lib, li, time);
}

bool bot_go_for_item(BotGoalState& gs, const BotItems& items, const BotLib& lib, int32_t number) {
  for (const BotLevelItem& li : items.level) {
    if (li.number != number) continue;
    go_for(gs, items, lib, li);
    return true;
  }
  return false;
}

int32_t bot_goals_area(BotGoalState& gs, const BotLib& lib, sh::Vec3f origin) {
  return bot_area(gs, lib, origin);
}

bool bot_choose_near_goal(BotGoalState& gs, const BotItems& items, BotLib& lib, sh::Vec3f origin,
                          std::span<const int32_t> inventory, int32_t allowed,
                          const BotGoal* long_goal, float max_time) {
  const NearTo near{long_goal, max_time};
  return choose(gs, items, lib, origin, inventory, allowed, &near);
}

bool bot_touching_goal(sh::Vec3f origin, const BotGoal& goal) {
  sh::Vec3f bmins, bmaxs;
  aas_presence_box(kAasPresenceStand, bmins, bmaxs);
  const sh::Vec3f lo = goal.origin + goal.mins - bmaxs, hi = goal.origin + goal.maxs - bmins;
  return origin.x >= lo.x && origin.x <= hi.x && origin.y >= lo.y && origin.y <= hi.y &&
         origin.z >= lo.z && origin.z <= hi.z;
}

bool bot_goal_seen_gone(const BotLib& lib, int32_t viewer, sh::Vec3f eye, const BotGoal& goal) {
  if (!(goal.flags & botgfl::kItem) || lib.world.trace == nullptr) return false;
  // The goal's low corner stands for its middle, as the bots have always looked.
  const sh::Vec3f middle = goal.origin + goal.mins;
  AasWorldHit sight;
  lib.world.trace(lib.world.context, eye, {}, {}, middle, viewer, kContentsSolid, sight);
  if (sight.fraction < 1 || goal.entity <= 0) return false;
  const std::vector<BotEntity>& ents = lib.entities.entities;
  if (static_cast<size_t>(goal.entity) >= ents.size()) return false;
  return ents[static_cast<size_t>(goal.entity)].at < lib.time - 0.5f;
}

}  // namespace ge::gen3
