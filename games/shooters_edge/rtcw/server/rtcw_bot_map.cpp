// The bot maps of Return to Castle Wolfenstein's multiplayer matches (rtcw_bot_map.hpp).
//
// ge:summary Return to Castle Wolfenstein's bot maps: the blocks as the builder reads them, walls
// ge:summary shut and opened
// ge:keywords rtcw match bots bot-map wall gate shut-area rtcw_bot_map_blocks
// ge:skill bots shooter
// ge:test tests/rtcw_bot_map_test.cpp
#include "shooters_edge/rtcw/server/rtcw_bot_map.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <utility>

#include "brush/read.hpp"
#include "gen3/aas_route.hpp"
#include "shooters_edge/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

namespace {

namespace g3 = ge::gen3;

int32_t number(const ge::brush::Entity& e, const char* key) {
  return std::atoi(e.get(key).c_str());
}

// Whether the block's brushes stand in the way until something other than a bullet takes them
// away.
bool may_go(const ge::brush::Entity& e) {
  constexpr int32_t kStops = 2;           // a scripted mover's flag
  constexpr int32_t kToBlasts = 32 | 64;  // what harms a wall: any blast, or dynamite alone
  const std::string& name = e.get("classname");
  const int32_t flags = number(e, "spawnflags");
  if (name == "func_explosive") return number(e, "health") == 0 || (flags & kToBlasts) != 0;
  if (name == "script_mover") return (flags & kStops) != 0;
  if (name == "func_static") return !e.get("scriptname").empty() || !e.get("targetname").empty();
  return false;
}

// A plinth under a flag: it is stepped on, and is ground whether it stands there or not.
bool low(const ge::brush::Entity& e, const std::vector<float>& heights) {
  constexpr float kLow = 24;
  const std::string& model = e.get("model");
  if (e.get("classname") != "func_static" || model.size() < 2) return false;
  const auto number = size_t(std::atoi(model.c_str() + 1));
  return number < heights.size() && heights[number] <= kLow;
}

// The names of what the walls set off as they go: the harm of their barbs, which lasts no longer
// than the wall that shuts the way anyway, and what is left of them, which stands from then on.
std::vector<std::string> named_by_walls(const std::vector<ge::brush::Entity>& blocks) {
  std::vector<std::string> names;
  for (const ge::brush::Entity& e : blocks)
    if (e.get("classname") == "func_explosive" && may_go(e) && !e.get("target").empty())
      names.push_back(e.get("target"));
  return names;
}

void set_class(ge::brush::Entity& e, const char* name) {
  for (auto& [key, value] : e.pairs)
    if (key == "classname") value = name;
}

std::string text_of(const std::vector<ge::brush::Entity>& blocks) {
  std::string text;
  for (const ge::brush::Entity& e : blocks) {
    text += "{\n";
    for (const auto& [key, value] : e.pairs)
      text.append("\"").append(key).append("\" \"").append(value).append("\"\n");
    text += "}\n";
  }
  text.push_back('\0');
  return text;
}

// A part of a map file: where it lies, and how long.
struct Part {
  int32_t at = 0, size = 0;
};
constexpr size_t kPartsAt = 8;  // after the file's mark and version
constexpr size_t kBlocks = 0, kModels = 7;
constexpr size_t kModelSize = 40;

bool read_part(const std::string& bytes, size_t which, Part& part) {
  const size_t at = kPartsAt + which * sizeof part;
  if (bytes.size() < at + sizeof part) return false;
  std::memcpy(&part, bytes.data() + at, sizeof part);
  return part.at >= 0 && part.size >= 0 && size_t(part.at) <= bytes.size() &&
         size_t(part.size) <= bytes.size() - size_t(part.at);
}

// The part's new bytes put at the file's end.
void write_part(std::string& bytes, size_t which, const std::string& with) {
  bytes.resize((bytes.size() + 3) / 4 * 4);
  const Part part{int32_t(bytes.size()), int32_t(with.size())};
  std::memcpy(bytes.data() + kPartsAt + which * sizeof part, &part, sizeof part);
  bytes += with;
}

// Each scripted mover once more at every marker the scripts send it to, under a model number of its
// own: the builder keeps apart what bears different numbers, also where two places overlap (there
// the numbers' bits are joined).
void stand_at_markers(std::vector<ge::brush::Entity>& blocks, std::string& models,
                      std::string_view scripts) {
  std::vector<ge::brush::Entity> more;
  for (const ge::brush::Entity& e : blocks) {
    if (e.get("classname") != "script_mover" || !may_go(e) || e.get("model").empty()) continue;
    const auto model = size_t(std::atoi(e.get("model").c_str() + 1));
    if ((model + 1) * kModelSize > models.size()) continue;
    for (const std::string& marker : rtcw_bot_map_markers(scripts, e.get("scriptname"))) {
      const auto at = std::ranges::find_if(
          blocks, [&](const ge::brush::Entity& m) { return m.get("targetname") == marker; });
      if (at == blocks.end() || at->get("origin") == e.get("origin")) continue;
      const std::string own = models.substr(model * kModelSize, kModelSize);
      size_t as = models.size() / kModelSize;
      for (; (as | model) == as || (as | model) == model; ++as) models += own;
      models += own;
      ge::brush::Entity there = e;
      for (auto& [key, value] : there.pairs) {
        if (key == "model") value = "*" + std::to_string(as);
        if (key == "origin") value = at->get("origin");
      }
      more.push_back(std::move(there));
    }
  }
  blocks.insert(blocks.end(), more.begin(), more.end());
}

// Whether the block reaches into the box `lo`..`hi`.
bool beside(const RtcwEnt& e, sh::Vec3f lo, sh::Vec3f hi) {
  const sh::Vec3f under = hi - e.r.absmin, over = e.r.absmax - lo;
  return std::min({under.x, under.y, under.z, over.x, over.y, over.z}) >= 0;
}

// Whether something stops a body in the box that a player cannot open by walking up to it.
bool stands_in(const RtcwGameRules& r, sh::Vec3f mins, sh::Vec3f maxs) {
  constexpr int32_t kStops = gc::kRtcwSolid | gc::kRtcwPlayerClip;
  const sh::Vec3f at = (mins + maxs) * 0.5f;
  const RtcwTrace met = g3::space_trace(r.space, r.game.ents.data(), at, mins - at, maxs - at, at,
                                        gc::kRtcwEntityNone, kStops);
  if (!met.start_solid && !met.all_solid) return false;
  if (met.entity < 0 || size_t(met.entity) >= r.game.sp.size()) return true;
  const RtcwSpawnClass by = r.game.sp[size_t(met.entity)].spawn;
  return by != kRtcwSpawnFuncDoor && by != kRtcwSpawnFuncDoorRotating;
}

}  // namespace

g3::BotSettings rtcw_bot_settings() {
  g3::BotSettings settings = g3::bot_settings();
  settings.body = &kRtcwBotBody;
  return settings;
}

void rtcw_bot_map_blocks(std::vector<ge::brush::Entity>& blocks,
                         const std::vector<float>& heights) {
  constexpr int32_t kStartsOff = 1;
  const std::vector<std::string> after = named_by_walls(blocks);
  const auto set_off = [&](const ge::brush::Entity& e) {
    const std::string& name = e.get("targetname");
    return !name.empty() && std::ranges::find(after, name) != after.end();
  };
  std::erase_if(blocks, [&](const ge::brush::Entity& e) {
    return e.get("classname") == "trigger_hurt" && set_off(e);
  });
  for (ge::brush::Entity& e : blocks) {
    // A wall's ruins are ground: often the only floor there is once it has gone.
    const bool ruins = e.get("classname") == "func_static" && set_off(e) &&
                       (number(e, "spawnflags") & kStartsOff) != 0;
    if (may_go(e) && !ruins && !low(e, heights)) set_class(e, "func_door");
  }
}

std::vector<std::string> rtcw_bot_map_markers(std::string_view scripts, std::string_view name) {
  std::vector<std::string> markers;
  if (name.empty()) return markers;
  int depth = 0;
  std::string owner, before;
  std::istringstream lines{std::string(scripts)};
  for (std::string line; std::getline(lines, line);) {
    std::istringstream words(line.substr(0, line.find("//")));
    for (std::string word; words >> word; before = word) {
      if (word == "{") ++depth;
      if (word == "}") --depth;
      if (depth == 0 && word != "}") owner = word;
      if (owner == name && before == "gotomarker" &&
          std::ranges::find(markers, word) == markers.end())
        markers.push_back(word);
    }
  }
  return markers;
}

std::string rtcw_bot_map_file(std::string bytes, std::string_view scripts) {
  Part text, models;
  std::vector<ge::brush::Entity> blocks;
  std::string why;
  if (!read_part(bytes, kBlocks, text) || !read_part(bytes, kModels, models) ||
      !ge::brush::parse_entities(std::string_view(bytes).substr(size_t(text.at), size_t(text.size)),
                                 &blocks, &why))
    return bytes;
  const std::string had = bytes.substr(size_t(models.at), size_t(models.size));
  std::string now = had;
  stand_at_markers(blocks, now, scripts);
  if (now != had) write_part(bytes, kModels, now);
  std::vector<float> heights(now.size() / kModelSize);
  for (size_t i = 0; i < heights.size(); ++i) {
    float box[6];
    std::memcpy(box, now.data() + i * kModelSize, sizeof box);
    heights[i] = box[5] - box[2];
  }
  rtcw_bot_map_blocks(blocks, heights);
  write_part(bytes, kBlocks, text_of(blocks));
  return bytes;
}

g3::BotMapFrom rtcw_bot_map_for(std::string_view name, const RtcwReadFile& read,
                                const std::string& keep, g3::Aas& out,
                                std::vector<std::string>& said, std::string& error,
                                g3::BotMapWatch* watch, bool foreign) {
  const auto as_built = [&read, foreign](const std::string& path, std::string& bytes) {
    if (!read(path, bytes)) return false;
    if (foreign || !path.ends_with(".bsp")) return true;
    std::string scripts;
    for (const char* which : {".script", "_cp.script"}) {
      std::string one;
      if (read(path.substr(0, path.size() - 4) + which, one)) scripts.append(one).append("\n");
    }
    bytes = rtcw_bot_map_file(std::move(bytes), scripts);
    return true;
  };
  return g3::botmap_for(name, g3::botmap_files(as_built, keep), rtcw_bot_settings(), {}, out, said,
                        error, watch);
}

bool rtcw_bot_map_build(ge::brush::Map map, g3::Aas& out, std::string& error) {
  std::vector<float> heights;
  heights.reserve(map.models.size());
  for (const ge::brush::Model& m : map.models) heights.push_back(m.maxs[2] - m.mins[2]);
  rtcw_bot_map_blocks(map.entities, heights);
  std::string bytes;
  return g3::botmap_build(map, 1, rtcw_bot_settings(), {}, out, bytes, error);
}

g3::BotPlaceAsk rtcw_bot_place_ask() {
  static constexpr float kLifts[] = {0, 12, 25, 40};
  constexpr float kStorey = 160;
  return {.starts = kLifts, .drop = kStorey};
}

g3::BotPlace rtcw_bot_ground(const g3::Aas& aas, sh::Vec3f at) {
  return g3::bot_place_under(aas, at, rtcw_bot_place_ask());
}

void rtcw_bot_shut_begin(RtcwMatchBots& bots) {
  constexpr g3::BotFalseRule kFalse{.slack = -1, .endless = 1000};  // only what has no end
  bots.shut = g3::bot_walls(*bots.aas);
  g3::bot_shut_false_ground(bots.shut, *bots.aas, bots.lib->routes, kFalse);
}

void rtcw_bot_shut_end(RtcwMatchBots& bots) {
  for (size_t i = 0; i < bots.ground.areas.size(); ++i)
    if (bots.ground.filled[i] != 0)
      g3::bot_hold_area(bots.shut, bots.lib->routes, bots.ground.areas[i], -1);
  bots.ground = {};
  bots.walls.clear();
  for (const int32_t area : bots.bad_ways.forget())
    g3::bot_hold_area(bots.shut, bots.lib->routes, area, -1);
}

void rtcw_bot_walls_find(const RtcwGameRules& r, RtcwMatchBots& bots) {
  bots.walls.clear();
  if (!bots.aas) return;
  ge::brush::Entity one;
  for (size_t i = 0; i < r.game.sp.size(); ++i) {
    one.pairs = r.game.sp[i].pairs;
    if (r.game.sp[i].model.starts_with("*") && may_go(one)) bots.walls.push_back({int32_t(i), {}});
  }
  bots.ground = g3::bot_marked_ground(*bots.aas);
}

std::optional<g3::BotBeside> rtcw_bot_gap(const RtcwGameRules& r, const RtcwMatchBots& bots,
                                          int32_t slot, sh::Vec3f from) {
  constexpr float kBeside = 48;
  g3::BotBesideAsk ask;
  ask.at = from;
  const sh::Vec3f reach{kBeside, kBeside, 0};
  const g3::BotPasses passes = [&](sh::Vec3f a, sh::Vec3f b, sh::Vec3f lo, sh::Vec3f hi) {
    return g3::space_trace(r.space, r.game.ents.data(), a, lo, hi, b, slot,
                           gc::kRtcwMaskPlayerSolid)
               .fraction == 1;
  };
  for (const RtcwBotWall& w : bots.walls) {
    const RtcwEnt& e = r.game.ents[size_t(w.entity)];
    if (!e.r.linked || !beside(e, from + ask.mins - reach, from + ask.maxs + reach)) continue;
    ask.wall_mins = e.r.absmin;
    ask.wall_maxs = e.r.absmax;
    if (const auto way = g3::bot_way_beside(ask, passes)) return way;
  }
  return std::nullopt;
}

bool rtcw_bot_walls_mind(const RtcwGameRules& r, RtcwMatchBots& bots) {
  constexpr sh::Vec3f kAway{1e6f, 1e6f, 1e6f};
  constexpr sh::Vec3f kHalf{17, 17, 23};  // of a ducked body, a hair smaller
  constexpr float kMoved = 1;
  bool moved = false;
  for (RtcwBotWall& w : bots.walls) {
    const RtcwEnt& e = r.game.ents[size_t(w.entity)];
    const sh::Vec3f at = e.r.linked && e.r.contents != 0 ? e.r.origin : kAway;
    if (w.seen && sh::length(at - w.at) < kMoved) continue;
    w = {w.entity, at, true};
    moved = true;
  }
  if (!moved) return false;
  return g3::bot_ground_look(
             bots.ground, bots.shut, bots.lib->routes, kHalf,
             [&r](sh::Vec3f mins, sh::Vec3f maxs) { return stands_in(r, mins, maxs); }) > 0;
}

}  // namespace shooters_edge::server
