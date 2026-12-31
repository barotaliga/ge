// Another game's map in a match of Return to Castle Wolfenstein (rtcw_foreign_map.hpp).
//
// ge:summary Another game's map for RtCW's match: classes, keys, starts split into sides, script
// ge:keywords rtcw foreign-map remix rewrite entity-text mover-defaults item-roles target_delay
// ge:keywords target_kill trigger_teleport func_train approach intermission-camera
// ge:skill shooter classic
// ge:test tests/rtcw_foreign_map_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_foreign_map.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <utility>
#include <vector>

#include "bsp/read.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/classic/hosted_movers.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_item_roles.hpp"
#include "shooters_edge/profiles/remix.hpp"

namespace shooters_edge::server {

namespace {

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sh = ge::shooter;

constexpr int32_t kNotInMatch = 0x800;  // Quake's and Quake II's flag: left out of a deathmatch
constexpr float kFalls = 800;           // units/s², where the map says nothing
constexpr const char* kNoise = "6";     // a sliding door's sounds, its hum as it runs among them

float number_or(const br::Entity& e, const std::string& key, float otherwise) {
  const std::string& text = e.get(key);
  return text.empty() ? otherwise : std::strtof(text.c_str(), nullptr);
}
// The same where a 0 written out means nothing was.
float some_or(const br::Entity& e, const std::string& key, float otherwise) {
  const float v = number_or(e, key, 0);
  return v == 0 ? otherwise : v;
}

sh::Vec3f vector_of(const std::string& text) {
  sh::Vec3f v;
  std::sscanf(text.c_str(), "%f %f %f", &v.x, &v.y, &v.z);
  return v;
}

std::string text_of(float v) {
  char text[32];
  std::snprintf(text, sizeof text, "%g", double(v));
  return text;
}
std::string text_of(sh::Vec3f v) { return text_of(v.x) + " " + text_of(v.y) + " " + text_of(v.z); }

// What a class's keys are where the map leaves them to its own game.
struct Usual {
  float speed, wait, lip;
};

struct Rewrite {
  const br::Map& map;
  std::string_view game;
  const std::vector<br::Entity>& all;
  float gravity = kFalls;
  bool capture = false;  // the map is laid out for two sides
  std::vector<br::Entity> made{};
  std::array<std::vector<const br::Entity*>, 2> sides{};
  std::vector<const br::Entity*> anyones{}, alone{}, cameras{};
  std::set<std::string> took_turns{};
  int chained = 0;

  bool q3() const { return game == "q3"; }

  br::Entity& put(std::string_view class_name) {
    made.push_back({{{"classname", std::string(class_name)}}});
    return made.back();
  }
  static void say(br::Entity& e, std::string_view key, std::string value) {
    if (!value.empty()) e.pairs.emplace_back(std::string(key), std::move(value));
  }
  static void copy(br::Entity& to, const br::Entity& from, std::string_view key) {
    say(to, key, from.get(std::string(key)));
  }
  // The brush model, place and names every thing of the map keeps.
  br::Entity& put_like(std::string_view class_name, const br::Entity& e) {
    br::Entity& to = put(class_name);
    for (const char* key : {"model", "origin", "targetname", "target", "message"}) copy(to, e, key);
    return to;
  }

  const br::Model* model_of(const br::Entity& e) const {
    const std::string& text = e.get("model");
    if (text.size() < 2 || text[0] != '*') return nullptr;
    const auto n = size_t(std::atoi(text.c_str() + 1));
    return n < map.models.size() ? &map.models[n] : nullptr;
  }

  bool left_out(const br::Entity& e, int32_t flags) const {
    if (!q3()) return (flags & kNotInMatch) != 0;
    if (std::atoi(e.get("notteam").c_str()) != 0) return true;
    const std::string& kinds = e.get("gametype");
    return !kinds.empty() && kinds.find(capture ? "ctf" : "team") == std::string::npos;
  }

  bool item(const br::Entity& e, const std::string& kind, int32_t flags) {
    const bool is_item = std::ranges::any_of(
        profiles::kItemPrefixes, [&](std::string_view p) { return kind.starts_with(p); });
    if (!is_item) return false;
    const gc::GameItems* from = profiles::game_items(game);
    std::string_view as =
        from ? gc::swap_item(*from, gc::kRtcwGameItems, kind, flags).becomes : std::string_view();
    // The older games' lightning gun has one kin here, whatever its role in each: what is held on
    // whoever is near.
    if (kind == "weapon_lightning") as = "weapon_flamethrower";
    if (as.empty()) return true;
    if (const std::string& turns = e.get_any_case("team"); !turns.empty())
      if (!took_turns.insert(turns).second) return true;
    sh::Vec3f at = vector_of(e.get("origin"));
    if (game == "q1") {  // its origin is a corner of the item, down on the floor
      const float* foot = profiles::item_foot(game, kind);
      at = at + sh::Vec3f{foot[0], foot[1], foot[2] + profiles::kFootLift};
    }
    constexpr int32_t kHangs = 1;  // Quake III Arena's and this game's
    br::Entity& to = put(as);
    say(to, "origin", text_of(at));
    if (q3() && (flags & kHangs) != 0) say(to, "spawnflags", "1");
    return true;
  }

  bool start(const br::Entity& e, const std::string& kind) {
    if (kind == "info_player_deathmatch") {
      anyones.push_back(&e);
    } else if (kind == "info_player_start") {
      alone.push_back(&e);
    } else if (kind == "info_player_intermission" || kind == "info_intermission") {
      cameras.push_back(&e);
    } else if (kind == "team_CTF_redplayer" || kind == "team_CTF_redspawn" ||
               kind == "info_player_team1") {
      sides[0].push_back(&e);
    } else if (kind == "team_CTF_blueplayer" || kind == "team_CTF_bluespawn" ||
               kind == "info_player_team2") {
      sides[1].push_back(&e);
    } else {
      return false;
    }
    return true;
  }

  static void face(br::Entity& to, const br::Entity& e) {
    copy(to, e, "angles");
    if (e.get("angles").empty()) copy(to, e, "angle");
  }

  // What a mover does as it opens: which way, how fast, for how long.
  static void run(br::Entity& to, const br::Entity& e, Usual usual, float faster = 1) {
    say(to, "speed", text_of(some_or(e, "speed", usual.speed) * faster));
    say(to, "wait", text_of(some_or(e, "wait", usual.wait)));
    say(to, "lip", text_of(number_or(e, "lip", usual.lip)));
  }

  // Bits of another game's flags as this game's.
  struct Bit {
    int32_t is, becomes;
  };
  static std::string flags_as(int32_t flags, std::initializer_list<Bit> bits) {
    int32_t out = 0;
    for (const Bit& b : bits) out |= (flags & b.is) != 0 ? b.becomes : 0;
    return out == 0 ? std::string() : std::to_string(out);
  }

  void opens_to_who_comes(br::Entity& to) const { say(to, "approach", q3() ? "thin" : "near"); }

  bool door(const br::Entity& e, const std::string& kind, int32_t flags) {
    if (kind == "func_door") {
      // Quake II's doors run twice as fast in a match.
      const Usual usual = q3() ? Usual{400, 2, 8} : Usual{100, 3, 8};
      br::Entity& to = put_like("func_door", e);
      face(to, e);
      run(to, e, usual, game == "q2" ? 2.0f : 1.0f);
      for (const char* key : {"health", "dmg"}) copy(to, e, key);
      say(to, "team", e.get_any_case("team"));
      say(to, "type", kNoise);
      say(to, "spawnflags", flags_as(flags, {{1, 1}, {4, 4}, {q3() ? 0 : 32, 2}}));
      if (e.get("health").empty()) opens_to_who_comes(to);
      return true;
    }
    if (kind == "func_door_rotating" && game == "q2") {
      const float degrees = some_or(e, "distance", 90), rate = some_or(e, "speed", 100);
      br::Entity& to = put_like("func_door_rotating", e);
      say(to, "degrees", text_of(degrees));
      say(to, "speed", text_of(std::fabs(degrees / rate) * 1000));  // its whole swing, in ms
      say(to, "wait", text_of(some_or(e, "wait", 3)));
      say(to, "team", e.get_any_case("team"));
      say(to, "spawnflags", flags_as(flags, {{2, 16}, {32, 2}, {64, 4}, {128, 8}}));
      opens_to_who_comes(to);
      return true;
    }
    if (kind == "func_button") {
      br::Entity& to = put_like("func_button", e);
      face(to, e);
      run(to, e, {40, game == "q2" ? 3.0f : 1.0f, 4});
      copy(to, e, "health");
      if (e.get("health").empty()) say(to, "spawnflags", "8");  // pressed by walking into it
      return true;
    }
    return false;
  }

  // A lift is a door drawn open that shuts downwards.
  void plat(const br::Entity& e) {
    const br::Model* box = model_of(e);
    if (box == nullptr) return;
    const float tall = box->maxs[2] - box->mins[2];
    const float travel = some_or(e, "height", tall - number_or(e, "lip", 8));
    br::Entity& to = put("func_door");
    copy(to, e, "model");
    copy(to, e, "origin");
    say(to, "angle", "-2");
    say(to, "spawnflags", "1");
    say(to, "speed", text_of(some_or(e, "speed", 200)));
    say(to, "wait", text_of(some_or(e, "wait", q3() ? 1.0f : 3.0f)));
    say(to, "lip", text_of(tall - travel));
    say(to, "type", kNoise);
    say(to, "approach", "lift");
  }

  bool moves(const br::Entity& e, const std::string& kind, int32_t flags) {
    if (kind == "func_plat") {
      plat(e);
    } else if (kind == "func_train") {
      br::Entity& to = put_like("func_train", e);
      say(to, "speed", text_of(some_or(e, "speed", 100)));
      // A train with a name waits for it, unless the map has it start.
      const bool waits = !q3() && !e.get("targetname").empty() && (game == "q1" || !(flags & 1));
      if (waits) say(to, "spawnflags", "1");
      // The older games lay the train's lowest corner on the path, not its middle.
      if (const br::Model* box = model_of(e); box != nullptr && !q3())
        say(to, "corner", text_of(sh::Vec3f{box->mins[0], box->mins[1], box->mins[2]}));
    } else if (kind == "path_corner") {
      br::Entity& to = put_like("path_corner", e);
      for (const char* key : {"wait", "speed"}) copy(to, e, key);
    } else if (kind == "func_bobbing" || kind == "func_pendulum") {
      br::Entity& to = put_like(kind, e);
      if (kind == "func_pendulum") face(to, e);
      for (const char* key : {"height", "speed", "phase", "dmg", "spawnflags"}) copy(to, e, key);
    } else if (kind == "func_rotating") {
      const bool starts = q3() || (flags & 1) != 0;
      const bool back = game == "q2" && (flags & 2) != 0;
      br::Entity& to = put_like("func_rotating", e);
      say(to, "speed", text_of(some_or(e, "speed", 100) * (back ? -1.0f : 1.0f)));
      say(to, "spawnflags", flags_as((flags & 12) | int32_t(starts), {{1, 1}, {4, 4}, {8, 8}}));
    } else {
      return false;
    }
    return true;
  }

  // The place a body thrown along the trigger's angle would be at the top of its flight.
  void pad(const br::Entity& e) {
    constexpr float kMostSpeed = 2000, kLeastLift = 100;
    const br::Model* box = model_of(e);
    if (box == nullptr) return;
    br::Entity& to = put_like("trigger_push", e);
    if (q3()) return;
    std::erase_if(to.pairs, [](const auto& p) { return p.first == "target"; });
    const float angle = number_or(e, "angle", 0);
    const float speed = std::min(some_or(e, "speed", 1000) * 10, kMostSpeed);
    sh::Vec3f way = sh::angle_vectors({0, angle, 0}).forward;
    if (const std::string& three = e.get("angles"); !three.empty())
      way = sh::angle_vectors(vector_of(three)).forward;
    else if (angle == -1)
      way = {0, 0, 1};
    if (angle == -2) return void(made.pop_back());
    sh::Vec3f throws = way * speed;
    throws.z = std::max(throws.z, kLeastLift);
    const float rise = throws.z / gravity;
    const sh::Vec3f middle{(box->mins[0] + box->maxs[0]) / 2, (box->mins[1] + box->maxs[1]) / 2,
                           (box->mins[2] + box->maxs[2]) / 2};
    const sh::Vec3f top = middle + vector_of(e.get("origin")) +
                          sh::Vec3f{throws.x * rise, throws.y * rise, throws.z * rise / 2};
    const std::string name = fresh_name();
    say(to, "target", name);
    br::Entity& aim = put("info_notnull");
    say(aim, "targetname", name);
    say(aim, "origin", text_of(top));
  }

  bool teleports(const br::Entity& e, const std::string& kind) {
    if (kind == "trigger_teleport") {
      br::Entity& to = put_like("trigger_teleport", e);
      std::erase_if(to.pairs, [](const auto& p) { return p.first == "targetname"; });
    } else if (kind == "misc_teleporter" && game == "q2") {
      // It has no brushes: a box above its disc.
      const sh::Vec3f at = vector_of(e.get("origin"));
      br::Entity& to = put("trigger_teleport");
      say(to, "mins", text_of(at + sh::Vec3f{-8, -8, 8}));
      say(to, "maxs", text_of(at + sh::Vec3f{8, 8, 24}));
      copy(to, e, "target");
    } else if (kind == "info_teleport_destination" || kind == "misc_teleporter_dest") {
      const float raised = game == "q1" ? 27.0f : game == "q2" ? 10.0f : 1.0f;
      br::Entity& to = put("misc_teleporter_dest");
      copy(to, e, "targetname");
      face(to, e);
      say(to, "origin", text_of(vector_of(e.get("origin")) + sh::Vec3f{0, 0, raised}));
    } else {
      return false;
    }
    return true;
  }

  bool triggers(const br::Entity& e, const std::string& kind, int32_t flags) {
    constexpr const char* kAnyBody = "1";
    if (kind == "trigger_multiple" || kind == "trigger_once") {
      constexpr int32_t kNotPlayers = 2;
      const bool only_named = game == "q2" && (flags & kNotPlayers) != 0;
      br::Entity& to = put_like(only_named ? "target_relay" : kind, e);
      if (only_named) return true;
      say(to, "spawnflags", kAnyBody);
      if (kind == "trigger_multiple")
        say(to, "wait", text_of(some_or(e, "wait", q3() ? 0.5f : 0.2f)));
    } else if (kind == "trigger_counter") {
      say(put_like("target_counter", e), "count", text_of(some_or(e, "count", 2)));
    } else if (kind == "trigger_relay" || kind == "target_relay") {
      put_like("target_relay", e);
    } else if (kind == "trigger_always") {
      put_like("trigger_always", e);
    } else if (kind == "target_delay") {
      br::Entity& to = put_like("target_delay", e);
      for (const char* key : {"wait", "delay", "random"}) copy(to, e, key);
    } else if (kind == "func_timer") {
      br::Entity& to = put_like("func_timer", e);
      for (const char* key : {"wait", "random"}) copy(to, e, key);
      if ((flags & 1) != 0) say(to, "spawnflags", "1");
    } else if (kind == "trigger_push") {
      pad(e);
    } else if (kind == "trigger_hurt") {
      constexpr int32_t kSlow = 16;  // once a second: how Quake's always hurt
      br::Entity& to = put_like("trigger_hurt", e);
      say(to, "dmg", text_of(some_or(e, "dmg", 5)));
      const int32_t kept = game == "q1" ? kSlow : (flags & (1 | kSlow));
      if (kept != 0) say(to, "spawnflags", std::to_string(kept));
    } else {
      return false;
    }
    return true;
  }

  // Brushes that only stand there, or break.
  void stands(const br::Entity& e, const std::string& kind, int32_t flags) {
    if (model_of(e) == nullptr || !kind.starts_with("func_")) return;
    // Quake's gates to other episodes and to its last boss, and what only kills when used.
    for (const std::string_view gone : {"func_episodegate", "func_bossgate", "func_door_secret",
                                        "func_killbox", "func_areaportal"})
      if (kind == gone) return;
    if (kind == "func_explosive") {
      br::Entity& to = put_like("func_explosive", e);
      const float health = some_or(e, "health", e.get("targetname").empty() ? 100.0f : 0.0f);
      say(to, "health", text_of(health));
      return;
    }
    br::Entity& to = put_like("func_static", e);
    // Quake II's wall that appears when it is used.
    if (kind == "func_wall" && game == "q2" && (flags & 1) != 0 && (flags & 4) == 0)
      say(to, "spawnflags", "1");
  }

  std::string fresh_name() { return "remix" + std::to_string(++chained); }

  // The two older games let anything wait before it uses what it names, or take things out of the
  // level: said by a delay and a kill of this game's, in between.
  void chain(size_t from, const br::Entity& e) {
    if (q3() || from >= made.size()) return;
    const float delay = number_or(e, "delay", 0);
    const std::string& kills = e.get("killtarget");
    if (delay <= 0 && kills.empty()) return;
    std::string goes_to = e.get("target");
    if (!kills.empty()) {
      const std::string both = fresh_name();
      if (!goes_to.empty()) link("target_relay", both, goes_to);
      link("target_kill", both, kills);
      goes_to = both;
    }
    if (delay > 0 && !goes_to.empty()) {
      const std::string later = fresh_name();
      say(link("target_delay", later, goes_to), "delay", text_of(delay));
      goes_to = later;
    }
    std::erase_if(made[from].pairs, [](const auto& p) { return p.first == "target"; });
    say(made[from], "target", goes_to);
  }
  br::Entity& link(std::string_view class_name, const std::string& name, const std::string& to) {
    br::Entity& e = put(class_name);
    say(e, "targetname", name);
    say(e, "target", to);
    return e;
  }

  void one(const br::Entity& e) {
    const std::string& kind = e.get("classname");
    const int32_t flags = std::atoi(e.get("spawnflags").c_str());
    if (left_out(e, flags)) return;
    const size_t from = made.size();
    if (kind == "worldspawn") {
      br::Entity& to = put(kind);
      copy(to, e, "message");
      copy(to, e, "gravity");
    } else if (kind == "info_notnull" || kind == "target_position" ||
               (q3() && kind == "target_location")) {
      put_like(kind, e);
    } else if (!item(e, kind, flags) && !start(e, kind) && !door(e, kind, flags) &&
               !moves(e, kind, flags) && !teleports(e, kind) && !triggers(e, kind, flags)) {
      stands(e, kind, flags);
    }
    const bool runs_itself = kind == "func_train" || kind == "path_corner";
    if (!runs_itself) chain(from, e);
  }

  // A door whose name nothing calls any more would never open: it opens to who comes near.
  void free_doors() {
    std::set<std::string> called;
    for (const br::Entity& e : made) called.insert(e.get("target"));
    for (br::Entity& e : made) {
      if (!e.get("classname").starts_with("func_door")) continue;
      const bool named = called.contains(e.get("targetname")) && !e.get("targetname").empty();
      std::erase_if(e.pairs,
                    [&](const auto& p) { return p.first == (named ? "approach" : "targetname"); });
    }
    // A team answers as one: where one of it waits for its name, all do.
    std::set<std::string> held;
    for (const br::Entity& e : made)
      if (!e.get("team").empty() && !e.get("targetname").empty()) held.insert(e.get("team"));
    for (br::Entity& e : made)
      if (held.contains(e.get("team")))
        std::erase_if(e.pairs, [](const auto& p) { return p.first == "approach"; });
  }

  // The starts for everyone, by which of the two farthest apart each is nearer to.
  void split() {
    const std::vector<const br::Entity*>& from = anyones.empty() ? alone : anyones;
    if (from.empty()) return;
    const auto at = [](const br::Entity* e) { return vector_of(e->get("origin")); };
    const auto apart = [&](const br::Entity* a, const br::Entity* b) {
      const sh::Vec3f d = at(a) - at(b);
      return sh::dot(d, d);
    };
    const br::Entity* ends[2] = {from.front(), from.front()};
    for (const br::Entity* a : from)
      for (const br::Entity* b : from)
        if (apart(a, b) > apart(ends[0], ends[1])) ends[0] = a, ends[1] = b;
    std::vector<const br::Entity*> row = from;
    std::ranges::stable_sort(
        row, {}, [&](const br::Entity* e) { return apart(e, ends[0]) - apart(e, ends[1]); });
    const size_t half = (row.size() + 1) / 2;
    sides[0].assign(row.begin(), row.begin() + std::ptrdiff_t(half));
    sides[1].assign(row.begin() + std::ptrdiff_t(half), row.end());
    if (sides[1].empty()) sides[1] = sides[0];
  }

  bool starts() {
    if (sides[0].empty() || sides[1].empty()) split();
    if (sides[0].empty()) return false;
    constexpr std::string_view kFirst[] = {"team_CTF_redplayer", "team_CTF_blueplayer"};
    constexpr std::string_view kLater[] = {"team_CTF_redspawn", "team_CTF_bluespawn"};
    constexpr const char* kTheirs = "3";  // a side has it now and never loses it
    for (const size_t side : {size_t(0), size_t(1)})
      for (const br::Entity* e : sides[side])
        for (const std::string_view as : {kFirst[side], kLater[side]}) {
          br::Entity& to = put(as);
          copy(to, *e, "origin");
          face(to, *e);
          if (as == kLater[side]) say(to, "spawnflags", kTheirs);
        }
    if (cameras.empty()) cameras.push_back(sides[0].front());
    // The end is watched from one of its own by the winners' side, the losers' and the watchers.
    for (const br::Entity* e : cameras)
      for (const char* whose : {"", "1", "2"}) {
        br::Entity& to = put("info_player_intermission");
        for (const char* key : {"origin", "target"}) copy(to, *e, key);
        if (const std::string& turned = e->get("mangle"); !turned.empty())
          say(to, "angles", turned);
        else
          face(to, *e);
        say(to, "spawnflags", whose);
      }
    return true;
  }
};

std::string whole_text(const std::vector<br::Entity>& all) {
  std::string out;
  for (const br::Entity& e : all) {
    out += "{\n";
    for (const auto& [key, value] : e.pairs)
      out.append("\"").append(key).append("\" \"").append(value).append("\"\n");
    out += "}\n";
  }
  return out;
}

// A map's words as a script may hold them between quotes.
std::string plain(std::string_view text) {
  std::string out;
  for (size_t i = 0; i < text.size(); ++i) {
    const bool breaks = text[i] == '\\' && i + 1 < text.size() && text[i + 1] == 'n';
    i += breaks ? 1 : 0;
    out += breaks || text[i] == '"' || text[i] == '\\' || text[i] < ' ' ? ' ' : text[i];
  }
  return out;
}

std::string script_for(std::string_view name, std::string_view message) {
  constexpr std::string_view kRest = R"(    wm_axis_respawntime 10
    wm_allied_respawntime 10
    wm_set_round_timelimit 10
  }
}
)";
  std::string out = "game_manager\n{\n  spawn\n  {\n    wm_mapdescription \"";
  out += plain(message.empty() ? name : message);
  out.append(": the side with the most kills when the time is up wins.\"\n").append(kRest);
  return out;
}

}  // namespace

bool rtcw_foreign_level(const br::Map& map, std::string_view game, std::string_view name,
                        RtcwForeignLevel& out, std::string& why) {
  out = {};
  if (profiles::game_items(game) == nullptr) {
    why = "it is of no game whose maps are known here";
    return false;
  }
  // Quake's touching doors joined and its flags sorted out, as for the other game of this family.
  std::string text;
  std::vector<br::Entity> all;
  if (!gc::hosted_movers(map.entity_text, map, game, "q3", text, why) ||
      !br::parse_entities(text, &all, &why))
    return false;
  Rewrite to{map, game, all};
  std::string message;
  for (const br::Entity& e : all) {
    const std::string& kind = e.get("classname");
    if (kind == "team_CTF_redflag") to.capture = true;
    if (kind != "worldspawn") continue;
    message = e.get("message");
    to.gravity = some_or(e, "gravity", kFalls);
  }
  for (const br::Entity& e : all) to.one(e);
  to.free_doors();
  if (!to.starts()) {
    why = "it has no place for a player to start from";
    return false;
  }
  br::Entity& manager = to.put("script_multiplayer");
  Rewrite::say(manager, "scriptname", "game_manager");
  out.entities = whole_text(to.made);
  out.script = script_for(name, message);
  return true;
}

}  // namespace shooters_edge::server
