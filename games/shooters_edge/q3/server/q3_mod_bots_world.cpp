// Quake III Arena's bot library for a hosted game module, its world (q3_mod_bots.hpp): set up
// and shut down, the map and its entities, areas and routes foreseen, the bots' hands, the move
// toward a goal and the weapons.
//
// ge:summary Quake III Arena's bot library for a hosted module: setup, the map, areas, routes,
// ge:summary hands, weapons
// ge:keywords q3 botlib set-up load-map predict-route detours foresee area-info move-to-goal
// ge:keywords weapon-info
// ge:skill bots progs shooter
// ge:test tests/shooters_edge_q3_mod_host_test.cpp
#include "shooters_edge/q3/server/q3_mod_bots_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q3_mod_bots;

namespace detail::q3_mod_bots {

// SETUP, SETTINGS, THE MAP.

int32_t set_up(Q3ModBots& b) {
  const bool again = setting(b, "bot_reloadcharacters", 0) != 0;
  const ge::gen3::ScriptOpen open = bot_files(b);
  b.characters = ge::gen3::bot_characters(open);
  b.characters.read_again = again;
  b.weights = Q3BotWeightBook{};
  b.weights.open = open;
  b.weights.read_again = again;
  b.lib = std::make_unique<Q3BotLib>(ge::gen3::bot_lib(*b.aas, b.settings));
  b.lib->world = b.world;
  b.lib->links.clip = b.clip;
  b.lib->links.world = b.clip_world;
  b.weapons = Q3BotWeaponList{};
  if (!ge::gen3::bot_read_weapons(open, setting_text(b, "weaponconfig", "weapons.c"), b.weapons,
                                  b.items.notes,
                                  static_cast<int32_t>(setting(b, "max_weaponinfo", 32)),
                                  static_cast<int32_t>(setting(b, "max_projectileinfo", 32)))) {
    print_all_notes(b);
    return kNoWeaponList;
  }
  b.items = Q3BotItems{};
  b.items.game_type = static_cast<int32_t>(setting(b, "g_gametype", 0));
  b.items.dropped_weight = setting(b, "droppedweight", 1000);
  b.items.most_level = static_cast<int32_t>(setting(b, "max_levelitems", 256));
  if (!ge::gen3::bot_read_item_kinds(open, setting_text(b, "itemconfig", "items.c"), b.items.kinds,
                                     b.items.notes,
                                     static_cast<int32_t>(setting(b, "max_iteminfo", 256)))) {
    print_all_notes(b);
    return kNoItemList;
  }
  b.chat = Q3BotChatBook{};
  b.chat.open = open;
  b.chat.read_again = again;
  b.chat.most_console = static_cast<int32_t>(setting(b, "max_messages", 1024));
  Q3ChatFiles files;
  files.synonyms = setting_text(b, "synfile", "syn.c");
  files.randoms = setting_text(b, "rndfile", "rnd.c");
  files.matches = setting_text(b, "matchfile", "match.c");
  files.replies = setting_text(b, "rchatfile", "rchat.c");
  files.no_replies = setting(b, "nochat", 0) != 0;
  ge::gen3::bot_setup_chat(b.chat, files);
  print_all_notes(b);
  b.set_up = true;
  return kOk;
}

void shut_down(Q3ModBots& b) {
  Q3ModBots fresh;
  fresh.read = std::move(b.read);
  fresh.world = b.world;
  fresh.clip = b.clip;
  fresh.clip_world = b.clip_world;
  fresh.model_box = std::move(b.model_box);
  fresh.command = std::move(b.command);
  fresh.print = std::move(b.print);
  fresh.entities = std::move(b.entities);
  b = std::move(fresh);
}

// The brush models of the map: each one's box from the match's world, its kind from the class of
// the entity that names it.
std::vector<Q3BotModel> models_of(const Q3ModBots& b) {
  int32_t count = 1;
  for (const ge::brush::Entity& e : b.map_entities) {
    const std::string& model = e.get("model");
    if (model.size() > 1 && model[0] == '*')
      count = std::max(count, std::atoi(model.c_str() + 1) + 1);
  }
  std::vector<Q3BotModel> models(static_cast<size_t>(count));
  for (int32_t n = 0; n < count && b.model_box; ++n)
    b.model_box(n, models[static_cast<size_t>(n)].mins, models[static_cast<size_t>(n)].maxs);
  for (const ge::brush::Entity& e : b.map_entities) {
    const std::string& model = e.get("model");
    if (model.size() < 2 || model[0] != '*') continue;
    const int32_t n = std::atoi(model.c_str() + 1);
    if (n > 0 && n < count)
      models[static_cast<size_t>(n)].kind = ge::gen3::bot_model_kind(e.get("classname").c_str());
  }
  return models;
}

int32_t load_map(Q3ModBots& b, const std::string& name) {
  if (!b.set_up) return kNotSetUp;
  b.loaded = b.ready = false;
  std::vector<ge::brush::Entity> entities;
  std::string error;
  if (!ge::brush::parse_entities(b.entities, &entities, &error)) {
    say(b, "The bots could not read the map's entities: " + error);
    entities.clear();
  }
  b.map_entities = std::move(entities);
  std::vector<Q3BotHands> hands = b.lib ? std::move(b.lib->hands) : std::vector<Q3BotHands>{};
  auto aas = std::make_unique<Q3Aas>();
  std::vector<std::string> said;
  const Q3BotMapFiles files = ge::gen3::botmap_files(b.read, b.keep_folder);
  const bool valid = ge::gen3::botmap_for(name, files, b.settings, q3_bot_blast_gear(), *aas, said,
                                          error) != Q3BotMapFrom::none;
  for (const std::string& line : said) say(b, line);
  if (!valid) {
    say(b, "The bots cannot play this map: " + error + ".");
    aas = std::make_unique<Q3Aas>();
  }
  // The library over the new map; the hands it had carry on.
  b.lib.reset();
  b.aas = std::move(aas);
  b.lib = std::make_unique<Q3BotLib>(ge::gen3::bot_lib(*b.aas, b.settings, models_of(b)));
  b.lib->world = b.world;
  b.lib->links.clip = b.clip;
  b.lib->links.world = b.clip_world;
  if (hands.size() == b.lib->hands.size()) b.lib->hands = std::move(hands);
  if (!valid) return kNoMap;
  b.loaded = true;
  ge::gen3::bot_items_for_level(b.items, *b.lib, b.map_entities);
  print_all_notes(b);
  return kOk;
}

int32_t update_entity(Q3ModBots& b, gp::Qvm& vm, int32_t n, int32_t addr) {
  if (!b.set_up) return kNotSetUp;
  if (!b.loaded) return kNoMap;
  if (n < 0 || n > static_cast<int32_t>(setting(b, "maxentities", 1024))) return kBadEntity;
  if (addr == 0) {
    ge::gen3::bot_world_update(b.lib->entities, *b.aas, b.lib->links, n, nullptr, b.lib->time);
    return kOk;
  }
  const uint8_t* p = at(vm, addr, HandOverAt::kSize, "an entity's state");
  if (p == nullptr) return kOk;
  Q3BotEntityState s;
  s.kind = take<int32_t>(p + HandOverAt::kKind);
  s.flags = take<int32_t>(p + HandOverAt::kFlags);
  s.origin = take_vec(p + HandOverAt::kOrigin);
  s.angles = take_vec(p + HandOverAt::kAngles);
  s.old_origin = take_vec(p + HandOverAt::kOldOrigin);
  s.mins = take_vec(p + HandOverAt::kMins);
  s.maxs = take_vec(p + HandOverAt::kMaxs);
  s.ground = take<int32_t>(p + HandOverAt::kGround);
  s.solid = take<int32_t>(p + HandOverAt::kSolid);
  s.model = take<int32_t>(p + HandOverAt::kModel);
  s.model2 = take<int32_t>(p + HandOverAt::kModel2);
  s.frame = take<int32_t>(p + HandOverAt::kFrame);
  s.event = take<int32_t>(p + HandOverAt::kEvent);
  s.event_parm = take<int32_t>(p + HandOverAt::kEventParm);
  s.powerups = take<int32_t>(p + HandOverAt::kPowerups);
  s.weapon = take<int32_t>(p + HandOverAt::kWeapon);
  s.legs = take<int32_t>(p + HandOverAt::kLegs);
  s.torso = take<int32_t>(p + HandOverAt::kTorso);
  if (!ge::gen3::bot_world_update(b.lib->entities, *b.aas, b.lib->links, n, &s, b.lib->time))
    return kBadEntity;
  return kOk;
}

// THE MAP'S OWN ENTITIES by number (1 the first after the world's), and their keys; the last of
// a key written twice counts.
const ge::brush::Entity* map_entity(const Q3ModBots& b, int32_t n) {
  if (n <= 0 || n >= static_cast<int32_t>(b.map_entities.size())) return nullptr;
  return &b.map_entities[static_cast<size_t>(n)];
}
bool map_key(const Q3ModBots& b, int32_t n, const std::string& key, std::string& value) {
  value.clear();
  const ge::brush::Entity* e = map_entity(b, n);
  if (e == nullptr) return false;
  for (auto pair = e->pairs.rbegin(); pair != e->pairs.rend(); ++pair)
    if (pair->first == key) {
      value = pair->second;
      return true;
    }
  return false;
}

// THE BOT MAP'S ANSWERS.

bool area_ok(const Q3ModBots& b, int32_t area) {
  return b.ready && area > 0 && area < static_cast<int32_t>(b.aas->areas.size());
}

int32_t travel_time(Q3ModBots& b, int32_t area, const sh::Vec3f* origin, int32_t goal,
                    int32_t allowed) {
  if (!b.ready || !area_ok(b, area) || !area_ok(b, goal)) return 0;
  int32_t time = 0, way = 0;
  return ge::gen3::aas_route(b.lib->routes, area, origin, goal, allowed, time, way) ? time : 0;
}

// The bits a way's kind needs, its team bars with it.
int32_t way_bits(const Q3AasWay& way) {
  int32_t bits = ge::gen3::tfl_of(ge::gen3::travel_of(way));
  if (way.kind & kQ3TravelNotRed) bits |= q3tfl::kNotRed;
  if (way.kind & kQ3TravelNotBlue) bits |= q3tfl::kNotBlue;
  return bits;
}
int32_t area_bits(const Q3ModBots& b, int32_t area) {
  return area >= 0 && area < static_cast<int32_t>(b.lib->routes.area_tfl.size())
             ? b.lib->routes.area_tfl[static_cast<size_t>(area)]
             : 0;
}
int32_t contents_of(const Q3ModBots& b, int32_t area) {
  return area > 0 && area < static_cast<int32_t>(b.aas->settings.size())
             ? b.aas->settings[static_cast<size_t>(area)].contents
             : 0;
}

// The areas a way crosses between its own two, for the kinds of way that cross any: a barrier
// or water jump straight up, a walk off a ledge straight down, a grapple's line.
std::vector<int32_t> way_crossed(const Q3Aas& aas, const Q3AasWay& way) {
  sh::Vec3f from = way.start, to = way.end;
  switch (ge::gen3::travel_of(way)) {
    case Q3Travel::barrier_jump:
    case Q3Travel::water_jump:
      to = {way.start.x, way.start.y, way.end.z};
      break;
    case Q3Travel::walk_off_ledge:
      from = {way.end.x, way.end.y, way.start.z};
      break;
    case Q3Travel::grapple:
      break;
    default:
      return {};
  }
  std::vector<int32_t> out;
  for (const Q3AasCrossing& c : ge::gen3::aas_trace_areas(aas, from, to, 32)) out.push_back(c.area);
  return out;
}

int32_t predict_route(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  uint8_t* out = at(vm, a[1], RouteAt::kSize, "a route");
  if (out == nullptr) return 0;
  const int32_t start_area = a[2], goal = a[4], allowed = a[5], most_areas = a[6], most_time = a[7],
                stop = a[8], stop_contents = a[9], stop_kinds = a[10], stop_area = a[11];
  const sh::Vec3f origin = vec_arg(vm, a[3]);
  int32_t stopped = kRouteNone, end_area = goal, end_contents = 0, end_travel = 0, time = 0;
  sh::Vec3f end = origin;
  bool reached = false;
  const auto write = [&](bool r) {
    put_vec(out + RouteAt::kEnd, end);
    put(out + RouteAt::kEndArea, end_area);
    put(out + RouteAt::kStoppedBy, stopped);
    put(out + RouteAt::kEndContents, end_contents);
    put(out + RouteAt::kEndTravel, end_travel);
    put(out + RouteAt::kTime, time);
    return r ? 1 : 0;
  };
  if (!b.ready) return write(false);
  int32_t area = start_area;
  sh::Vec3f here = origin;
  const auto areas = static_cast<int32_t>(b.aas->areas.size());
  // Each leg's time from the start counts the run across the first area to the leg's start (the
  // library's own way of adding it up).
  const auto leg = [&](const Q3AasWay& way) {
    return static_cast<int32_t>(ge::gen3::aas_area_time(*b.aas, start_area, origin, way.start)) +
           way.time;
  };
  int32_t i = 0;
  for (; area != goal && (most_areas == 0 || i < most_areas) && i < areas; ++i) {
    int32_t leg_time = 0, way_index = 0;
    if (!ge::gen3::aas_route(b.lib->routes, area, &here, goal, allowed, leg_time, way_index) ||
        way_index <= 0) {
      stopped = kRouteNoWay;
      return write(false);
    }
    const Q3AasWay& way = b.aas->ways[static_cast<size_t>(way_index)];
    if (stop & kRouteUseKind) {
      if (way_bits(way) & stop_kinds) {
        stopped = kRouteUseKind;
        end_area = area;
        end_contents = contents_of(b, area);
        end_travel = way_bits(way);
        end = way.start;
        return write(true);
      }
      if (area_bits(b, way.area) & stop_kinds) {
        stopped = kRouteUseKind;
        end_area = way.area;
        end_contents = contents_of(b, way.area);
        end_travel = area_bits(b, way.area);
        end = way.end;
        time += leg(way);
        return write(true);
      }
    }
    std::vector<int32_t> crossed = way_crossed(*b.aas, way);
    crossed.push_back(way.area);
    for (const int32_t test : crossed) {
      if ((stop & kRouteEnterContents) && (contents_of(b, test) & stop_contents)) {
        stopped = kRouteEnterContents;
        end_area = test;
        end_contents = contents_of(b, test);
        end = way.end;
        time += leg(way);
        return write(true);
      }
      if ((stop & kRouteEnterArea) && test == stop_area) {
        stopped = kRouteEnterArea;
        end_area = test;
        end_contents = contents_of(b, test);
        end = way.start;
        return write(true);
      }
    }
    time += leg(way);
    end_area = way.area;
    end_contents = contents_of(b, way.area);
    end_travel = way_bits(way);
    end = way.end;
    area = way.area;
    here = way.end;
    if (most_time != 0 && time > most_time) break;
  }
  reached = area == goal;
  return write(reached);
}

// Goals for another way round to `goal`: areas (of the kinds asked) on the way neither much
// longer from the start nor too near the goal, joined where they touch, each group's most
// central area.
int32_t detours(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  const sh::Vec3f start = vec_arg(vm, a[1]);
  const int32_t start_area = a[2], goal_area = a[4], allowed = a[5], most = a[7], kinds = a[8];
  if (!b.ready || start_area == 0 || goal_area == 0 || most <= 0) return 0;
  const Q3Aas& aas = *b.aas;
  const int32_t goal_time = travel_time(b, start_area, &start, goal_area, allowed);
  const auto count = static_cast<int32_t>(aas.areas.size());
  struct Mid {
    bool valid = false;
    int32_t start_time = 0, goal_time = 0;
  };
  std::vector<Mid> mid(static_cast<size_t>(count));
  for (int32_t i = 1; i < count; ++i) {
    const int32_t contents = aas.settings[static_cast<size_t>(i)].contents;
    if (!(kinds & kDetourAll) &&
        !((kinds & kDetourClusterPortals) && (contents & kQ3AasClusterPortal)) &&
        !((kinds & kDetourViewPortals) && (contents & kQ3AasViewPortal)))
      continue;
    if (aas.settings[static_cast<size_t>(i)].way_count == 0) continue;
    const int32_t to_area = travel_time(b, start_area, &start, i, allowed);
    if (to_area == 0 || static_cast<float>(to_area) > 1.1f * static_cast<float>(goal_time))
      continue;
    const int32_t to_goal = travel_time(b, i, nullptr, goal_area, allowed);
    if (to_goal == 0 || static_cast<float>(to_goal) > 0.8f * static_cast<float>(goal_time))
      continue;
    mid[static_cast<size_t>(i)] = {true, to_area, to_goal};
  }
  int32_t found = 0;
  for (int32_t i = 1; i < count && found < most; ++i) {
    if (!mid[static_cast<size_t>(i)].valid) continue;
    // The group: the mid areas that touch it through their faces, and those that touch them.
    std::vector<int32_t> group, open{i};
    mid[static_cast<size_t>(i)].valid = false;
    while (!open.empty()) {
      const int32_t area = open.back();
      open.pop_back();
      group.push_back(area);
      const Q3AasArea& ar = aas.areas[static_cast<size_t>(area)];
      for (int32_t f = 0; f < ar.face_count; ++f) {
        const int32_t listed = ar.first_face + f;
        const int32_t face_at = std::abs(aas.face_index[static_cast<size_t>(listed)]);
        const Q3AasFace& face = aas.faces[static_cast<size_t>(face_at)];
        const int32_t other = face.front == area ? face.back : face.front;
        if (other <= 0 || !mid[static_cast<size_t>(other)].valid) continue;
        mid[static_cast<size_t>(other)].valid = false;
        open.push_back(other);
      }
    }
    sh::Vec3f centre{};
    for (const int32_t g : group) centre = centre + aas.areas[static_cast<size_t>(g)].center;
    centre = centre * (1.0f / static_cast<float>(group.size()));
    int32_t best = 0;
    float best_dist = 999999;
    for (const int32_t g : group) {
      const float d = sh::length(centre - aas.areas[static_cast<size_t>(g)].center);
      if (d < best_dist) {
        best_dist = d;
        best = g;
      }
    }
    uint8_t* out = at(vm, a[6] + found * DetourAt::kSize, DetourAt::kSize, "a detour");
    if (out == nullptr) break;
    const Mid& m = mid[static_cast<size_t>(best)];
    put_vec(out + DetourAt::kOrigin, aas.areas[static_cast<size_t>(best)].center);
    put(out + DetourAt::kArea, best);
    put(out + DetourAt::kStartTime, static_cast<uint16_t>(m.start_time));
    put(out + DetourAt::kGoalTime, static_cast<uint16_t>(m.goal_time));
    put(out + DetourAt::kExtraTime, static_cast<uint16_t>(m.start_time + m.goal_time - goal_time));
    ++found;
  }
  return found;
}

int32_t foresee(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  uint8_t* out = at(vm, a[1], ForesightAt::kSize, "a foresight");
  if (out == nullptr || !b.ready) return 0;
  Q3AasMoveAsk ask;
  ask.entity = a[2];
  ask.origin = vec_arg(vm, a[3]);
  ask.presence = a[4];
  ask.on_ground = a[5] != 0;
  ask.velocity = vec_arg(vm, a[6]);
  ask.wish = vec_arg(vm, a[7]);
  ask.wish_frames = a[8];
  ask.frames = a[9];
  ask.frame_time = as_float(a[10]);
  ask.stop = a[11];
  ask.stop_area = a[12];
  Q3AasMove move;
  const bool ok = ge::gen3::aas_predict(*b.aas, &b.lib->links, b.world, b.lib->physics, ask, move);
  put_vec(out + ForesightAt::kEnd, move.end);
  put(out + ForesightAt::kEndArea, move.end_area);
  put_vec(out + ForesightAt::kVelocity, move.velocity);
  put<int32_t>(out + ForesightAt::kLineStartSolid, move.hit.start_solid ? 1 : 0);
  put(out + ForesightAt::kLineFraction, move.hit.fraction);
  put_vec(out + ForesightAt::kLineEnd, move.hit.end);
  put(out + ForesightAt::kLineEntity, move.hit.entity);
  put(out + ForesightAt::kLineLastArea, move.hit.last_area);
  put(out + ForesightAt::kLineArea, move.hit.area);
  put(out + ForesightAt::kLinePlane, move.hit.plane);
  put(out + ForesightAt::kPresence, move.presence);
  put(out + ForesightAt::kStoppedBy, move.stopped_by);
  put(out + ForesightAt::kEndContents, move.end_contents);
  put(out + ForesightAt::kTime, move.time);
  put(out + ForesightAt::kFrames, move.frames);
  return ok ? 1 : 0;
}

void entity_info(Q3ModBots& b, gp::Qvm& vm, int32_t n, int32_t addr) {
  uint8_t* p = at(vm, addr, EntityInfoAt::kSize, "an entity's record");
  if (p == nullptr) return;
  std::memset(p, 0, EntityInfoAt::kSize);
  if (!b.ready || n < 0 || n >= static_cast<int32_t>(b.lib->entities.entities.size())) return;
  const Q3BotEntity& e = b.lib->entities.entities[static_cast<size_t>(n)];
  const Q3BotEntityState& s = e.state;
  put<int32_t>(p + EntityInfoAt::kValid, e.seen ? 1 : 0);
  put(p + EntityInfoAt::kKind, s.kind);
  put(p + EntityInfoAt::kFlags, s.flags);
  put(p + EntityInfoAt::kAt, e.at);
  put(p + EntityInfoAt::kSince, e.since);
  put(p + EntityInfoAt::kNumber, e.number);
  put_vec(p + EntityInfoAt::kOrigin, s.origin);
  put_vec(p + EntityInfoAt::kAngles, s.angles);
  put_vec(p + EntityInfoAt::kOldOrigin, s.old_origin);
  put_vec(p + EntityInfoAt::kBefore, e.before);
  put_vec(p + EntityInfoAt::kMins, s.mins);
  put_vec(p + EntityInfoAt::kMaxs, s.maxs);
  put(p + EntityInfoAt::kGround, s.ground);
  put(p + EntityInfoAt::kSolid, s.solid);
  put(p + EntityInfoAt::kModel, s.model);
  put(p + EntityInfoAt::kModel2, s.model2);
  put(p + EntityInfoAt::kFrame, s.frame);
  put(p + EntityInfoAt::kEvent, s.event);
  put(p + EntityInfoAt::kEventParm, s.event_parm);
  put(p + EntityInfoAt::kPowerups, s.powerups);
  put(p + EntityInfoAt::kWeapon, s.weapon);
  put(p + EntityInfoAt::kLegs, s.legs);
  put(p + EntityInfoAt::kTorso, s.torso);
}

int32_t area_info(Q3ModBots& b, gp::Qvm& vm, int32_t area, int32_t addr) {
  uint8_t* p = at(vm, addr, AreaInfoAt::kSize, "an area's record");
  if (p == nullptr || !area_ok(b, area)) return 0;
  const Q3AasAreaSettings& s = b.aas->settings[static_cast<size_t>(area)];
  const Q3AasArea& ar = b.aas->areas[static_cast<size_t>(area)];
  put(p + AreaInfoAt::kContents, s.contents);
  int32_t flags = s.flags;
  if (static_cast<size_t>(area) < b.lib->routes.disabled.size() &&
      b.lib->routes.disabled[static_cast<size_t>(area)])
    flags |= kQ3AasDisabled;
  put(p + AreaInfoAt::kFlags, flags);
  put(p + AreaInfoAt::kPresence, s.presence);
  put(p + AreaInfoAt::kCluster, s.cluster);
  put_vec(p + AreaInfoAt::kMins, ar.mins);
  put_vec(p + AreaInfoAt::kMaxs, ar.maxs);
  put_vec(p + AreaInfoAt::kCenter, ar.center);
  return AreaInfoAt::kSize;
}

int32_t open_area(Q3ModBots& b, int32_t area, int32_t open) {
  if (!b.ready || area <= 0 || area >= static_cast<int32_t>(b.lib->routes.disabled.size()))
    return 0;
  if (open < 0) return b.lib->routes.disabled[static_cast<size_t>(area)] ? 0 : 1;
  return ge::gen3::aas_open_area(b.lib->routes, area, open != 0) ? 1 : 0;
}

int32_t box_areas(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  if (!b.ready || a[4] <= 0) return 0;
  const std::vector<int32_t> areas = ge::gen3::aas_box_areas(
      *b.aas, vec_arg(vm, a[1]), vec_arg(vm, a[2]), static_cast<size_t>(a[4]));
  if (uint8_t* p = at(vm, a[3], static_cast<int32_t>(areas.size()) * 4, "an area list"))
    std::memcpy(p, areas.data(), areas.size() * 4);
  return static_cast<int32_t>(areas.size());
}

int32_t line_areas(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  if (!b.ready || a[5] <= 0) return 0;
  const std::vector<Q3AasCrossing> crossed = ge::gen3::aas_trace_areas(
      *b.aas, vec_arg(vm, a[1]), vec_arg(vm, a[2]), static_cast<size_t>(a[5]));
  const auto n = static_cast<int32_t>(crossed.size());
  uint8_t* areas = at(vm, a[3], n * 4, "an area list");
  uint8_t* points = at(vm, a[4], n * 12, "a point list");
  for (int32_t i = 0; i < n; ++i) {
    const ptrdiff_t k = i;
    if (areas != nullptr) put(areas + k * kWord, crossed[static_cast<size_t>(i)].area);
    if (points != nullptr) put_vec(points + k * kVec, crossed[static_cast<size_t>(i)].at);
  }
  return n;
}

// THE HANDS.

void hands_in(Q3ModBots& b, gp::Qvm& vm, int32_t client, float think_time, int32_t addr) {
  Q3BotHands* h = hands_of(b, client);
  uint8_t* p = at(vm, addr, InputAt::kSize, "a bot's input");
  if (h == nullptr || p == nullptr) return;
  h->think_time = think_time;
  put(p + InputAt::kThinkTime, h->think_time);
  put_vec(p + InputAt::kDir, h->dir);
  put(p + InputAt::kSpeed, h->speed);
  put_vec(p + InputAt::kView, h->view);
  put(p + InputAt::kActions, h->actions);
  put(p + InputAt::kWeapon, h->weapon);
}

void act(Q3ModBots& b, int32_t client, int32_t bit) {
  if (Q3BotHands* h = hands_of(b, client)) ge::gen3::bot_act(*h, bit);
}

void bot_command(Q3ModBots& b, int32_t client, const std::string& line) {
  if (b.command && hands_of(b, client) != nullptr) b.command(client, line);
}

// THE MOVING.

Q3BotMoveInit move_init(const uint8_t* p) {
  Q3BotMoveInit init;
  init.origin = take_vec(p + InitMoveAt::kOrigin);
  init.velocity = take_vec(p + InitMoveAt::kVelocity);
  init.view_offset = take_vec(p + InitMoveAt::kViewOffset);
  init.entity = take<int32_t>(p + InitMoveAt::kEntity);
  init.client = take<int32_t>(p + InitMoveAt::kClient);
  init.think_time = take<float>(p + InitMoveAt::kThinkTime);
  init.presence = take<int32_t>(p + InitMoveAt::kPresence);
  init.view = take_vec(p + InitMoveAt::kView);
  init.flags = take<int32_t>(p + InitMoveAt::kFlags);
  return init;
}

void move_to_goal(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  uint8_t* out = at(vm, a[1], MoveResultAt::kSize, "a move's result");
  if (out == nullptr) return;
  std::memset(out, 0, MoveResultAt::kSize);
  Q3BotMoveState* ms = slot(b.moves, a[2]);
  const std::optional<Q3BotGoal> goal = goal_arg(vm, a[3]);
  Q3BotMoveResult r;
  if (ms == nullptr || !b.ready) {
    r.failure = true;
  } else {
    r = ge::gen3::bot_move_to_goal(*b.lib, *ms, goal ? &*goal : nullptr, a[4]);
  }
  put<int32_t>(out + MoveResultAt::kFailure, r.failure ? 1 : 0);
  put(out + MoveResultAt::kWhy, r.why);
  put<int32_t>(out + MoveResultAt::kBlocked, r.blocked ? 1 : 0);
  put(out + MoveResultAt::kBlocker, r.blocker);
  put(out + MoveResultAt::kTravel, r.travel);
  put(out + MoveResultAt::kFlags, r.flags);
  put(out + MoveResultAt::kWeapon, r.weapon);
  put_vec(out + MoveResultAt::kDir, r.dir);
  put_vec(out + MoveResultAt::kView, r.view);
}

// THE WEAPON LIST.

void put_projectile(uint8_t* p, const Q3BotProjectile& f) {
  put_field(p + ProjectileAt::kName, kNameField, f.name);
  put_field(p + ProjectileAt::kModel, kNameField, f.model);
  put(p + ProjectileAt::kFlags, f.flags);
  put(p + ProjectileAt::kGravity, f.gravity);
  put(p + ProjectileAt::kDamage, f.damage);
  put(p + ProjectileAt::kRadius, f.radius);
  put(p + ProjectileAt::kSightDamage, f.sight_damage);
  put(p + ProjectileAt::kDamageKind, f.damage_kind);
  put(p + ProjectileAt::kHealthGain, f.health_gain);
  put(p + ProjectileAt::kPush, f.push);
  put(p + ProjectileAt::kFuse, f.fuse);
  put(p + ProjectileAt::kBounce, f.bounce);
  put(p + ProjectileAt::kBounceLoss, f.bounce_loss);
  put(p + ProjectileAt::kBounceStop, f.bounce_stop);
}

void weapon_info(Q3ModBots& b, gp::Qvm& vm, int32_t n, int32_t addr) {
  if (n < 0 || n >= static_cast<int32_t>(setting(b, "max_weaponinfo", 32))) return;
  uint8_t* p = at(vm, addr, WeaponAt::kSize, "a weapon's record");
  if (p == nullptr) return;
  std::memset(p, 0, WeaponAt::kSize);
  const Q3BotWeapon* w = ge::gen3::bot_weapon(b.weapons, n);
  if (w == nullptr) return;
  put<int32_t>(p + WeaponAt::kValid, w->valid ? 1 : 0);
  put(p + WeaponAt::kNumber, w->number);
  put_field(p + WeaponAt::kName, kNameField, w->name);
  put_field(p + WeaponAt::kModel, kNameField, w->model);
  put(p + WeaponAt::kLevel, w->level);
  put(p + WeaponAt::kSlot, w->slot);
  put(p + WeaponAt::kFlags, w->flags);
  put_field(p + WeaponAt::kProjectile, kNameField, w->projectile);
  put(p + WeaponAt::kShots, w->shots);
  put(p + WeaponAt::kSpreadAcross, w->spread_across);
  put(p + WeaponAt::kSpreadUp, w->spread_up);
  put(p + WeaponAt::kSpeed, w->speed);
  put(p + WeaponAt::kAcceleration, w->acceleration);
  put_vec(p + WeaponAt::kRecoil, w->recoil);
  put_vec(p + WeaponAt::kOffset, w->offset);
  put_vec(p + WeaponAt::kAngleOffset, w->angle_offset);
  put(p + WeaponAt::kExtraUp, w->extra_up);
  put(p + WeaponAt::kAmmoPerShot, w->ammo_per_shot);
  put(p + WeaponAt::kAmmoSlot, w->ammo_slot);
  put(p + WeaponAt::kRaise, w->raise);
  put(p + WeaponAt::kReload, w->reload);
  put(p + WeaponAt::kSpinUp, w->spin_up);
  put(p + WeaponAt::kSpinDown, w->spin_down);
  put_projectile(p + WeaponAt::kFired, w->fired);
}

}  // namespace detail::q3_mod_bots

}  // namespace shooters_edge::server
