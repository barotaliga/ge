// A classic map file as a way level (way_map.hpp).
//
// ge:summary The entities of a classic map read into a way level's solids, zones and carries
// ge:keywords way way-map entities solids doors lifts teleporters hurt spots
// ge:skill classic shooterbots bots
// ge:test tests/classic_way_map_test.cpp
#include "shooters_edge/classic/way_map.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "bsp/map.hpp"
#include "bsp/trace.hpp"
#include "shooterbots/nav.hpp"
#include "shooters_edge/classic/teleporters.hpp"

namespace ge::classic {

namespace {

namespace br = ge::bsp;
namespace sb = ge::shooterbots;
namespace sh = ge::shooter;
using sh::Vec3f;

constexpr float kItemReach = 15;  // how far off Quake's items are touched, sideways
constexpr float kDoorWait = 0.6f, kShotDoorWait = 2;  // s, before it is open
constexpr float kLiftSpeed = 150, kLiftWait = 1;
constexpr int32_t kLadderSurface46 = 8;  // a 46 map marks a ladder on its brush's side
constexpr float kDeadlyHurt = 40;        // a hurt this large is not for crossing

bool starts(const std::string& s, const char* with) { return s.rfind(with, 0) == 0; }

float number(const br::Entity& e, const char* key, float unset) {
  const std::string& v = e.get(key);
  return v.empty() ? unset : static_cast<float>(std::atof(v.c_str()));
}

// The entity's own brush model, 0 when it has none.
size_t model_of(const br::Entity& e, const br::Map& map) {
  const std::string& m = e.get("model");
  if (m.size() < 2 || m[0] != '*') return 0;
  const int i = std::atoi(m.c_str() + 1);
  return i > 0 && static_cast<size_t>(i) < map.models.size() ? static_cast<size_t>(i) : 0;
}

struct Reader {
  const br::Map& map;
  WayMap& out;
  bool brushes;  // versions 38 and 46
  bool third;    // 46
  WayMapMode mode;
  // Version 47: a door's name shuts it to a hand only when something of the map calls that name.
  bool locks_by_target = false;

  [[nodiscard]] bool there(const br::Entity& e) const {
    if (third) return number(e, mode.match ? "notfree" : "notsingle", 0) == 0;
    const int flags = static_cast<int>(number(e, "spawnflags", 0));
    if (mode.match) return (flags & 2048) == 0;
    return (flags & (mode.skill <= 0 ? 256 : mode.skill == 1 ? 512 : 1024)) == 0;
  }

  // Where an entity's model stands: about its origin, when the map gives it one of its own.
  [[nodiscard]] static Vec3f origin_of(const br::Entity& e) {
    Vec3f at;
    if (std::sscanf(e.get("origin").c_str(), "%f %f %f", &at.x, &at.y, &at.z) != 3) return {};
    return at;
  }
  [[nodiscard]] sh::Solid solid(const br::Entity& e) const { return solid(model_of(e, map), e); }
  [[nodiscard]] sh::Solid solid(size_t model, const br::Entity& e) const {
    const br::Model& m = map.models[model];
    // A file's bounds may be a unit short of the brush on each side.
    const Vec3f lo{m.mins[0] - 1, m.mins[1] - 1, m.mins[2] - 1};
    const Vec3f hi{m.maxs[0] + 1, m.maxs[1] + 1, m.maxs[2] + 1};
    const Vec3f at = model == 0 ? Vec3f{} : origin_of(e);
    if (brushes) return sh::brushes_solid(*out.tracer, static_cast<uint32_t>(model), at, lo, hi);
    sh::Solid s;
    s.origin = at;
    s.point_hull = out.hulls.models[model].hulls[0];
    s.clip_hull = out.hulls.models[model].hulls[1];
    s.mins = lo;
    s.maxs = hi;
    return s;
  }
  void stands(const br::Entity& e) {
    if (out.unbarred.count >= sh::kMaxSolids) {
      out.left_out++;
      return;
    }
    out.unbarred.solids[out.unbarred.count++] = solid(e);
  }
  void zone(const br::Entity& e, int32_t thing, sb::WayZoneKind kind, float seconds) {
    const sh::Solid s = solid(e);
    out.zones.push_back({s.origin + s.mins, s.origin + s.maxs, seconds, thing, kind});
  }

  // What opens the doors: those that go as one (Quake's that touch each other, Quake II's of a
  // team) are opened by what opens any of them.
  struct Opened {
    size_t group = 0;
    bool named = false, shot = false, key = false;
  };
  std::vector<Opened> opened;

  [[nodiscard]] static bool same(const std::string& a, const std::string& b) {
    return std::ranges::equal(a, b, [](char x, char y) {
      const auto low = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
      return low(x) == low(y);
    });
  }
  // Whether something works this door by its name (in any case): what lets characters through it
  // does not count, and a door with a `key` of its own, 0 for none, never asks.
  [[nodiscard]] bool called(const br::Entity& door) const {
    const std::string& name = door.get("targetname");
    if (name.empty() || !door.get("key").empty()) return false;
    return std::ranges::any_of(map.entities, [&](const br::Entity& e) {
      const std::string& by = e.get("classname");
      return &e != &door && same(e.get("target"), name) && by != "trigger_aidoor" &&
             by != "func_invisible_user";
    });
  }

  void join_doors() {
    const size_t n = map.entities.size();
    opened.resize(n);
    std::vector<size_t> doors;
    for (size_t i = 0; i < n; i++) {
      const br::Entity& e = map.entities[i];
      opened[i].group = i;
      if (!starts(e.get("classname"), "func_door") || model_of(e, map) == 0 || !there(e)) continue;
      const bool secret = starts(e.get("classname"), "func_door_secret");
      const int flags = static_cast<int>(number(e, "spawnflags", 0));
      opened[i].named = locks_by_target ? called(e) : !e.get("targetname").empty();
      opened[i].shot = number(e, "health", 0) > 0;
      opened[i].key = locks_by_target ? number(e, "key", 0) != 0
                                      : !brushes && !secret && (flags & (8 | 16)) != 0;
      if (!secret) doors.push_back(i);
    }
    const auto one = [&](const br::Entity& a, const br::Entity& b) {
      if (brushes) return !a.get("team").empty() && a.get("team") == b.get("team");
      const int flags = static_cast<int>(number(a, "spawnflags", 0)) |
                        static_cast<int>(number(b, "spawnflags", 0));
      if ((flags & 4) != 0) return false;
      const sh::Solid x = solid(a), y = solid(b);
      for (int k = 0; k < 3; k++)
        if (x.origin[k] + x.mins[k] > y.origin[k] + y.maxs[k] ||
            y.origin[k] + y.mins[k] > x.origin[k] + x.maxs[k])
          return false;
      return true;
    };
    for (size_t a = 0; a < doors.size(); a++)
      for (size_t b = a + 1; b < doors.size(); b++) {
        const size_t from = opened[doors[b]].group, to = opened[doors[a]].group;
        if (from == to || !one(map.entities[doors[a]], map.entities[doors[b]])) continue;
        for (const size_t d : doors)
          if (opened[d].group == from) opened[d].group = to;
      }
    // A version 47 team keeps its first door's lock, any other's its strictest.
    for (const size_t a : doors)
      for (const size_t b : doors) {
        if (opened[a].group != opened[b].group) continue;
        if (locks_by_target) {
          opened[a].named = opened[b].named;
          opened[a].key = opened[b].key;
          break;
        }
        opened[a].named = opened[a].named || opened[b].named;
        opened[a].shot = opened[a].shot || opened[b].shot;
        opened[a].key = opened[a].key || opened[b].key;
      }
  }

  void door(const br::Entity& e, int32_t thing) {
    const int flags = static_cast<int>(number(e, "spawnflags", 0));
    const bool secret = starts(e.get("classname"), "func_door_secret");
    if (!secret && (flags & 1) != 0) return;  // starts open
    const auto& [group, named, shot, key] = opened[static_cast<size_t>(thing)];
    if (key || (named && !shot) || (secret && !shot && brushes))
      bar(e, thing);
    else
      zone(e, thing, sb::WayZoneKind::open, shot || secret ? kShotDoorWait : kDoorWait);
  }
  void bar(const br::Entity& e, int32_t thing) {
    WayMap::Door d;
    d.solid = solid(e);
    d.thing = {thing, d.solid.origin + d.solid.mins, d.solid.origin + d.solid.maxs, 0};
    out.doors.push_back(d);
    zone(e, thing, sb::WayZoneKind::bar, 0);
  }
  // A wall that blows up: by a shot, or only when something else sets it off.
  void breaks(const br::Entity& e, int32_t thing) {
    if (e.get("targetname").empty())
      zone(e, thing, sb::WayZoneKind::open, kShotDoorWait);
    else
      bar(e, thing);
  }

  // Its model stands at the top of its travel in the file and starts at the foot.
  void lift(const br::Entity& e, size_t model, int32_t thing, const sb::WayWalker& body) {
    br::Model m = map.models[model];
    const Vec3f at = origin_of(e);
    for (int k = 0; k < 3; k++) m.mins[k] += at[k], m.maxs[k] += at[k];
    float rise = number(e, "height", 0);
    if (rise <= 0) rise = m.maxs[2] - m.mins[2] + 2 - 8;
    if (rise < body.step) return;
    const Vec3f middle{(m.mins[0] + m.maxs[0]) * 0.5f, (m.mins[1] + m.maxs[1]) * 0.5f, 0};
    const float foot = m.maxs[2] - rise;
    sb::WayCarry c;
    // His middle on it, not a toe: he is over it by his own half width at least.
    const auto inset = [&](int k) { return std::min(8.f, (m.maxs[k] - m.mins[k]) * 0.4f); };
    c.lo = {m.mins[0] + inset(0) + body.half(), m.mins[1] + inset(1) + body.half(), foot - 8};
    c.hi = {m.maxs[0] - inset(0) - body.half(), m.maxs[1] - inset(1) - body.half(), foot + 24};
    for (int k = 0; k < 2; k++)
      if (c.lo[k] > c.hi[k]) c.lo[k] = c.hi[k] = middle[k];
    c.seconds = kLiftWait + rise / number(e, "speed", brushes ? 200 : kLiftSpeed);
    c.thing = thing;
    // Up there he walks off it: to the floor beside each side of its top, where there is one.
    const Vec3f top{middle.x, middle.y, m.maxs[2] - body.mins.z + 2};
    for (int side = 0; side < 4; side++) {
      const int k = side / 2;
      const float past = body.half() + 6;
      Vec3f off = top;
      off[k] = side % 2 == 0 ? m.maxs[k] + past : m.mins[k] - past;
      if (sh::player_trace(out.unbarred, top, off, body.mins, body.maxs).fraction < 1) continue;
      const sh::HullTrace floor = sh::player_trace(
          out.unbarred, off, off - Vec3f{0, 0, body.step + 2}, body.mins, body.maxs);
      if (floor.startsolid || floor.fraction >= 1) continue;
      c.to = floor.endpos;
      c.seconds += std::fabs(off[k] - top[k]) / body.run;
      out.carries.push_back(c);
    }
  }

  void spot(const br::Entity& e, const std::string& name) {
    Vec3f at;
    if (std::sscanf(e.get("origin").c_str(), "%f %f %f", &at.x, &at.y, &at.z) != 3) return;
    WayMap::Spot s;
    s.name = name;
    s.flags = static_cast<int>(number(e, "spawnflags", 0));
    s.start = starts(name, "info_player") ||
              (starts(name, "team_CTF_") && name.find("flag") == std::string::npos);
    // Quake's boxes of health and ammunition stand on their corner, all else on its middle.
    const bool corner = !brushes && !s.start &&
                        (name == "item_health" || name == "item_shells" || name == "item_spikes" ||
                         name == "item_rockets" || name == "item_cells");
    s.lo = corner ? at : at - Vec3f{16, 16, brushes || s.start ? 16.f : 0.f};
    s.hi = s.lo + Vec3f{32, 32, brushes ? 32.f : 56.f};
    if (!brushes && !s.start) {  // Quake's items are touched from a little way off
      s.lo = s.lo - Vec3f{kItemReach, kItemReach, 0};
      s.hi = s.hi + Vec3f{kItemReach, kItemReach, 0};
    }
    // It lies on the floor under it.
    const Vec3f middle{(s.lo.x + s.hi.x) * 0.5f, (s.lo.y + s.hi.y) * 0.5f, s.lo.z + 8};
    const sh::HullTrace t = sh::point_trace(out.unbarred, middle, middle - Vec3f{0, 0, 256});
    if (!t.startsolid && t.fraction < 1) {
      const float down = s.lo.z - t.endpos.z;
      if (down > 0) s.lo.z -= down, s.hi.z -= down;
    }
    out.spots.push_back(s);
  }

  // A 46 map's teleporters: a trigger to the entity its target names, put a unit over it.
  void teleporters_46() {
    for (const br::Entity& e : map.entities) {
      if (e.get("classname") != "trigger_teleport" || model_of(e, map) == 0 || !there(e)) continue;
      const std::string& target = e.get("target");
      for (const br::Entity& d : map.entities) {
        if (target.empty() || d.get("targetname") != target) continue;
        const sh::Solid s = solid(e);
        out.carries.push_back(
            {s.origin + s.mins, s.origin + s.maxs, origin_of(d) + Vec3f{0, 0, 1}, 0.1f, -1});
        break;
      }
    }
  }

  void read(const sb::WayWalker& body) {
    join_doors();
    for (size_t i = 0; i < map.entities.size(); i++) {
      const br::Entity& e = map.entities[i];
      if (!there(e)) continue;
      const std::string& name = e.get("classname");
      const auto thing = static_cast<int32_t>(i);
      const size_t model = model_of(e, map);
      if (starts(name, "info_player_") || starts(name, "item_") || starts(name, "weapon_") ||
          starts(name, "ammo_") || starts(name, "key_") || (third && starts(name, "team_CTF_"))) {
        if (name != "info_player_intermission") spot(e, name);
        continue;
      }
      if (model == 0) continue;
      if (starts(name, "func_door"))
        door(e, thing);
      else if (name == "func_explosive")
        breaks(e, thing);
      else if (name == "func_wall" || name == "func_button" || (third && name == "func_static"))
        stands(e);
      else if (name == "trigger_hurt" && e.get("targetname").empty())
        zone(e, thing, sb::WayZoneKind::risk,
             number(e, "dmg", 5) >= kDeadlyHurt ? sb::kWayNever : 4);
    }
    // The lifts last: what stands beside them is all there.
    for (size_t i = 0; i < map.entities.size(); i++) {
      const br::Entity& e = map.entities[i];
      const size_t model = model_of(e, map);
      if (model != 0 && e.get("classname") == "func_plat" && there(e))
        lift(e, model, static_cast<int32_t>(i), body);
    }
    if (third) {
      teleporters_46();
      return;
    }
    for (const sh::Teleporter& t : level_teleporters(map)) {
      if (t.push) continue;
      sb::WayCarry c;
      c.lo = t.lo;
      c.hi = t.hi;
      c.to = t.dest;
      c.seconds = 0.1f + static_cast<float>(t.hold_ms) * 0.001f;
      c.thing = -1;
      out.carries.push_back(c);
    }
  }
};

// The world with the doors that are shut now.
void shut_doors(WayMap& m) {
  m.world = m.unbarred;
  m.shut.clear();
  for (const WayMap::Door& d : m.doors) {
    if (d.open) continue;
    m.shut.push_back(d.thing);
    if (m.world.count < sh::kMaxSolids)
      m.world.solids[m.world.count++] = d.solid;
    else
      m.left_out++;
  }
}

}  // namespace

WayMap::WayMap() = default;
WayMap::~WayMap() = default;

sb::WayLevel WayMap::level() const {
  sb::WayLevel l = way.level();
  l.zones = zones;
  l.carries = carries;
  l.things = shut;
  return l;
}

bool way_map(const br::Map& map, const sb::WayWalker& body, WayMap* out, std::string* error,
             const WayMapMode& mode) {
  if (map.models.empty()) {
    *error = "the map has no world in it";
    return false;
  }
  const bool third = map.family == br::Family::v46;
  const bool brushes = third || map.family == br::Family::v38;
  out->unbarred.count = 0;
  Reader r{map, *out, brushes, third, mode, map.version == 47, {}};
  if (brushes) {
    out->tracer = std::make_unique<br::BrushTracer>(map);
    out->unbarred.solids[out->unbarred.count++] = r.solid(0, {});
  } else {
    if (!sh::bsp_world(map, &out->hulls, error)) return false;
    sb::map_world(out->hulls.models[0], out->unbarred);
  }
  r.read(body);
  shut_doors(*out);
  out->way.world = &out->world;
  out->way.unbarred = &out->unbarred;
  out->way.body = body;
  out->way.ladder_surface = third ? kLadderSurface46 : 0;
  return true;
}

void way_map_door(WayMap& m, int32_t thing, bool open) {
  for (WayMap::Door& d : m.doors) {
    if (d.thing.id != thing || d.open == open) continue;
    d.open = open;
    for (sb::WayZone& z : m.zones)
      if (z.thing == thing) z.kind = open ? sb::WayZoneKind::open : sb::WayZoneKind::bar;
    shut_doors(m);
    return;
  }
}

}  // namespace ge::classic
