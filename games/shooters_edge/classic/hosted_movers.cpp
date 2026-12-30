// One classic game's doors, buttons and plats in the hosting game's keys (hosted_movers.hpp).
//
// ge:summary One classic game's doors, buttons and plats rewritten in the hosting game's keys
// ge:keywords hosted_movers remix quake-map door-link door-team touching-doors spawnflags
// ge:skill classic shooter
// ge:test tests/classic_hosted_movers_test.cpp
#include "shooters_edge/classic/hosted_movers.hpp"

#include <cstdlib>
#include <utility>
#include <vector>

#include "brush/map.hpp"
#include "brush/read.hpp"

namespace ge::classic {

namespace {

using ge::brush::Entity;

constexpr int kNoTouch = 1;                           // a trigger's
constexpr int kApart = 4;                             // a door's: joined to no other
constexpr int kWhen = 0x100 | 0x200 | 0x400 | 0x800;  // the skills and the match it is left out of
constexpr int kDoorKept = 1 | 32 | kWhen;             // starts open, toggles
// A secret door's bits: Quake's stays open, is never shot, is shot though named; Quake II's last.
constexpr int kSecretStays = 1, kSecretNeverShot = 8, kSecretShotToo = 16, kHostShotToo = 1;
constexpr int kSecretKept = 2 | 4 | kWhen;  // aside to the left, down
constexpr float kLinkReach = 2;  // two boxes this near touch: each is linked a unit wider

void set(Entity& e, const char* key, std::string value) {
  for (auto& [k, v] : e.pairs)
    if (k == key) {
      v = std::move(value);
      return;
    }
  e.pairs.emplace_back(key, std::move(value));
}

int flags_of(const Entity& e) { return std::atoi(e.get("spawnflags").c_str()); }

bool unset(const Entity& e, const char* key) { return std::atof(e.get(key).c_str()) == 0; }

// One of the map's doors that may join a group.
struct Door {
  size_t entity = 0;
  const ge::brush::Model* box = nullptr;
  int group = -1;
};

bool touch(const ge::brush::Model& a, const ge::brush::Model& b) {
  for (int k = 0; k < 3; k++)
    if (a.mins[k] > b.maxs[k] + kLinkReach || b.mins[k] > a.maxs[k] + kLinkReach) return false;
  return true;
}

// The doors that touch, each group given a team, one name and one health.
void join_doors(std::vector<Entity>& entities, const ge::brush::Map& map) {
  std::vector<Door> doors;
  for (size_t i = 0; i < entities.size(); i++) {
    const Entity& e = entities[i];
    const std::string& model = e.get("model");
    if (e.get("classname") != "func_door" || (flags_of(e) & kApart) != 0) continue;
    if (model.size() < 2 || model[0] != '*') continue;
    const int k = std::atoi(model.c_str() + 1);
    if (k > 0 && static_cast<size_t>(k) < map.models.size())
      doors.push_back({i, &map.models[static_cast<size_t>(k)], -1});
  }
  for (size_t first = 0; first < doors.size(); first++) {
    if (doors[first].group >= 0) continue;
    std::vector<size_t> members{first};
    std::string name = entities[doors[first].entity].get("targetname");
    doors[first].group = static_cast<int>(first);
    for (size_t at = 0; at < members.size(); at++)  // grows as doors join
      for (size_t d = first + 1; d < doors.size(); d++) {
        if (doors[d].group >= 0 || !touch(*doors[members[at]].box, *doors[d].box)) continue;
        const std::string& its = entities[doors[d].entity].get("targetname");
        if (!its.empty() && !name.empty() && its != name) continue;
        if (name.empty()) name = its;
        doors[d].group = static_cast<int>(first);
        members.push_back(d);
      }
    if (members.size() < 2) continue;
    std::string health;
    for (const size_t m : members)
      if (health.empty() && !unset(entities[doors[m].entity], "health"))
        health = entities[doors[m].entity].get("health");
    for (const size_t m : members) {
      Entity& e = entities[doors[m].entity];
      set(e, "team", "touching" + std::to_string(first + 1));
      if (!name.empty()) set(e, "targetname", name);
      if (!health.empty()) set(e, "health", health);
    }
  }
}

std::string text_of(const std::vector<Entity>& entities) {
  std::string out;
  for (const Entity& e : entities) {
    out += "{\n";
    for (const auto& [k, v] : e.pairs)
      out.append("\"").append(k).append("\" \"").append(v).append("\"\n");
    out += "}\n";
  }
  return out;
}

}  // namespace

bool hosted_movers(std::string_view text, const ge::brush::Map& map, std::string_view from,
                   std::string_view host, std::string& out, std::string& error) {
  if (from != "q1" || (host != "q2" && host != "q3")) {
    out = std::string(text);
    return true;
  }
  std::vector<Entity> entities;
  if (!ge::brush::parse_entities(std::string(text), &entities, &error)) return false;
  join_doors(entities, map);
  for (Entity& e : entities) {
    const std::string kind = e.get("classname");
    const int flags = flags_of(e);
    if (kind == "func_door") {
      if ((flags & ~kDoorKept) != 0) set(e, "spawnflags", std::to_string(flags & kDoorKept));
    } else if (kind == "func_door_secret") {
      if ((flags & kSecretStays) != 0) set(e, "wait", "-1");
      if ((flags & kSecretNeverShot) != 0 && e.get("targetname").empty())
        set(e, "targetname", "never_shot");
      const int shot_too =
          (flags & (kSecretShotToo | kSecretNeverShot)) == kSecretShotToo ? kHostShotToo : 0;
      set(e, "spawnflags", std::to_string((flags & kSecretKept) | shot_too));
    } else if (kind == "func_button") {
      if (unset(e, "wait")) set(e, "wait", "1");
    } else if (kind == "func_plat") {
      if (unset(e, "speed")) set(e, "speed", "150");
    } else if (kind == "func_wall" || kind == "func_illusionary") {
      // The second is walked through: its model has no brushes (brush/cells.hpp).
      set(e, "classname", "func_wall");
      set(e, "spawnflags", std::to_string(flags & kWhen));
      set(e, "angle", "0");
    } else if ((kind == "trigger_multiple" || kind == "trigger_once") && (flags & kNoTouch) != 0) {
      set(e, "classname", host == "q3" ? "target_relay" : "trigger_relay");
      set(e, "spawnflags", std::to_string(flags & kWhen));
    }
  }
  out = text_of(entities);
  return true;
}

}  // namespace ge::classic
