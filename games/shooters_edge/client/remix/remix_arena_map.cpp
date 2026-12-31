// A Quake III Arena map's entities as another game's rules read them (remix_arena_map.hpp).
//
// ge:summary Classic remix: a Quake III Arena map's pads, teleporters and movers rewritten
// ge:keywords remix arena_map_entities pad_push jump-pad intermission-aim mover-defaults
// ge:skill shooter
// ge:test tests/shooters_edge_remix_test.cpp
#include "shooters_edge/client/remix/remix_arena_map.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <numbers>
#include <vector>

#include "quakec/entity_text.hpp"

namespace shooters_edge::client {

namespace {

using ge::quakec::EntityBlock;

constexpr float kGravity = 800;    // the games' own, which the pads were aimed under
constexpr float kLandsAbove = 26;  // Quake's landings: 27 over their place, one of it given here
constexpr float kFeetBelow = 24;   // a player's feet under his origin, in every classic game

std::string* find_value(EntityBlock& b, std::string_view key) {
  for (auto& [k, v] : b.pairs)
    if (k == key) return &v;
  return nullptr;
}

std::string_view value_of(EntityBlock& b, std::string_view key) {
  const std::string* v = find_value(b, key);
  return v != nullptr ? std::string_view(*v) : std::string_view();
}

void put_value(EntityBlock& b, std::string_view key, std::string value) {
  if (std::string* v = find_value(b, key))
    *v = std::move(value);
  else
    b.pairs.emplace_back(std::string(key), std::move(value));
}

void put_default(EntityBlock& b, std::string_view key, std::string_view value) {
  if (find_value(b, key) == nullptr) b.pairs.emplace_back(std::string(key), std::string(value));
}

void drop_value(EntityBlock& b, std::string_view key) {
  std::erase_if(b.pairs, [&](const auto& pair) { return pair.first == key; });
}

int32_t flags_of(EntityBlock& b) {
  return std::atoi(std::string(value_of(b, "spawnflags")).c_str());
}

struct Point {
  float at[3] = {0, 0, 0};
};

Point origin_of(EntityBlock& b) {
  Point p;
  std::sscanf(std::string(value_of(b, "origin")).c_str(), "%f %f %f", &p.at[0], &p.at[1], &p.at[2]);
  return p;
}

// "pitch yaw 0" of the direction `d`, pitch below 0 looking up.
std::string angles_text(const float d[3]) {
  constexpr float kDegrees = 180 / std::numbers::pi_v<float>;
  const float flat = std::hypot(d[0], d[1]);
  char text[64];
  std::snprintf(text, sizeof text, "%g %g 0", double(-std::atan2(d[2], flat) * kDegrees),
                double(flat > 0 ? std::atan2(d[1], d[0]) * kDegrees : 0));
  return text;
}

// The block `name` targets, or null.
EntityBlock* named(std::vector<EntityBlock>& blocks, std::string_view name) {
  if (name.empty()) return nullptr;
  for (EntityBlock& b : blocks)
    if (value_of(b, "targetname") == name) return &b;
  return nullptr;
}

// The pad `b` pushing as its aim at `target` asks: false when its box or its target is no use.
bool aim_pad(EntityBlock& b, const ge::bsp::Map& map, EntityBlock* target) {
  const std::string_view model = value_of(b, "model");
  if (target == nullptr || model.size() < 2 || model[0] != '*') return false;
  const size_t n = size_t(std::atoi(std::string(model.substr(1)).c_str()));
  if (n == 0 || n >= map.models.size()) return false;
  const ge::bsp::Model& box = map.models[n];
  const Point off = origin_of(b), to = origin_of(*target);
  float from[3];
  for (int k = 0; k < 2; k++) from[k] = (box.mins[k] + box.maxs[k]) / 2 + off.at[k];
  from[2] = box.maxs[2] + off.at[2] + kFeetBelow;
  float rise = to.at[2] - from[2];
  if (rise <= 0) {  // a target below the top of the box: the flight taken from its middle
    from[2] = (box.mins[2] + box.maxs[2]) / 2 + off.at[2];
    rise = to.at[2] - from[2];
  }
  if (rise <= 0) return false;
  const float seconds = std::sqrt(2 * rise / kGravity);  // the target is the top of the flight
  const float push[3] = {(to.at[0] - from[0]) / seconds, (to.at[1] - from[1]) / seconds,
                         kGravity * seconds};
  const float speed = std::sqrt(push[0] * push[0] + push[1] * push[1] + push[2] * push[2]);
  drop_value(b, "angle");
  put_value(b, "angles", angles_text(push));
  char tenth[32];  // the other games' pads push at ten times their speed
  std::snprintf(tenth, sizeof tenth, "%g", double(speed / 10));
  put_value(b, "speed", tenth);
  drop_value(b, "target");
  drop_value(b, "spawnflags");
  return true;
}

// A mover, its keys the other rules read with this game's defaults written out.
struct MoverDefault {
  std::string_view cls, key, value;
};
constexpr MoverDefault kMoverDefaults[] = {
    {"func_door", "speed", "400"}, {"func_door", "wait", "2"},     {"func_door", "lip", "8"},
    {"func_door", "dmg", "2"},     {"func_button", "speed", "40"}, {"func_button", "wait", "1"},
    {"func_button", "lip", "4"},   {"func_plat", "speed", "200"},
};

// Classes both other games' rules know as they stand.
constexpr std::string_view kShared[] = {"worldspawn",
                                        "light",
                                        "info_player_deathmatch",
                                        "info_player_start",
                                        "func_door",
                                        "func_button",
                                        "func_plat",
                                        "func_train",
                                        "path_corner",
                                        "func_explosive",
                                        "func_door_rotating",
                                        "info_notnull",
                                        "trigger_multiple",
                                        "trigger_hurt"};
// This game's names for what the others have under another.
struct Renamed {
  std::string_view was, is;
};
constexpr Renamed kRenamed[] = {
    {"func_static", "func_wall"},      {"func_bobbing", "func_wall"},
    {"func_pendulum", "func_wall"},    {"func_rotating", "func_wall"},
    {"target_relay", "trigger_relay"}, {"target_delay", "trigger_relay"}};

// Whether a match of free for all leaves the entity out.
bool left_out(EntityBlock& b) {
  if (value_of(b, "notfree") == "1" || value_of(b, "notq3a") == "1") return true;
  const std::string_view kinds = value_of(b, "gametype");
  return !kinds.empty() && kinds.find("ffa") == std::string_view::npos;
}

}  // namespace

bool arena_map_entities(std::string_view text, const ge::bsp::Map& map, std::string_view to,
                        std::string& out, std::string& error) {
  std::vector<EntityBlock> blocks;
  const std::string owned(text);
  if (!ge::quakec::parse_entity_text(owned.c_str(), blocks, error)) return false;
  std::erase_if(blocks, left_out);
  // The places teleporters name, before any class changes.
  std::vector<std::string> arrivals;
  bool starts = false;
  for (EntityBlock& b : blocks) {
    const std::string_view cls = value_of(b, "classname");
    if (cls == "trigger_teleport") arrivals.emplace_back(value_of(b, "target"));
    starts = starts || cls == "info_player_deathmatch";
  }
  std::vector<bool> kept(blocks.size(), false);
  for (size_t i = 0; i < blocks.size(); i++) {
    EntityBlock& b = blocks[i];
    const std::string cls(value_of(b, "classname"));
    if (std::find(arrivals.begin(), arrivals.end(), value_of(b, "targetname")) != arrivals.end() &&
        !value_of(b, "targetname").empty()) {
      put_value(b, "classname", "info_teleport_destination");
      Point at = origin_of(b);  // the other rules land a player this far above the place
      at.at[2] -= kLandsAbove;
      char place[96];
      std::snprintf(place, sizeof place, "%g %g %g", double(at.at[0]), double(at.at[1]),
                    double(at.at[2]));
      put_value(b, "origin", place);
      kept[i] = true;
    } else if (cls == "trigger_push") {
      kept[i] = aim_pad(b, map, named(blocks, value_of(b, "target")));
    } else if (cls == "trigger_teleport") {
      kept[i] = (flags_of(b) & 1) == 0;  // bit 1: for watchers alone
      drop_value(b, "spawnflags");
    } else if (cls == "info_player_intermission") {
      if (EntityBlock* seen = named(blocks, value_of(b, "target")); seen != nullptr) {
        const Point eye = origin_of(b), at = origin_of(*seen);
        const float d[3] = {at.at[0] - eye.at[0], at.at[1] - eye.at[1], at.at[2] - eye.at[2]};
        drop_value(b, "angle");
        put_value(b, "angles", angles_text(d));
      }
      if (to == "q1") {
        put_value(b, "classname", "info_intermission");
        if (const std::string_view a = value_of(b, "angles"); !a.empty())
          put_value(b, "mangle", std::string(a));
      }
      kept[i] = true;
    } else if (!starts && (cls.starts_with("team_CTF_") && cls.find("spawn") != cls.npos)) {
      put_value(b, "classname", "info_player_deathmatch");
      kept[i] = true;
    } else {
      for (const Renamed& r : kRenamed)
        if (cls == r.was) {
          put_value(b, "classname", std::string(r.is));
          if (r.is == "func_wall") drop_value(b, "spawnflags"), drop_value(b, "targetname");
          if (cls == "target_delay" && find_value(b, "delay") == nullptr) {
            const std::string_view wait = value_of(b, "wait");
            put_value(b, "delay", std::string(wait.empty() ? "1" : wait));
          }
          kept[i] = true;
        }
      // An item is the played game's by now (`remix_entities`), whatever it was.
      kept[i] = kept[i] ||
                std::find(std::begin(kShared), std::end(kShared), cls) != std::end(kShared) ||
                cls.starts_with("weapon_") || cls.starts_with("item_") || cls.starts_with("ammo_");
      for (const MoverDefault& d : kMoverDefaults)
        if (cls == d.cls) put_default(b, d.key, d.value);
    }
  }
  // A game alone starts at the one place made for it, which these maps have none of: the first
  // place of the match, else a player would stand at the map's middle, wall or not.
  size_t first = blocks.size();
  bool alone = false;
  for (size_t i = blocks.size(); i-- > 0;) {
    if (!kept[i]) continue;
    const std::string_view cls = value_of(blocks[i], "classname");
    if (cls == "info_player_deathmatch") first = i;
    alone = alone || cls == "info_player_start";
  }
  if (!alone && first < blocks.size()) {
    EntityBlock start = blocks[first];
    put_value(start, "classname", "info_player_start");
    drop_value(start, "targetname");
    drop_value(start, "target");
    blocks.push_back(std::move(start));
    kept.push_back(true);
  }
  out.clear();
  out.reserve(text.size());
  for (size_t i = 0; i < blocks.size(); i++) {
    if (!kept[i]) continue;
    out += "{\n";
    for (const auto& [k, v] : blocks[i].pairs) {
      out += '"';
      out += k;
      out += "\" \"";
      out += v;
      out += "\"\n";
    }
    out += "}\n";
  }
  return true;
}

}  // namespace shooters_edge::client
