// A Return to Castle Wolfenstein map in the third family's plain words (rtcw_map.hpp).
//
// ge:summary Its starts, doors, breakable things, scripted pieces and triggers, one by one
// ge:keywords rtcw_map_entities map-script remove gotomarker spawnflags starts soldiers laid-items
// ge:skill classic shooter
// ge:test tests/classic_rtcw_map_test.cpp
#include "shooters_edge/classic/rtcw_map.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <map>
#include <span>
#include <vector>

#include "brush/map.hpp"
#include "brush/trace.hpp"
#include "progs/entity_text.hpp"
#include "shooters_edge/classic/rtcw_laid_items.hpp"

namespace ge::classic {

namespace {

using ge::progs::EntityBlock;

struct Point {
  float at[3] = {0, 0, 0};
};

const std::string* find_value(const EntityBlock& b, std::string_view key) {
  for (const auto& [k, v] : b.pairs)
    if (k == key) return &v;
  return nullptr;
}
std::string_view value_of(const EntityBlock& b, std::string_view key) {
  const std::string* v = find_value(b, key);
  return v != nullptr ? std::string_view(*v) : std::string_view();
}
float number_of(const EntityBlock& b, std::string_view key) {
  return float(std::atof(std::string(value_of(b, key)).c_str()));
}
int32_t flags_of(const EntityBlock& b) {
  return std::atoi(std::string(value_of(b, "spawnflags")).c_str());
}
Point origin_of(const EntityBlock& b) {
  Point p;
  std::sscanf(std::string(value_of(b, "origin")).c_str(), "%f %f %f", &p.at[0], &p.at[1], &p.at[2]);
  return p;
}
std::string text_of(const float at[3]) {
  char text[96];
  std::snprintf(text, sizeof text, "%g %g %g", double(at[0]), double(at[1]), double(at[2]));
  return text;
}
float apart(const Point& a, const Point& b) {
  float d2 = 0;
  for (int k = 0; k < 3; ++k) d2 += (a.at[k] - b.at[k]) * (a.at[k] - b.at[k]);
  return d2;
}

// The brush model `b` names, or null.
const ge::brush::Model* model_of(const EntityBlock& b, const ge::brush::Map& map) {
  const std::string name(value_of(b, "model"));
  if (name.size() < 2 || name[0] != '*') return nullptr;
  const size_t n = size_t(std::atoi(name.c_str() + 1));
  return n > 0 && n < map.models.size() ? &map.models[n] : nullptr;
}

// THE MAP'S SCRIPT: blocks by a piece's `scriptname`, each of events. Two things are read out of
// it.
struct Scripted {
  bool taken = false;  // its `spawn` takes it away before anyone sees it
  bool moves = false;  // something in it sends the piece elsewhere
};

std::vector<std::string_view> words_of(std::string_view text) {
  std::vector<std::string_view> out;
  for (size_t i = 0; i < text.size();) {
    const char c = text[i];
    if (c == '/' && i + 1 < text.size() && (text[i + 1] == '/' || text[i + 1] == '*')) {
      const bool line = text[i + 1] == '/';
      const size_t end = line ? text.find('\n', i) : text.find("*/", i + 2);
      i = end == std::string_view::npos ? text.size() : end + (line ? 1 : 2);
    } else if (static_cast<unsigned char>(c) <= ' ') {
      ++i;
    } else if (c == '{' || c == '}') {
      out.push_back(text.substr(i++, 1));
    } else if (c == '"') {
      const size_t end = std::min(text.find('"', i + 1), text.size());
      out.push_back(text.substr(i, end - i));
      i = end + 1;
    } else {
      const size_t from = i;
      while (i < text.size() && static_cast<unsigned char>(text[i]) > ' ' && text[i] != '{' &&
             text[i] != '}')
        ++i;
      out.push_back(text.substr(from, i - from));
    }
  }
  return out;
}

std::map<std::string_view, Scripted> read_script(std::string_view text) {
  std::map<std::string_view, Scripted> out;
  int depth = 0;
  std::string_view piece, event, last;
  for (const std::string_view word : words_of(text)) {
    if (word == "{") {
      if (depth == 0) piece = last;
      ++depth;
      last = {};
      continue;
    }
    if (word == "}") {
      depth = std::max(depth - 1, 0);
      event = {};
      continue;
    }
    if (depth == 1 && event.empty()) event = word;  // an event's name; what follows it narrows it
    if (depth == 2) {
      Scripted& s = out[piece];
      s.taken = s.taken || (event == "spawn" && word == "remove");
      s.moves = s.moves || word == "gotomarker" || word == "faceangles";
    }
    last = word;
  }
  return out;
}

// The keys a class of the other games reads, all a rewritten thing keeps.
EntityBlock as(std::string_view cls, const EntityBlock& b, std::span<const std::string_view> keys) {
  EntityBlock out;
  out.pairs.emplace_back("classname", std::string(cls));
  for (const std::string_view key : keys)
    if (const std::string* v = find_value(b, key)) out.pairs.emplace_back(std::string(key), *v);
  return out;
}
EntityBlock as(std::string_view cls, const EntityBlock& b,
               std::initializer_list<std::string_view> keys) {
  return as(cls, b, std::span<const std::string_view>(keys.begin(), keys.size()));
}

bool starts_with_any(std::string_view s, std::initializer_list<std::string_view> prefixes) {
  return std::any_of(prefixes.begin(), prefixes.end(),
                     [&](std::string_view p) { return s.starts_with(p); });
}

constexpr float kPane = 8;           // what is no thicker is a pane, a board or a curtain
constexpr float kSameStart = 40;     // two starts nearer each other are one
constexpr size_t kMostStarts = 16;   // of a campaign map
constexpr float kFeetBelow = 24;     // a player's feet under his origin
constexpr float kItemHalf = 15;      // an item's floor under its origin
constexpr int32_t kChargeOnly = 64;  // a `func_explosive` nothing but a planted charge breaks
constexpr int32_t kSolidPiece = 2;   // a `script_mover` that stops what runs into it

struct Rewrite {
  const RtcwMapText& text;
  const ge::brush::Map& map;
  std::string_view host;
  std::map<std::string_view, Scripted> script;
  std::vector<EntityBlock> out{};
  std::vector<EntityBlock> starts{};  // everyone's
  std::vector<EntityBlock> posts{};   // where the campaign's soldiers stand
  bool items = false;

  Scripted scripted(const EntityBlock& b) const {
    const auto at = script.find(value_of(b, "scriptname"));
    return at != script.end() ? at->second : Scripted{};
  }

  void breakable(const EntityBlock& b) {
    const ge::brush::Model* m = model_of(b, map);
    if (m == nullptr || (flags_of(b) & (1 | kChargeOnly)) != 0 || number_of(b, "health") <= 0 ||
        find_value(b, "model2") != nullptr)
      return;
    if (host == "q2") {
      out.push_back(as("func_explosive", b, {"model", "health", "mass", "dmg", "target"}));
      return;
    }
    const float thin =
        std::min({m->maxs[0] - m->mins[0], m->maxs[1] - m->mins[1], m->maxs[2] - m->mins[2]});
    if (thin > kPane) out.push_back(as("func_static", b, {"model"}));
  }

  void read(const EntityBlock& b) {
    const std::string_view cls = value_of(b, "classname");
    if (cls == "worldspawn") {
      EntityBlock world = b;
      std::erase_if(world.pairs, [](const auto& pair) { return pair.first == "spawnflags"; });
      out.push_back(std::move(world));
    } else if (cls == "info_player_start") {
      out.push_back(as(cls, b, {"origin", "angle", "angles"}));
    } else if (starts_with_any(cls,
                               {"team_CTF_redspawn", "team_CTF_bluespawn", "team_CTF_redplayer",
                                "team_CTF_blueplayer", "info_player_deathmatch"})) {
      const Point at = origin_of(b);
      const bool had = std::any_of(starts.begin(), starts.end(), [&](const EntityBlock& s) {
        return apart(origin_of(s), at) < kSameStart * kSameStart;
      });
      if (!had) starts.push_back(as("info_player_deathmatch", b, {"origin", "angle", "angles"}));
    } else if (cls.starts_with("ai_")) {
      if (cls != "ai_marker" && cls != "ai_trigger" && cls != "ai_effect")
        posts.push_back(as("info_player_deathmatch", b, {"origin", "angle", "angles"}));
    } else if (cls == "info_player_intermission" || cls == "info_notnull" || cls == "info_null") {
      // A place looked at: kept when something left looks there.
      out.push_back(as(cls == "info_null" ? "info_notnull" : cls, b,
                       {"origin", "angle", "angles", "target", "targetname"}));
    } else if (starts_with_any(cls, {"weapon_", "ammo_", "item_", "key_", "holdable_"})) {
      out.push_back(as(cls, b, {"origin", "angle", "spawnflags"}));
      items = true;
    } else if (model_of(b, map) != nullptr) {
      brush_thing(cls, b);
    } else if (cls == "target_relay") {
      out.push_back(as(cls, b, {"targetname", "target"}));
    } else if (cls == "target_delay") {
      out.push_back(as(cls, b, {"targetname", "target", "wait", "delay"}));
    }
  }

  void brush_thing(std::string_view cls, const EntityBlock& b) {
    const int32_t flags = flags_of(b);
    const Scripted s = scripted(b);
    if (s.taken) return;
    if (cls == "func_door") {
      EntityBlock door =
          as(cls, b,
             {"model", "angle", "angles", "speed", "wait", "lip", "dmg", "team", "targetname"});
      if ((flags & 1) != 0) door.pairs.emplace_back("spawnflags", "1");  // starts open
      if (find_value(b, "speed") == nullptr) door.pairs.emplace_back("speed", "100");
      out.push_back(std::move(door));
    } else if (cls == "func_door_rotating") {
      if (host != "q2") return;
      EntityBlock door =
          as(cls, b, {"model", "origin", "speed", "wait", "dmg", "team", "targetname"});
      door.pairs.emplace_back("distance", "90");
      out.push_back(std::move(door));
    } else if (cls == "func_button") {
      out.push_back(
          as(cls, b, {"model", "angle", "angles", "speed", "wait", "lip", "target", "targetname"}));
    } else if (cls == "func_invisible_user" || cls == "trigger_multiple") {
      if (cls == "trigger_multiple" && flags != 0) return;  // a side's, or the soldiers' own
      out.push_back(as("trigger_multiple", b, {"model", "target", "wait", "delay"}));
    } else if (cls == "trigger_once") {
      EntityBlock once = as("trigger_multiple", b, {"model", "target"});
      once.pairs.emplace_back("wait", "-1");
      out.push_back(std::move(once));
    } else if (cls == "trigger_hurt") {
      if ((flags & 1) == 0) out.push_back(as(cls, b, {"model", "dmg", "spawnflags"}));
    } else if (cls == "func_static" || cls == "func_leaky") {
      if ((flags & 1) == 0) out.push_back(as("func_static", b, {"model", "origin"}));  // 1: hidden
    } else if (cls == "func_rotating") {
      out.push_back(as(cls, b, {"model", "origin", "speed", "dmg", "spawnflags"}));
    } else if (cls == "script_mover") {
      if ((flags & kSolidPiece) != 0 && !s.moves && find_value(b, "model2") == nullptr)
        out.push_back(as("func_static", b, {"model", "origin"}));
    } else if (cls == "func_explosive") {
      breakable(b);
    }
  }

  // Whether something left calls `name` (or looks at it).
  bool called(std::string_view name) const {
    return !name.empty() && std::any_of(out.begin(), out.end(), [&](const EntityBlock& b) {
      return value_of(b, "target") == name;
    });
  }
  bool there(std::string_view name) const {
    return !name.empty() && std::any_of(out.begin(), out.end(), [&](const EntityBlock& b) {
      return value_of(b, "targetname") == name;
    });
  }

  // What calls nothing left goes, then what nothing calls: doors lose their names, the rest go.
  void tie_off() {
    for (size_t before = 0; before != out.size();) {
      before = out.size();
      std::erase_if(out, [&](const EntityBlock& b) {
        const std::string_view cls = value_of(b, "classname");
        const bool passes_on = cls == "target_relay" || cls == "target_delay";
        if (cls == "trigger_multiple" || passes_on)
          if (!there(value_of(b, "target"))) return true;
        if (passes_on || cls == "info_notnull") return !called(value_of(b, "targetname"));
        return false;
      });
    }
    for (EntityBlock& b : out)
      if (value_of(b, "classname") != "info_notnull" && !called(value_of(b, "targetname")))
        std::erase_if(b.pairs, [](const auto& pair) { return pair.first == "targetname"; });
  }

  // The campaign's: where a soldier stands with room for a player, the furthest from the rest
  // first.
  void starts_of_posts() {
    ge::brush::BrushTracer tracer(map);
    const float lo[3] = {-16, -16, -kFeetBelow}, hi[3] = {16, 16, 32};
    std::erase_if(posts, [&](const EntityBlock& b) {
      Point at = origin_of(b);
      at.at[2] += 1;
      return tracer.trace(at.at, at.at, lo, hi, 1 | 0x10000).start_solid;
    });
    std::vector<Point> had;
    for (const EntityBlock& b : out)
      if (value_of(b, "classname") == "info_player_start") {
        had.push_back(origin_of(b));
        starts.push_back(as("info_player_deathmatch", b, {"origin", "angle", "angles"}));
      }
    while (starts.size() < kMostStarts && !posts.empty()) {
      size_t best = 0;
      float best_by = -1;
      for (size_t i = 0; i < posts.size(); ++i) {
        float by = std::numeric_limits<float>::max();
        for (const Point& p : had) by = std::min(by, apart(p, origin_of(posts[i])));
        if (by > best_by) best = i, best_by = by;
      }
      if (best_by < kSameStart * kSameStart) break;
      had.push_back(origin_of(posts[best]));
      starts.push_back(std::move(posts[best]));
      posts.erase(posts.begin() + ptrdiff_t(best));
    }
  }

  void item(std::string_view cls, const float at[3]) {
    out.push_back({{{"classname", std::string(cls)}, {"origin", text_of(at)}}});
  }

  // A match map's set: its own rows, else a thing at every other start.
  void lay() {
    bool laid = false;
    for (const RtcwLaidItem& i : kRtcwLaidItems)
      if (i.map == text.name) {
        const float at[3] = {i.x, i.y, i.z + kItemHalf};
        item(i.class_name, at);
        laid = true;
      }
    if (laid || starts.size() < 4) return;
    std::vector<EntityBlock> kept;
    for (size_t i = 0; i < starts.size(); ++i) {
      if (i % 2 == 0) {
        kept.push_back(std::move(starts[i]));
        continue;
      }
      Point at = origin_of(starts[i]);
      at.at[2] += kItemHalf - kFeetBelow;
      item(kRtcwLaidKinds[i / 2 % std::size(kRtcwLaidKinds)].class_name, at.at);
    }
    starts = std::move(kept);
  }
};

}  // namespace

bool rtcw_map_entities(const RtcwMapText& text, const ge::brush::Map& map, std::string_view host,
                       std::string& out, std::string& error) {
  std::vector<EntityBlock> blocks;
  const std::string owned(text.entities);
  if (!ge::progs::parse_entity_text(owned.c_str(), blocks, error)) return false;
  Rewrite r{.text = text, .map = map, .host = host, .script = read_script(text.script)};
  for (const EntityBlock& b : blocks) r.read(b);
  r.tie_off();
  if (r.starts.empty())
    r.starts_of_posts();
  else  // a match map's one start for a player alone is its watchers'
    std::erase_if(r.out, [](const EntityBlock& b) {
      return value_of(b, "classname") == "info_player_start";
    });
  if (!r.items) r.lay();
  for (EntityBlock& b : r.starts) r.out.push_back(std::move(b));
  out.clear();
  for (const EntityBlock& b : r.out) {
    out += "{\n";
    for (const auto& [k, v] : b.pairs)
      out.append("\"").append(k).append("\" \"").append(v).append("\"\n");
    out += "}\n";
  }
  return true;
}

}  // namespace ge::classic
