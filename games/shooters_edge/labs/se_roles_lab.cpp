// The `se-roles` lab: who held what in a recorded team match, and the team's plan over time
// (shooterbots/roles.hpp): every player's track read off a multiview recording, the map's
// key items as the areas, each player's role every 0.5 s and each team's plan, as a table and a
// timeline. With no recording it runs a made-up match of two teams (the smoke).
//
// ge:summary Lab: players' roles (an area held, or roaming) and each team's plan off a recording
// ge:keywords lab roles holding area-held team-plan camp take free multiview timeline m82h
// ge:keywords item-clock strategy-rows
// ge:skill shooterbots labs
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bot/brain/match_strategy.hpp"
#include "bsp/read.hpp"
#include "core/num_text.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "shooterbots/net.hpp"
#include "shooterbots/net_view.hpp"
#include "shooterbots/roles.hpp"
#include "shooterbots/team_talk.hpp"
#include "shooterbots/where.hpp"
#include "shooters_edge/bots/talk.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/labs/move_study.hpp"

namespace {

namespace gl = ge::lab;
namespace sb = ge::shooterbots;
namespace sh = ge::shooter;
namespace cl = shooters_edge::client;
namespace la = shooters_edge::labs;
using ge::core::num::to_fixed;

constexpr double kStepS = 0.5;  // a role is read this often

// A name in the game's characters as plain text: the high (coloured) half folded down, the
// coloured digits to digits, anything else unprintable a dot.
std::string plain(const std::string& name) {
  std::string out;
  for (const char ch : name) {
    int c = static_cast<unsigned char>(ch) & 127;
    if (c >= 18 && c <= 27) c = '0' + c - 18;
    out += c >= 32 && c < 127 ? static_cast<char>(c) : '.';
  }
  return out;
}

struct Player {
  std::string name, team;  // plain text
  std::vector<sb::RolePoint> track;
  std::vector<sb::HeldArea> roles;
  std::vector<int32_t> frags;  // beside each track point
};

// The key items a team holds, by classname (Quake's; a map's own spawnflags aside).
const char* area_of(const std::string& classname, int spawnflags) {
  if (classname == "item_armorInv") return "ra";
  if (classname == "item_armor2") return "ya";
  if (classname == "weapon_rocketlauncher") return "rl";
  if (classname == "weapon_lightning") return "lg";
  if (classname == "item_artifact_super_damage") return "quad";
  if (classname == "item_artifact_invulnerability") return "pent";
  if (classname == "item_artifact_invisibility") return "ring";
  if (classname == "item_health" && (spawnflags & 2) != 0) return "mh";
  return nullptr;
}

std::vector<sb::KeyArea> key_areas(const std::string& entities) {
  std::vector<ge::bsp::Entity> list;
  std::string error;
  std::vector<sb::KeyArea> out;
  if (!ge::bsp::parse_entities(entities, &list, &error)) return out;
  std::map<std::string, int> seen;
  for (const ge::bsp::Entity& e : list) {
    const char* a = area_of(e.get("classname"), std::atoi(e.get("spawnflags").c_str()));
    if (a == nullptr) continue;
    float x = 0, y = 0, z = 0;
    if (std::sscanf(e.get("origin").c_str(), "%f %f %f", &x, &y, &z) != 3) continue;
    const int n = ++seen[a];
    out.push_back({n == 1 ? std::string(a) : std::string(a) + std::to_string(n), {x, y, z}});
  }
  return out;
}

// A made-up 4 on 4: red holds ra and rl, blue roams then all goes to quad.
void made_up(std::vector<Player>& players, std::vector<sb::KeyArea>& areas) {
  areas = {{"ra", {0, 0, 0}, 384}, {"rl", {2000, 0, 0}, 384}, {"quad", {1000, 1500, 0}, 384}};
  const auto pace = [](sh::Vec3f c, double t) {
    const double k = t - 4.0 * static_cast<int>(t / 4.0);
    return sh::Vec3f{c.x + static_cast<float>(k < 2 ? 100 * k : 400 - 100 * k), c.y, c.z};
  };
  for (int i = 0; i < 8; i++) {
    Player p;
    p.team = i < 4 ? "red" : "blue";
    p.name = p.team + std::to_string(i % 4 + 1);
    for (int s = 0; s <= 1200; s++) {
      const double t = s * 0.1;
      sh::Vec3f at;
      if (i < 2) {
        at = pace(areas[0].centre, t);
      } else if (i < 4) {
        at = i == 2 ? pace(areas[1].centre, t) : sh::Vec3f{static_cast<float>(300 * t), 800, 0};
      } else if (t < 60) {
        at = {static_cast<float>(3000 - 280 * (t - 10 * static_cast<int>(t / 10))), -900, 0};
      } else {
        at = pace(areas[2].centre, t);
      }
      p.track.push_back({t, at});
      p.frags.push_back(i < 4 ? static_cast<int32_t>(t / 20) : static_cast<int32_t>(t / 30));
    }
    players.push_back(std::move(p));
  }
}

// An area's kind: its name without the number a map's second one carries ("rl2": "rl").
std::string kind_of(const std::string& area) {
  std::string k = area;
  while (!k.empty() && k.back() >= '0' && k.back() <= '9') k.pop_back();
  return k;
}

// A team line as recorded: when, who typed it (plain text) and what (plain text).
struct Line {
  double t = 0;
  std::string speaker, text;
};

// The team lines in a frame's prints: "(name): text" at the chat level. A multiview recording
// carries a line once for each teammate it went to, so a repeat within a second is dropped.
void team_lines(const std::vector<cl::DemoPrint>& prints, double now, std::vector<Line>& out) {
  for (const cl::DemoPrint& p : prints) {
    if (p.level != 3 || p.text.size() < 4 || p.text[0] != '(') continue;
    const size_t close = p.text.find("): ");
    if (close == std::string::npos || close > 41) continue;
    Line l{now, plain(p.text.substr(1, close - 1)), plain(p.text.substr(close + 3))};
    while (!l.text.empty() && (l.text.back() == '.' || l.text.back() == ' ')) l.text.pop_back();
    const size_t from = l.text.find_first_not_of(". ");  // a bind's coloured lead-in
    l.text.erase(0, from == std::string::npos ? l.text.size() : from);
    bool seen = false;
    for (auto it = out.rbegin(); it != out.rend() && now - it->t < 1; ++it)
      seen = seen || (it->speaker == l.speaker && it->text == l.text);
    if (!seen) out.push_back(std::move(l));
  }
}

// The timed items whose clocks a strategy row carries, in its column order.
constexpr const char* kClockKinds[] = {"quad", "pent", "ra", "ya", "mh"};
constexpr size_t kClocks = std::size(kClockKinds);

// The timed item a team line's place names, as a clock's column (-1 none): the place word (else
// the item word) or one of its words is, or begins with, the item's word or a word people use for
// it ("rawater": the red armour's place, "mega"/"100h" the mega, "666" the pentagram).
int clock_of_said(const sb::Said& said) {
  static constexpr std::pair<std::string_view, int> kWords[] = {
      {"quad", 0}, {"pent", 1},   {"666", 1}, {"ra", 2},   {"red", 2},
      {"ya", 3},   {"yellow", 3}, {"mh", 4},  {"mega", 4}, {"100h", 4}};
  const std::string& text = said.loc.empty() ? said.item : said.loc;
  std::string word;
  for (size_t i = 0; i <= text.size(); i++) {
    const char c = i < text.size() ? text[i] : ' ';
    if (std::isalnum(static_cast<unsigned char>(c)) != 0) {
      word += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
      continue;
    }
    for (const auto& [w, k] : kWords)
      if (word.compare(0, w.size(), w) == 0) return k;
    word.clear();
  }
  return -1;
}

// The timed items' clocks at a moment: for each kind, the seconds since the map's last one of
// that kind was taken (0 while one stands, -1 when the map has none), off the recording's own
// entities: an item stands while an entity with a model is on its spot.
struct ItemClock {
  double t = 0;
  std::array<float, kClocks> gone{};
  std::vector<char> up;  // per key area: its item stands at this moment
};

// Is an entity with a model standing on the key area's spot (the item, dropped to the floor)?
bool item_stands(const cl::DemoState& s, const sb::KeyArea& a) {
  for (const cl::DemoEntity& e : s.entities) {
    if (!e.present || e.model == 0) continue;
    const float dx = e.origin.x - a.centre.x, dy = e.origin.y - a.centre.y;
    const float dz = e.origin.z - a.centre.z;
    if (dx * dx + dy * dy < 24 * 24 && dz < 16 && dz > -64) return true;
  }
  return false;
}

// A key item taken: which area's, when, and the side of the player nearest its spot then.
struct Pickup {
  double t = 0;
  size_t area = 0;
  std::string team;
};

bool from_recording(const std::string& path, const std::string& basedir, const std::string& game,
                    std::vector<Player>& players, std::vector<sb::KeyArea>& areas, std::string& map,
                    std::vector<Line>& lines, std::vector<ItemClock>& clocks,
                    std::vector<Pickup>& pickups, std::string& error) {
  map.clear();
  cl::SearchPath files;
  if (!cl::open_game_dir(basedir, game, files, error)) return false;
  // The map's key areas, once its name is known (the first frame); each one's time taken.
  const auto load_areas = [&](const std::string& name) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bsp = cl::find_file(files, "maps/" + name + ".bsp", store);
    std::unique_ptr<cl::LoadedMap> loaded =
        bsp.empty() ? nullptr : cl::map_from_bytes(bsp, name, error);
    if (!loaded) {
      error = "no maps/" + name + ".bsp under " + basedir + (error.empty() ? "" : ": " + error);
      return false;
    }
    areas = key_areas(loaded->spec.entities);
    return true;
  };
  std::vector<double> taken;  // by area: when its item went (-1 standing)
  std::vector<uint8_t> bytes = la::read_whole(path);
  if (bytes.empty()) {
    error = "cannot read " + path;
    return false;
  }
  cl::Timedemo t;
  t.hear = true;  // the frames' prints, for the team lines
  if (!cl::open_demo(std::move(bytes), t.demo, error)) return false;
  const cl::DemoState& s = t.demo.state;
  std::array<int, 32> index{};
  index.fill(-1);
  double next = 0;
  for (;;) {
    const cl::TimedemoStep st = cl::timedemo_step(t, error);
    if (st == cl::TimedemoStep::error) return false;
    if (st == cl::TimedemoStep::end) break;
    if (map.empty() && !s.map.empty()) {
      map = s.map;
      if (!load_areas(map)) return false;
      taken.assign(areas.size(), -1);
    }
    if (s.map != map) break;  // the first level only
    const double now = t.timeline.t;
    team_lines(t.heard.prints, now, lines);
    t.heard.clear();
    if (now < next || s.intermission || s.paused) continue;
    next = now + 0.1;
    ItemClock clock{now, {}, {}};
    clock.gone.fill(-1);
    clock.up.assign(areas.size(), 0);
    for (size_t a = 0; a < areas.size(); a++) {
      const bool stands = item_stands(s, areas[a]);
      clock.up[a] = stands ? 1 : 0;
      if (stands) taken[a] = -1;
      if (!stands && taken[a] < 0) {
        taken[a] = now;
        // Its taker: the living player nearest the spot (within reach of a pickup's box).
        float best = 96 * 96;
        int who = -1;
        for (size_t k = 0; k < s.players.size() && k < 32; k++) {
          const cl::DemoEntity& q = s.players[k];
          if (!q.present || s.spectator[k] || q.dead || s.names[k].empty()) continue;
          const sh::Vec3f d = q.origin - areas[a].centre;
          if (const float dd = sh::dot(d, d); dd < best) {
            best = dd;
            who = static_cast<int>(k);
          }
        }
        if (who >= 0) {
          const auto k = static_cast<size_t>(who);
          pickups.push_back({now, a, s.teams[k].empty() ? plain(s.names[k]) : plain(s.teams[k])});
        }
      }
      const std::string kind = kind_of(areas[a].name);
      for (size_t c = 0; c < kClocks; c++) {
        if (kind != kClockKinds[c]) continue;
        const float gone = stands ? 0.0f : static_cast<float>(now - taken[a]);
        clock.gone[c] = clock.gone[c] < 0 ? gone : std::min(clock.gone[c], gone);
      }
    }
    clocks.push_back(clock);
    for (size_t k = 0; k < s.players.size() && k < 32; k++) {
      const cl::DemoEntity& p = s.players[k];
      if (!p.present || s.spectator[k] || p.dead || s.names[k].empty()) continue;
      const std::string name = plain(s.names[k]);
      // A duel's sides are its two players: no team, the player's name stands for one.
      const std::string team = s.teams[k].empty() ? name : plain(s.teams[k]);
      if (index[k] < 0 || players[static_cast<size_t>(index[k])].name != name) {
        index[k] = -1;
        for (size_t j = 0; j < players.size(); j++)
          if (players[j].name == name) index[k] = static_cast<int>(j);
        if (index[k] < 0) {
          players.push_back({name, team, {}, {}, {}});
          index[k] = static_cast<int>(players.size()) - 1;
        }
      }
      players[static_cast<size_t>(index[k])].track.push_back({now, p.origin, s.frags[k]});
      players[static_cast<size_t>(index[k])].frags.push_back(s.frags[k]);
    }
  }
  if (map.empty()) {
    error = path + " holds no level";
    return false;
  }
  return true;
}

const gl::Rgba kColours[] = {{196, 72, 60, 255},   {222, 170, 40, 255}, {64, 120, 200, 255},
                             {150, 90, 190, 255},  {60, 160, 110, 255}, {230, 120, 40, 255},
                             {110, 110, 110, 255}, {40, 170, 190, 255}};

void run(gl::Lab& lab) {
  const std::string demo = lab.arg("demo");
  sb::RoleRules rules;
  rules.window_s = std::atof(lab.arg("window").c_str());
  rules.hold_share = std::atof(lab.arg("share").c_str());
  rules.hold_speed = static_cast<float>(std::atof(lab.arg("speed").c_str()));
  rules.hold_drift = static_cast<float>(std::atof(lab.arg("drift").c_str()));
  rules.hold_kills = std::atoi(lab.arg("kills").c_str());
  const float radius = static_cast<float>(std::atof(lab.arg("radius").c_str()));
  std::vector<Player> players;
  std::vector<sb::KeyArea> areas;
  std::string map = "made-up", error;
  std::vector<Line> lines;
  std::vector<ItemClock> clocks;
  std::vector<Pickup> pickups;
  if (demo.empty()) {
    made_up(players, areas);
  } else if (!from_recording(demo, lab.arg("basedir"), lab.arg("game"), players, areas, map, lines,
                             clocks, pickups, error)) {
    lab.fail("se-roles: " + error,
             "next: pass --demo=<a multiview recording> --basedir=<the folder holding id1>");
    return;
  }
  for (sb::KeyArea& a : areas) a.radius = radius;
  if (areas.empty()) {
    lab.fail("se-roles: the map " + map + " has none of the key items",
             "next: try a deathmatch map with armour, a launcher or quad");
    return;
  }
  double end = 0;
  for (Player& p : players) {
    p.roles = sb::player_roles(p.track, areas, rules);
    if (!p.track.empty()) end = std::max(end, p.track.back().t);
  }
  std::sort(players.begin(), players.end(), [](const Player& a, const Player& b) {
    return a.team != b.team ? a.team < b.team : a.name < b.name;
  });
  // Each player's role at time t: the last point at or before it (roaming when unseen).
  const auto role_at = [](const Player& p, double t) {
    const auto it = std::upper_bound(p.track.begin(), p.track.end(), t,
                                     [](double v, const sb::RolePoint& q) { return v < q.t; });
    if (it == p.track.begin()) return -2;  // not seen yet
    const size_t i = static_cast<size_t>(it - p.track.begin()) - 1;
    return t - p.track[i].t > 2 ? -2 : p.roles[i];
  };
  std::vector<std::string> teams;
  for (const Player& p : players)
    if (std::find(teams.begin(), teams.end(), p.team) == teams.end()) teams.push_back(p.team);

  gl::LabTable t{"who held what on " + map + " (share of the time seen)", {"player", "team"}, {}};
  for (const sb::KeyArea& a : areas) t.columns.push_back(a.name);
  t.columns.push_back("roaming");
  int held_total = 0, seen_total = 0;
  for (const Player& p : players) {
    std::vector<int> count(areas.size() + 1, 0);
    int seen = 0;
    for (int step = 0; step * kStepS <= end; step++) {
      const double x = step * kStepS;
      const int r = role_at(p, x);
      if (r == -2) continue;
      seen++;
      count[r < 0 ? areas.size() : static_cast<size_t>(r)]++;
    }
    std::vector<std::string> row = {p.name, p.team};
    for (int c : count) row.push_back(to_fixed(seen > 0 ? 100.0 * c / seen : 0, 0) + "%");
    t.rows.push_back(row);
    held_total += seen - count.back();
    seen_total += seen;
  }
  lab.table(t);
  gl::LabTable plans{"each team's plan on " + map + " (share of the match)",
                     {"team", "free", "take", "camp", "most held"},
                     {}};
  std::vector<std::vector<sb::TeamPlan>> by_team(teams.size());
  for (size_t ti = 0; ti < teams.size(); ti++) {
    int counts[3] = {0, 0, 0}, n = 0;
    std::map<std::string, int> what;
    for (int step = 0; step * kStepS <= end; step++) {
      const double x = step * kStepS;
      std::vector<sb::HeldArea> roles;
      for (const Player& p : players)
        if (p.team == teams[ti]) {
          const int r = role_at(p, x);
          roles.push_back(r < 0 ? -1 : r);
        }
      const sb::TeamPlan plan = sb::team_plan(roles, static_cast<int>(areas.size()));
      by_team[ti].push_back(plan);
      n++;
      if (plan.plan == sb::Plan::take) {
        counts[1]++;
        what["take " + areas[static_cast<size_t>(plan.area)].name]++;
      } else if (plan.plan == sb::Plan::camp) {
        counts[2]++;
        std::string a = areas[static_cast<size_t>(plan.area)].name,
                    b = areas[static_cast<size_t>(plan.area2)].name;
        if (b < a) std::swap(a, b);
        what["camp " + a.append("+").append(b)]++;
      } else {
        counts[0]++;
      }
    }
    std::string best = "-";
    int best_n = 0;
    for (const auto& [k, v] : what)
      if (v > best_n) best = k, best_n = v;
    plans.rows.push_back({teams[ti], to_fixed(100.0 * counts[0] / std::max(n, 1), 0) + "%",
                          to_fixed(100.0 * counts[1] / std::max(n, 1), 0) + "%",
                          to_fixed(100.0 * counts[2] / std::max(n, 1), 0) + "%", best});
  }
  lab.table(plans);
  // THE MATCH STRATEGY each side followed (match_strategy.hpp), when two sides play: its control
  // (its share of the held key areas) and frags every step, labelled by the minute ahead.
  std::vector<std::vector<sb::MatchStrategy>> strategies(teams.size());
  std::vector<std::vector<sb::SideMoment>> sides(teams.size());
  if (teams.size() == 2) {
    // A player's frags at time t: the last known (dead players are not in the track).
    const auto frags_at = [](const Player& p, double when) {
      const auto it = std::upper_bound(p.track.begin(), p.track.end(), when,
                                       [](double v, const sb::RolePoint& q) { return v < q.t; });
      return it == p.track.begin() ? 0 : p.frags[static_cast<size_t>(it - p.track.begin()) - 1];
    };
    for (int step = 0; step * kStepS <= end; step++) {
      const double x = step * kStepS;
      std::vector<std::vector<bool>> held(2, std::vector<bool>(areas.size(), false));
      int32_t frags[2] = {0, 0};
      for (const Player& p : players) {
        const size_t ti = p.team == teams[0] ? 0 : 1;
        const int r = role_at(p, x);
        if (r >= 0) held[ti][static_cast<size_t>(r)] = true;
        frags[ti] += frags_at(p, x);
      }
      int count[2] = {0, 0};
      for (size_t ti = 0; ti < 2; ti++)
        for (const bool h : held[ti]) count[ti] += h ? 1 : 0;
      for (size_t ti = 0; ti < 2; ti++) {
        const int all = count[0] + count[1];
        sides[ti].push_back(
            {x, all > 0 ? static_cast<float>(count[ti]) / static_cast<float>(all) : 0.5f,
             frags[ti]});
      }
    }
    for (size_t ti = 0; ti < 2; ti++)
      strategies[ti] = sb::match_strategies(sides[ti], sides[1 - ti]);
    gl::LabTable st{
        "each side's match strategy on " + map + " (share of the moments with a minute after them)",
        {"side", "hold", "retake", "trade", "give", "control"},
        {}};
    int labelled = 0;
    for (size_t ti = 0; ti < 2; ti++) {
      int counts[sb::kMatchStrategies] = {}, n = 0;
      double control = 0;
      for (size_t i = 0; i < strategies[ti].size(); i++) {
        control += sides[ti][i].control;
        if (strategies[ti][i] == sb::MatchStrategy::none) continue;
        counts[static_cast<int>(strategies[ti][i])]++;
        n++;
      }
      labelled += n;
      std::vector<std::string> row = {teams[ti]};
      for (int c : counts) row.push_back(to_fixed(100.0 * c / std::max(n, 1), 0) + "%");
      row.push_back(to_fixed(100.0 * control /
                                 static_cast<double>(std::max<size_t>(strategies[ti].size(), 1)),
                             0) +
                    "%");
      st.rows.push_back(row);
    }
    lab.table(st);
    lab.metric("strategy-moments", static_cast<double>(labelled), "count");
    // STRATEGY ROWS (`--strategy-rows`): every labelled moment of each side, what a strategy head
    // would see then and the label. Columns: map, side, t, the side's size, time left (to the
    // recording's end) in s, its lead in frags, its control, its plan (0 free, 1 take, 2 camp), the
    // label (0 hold, 1 retake, 2 trade, 3 give); then what its members last typed, as the bot's
    // view keeps it (`net_hear`): the alarm (0 none or stale past 30 s, 1 danger, 2 enemy, 3 safe,
    // 4 coming), the status's health and armour (-1 none or stale), the seconds since the side
    // last typed (-1 never); then the timed items' clocks off the recording (`ItemClock`: quad,
    // pent, ra, ya, mh, each the seconds since taken, 0 standing, -1 none on the map). Typed
    // timers are left out: 52 of 37,284 real team lines are one.
    if (const std::string path = lab.arg("strategy-rows"); !path.empty()) {
      const auto side_of = [&](const std::string& speaker) -> int {
        for (const Player& p : players)
          if (p.name == speaker) return p.team == teams[0] ? 0 : 1;
        return -1;
      };
      std::FILE* f = std::fopen(path.c_str(), "a");
      if (f == nullptr) {
        lab.fail("se-roles: cannot write " + path, "next: pass --strategy-rows=<a writable file>");
        return;
      }
      for (size_t ti = 0; ti < 2; ti++) {
        int size = 0;
        for (const Player& p : players) size += p.team == teams[ti] ? 1 : 0;
        sb::NetTalk talk;
        double last_line = -1;
        size_t next_line = 0;
        for (size_t i = 0; i < strategies[ti].size(); i++) {
          const sb::SideMoment& m = sides[ti][i];
          for (; next_line < lines.size() && lines[next_line].t <= m.t; next_line++) {
            const Line& l = lines[next_line];
            if (side_of(l.speaker) != static_cast<int>(ti)) continue;
            sb::net_hear(talk, shooters_edge::bots::parse_say(l.text), l.t);
            last_line = l.t;
          }
          if (strategies[ti][i] == sb::MatchStrategy::none) continue;
          const sb::Plan plan = i < by_team[ti].size() ? by_team[ti][i].plan : sb::Plan::free;
          const int plan_kind = plan == sb::Plan::take ? 1 : plan == sb::Plan::camp ? 2 : 0;
          const auto fresh = [&](double at, double within) { return at >= 0 && m.t - at < within; };
          const int alarm =
              fresh(talk.alarm_t, sb::kNetTalkFreshS) ? static_cast<int>(talk.alarm) : 0;
          const bool status = fresh(talk.status_t, sb::kNetTalkFreshS);
          std::fprintf(
              f, "%s\t%s\t%s\t%d\t%s\t%d\t%s\t%d\t%d\t%d\t%d\t%d\t%s", map.c_str(),
              teams[ti].c_str(), to_fixed(m.t, 1).c_str(), size, to_fixed(end - m.t, 1).c_str(),
              m.frags - sides[1 - ti][i].frags, to_fixed(m.control, 3).c_str(), plan_kind,
              static_cast<int>(strategies[ti][i]), alarm, status ? talk.health : -1,
              status ? talk.armour : -1, to_fixed(last_line < 0 ? -1 : m.t - last_line, 1).c_str());
          // The clocks at the moment: the last kept at or before it.
          const auto at = std::upper_bound(clocks.begin(), clocks.end(), m.t,
                                           [](double v, const ItemClock& c) { return v < c.t; });
          for (size_t c = 0; c < kClocks; c++) {
            const float gone = at == clocks.begin() ? -1.0f : std::prev(at)->gone[c];
            std::fprintf(f, "\t%s", to_fixed(static_cast<double>(gone), 1).c_str());
          }
          std::fputc('\n', f);
        }
      }
      std::fclose(f);
    }
  }
  // WHAT PLAYERS TYPED AGAINST WHAT WAS READ: a line saying where its speaker is ("ra safe",
  // "@ quad", "took mega") names an item; was he read as holding an area of that kind then, near
  // one at all, holding another, or roaming? A typed plan is held against the team's read plan
  // 15 s later.
  const auto player_of = [&](const std::string& name) -> const Player* {
    for (const Player& p : players)
      if (p.name == name) return &p;
    return nullptr;
  };
  const auto near_kind = [&](const Player& p, double tt, const std::string& kind) {
    const auto it = std::upper_bound(p.track.begin(), p.track.end(), tt,
                                     [](double v, const sb::RolePoint& q) { return v < q.t; });
    if (it == p.track.begin()) return false;
    const sh::Vec3f o = (it - 1)->origin;
    for (const sb::KeyArea& a : areas) {
      const sh::Vec3f d = o - a.centre;
      if (kind_of(a.name) == kind && sh::dot(d, d) <= a.radius * a.radius) return true;
    }
    return false;
  };
  // [0] "took X" (a pickup on the way), [1] a report or "X safe" (where he stays); each: held
  // there, near only, held elsewhere, roaming, unseen.
  int typed[2][5] = {};
  int plans_typed = 0, plans_kept = 0;
  std::map<std::string, int> unread_places;
  for (const Line& l : lines) {
    const Player* p = player_of(l.speaker);
    const sb::Said said = shooters_edge::bots::parse_say(l.text);
    if (said.kind == sb::SayKind::plan && said.plan != sb::Plan::none && p != nullptr) {
      plans_typed++;
      std::vector<sb::HeldArea> roles;
      for (const Player& q : players)
        if (q.team == p->team) {
          const int r = role_at(q, l.t + 15);
          if (r != -2) roles.push_back(r);
        }
      plans_kept += sb::team_plan(roles, static_cast<int>(areas.size())).plan == said.plan;
      continue;
    }
    if (said.kind != sb::SayKind::report && said.kind != sb::SayKind::safe &&
        said.kind != sb::SayKind::took)
      continue;
    std::string kind = said.loc.empty() ? said.item : said.loc;
    bool known = false;
    for (const sb::KeyArea& a : areas) known = known || kind_of(a.name) == kind;
    if (!known) {
      if (!kind.empty()) unread_places[kind]++;
      continue;
    }
    int* row = typed[said.kind == sb::SayKind::took ? 0 : 1];
    const int r = p == nullptr ? -2 : role_at(*p, l.t);
    if (r == -2)
      row[4]++;
    else if (r >= 0 && kind_of(areas[static_cast<size_t>(r)].name) == kind)
      row[0]++;
    else if (near_kind(*p, l.t, kind))
      row[1]++;
    else
      row[r >= 0 ? 2 : 3]++;
  }
  const auto seen_of = [&](int k) { return typed[k][0] + typed[k][1] + typed[k][2] + typed[k][3]; };
  const auto pc = [](int a, int b) { return b > 0 ? to_fixed(100.0 * a / b, 0) + "%" : "-"; };
  gl::LabTable said_t{"where players said they were, against what was read (" +
                          std::to_string(lines.size()) + " team lines)",
                      {"read as", "\"safe\" or \"@\"", "share", "\"took\"", "share"},
                      {}};
  const char* const kRead[] = {"holding that item's area", "near it, not holding",
                               "holding another area", "roaming far from it"};
  for (int i = 0; i < 4; i++)
    said_t.rows.push_back({kRead[i], std::to_string(typed[1][i]), pc(typed[1][i], seen_of(1)),
                           std::to_string(typed[0][i]), pc(typed[0][i], seen_of(0))});
  said_t.rows.push_back({"typed plans kept 15 s on", std::to_string(plans_typed),
                         pc(plans_kept, plans_typed), "", ""});
  lab.table(said_t);
  lab.metric("team-lines", static_cast<double>(lines.size()), "count");
  const int stays = seen_of(1);
  lab.metric("said-held", stays > 0 ? static_cast<double>(typed[1][0]) / stays : 0, "share");
  lab.metric("said-near", stays > 0 ? static_cast<double>(typed[1][0] + typed[1][1]) / stays : 0,
             "share");
  // WHO TAKES THE KEY ITEMS (`--takes`): each key item kind's pickups by the side that won (more
  // frags at the end) and by the side that lost, a row per kind: map, kind, the winners' pickups,
  // the losers', the final lead, the players a side, then the seconds the winners and the losers
  // held its area (`player_roles`), then the same seconds counted only while its item stands or
  // comes back within 15 s (held at spawn time). The share the winners take, over many
  // recordings, says how much an item matters on a map (health, ammunition and the lesser
  // weapons are no key areas, so never counted).
  if (const std::string takes_path = lab.arg("takes");
      !takes_path.empty() && sides.size() == 2 && !sides[0].empty()) {
    const int lead = sides[0].back().frags - sides[1].back().frags;
    std::map<std::string, std::array<int, 2>> by_kind;  // [winners, losers]
    std::map<std::string, std::array<double, 2>> held;  // seconds its area was held, the same
    for (const Pickup& k : pickups) {
      if (lead == 0) break;
      const bool first = k.team == teams[0];
      if (!first && k.team != teams[1]) continue;
      by_kind[kind_of(areas[k.area].name)][first == (lead > 0) ? 0 : 1]++;
    }
    // Held at spawn time: the area's item stands, or comes back within 15 s (people take the
    // spot before the item returns). `next_up[a][j]`: the first clock at or after j it stands.
    std::map<std::string, std::array<double, 2>> held_hot;
    std::vector<std::vector<double>> next_up(areas.size());
    for (size_t a = 0; a < areas.size(); a++) {
      next_up[a].assign(clocks.size(), 1e9);
      for (size_t j = clocks.size(); j-- > 0;)
        next_up[a][j] = clocks[j].up[a] != 0    ? clocks[j].t
                        : j + 1 < clocks.size() ? next_up[a][j + 1]
                                                : 1e9;
    }
    for (const Player& p : players)
      for (size_t i = 1; i < p.track.size() && lead != 0; i++)
        if (const int r = p.roles[i]; r >= 0 && p.track[i].t - p.track[i - 1].t < 1) {
          const auto a = static_cast<size_t>(r);
          const std::string kind = kind_of(areas[a].name);
          const size_t side = (p.team == teams[0]) == (lead > 0) ? 0 : 1;
          const double dt = p.track[i].t - p.track[i - 1].t;
          held[kind][side] += dt;
          by_kind.try_emplace(kind, std::array<int, 2>{0, 0});
          const auto c = std::upper_bound(clocks.begin(), clocks.end(), p.track[i].t,
                                          [](double v, const ItemClock& k) { return v < k.t; });
          if (c == clocks.begin()) continue;
          const auto j = static_cast<size_t>(c - clocks.begin()) - 1;
          if (next_up[a][j] - clocks[j].t <= 15) held_hot[kind][side] += dt;
        }
    std::FILE* f = std::fopen(takes_path.c_str(), "a");
    if (f == nullptr) {
      lab.fail("se-roles: cannot write " + takes_path, "next: pass --takes=<a writable file>");
      return;
    }
    const size_t per_side = (players.size() + 1) / 2;
    for (const auto& [kind, n] : by_kind) {
      const std::array<double, 2> h = held[kind], hot = held_hot[kind];
      std::fprintf(f, "%s\t%s\t%d\t%d\t%d\t%zu\t%.1f\t%.1f\t%.1f\t%.1f\n", map.c_str(),
                   kind.c_str(), n[0], n[1], lead < 0 ? -lead : lead, per_side, h[0], h[1], hot[0],
                   hot[1]);
    }
    std::fclose(f);
    lab.metric("pickups", static_cast<double>(pickups.size()), "count");
  }
  // WHERE-TO-GO ROWS (`--rows`): every 0.5 s, each player's view of the key areas by kind and
  // the area kind he holds 10 s later, the example a "where to hold or go" head learns from. All
  // map-independent: by kind, never by place. Columns: map, player, t, then per kind (ra ya rl lg
  // quad pent ring mh) the distance to its nearest one over 2048 (2: none on the map), the
  // teammates holding one over 4 and whether he is within its radius; his own held kind (0..7,
  // 8 roaming), his team's plan (0 free, 1 take, 2 camp) and its first area's kind (8 none), then
  // the label: the kind held 10 s on (8 roaming); then the timed items' clocks at that moment
  // (quad, pent, ra, ya, mh: seconds since taken, 0 standing, -1 none on the map) and what his
  // teammates last said of each one's place within 30 s (`net_spot_of`: 0 nothing, 1 ours, 2
  // lost, 3 enemy there, 4 help wanted there, 5 a mate coming); then his side's lead in frags at
  // the end and what its lead gained over the next minute (a head weighted to winners reads them).
  if (const std::string rows_path = lab.arg("rows"); !rows_path.empty()) {
    struct SaidSpot {
      double t;
      std::string speaker;
      int clock, spot;
    };
    std::vector<SaidSpot> spoken;  // the lines that name a timed item's place, in time order
    for (const Line& l : lines) {
      const sb::Said said = shooters_edge::bots::parse_say(l.text);
      sb::NetTalk::Spot spot;
      if (const int c = clock_of_said(said); c >= 0 && sb::net_spot_of(said, spot))
        spoken.push_back({l.t, l.speaker, c, static_cast<int>(spot) + 1});
    }
    const auto team_of = [&](const std::string& name) -> const std::string* {
      for (const Player& q : players)
        if (q.name == name) return &q.team;
      return nullptr;
    };
    const auto kind_index = [&](int area) {
      return area < 0 ? sb::kWhereRoam
                      : sb::where_kind(kind_of(areas[static_cast<size_t>(area)].name));
    };
    // `--where-net`: a trained where head asked at every row, scored against its label.
    std::shared_ptr<const sb::Net> where_net;
    sb::NetScratch where_scratch;
    if (const std::string net_path = lab.arg("where-net"); !net_path.empty()) {
      std::string why;
      where_net = sb::where_net_load(net_path, why);
      if (!where_net) {
        lab.fail("se-roles: " + why, "next: pass --where-net=<a .genet where_train.py wrote>");
        return;
      }
    }
    const bool asking = where_net != nullptr;
    std::FILE* f = std::fopen(rows_path.c_str(), "a");
    if (f == nullptr) {
      lab.fail("se-roles: cannot write " + rows_path, "next: pass --rows=<a writable file>");
      return;
    }
    int written = 0, right = 0, moved = 0, moved_right = 0;
    for (const Player& p : players)
      for (size_t i = 0; i < p.track.size(); i += 5) {  // the track is sampled every 0.1 s
        const double now = p.track[i].t;
        const int later = role_at(p, now + 10);
        if (later == -2 || p.roles[i] == -2) continue;
        const sh::Vec3f o = p.track[i].origin;
        std::string row = map + "\t" + p.name + "\t" + to_fixed(now, 1);
        std::vector<sb::HeldArea> team;
        sb::WhereSeen seen;
        for (const Player& q : players)
          if (q.team == p.team) {
            const int r = role_at(q, now);
            if (r == -2) continue;
            team.push_back(r);
            if (const int k = kind_index(r); &q != &p && k < sb::kWhereKinds)
              seen.mates[static_cast<size_t>(k)]++;
          }
        seen.distance.fill(-1);
        for (const sb::KeyArea& a : areas) {
          const int k = sb::where_kind(kind_of(a.name));
          if (k >= sb::kWhereKinds) continue;
          const auto kk = static_cast<size_t>(k);
          const float d = sh::length(o - a.centre);
          if (seen.distance[kk] < 0 || d < seen.distance[kk]) seen.distance[kk] = d;
          seen.within[kk] = seen.within[kk] || d <= a.radius;
        }
        for (size_t k = 0; k < sb::kWhereKinds; k++)
          row += "\t" + to_fixed(seen.distance[k] < 0 ? 2.0 : seen.distance[k] / 2048.0, 3) + "\t" +
                 to_fixed(seen.mates[k] / 4.0, 2) + "\t" + (seen.within[k] ? "1" : "0");
        const sb::TeamPlan plan = sb::team_plan(team, static_cast<int>(areas.size()));
        seen.held = kind_index(p.roles[i]);
        seen.plan = plan.plan == sb::Plan::take ? 1 : plan.plan == sb::Plan::camp ? 2 : 0;
        seen.plan_kind = kind_index(plan.area);
        const int label = kind_index(later);
        row += "\t" + std::to_string(seen.held) + "\t" + std::to_string(seen.plan) + "\t" +
               std::to_string(seen.plan_kind) + "\t" + std::to_string(label);
        if (asking) {
          const int pick = sb::where_pick(*where_net, seen, where_scratch);
          right += pick == label ? 1 : 0;
          if (label != seen.held) {
            moved++;
            moved_right += pick == label ? 1 : 0;
          }
        }
        const auto at = std::upper_bound(clocks.begin(), clocks.end(), now,
                                         [](double v, const ItemClock& c) { return v < c.t; });
        for (size_t c = 0; c < kClocks; c++)
          row += "\t" + to_fixed(at == clocks.begin() ? -1.0 : std::prev(at)->gone[c], 1);
        std::array<int, kClocks> said{};
        for (const SaidSpot& l : spoken) {
          if (l.t > now) break;
          const std::string* side = team_of(l.speaker);
          if (now - l.t < sb::kNetTalkFreshS && l.speaker != p.name && side != nullptr &&
              *side == p.team)
            said[static_cast<size_t>(l.clock)] = l.spot;
        }
        for (const int v : said) row += "\t" + std::to_string(v);
        // How his side did: its lead in frags at the recording's end, and what its lead gained
        // over the next minute (to the end when less is left); 0 0 without two sides.
        int final_lead = 0, gained = 0;
        if (sides.size() == 2 && !sides[0].empty()) {
          const size_t ti = p.team == teams[0] ? 0 : 1, last = sides[ti].size() - 1;
          const auto lead = [&](size_t k) { return sides[ti][k].frags - sides[1 - ti][k].frags; };
          const size_t at_now = std::min(static_cast<size_t>(std::lround(now / kStepS)), last);
          const size_t at_min = std::min(at_now + static_cast<size_t>(60 / kStepS), last);
          final_lead = lead(last);
          gained = lead(at_min) - lead(at_now);
        }
        row += "\t" + std::to_string(final_lead) + "\t" + std::to_string(gained) + "\n";
        std::fputs(row.c_str(), f);
        written++;
      }
    std::fclose(f);
    lab.metric("rows", written, "count");
    if (asking) {
      lab.metric("where-net-right", written > 0 ? static_cast<double>(right) / written : 0,
                 "share");
      lab.metric("where-net-moved-right", moved > 0 ? static_cast<double>(moved_right) / moved : 0,
                 "share");
    }
  }
  lab.metric("players", static_cast<double>(players.size()), "count");
  lab.metric("held-share", seen_total > 0 ? static_cast<double>(held_total) / seen_total : 0,
             "share");

  // The timeline: a row a player, a row a team's plan; each area its colour, roaming pale.
  const int left = 150, width = 900, rowh = 18;
  const int rows = static_cast<int>(players.size() + 2 * teams.size()) + 2;
  gl::Picture pic =
      gl::create_picture(left + width + 20, 60 + rows * (rowh + 4) + 40, {250, 249, 246, 255});
  gl::draw_text(pic, 10, 10, "WHO HELD WHAT ON " + map + " (" + to_fixed(end / 60, 1) + " MIN)",
                {30, 30, 30, 255}, 2);
  const auto x_of = [&](double tt) { return left + width * tt / std::max(end, 1.0); };
  int y = 50;
  // One colour a kind of item: a map's second rl is drawn as its first.
  const auto colour = [&](int a) {
    static const char* const kKinds[] = {"ra", "ya", "rl", "lg", "quad", "pent", "ring", "mh"};
    const std::string k = kind_of(areas[static_cast<size_t>(a)].name);
    for (int i = 0; i < 8; i++)
      if (k == kKinds[i]) return kColours[i];
    return kColours[0];
  };
  const auto bar = [&](double from, int key) {
    const gl::Rgba c = key >= 0 ? colour(key) : gl::Rgba{225, 222, 215, 255};
    gl::fill_rect(pic, x_of(from), y, x_of(from + kStepS) - x_of(from) + 0.5, rowh, c);
  };
  for (const Player& p : players) {
    gl::draw_text(pic, 10, y + 5, p.name.substr(0, 16) + " " + p.team.substr(0, 4),
                  {40, 40, 40, 255});
    for (int step = 0; step * kStepS <= end; step++) {
      const double x = step * kStepS;
      const int r = role_at(p, x);
      if (r != -2) bar(x, r);
    }
    y += rowh + 4;
  }
  y += 8;
  for (size_t ti = 0; ti < teams.size(); ti++) {
    gl::draw_text(pic, 10, y + 5, "TEAM " + teams[ti].substr(0, 8), {40, 40, 40, 255});
    double x = 0;
    for (const sb::TeamPlan& plan : by_team[ti]) {
      if (plan.plan == sb::Plan::take) {
        bar(x, plan.area);
      } else if (plan.plan == sb::Plan::camp) {
        const gl::Rgba a = colour(plan.area), b = colour(plan.area2);
        gl::fill_rect(pic, x_of(x), y, x_of(x + kStepS) - x_of(x) + 0.5, rowh / 2.0, a);
        gl::fill_rect(pic, x_of(x), y + rowh / 2.0, x_of(x + kStepS) - x_of(x) + 0.5, rowh / 2.0,
                      b);
      } else {
        bar(x, -1);
      }
      x += kStepS;
    }
    y += rowh + 4;
  }
  // Each side's match strategy below its plan: hold green, retake blue, trade amber, give red.
  static const gl::Rgba kStrategy[] = {
      {60, 160, 110, 255}, {64, 120, 200, 255}, {222, 170, 40, 255}, {196, 72, 60, 255}};
  for (size_t ti = 0; ti < strategies.size(); ti++) {
    if (strategies[ti].empty()) continue;
    gl::draw_text(pic, 10, y + 5, "PLAYS " + teams[ti].substr(0, 8), {40, 40, 40, 255});
    for (size_t i = 0; i < strategies[ti].size(); i++) {
      if (strategies[ti][i] == sb::MatchStrategy::none) continue;
      const double x = static_cast<double>(i) * kStepS;
      gl::fill_rect(pic, x_of(x), y, x_of(x + kStepS) - x_of(x) + 0.5, rowh,
                    kStrategy[static_cast<int>(strategies[ti][i])]);
    }
    y += rowh + 4;
  }
  int kx = 10;
  y += 10;
  std::vector<std::string> kinds;
  for (int a = 0; a < static_cast<int>(areas.size()); a++) {
    const std::string k = kind_of(areas[static_cast<size_t>(a)].name);
    if (std::find(kinds.begin(), kinds.end(), k) != kinds.end()) continue;
    kinds.push_back(k);
    gl::fill_rect(pic, kx, y, 12, 12, colour(a));
    gl::draw_text(pic, kx + 16, y + 3, k, {40, 40, 40, 255});
    kx += 30 + gl::text_width(k);
  }
  gl::fill_rect(pic, kx, y, 12, 12, {225, 222, 215, 255});
  gl::draw_text(pic, kx + 16, y + 3, "roaming", {40, 40, 40, 255});
  if (teams.size() == 2) {
    kx = 10;
    y += 20;
    for (int k = 0; k < sb::kMatchStrategies; k++) {
      const std::string name = sb::match_strategy_name(static_cast<sb::MatchStrategy>(k));
      gl::fill_rect(pic, kx, y, 12, 12, kStrategy[k]);
      gl::draw_text(pic, kx + 16, y + 3, name, {40, 40, 40, 255});
      kx += 30 + gl::text_width(name);
    }
  }
  lab.shot({"roles-" + map,
            "WHO HELD WHAT ON " + map,
            "A row a player: each moment coloured by the key area he held (half of the " +
                to_fixed(rules.window_s, 0) + " s before it within " + to_fixed(radius, 0) +
                " units of the item), pale when roaming. Below, each team's plan: one colour is "
                "TAKE (most of the team on one area), two halves CAMP (two areas held). Last, each "
                "side's match strategy read off the minute after: HOLD its control, RETAKE it, "
                "or lacking it TRADE frags evenly or GIVE ground.",
            to_fixed(seen_total > 0 ? 100.0 * held_total / seen_total : 0, 0) +
                "% of the players' time was spent holding a key area",
            {{"demo", demo.empty() ? "made up" : demo}}},
           pic);
}

const gl::LabSpec kSpec{
    "se-roles",
    gl::LabKind::sim,
    "game:shooters_edge",
    "shooterbots/roles.hpp (games/shooters_edge/labs/se_roles_lab.cpp)",
    "bots",
    "Who held which key area in a recorded team match, what was each team's plan (take, camp "
    "or free) over time, and which match strategy did each side follow (hold, retake, trade, "
    "give), read off the players' tracks and frags alone?",
    {
        {"demo", "", "a multiview recording (empty: a made-up 4 on 4)"},
        {"basedir", "", "a folder holding the game folder, for the map's items"},
        {"game", "id1", "the game folder under --basedir"},
        {"window", "20", "how far back a role is judged, s"},
        {"share", "0.5", "the share of that time within an area that holds it"},
        {"speed", "0", "and the average speed there under which it is held, units/s (0: any)"},
        {"drift", "0",
         "and the net drift over the window (distance from where he was, over the time) under "
         "which it is held, units/s (0: any)"},
        {"kills", "0", "and the kills inside the area over the window it takes (0: none)"},
        {"radius", "512", "an area's radius around its item, units"},
        {"rows", "", "append each player's where-to-go rows to this file (tab-separated)"},
        {"takes", "",
         "append each key item kind's pickups by the winning and the losing side to this file"},
        {"where-net", "",
         "with --rows: a trained where head (.genet) asked at every row, scored against the label"},
        {"strategy-rows", "",
         "append each side's match strategy rows to this file (tab-separated)"},
    },
    "",
    run,
};

GE_LAB(kSpec);

}  // namespace
