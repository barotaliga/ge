// Another game's map's entities as Quake III Arena's rules read them (q3_foreign_map.hpp).
//
// ge:summary Another game's map's pads, teleporters, doors and relays rewritten for these rules
// ge:keywords q3 foreign-map remix q3_foreign_entities pad-target door-team mover-defaults
// ge:skill shooter
// ge:test tests/shooters_edge_q3_foreign_map_test.cpp
#include "shooters_edge/games/q3/server/q3_foreign_map.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <numbers>
#include <vector>

#include "core/libm/libm.hpp"
#include "quakec/entity_text.hpp"
#include "shooters_edge/classic/hosted_movers.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/server/q3_dressed.hpp"

namespace shooters_edge::server {

namespace {

using ge::quakec::EntityBlock;
namespace gc = ge::classic;

constexpr float kGravity = 800;
constexpr float kFastest = 2000;        // the most either game moves a player along an axis
constexpr int32_t kNotInMatch = 0x800;  // both games: left out of deathmatch

std::string* find_value(EntityBlock& b, std::string_view key) {
  for (auto& [k, v] : b.pairs)
    if (k == key) return &v;
  return nullptr;
}
std::string value_of(EntityBlock& b, std::string_view key) {
  const std::string* v = find_value(b, key);
  return v != nullptr ? *v : std::string();
}
void put_value(EntityBlock& b, std::string_view key, std::string value) {
  if (std::string* v = find_value(b, key))
    *v = std::move(value);
  else
    b.pairs.emplace_back(std::string(key), std::move(value));
}
void drop_value(EntityBlock& b, std::string_view key) {
  std::erase_if(b.pairs, [&](const auto& pair) { return pair.first == key; });
}
int32_t flags_of(EntityBlock& b) { return std::atoi(value_of(b, "spawnflags").c_str()); }

struct Point {
  float at[3] = {0, 0, 0};
};
Point point_of(EntityBlock& b, std::string_view key) {
  Point p;
  std::sscanf(value_of(b, key).c_str(), "%f %f %f", &p.at[0], &p.at[1], &p.at[2]);
  return p;
}
std::string text_of(const Point& p) {
  char text[96];
  std::snprintf(text, sizeof text, "%g %g %g", double(p.at[0]), double(p.at[1]), double(p.at[2]));
  return text;
}

struct Box {
  Point lo, hi;
};
// The box of the brush model `b` names; false when it names none.
bool box_of(EntityBlock& b, const ge::bsp::Map& map, Box& out) {
  const std::string model = value_of(b, "model");
  if (model.size() < 2 || model[0] != '*') return false;
  const size_t n = size_t(std::atoi(model.c_str() + 1));
  if (n == 0 || n >= map.models.size()) return false;
  const Point off = point_of(b, "origin");
  for (int k = 0; k < 3; k++) {
    out.lo.at[k] = map.models[n].mins[k] + off.at[k];
    out.hi.at[k] = map.models[n].maxs[k] + off.at[k];
  }
  return true;
}

// The way a map's `angle` or `angles` points: angle -1 is up, -2 down.
Point facing(EntityBlock& b) {
  constexpr float kRadians = std::numbers::pi_v<float> / 180;
  Point turn = point_of(b, "angles");
  if (find_value(b, "angle") != nullptr)
    turn = {{0, float(std::atof(value_of(b, "angle").c_str())), 0}};
  if (turn.at[0] == 0 && turn.at[2] == 0 && turn.at[1] == -1) return {{0, 0, 1}};
  if (turn.at[0] == 0 && turn.at[2] == 0 && turn.at[1] == -2) return {{0, 0, -1}};
  const float pitch = turn.at[0] * kRadians, yaw = turn.at[1] * kRadians;
  namespace libm = ge::core::libm;  // the same way on every platform
  const auto cp = float(libm::cos(pitch)), sp = float(libm::sin(pitch));
  const auto cy = float(libm::cos(yaw)), sy = float(libm::sin(yaw));
  return {{cp * cy, cp * sy, -sp}};
}

// The pad `b` given a target at the top of the flight its push starts; false when it throws no one
// up (a wind along the floor), which no pad here does.
bool aim_pad(EntityBlock& b, const ge::bsp::Map& map, int number, std::vector<EntityBlock>& made) {
  Box box;
  if (!box_of(b, map, box)) return false;
  const float asked = float(std::atof(value_of(b, "speed").c_str()));
  const float speed = 10 * (asked != 0 ? asked : 1000);
  const Point way = facing(b);
  float push[3];
  for (int k = 0; k < 3; k++) push[k] = std::clamp(way.at[k] * speed, -kFastest, kFastest);
  if (push[2] < 100) return false;
  const float seconds = push[2] / kGravity;
  Point top;  // the push lasts until the player is out of the box, so the flight starts at its top
  for (int k = 0; k < 2; k++) top.at[k] = (box.lo.at[k] + box.hi.at[k]) / 2 + push[k] * seconds;
  top.at[2] = box.hi.at[2] + push[2] * seconds / 2;
  const std::string name = "se_pad_" + std::to_string(number);
  EntityBlock target;
  target.pairs = {{"classname", "target_position"}, {"targetname", name}, {"origin", text_of(top)}};
  made.push_back(std::move(target));
  put_value(b, "target", name);
  for (const std::string_view key : {"angle", "angles", "speed", "spawnflags", "wait"})
    drop_value(b, key);
  return true;
}

struct Default {
  std::string_view game, cls, key, value;
};
// What the map's own game takes where a mover names nothing and these rules would take otherwise.
constexpr Default kDefaults[] = {
    {"q1", "func_door", "speed", "100"},  {"q1", "func_door", "wait", "3"},
    {"q2", "func_door", "speed", "100"},  {"q2", "func_door", "wait", "3"},
    {"q2", "func_plat", "speed", "200"},  {"q2", "func_button", "wait", "3"},
    {"q2", "func_button", "speed", "40"},
};

struct Kept {
  std::string_view was, is;
  int32_t flags = 0;  // the spawnflags bits that mean the same here
};
constexpr Kept kKept[] = {
    {"worldspawn", "worldspawn"},
    {"info_player_start", "info_player_start"},
    {"info_player_deathmatch", "info_player_deathmatch"},
    {"info_player_intermission", "info_player_intermission"},
    {"info_intermission", "info_player_intermission"},
    {"info_null", "info_null"},
    {"info_notnull", "info_notnull"},
    {"misc_teleporter_dest", "misc_teleporter_dest"},
    {"misc_teleporter", "trigger_teleport"},
    {"trigger_teleport", "trigger_teleport"},
    {"trigger_push", "trigger_push"},
    {"trigger_multiple", "trigger_multiple"},
    {"trigger_once", "trigger_multiple"},
    {"trigger_relay", "target_relay"},
    {"target_relay", "target_relay"},  // said so already (`hosted_movers`)
    {"trigger_hurt", "trigger_hurt", 1 | 4 | 8 | 16},
    {"path_corner", "path_corner"},
    {"func_door", "func_door", 1},
    {"func_door_secret", "func_door_secret", 1 | 2 | 4},
    {"func_button", "func_button"},
    {"func_plat", "func_plat"},
    {"func_train", "func_train"},
    {"func_rotating", "func_rotating", 4 | 8},
    {"func_wall", "func_static"},
    {"func_explosive", "func_static"},
    {"func_object", "func_static"},
};

}  // namespace

bool q3_foreign_entities(const ge::bsp::Map& map, std::string_view game, std::string& out,
                         std::string& error) {
  std::string dressed;
  if (!q3_dressed_entities(map.entity_text, game, dressed, error)) return false;
  // Quake's doors that touch made teams, and its movers' own words (classic/hosted_movers.hpp).
  // A Return to Castle Wolfenstein map is in these rules' own words already (classic/rtcw_map.hpp).
  if (game == "rtcw") {
    out = std::move(dressed);
    return true;
  }
  std::string moved;
  if (!gc::hosted_movers(dressed, map, game, "q3", moved, error)) return false;
  std::vector<EntityBlock> blocks, made;
  if (!ge::quakec::parse_entity_text(moved.c_str(), blocks, error)) return false;
  // The world is in every match, whatever flags its map gave it (Quake II's command has the bit).
  std::erase_if(blocks, [](EntityBlock& b) {
    return (flags_of(b) & kNotInMatch) != 0 && value_of(b, "classname") != "worldspawn";
  });
  std::vector<bool> kept(blocks.size(), false);
  for (size_t i = 0; i < blocks.size(); i++) {
    EntityBlock& b = blocks[i];
    const std::string cls = value_of(b, "classname");
    if (gc::q3_find_item(cls, true) != 0) {  // an item is dressed already
      drop_value(b, "spawnflags");
      kept[i] = true;
      continue;
    }
    const Kept* row = std::find_if(std::begin(kKept), std::end(kKept),
                                   [&](const Kept& k) { return k.was == cls; });
    if (row == std::end(kKept)) continue;
    for (const Default& d : kDefaults)
      if (d.game == game && d.cls == cls && find_value(b, d.key) == nullptr)
        put_value(b, d.key, std::string(d.value));
    const int32_t flags = flags_of(b);
    put_value(b, "classname", std::string(row->is));
    if ((flags & row->flags) != 0)
      put_value(b, "spawnflags", std::to_string(flags & row->flags));
    else
      drop_value(b, "spawnflags");
    kept[i] = true;
    if (cls == "trigger_push") {
      kept[i] = aim_pad(b, map, int(i), made);
    } else if (cls == "trigger_once") {
      put_value(b, "wait", "-1");
    } else if (cls == "misc_teleporter") {
      put_value(b, "volume_mins", "-8 -8 8");
      put_value(b, "volume_maxs", "8 8 24");
      kept[i] = find_value(b, "target") != nullptr;
    } else if (cls == "misc_teleporter_dest") {
      // Quake's landing lies on the floor, 27 under a player's origin; Quake II's is 10 under it.
      Point at = point_of(b, "origin");
      at.at[2] += game == "q1" ? 26.0f : 9.0f;  // and one more as the player lands
      put_value(b, "origin", text_of(at));
    } else if (cls == "info_intermission") {
      if (const std::string look = value_of(b, "mangle"); !look.empty()) {
        drop_value(b, "angle");
        put_value(b, "angles", look);
      }
    } else if (cls == "func_rotating" && game == "q2" && (flags & 1) == 0) {
      put_value(b, "classname", "func_static");  // it waits for a switch: it stands
      drop_value(b, "spawnflags");
    } else if (row->is == "func_static") {
      drop_value(b, "targetname");
    }
  }
  out.clear();
  const auto write = [&out](const EntityBlock& b) {
    out += "{\n";
    for (const auto& [k, v] : b.pairs)
      out.append("\"").append(k).append("\" \"").append(v).append("\"\n");
    out += "}\n";
  };
  for (size_t i = 0; i < blocks.size(); i++)
    if (kept[i]) write(blocks[i]);
  for (const EntityBlock& b : made) write(b);
  return true;
}

}  // namespace shooters_edge::server
