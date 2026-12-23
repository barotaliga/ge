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
#include "gen3/aas_sample.hpp"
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

// Whether something stops a body at `at` that a player cannot open by walking up to it.
bool beside(const RtcwEnt& e, sh::Vec3f lo, sh::Vec3f hi) {
  const sh::Vec3f under = hi - e.r.absmin, over = e.r.absmax - lo;
  return std::min({under.x, under.y, under.z, over.x, over.y, over.z}) >= 0;
}

bool blocked(const RtcwGameRules& r, sh::Vec3f at) {
  constexpr sh::Vec3f kLow{-17, -17, -23}, kHigh{17, 17, 23};  // a ducked body, a hair smaller
  constexpr int32_t kStops = gc::kRtcwSolid | gc::kRtcwPlayerClip;
  const RtcwTrace met = g3::space_trace(r.space, r.game.ents.data(), at, kLow, kHigh, at,
                                        gc::kRtcwEntityNone, kStops);
  if (!met.start_solid && !met.all_solid) return false;
  if (met.entity < 0 || size_t(met.entity) >= r.game.sp.size()) return true;
  const RtcwSpawnClass by = r.game.sp[size_t(met.entity)].spawn;
  return by != kRtcwSpawnFuncDoor && by != kRtcwSpawnFuncDoorRotating;
}

// Whether the area has an end on every side. The builder leaves some slivers open: their bounds
// say nothing.
bool ends(const g3::AasArea& area) {
  constexpr float kWidest = 16384;  // no map is wider
  return sh::length(area.maxs - area.mins) < kWidest;
}

// Where the ways into and out of an area touch it, for each area.
struct Touched {
  sh::Vec3f lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
  void at(sh::Vec3f p) {
    for (int i = 0; i < 3; ++i) {
      lo[i] = std::min(lo[i], p[i]);
      hi[i] = std::max(hi[i], p[i]);
    }
  }
};

std::vector<Touched> touched_of(const g3::Aas& aas) {
  std::vector<Touched> all(aas.areas.size());
  for (size_t i = 1; i < aas.settings.size(); ++i) {
    for (int32_t n = 0; n < aas.settings[i].way_count; ++n) {
      const g3::AasWay& way = aas.ways[size_t(aas.settings[i].first_way) + size_t(n)];
      all[i].at(way.start);
      all[size_t(way.area)].at(way.end);
    }
  }
  return all;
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
                                g3::BotMapWatch* watch) {
  const auto as_built = [&read](const std::string& path, std::string& bytes) {
    if (!read(path, bytes)) return false;
    if (!path.ends_with(".bsp")) return true;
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

RtcwBotSpot rtcw_bot_ground(const g3::Aas& aas, sh::Vec3f at) {
  constexpr float kStorey = 160;
  static constexpr float kLifts[] = {0, 12, 25, 40};
  for (const float lift : kLifts) {
    const sh::Vec3f from = at + sh::Vec3f{0, 0, lift};
    if (g3::aas_area_at(aas, from) == 0) continue;
    const g3::AasHit down = g3::aas_trace(aas, from, from - sh::Vec3f{0, 0, kStorey},
                                          g3::kAasPresenceCrouch, nullptr, -1);
    // Off a body that stands there a trace may begin a hair inside the floor: from higher, then.
    if (down.start_solid || down.fraction == 1) continue;
    for (const int32_t area : {down.last_area, g3::aas_area_at(aas, down.end)})
      if (area != 0 && (aas.settings[size_t(area)].flags & g3::kAasGrounded) != 0)
        return {down.end, area};
  }
  return {};
}

void rtcw_bot_false_ground_shut(RtcwMatchBots& bots) {
  constexpr float kFar = 1000;  // no true sliver's ways are as far apart
  const std::vector<Touched> touched = touched_of(*bots.aas);
  for (size_t i = 1; i < bots.aas->areas.size(); ++i)
    if (!ends(bots.aas->areas[i]) && sh::length(touched[i].hi - touched[i].lo) > kFar &&
        touched[i].hi.x >= touched[i].lo.x)
      g3::aas_open_area(bots.lib->routes, int32_t(i), false);
}

void rtcw_bot_walls_find(const RtcwGameRules& r, RtcwMatchBots& bots) {
  bots.walls.clear();
  bots.cut.clear();
  if (!bots.aas) return;
  ge::brush::Entity one;
  for (size_t i = 0; i < r.game.sp.size(); ++i) {
    one.pairs = r.game.sp[i].pairs;
    if (r.game.sp[i].model.starts_with("*") && may_go(one)) bots.walls.push_back({int32_t(i), {}});
  }
  constexpr sh::Vec3f kClear{0, 0, 4};  // off a floor that slopes
  const int32_t mover = g3::aas_marks(bots.aas->version).mover;
  const std::vector<Touched> touched = touched_of(*bots.aas);
  for (size_t i = 1; i < bots.aas->settings.size(); ++i) {
    if ((bots.aas->settings[i].contents & mover) == 0) continue;
    const g3::AasArea& area = bots.aas->areas[i];
    const sh::Vec3f middle =
        ends(area) ? area.center : (touched[i].lo + touched[i].hi) * 0.5f + kClear;
    bots.cut.push_back({int32_t(i), middle, false});
  }
}

std::optional<RtcwBotGap> rtcw_bot_gap(const RtcwGameRules& r, const RtcwMatchBots& bots,
                                       int32_t slot, sh::Vec3f from) {
  constexpr float kBeside = 48, kOff = 40, kEach = 24;
  constexpr int kMost = 24;
  const sh::Vec3f lo{-18, -18, -6}, hi{18, 18, 48}, reach{kBeside, kBeside, 0};
  const auto free = [&](sh::Vec3f a, sh::Vec3f b) {
    return g3::space_trace(r.space, r.game.ents.data(), a, lo, hi, b, slot,
                           gc::kRtcwMaskPlayerSolid)
               .fraction == 1;
  };
  for (const RtcwBotWall& w : bots.walls) {
    const RtcwEnt& e = r.game.ents[size_t(w.entity)];
    if (!e.r.linked || !beside(e, from + lo - reach, from + hi + reach)) continue;
    const sh::Vec3f size = e.r.absmax - e.r.absmin;
    const int thin = size.x < size.y ? 0 : 1, along = 1 - thin;
    const bool below = from[thin] < (e.r.absmin[thin] + e.r.absmax[thin]) * 0.5f;
    sh::Vec3f before = from, behind = from;
    before[thin] = below ? e.r.absmin[thin] - kOff : e.r.absmax[thin] + kOff;
    behind[thin] = below ? e.r.absmax[thin] + kOff : e.r.absmin[thin] - kOff;
    // Nearest first, to either side by turns.
    for (int i = 0; i < kMost * 2; ++i) {
      const int steps = (i + 1) / 2;
      const float off = float(steps) * (i % 2 == 0 ? kEach : -kEach);
      before[along] = behind[along] = from[along] + off;
      if (free(before, behind) && free(from, before)) return RtcwBotGap{before, behind};
    }
  }
  return std::nullopt;
}

bool rtcw_bot_walls_mind(const RtcwGameRules& r, RtcwMatchBots& bots) {
  constexpr sh::Vec3f kAway{1e6f, 1e6f, 1e6f};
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
  bool changed = false;
  for (RtcwBotCut& c : bots.cut) {
    const bool shut = blocked(r, c.middle);
    if (shut == c.shut) continue;
    c.shut = shut;
    changed = true;
    g3::aas_open_area(bots.lib->routes, c.area, !shut);
  }
  return changed;
}

}  // namespace shooters_edge::server
