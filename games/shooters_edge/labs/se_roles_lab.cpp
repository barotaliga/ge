// The `se-roles` lab: who held what in a recorded team match, and the team's plan over time
// (genres/shooterbots/roles.hpp): every player's track read off a multiview recording, the map's
// key items as the areas, each player's role every 0.5 s and each team's strategy, as a table and a
// timeline. With no recording it runs a made-up match of two teams (the smoke).
//
// ge:summary Lab: players' roles (an area held, or roaming) and each team's plan off a recording
// ge:keywords lab roles holding area-held team-strategy camp take free multiview timeline m82h
// ge:skill shooterbots labs
#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "brush/read.hpp"
#include "core/num_text.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "shooterbots/roles.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/client/timedemo.hpp"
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
  std::vector<ge::brush::Entity> list;
  std::string error;
  std::vector<sb::KeyArea> out;
  if (!ge::brush::parse_entities(entities, &list, &error)) return out;
  std::map<std::string, int> seen;
  for (const ge::brush::Entity& e : list) {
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
    }
    players.push_back(std::move(p));
  }
}

bool from_recording(const std::string& path, const std::string& basedir, const std::string& game,
                    std::vector<Player>& players, std::vector<sb::KeyArea>& areas, std::string& map,
                    std::string& error) {
  map.clear();
  std::vector<uint8_t> bytes = la::read_whole(path);
  if (bytes.empty()) {
    error = "cannot read " + path;
    return false;
  }
  cl::Timedemo t;
  if (!cl::open_demo(std::move(bytes), t.demo, error)) return false;
  const cl::DemoState& s = t.demo.state;
  std::array<int, 32> index{};
  index.fill(-1);
  double next = 0;
  for (;;) {
    const cl::TimedemoStep st = cl::timedemo_step(t, error);
    if (st == cl::TimedemoStep::error) return false;
    if (st == cl::TimedemoStep::end) break;
    if (map.empty()) map = s.map;
    if (s.map != map) break;  // the first level only
    const double now = t.timeline.t;
    if (now < next || s.intermission || s.paused) continue;
    next = now + 0.1;
    for (size_t k = 0; k < s.players.size() && k < 32; k++) {
      const cl::DemoEntity& p = s.players[k];
      if (!p.present || s.spectator[k] || p.dead || s.names[k].empty() || s.teams[k].empty())
        continue;
      const std::string name = plain(s.names[k]);
      if (index[k] < 0 || players[static_cast<size_t>(index[k])].name != name) {
        index[k] = -1;
        for (size_t j = 0; j < players.size(); j++)
          if (players[j].name == name) index[k] = static_cast<int>(j);
        if (index[k] < 0) {
          players.push_back({name, plain(s.teams[k]), {}, {}});
          index[k] = static_cast<int>(players.size()) - 1;
        }
      }
      players[static_cast<size_t>(index[k])].track.push_back({now, p.origin});
    }
  }
  cl::SearchPath files;
  if (!cl::open_game_dir(basedir, game, files, error)) return false;
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bsp = cl::find_file(files, "maps/" + map + ".bsp", store);
  std::unique_ptr<cl::LoadedMap> loaded =
      bsp.empty() ? nullptr : cl::map_from_bytes(bsp, map, error);
  if (!loaded) {
    error = "no maps/" + map + ".bsp under " + basedir + (error.empty() ? "" : ": " + error);
    return false;
  }
  areas = key_areas(loaded->spec.entities);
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
  const float radius = static_cast<float>(std::atof(lab.arg("radius").c_str()));
  std::vector<Player> players;
  std::vector<sb::KeyArea> areas;
  std::string map = "made-up", error;
  if (demo.empty()) {
    made_up(players, areas);
  } else if (!from_recording(demo, lab.arg("basedir"), lab.arg("game"), players, areas, map,
                             error)) {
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
      const sb::TeamPlan plan = sb::team_strategy(roles, static_cast<int>(areas.size()));
      by_team[ti].push_back(plan);
      n++;
      if (plan.strategy == sb::Strategy::take) {
        counts[1]++;
        what["take " + areas[static_cast<size_t>(plan.area)].name]++;
      } else if (plan.strategy == sb::Strategy::camp) {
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
  lab.metric("players", static_cast<double>(players.size()), "count");
  lab.metric("held-share", seen_total > 0 ? static_cast<double>(held_total) / seen_total : 0,
             "share");

  // The timeline: a row a player, a row a team's plan; each area its colour, roaming pale.
  const int left = 150, width = 900, rowh = 18;
  const int rows = static_cast<int>(players.size() + teams.size()) + 1;
  gl::Picture pic =
      gl::create_picture(left + width + 20, 60 + rows * (rowh + 4) + 40, {250, 249, 246, 255});
  gl::draw_text(pic, 10, 10, "WHO HELD WHAT ON " + map + " (" + to_fixed(end / 60, 1) + " MIN)",
                {30, 30, 30, 255}, 2);
  const auto x_of = [&](double tt) { return left + width * tt / std::max(end, 1.0); };
  int y = 50;
  // One colour a kind of item: a map's second rl is drawn as its first.
  const auto kind_of = [&](int a) {
    std::string k = areas[static_cast<size_t>(a)].name;
    while (!k.empty() && k.back() >= '0' && k.back() <= '9') k.pop_back();
    return k;
  };
  const auto colour = [&](int a) {
    static const char* const kKinds[] = {"ra", "ya", "rl", "lg", "quad", "pent", "ring", "mh"};
    const std::string k = kind_of(a);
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
      if (plan.strategy == sb::Strategy::take) {
        bar(x, plan.area);
      } else if (plan.strategy == sb::Strategy::camp) {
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
  int kx = 10;
  y += 10;
  std::vector<std::string> kinds;
  for (int a = 0; a < static_cast<int>(areas.size()); a++) {
    const std::string k = kind_of(a);
    if (std::find(kinds.begin(), kinds.end(), k) != kinds.end()) continue;
    kinds.push_back(k);
    gl::fill_rect(pic, kx, y, 12, 12, colour(a));
    gl::draw_text(pic, kx + 16, y + 3, k, {40, 40, 40, 255});
    kx += 30 + gl::text_width(k);
  }
  gl::fill_rect(pic, kx, y, 12, 12, {225, 222, 215, 255});
  gl::draw_text(pic, kx + 16, y + 3, "roaming", {40, 40, 40, 255});
  lab.shot({"roles-" + map,
            "WHO HELD WHAT ON " + map,
            "A row a player: each moment coloured by the key area he held (half of the " +
                to_fixed(rules.window_s, 0) + " s before it within " + to_fixed(radius, 0) +
                " units of the item), pale when roaming. Below, each team's plan: one colour is "
                "TAKE (most of the team on one area), two halves CAMP (two areas held).",
            to_fixed(seen_total > 0 ? 100.0 * held_total / seen_total : 0, 0) +
                "% of the players' time was spent holding a key area",
            {{"demo", demo.empty() ? "made up" : demo}}},
           pic);
}

const gl::LabSpec kSpec{
    "se-roles",
    gl::LabKind::sim,
    "game:shooters_edge",
    "genres/shooterbots/roles.hpp (games/shooters_edge/labs/se_roles_lab.cpp)",
    "bots",
    "Who held which key area in a recorded team match, and what was each team's plan (take, camp "
    "or free) over time, read off the players' tracks alone?",
    {
        {"demo", "", "a multiview recording (empty: a made-up 4 on 4)"},
        {"basedir", "", "a folder holding the game folder, for the map's items"},
        {"game", "id1", "the game folder under --basedir"},
        {"window", "20", "how far back a role is judged, s"},
        {"share", "0.5", "the share of that time within an area that holds it"},
        {"speed", "0", "and the average speed there under which it is held, units/s (0: any)"},
        {"radius", "512", "an area's radius around its item, units"},
    },
    "",
    run,
};

GE_LAB(kSpec);

}  // namespace
