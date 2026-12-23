// LAB `se-way`: WAYS FOUND ON A MAP NOBODY MADE A BOT MAP FOR. A classic game's own map file is
// read (games/shooters_edge/classic/way_map.hpp), trips are drawn between its starts and its items,
// a way is found for each with the player's own body (kits/shooterbots/way.hpp), and each is played
// to its end by the game's own player move (way_play.hpp). Beside it the made nav graph of the same
// map: what it takes to build, and which of the same trips it has a route for.
//
// The table says for each map how many trips have a way, how many of those the move played to the
// end, how many at the first asking, what stood in the way of the rest (a door that is opened from
// elsewhere is named), and the time the finding takes: the first look at the map, and a trip after
// it. The picture is the map from above in its own textures with the played trails over it,
// coloured by how he went.
//
// With `--game` (a game folder, <basedir>/<folder>) and `--map` (names, commas between) they are
// that game's maps; without, the lab's own small map, compiled here, so it runs anywhere.
//
// ge:summary Lab: ways found and played on real Quake and Quake II maps with no bot map, and timed
// ge:keywords lab se-way way way-finding no-bot-map found-ways real-maps player_move trails
// ge:keywords nav-graph beside barred timing from-above
// ge:skill shooterbots bots classic labs
// ge:test tests/classic_way_map_test.cpp
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "brush/compile/compile.hpp"
#include "brush/compile/plan.hpp"
#include "brush/read.hpp"
#include "core/num_text.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "shooterbots/nav.hpp"
#include "shooterbots/way_play.hpp"
#include "shooters_edge/classic/way_map.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/livemap/live_map.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/q1/defs/q1_move.hpp"
#include "shooters_edge/q2/defs/q2_step.hpp"

namespace {

namespace br = ge::brush;
namespace cl = shooters_edge::client;
namespace gc = ge::classic;
namespace gl = ge::lab;
namespace pf = shooters_edge::profiles;
namespace sb = ge::shooterbots;
namespace sh = ge::shooter;
using ge::core::num::to_fixed;

// Two halls, a pool between them, a ledge with stairs and a crate.
constexpr const char* kSample = R"(
room west z=0..320 box 0,0 512,512
room pool z=-160..320 box 512,0 640,512
room east z=0..320 box 640,0 1152,512
liquid z=-160..-24 box 512,0 640,512 kind=water tex=*water1
solid ledge z=0..128 box 896,0 1152,256
stairs z=0..128 box 896,256 1152,512 up=-y steps=8
solid crate z=0..40 box 192,320 256,384
spawn 64,64,24 class=info_player_start
spawn 760,448,24 class=info_player_deathmatch
entity item_armor2 1024,96,152
entity item_health 160,440,24
entity weapon_rocketlauncher 224,352,48
light 256,256,200 300
light 900,256,250 300
)";

struct Trip {
  size_t from = 0, to = 0;
  sb::WayPlayed played;
  bool by_nav = false, opened = false;
  std::vector<int32_t> barred;
};

double ms_since(std::chrono::steady_clock::time_point t) {
  return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
}

sh::Vec3f stand(const gc::WayMap::Spot& s) {
  return {(s.lo.x + s.hi.x) * 0.5f, (s.lo.y + s.hi.y) * 0.5f, s.lo.z + 25};
}

const gl::Rgba kWalk{255, 214, 64, 255}, kAir{255, 84, 64, 255}, kWater{64, 196, 255, 255};

// The trails over the map: yellow on the ground, red in the air, blue in the water.
void draw_trail(gl::Picture& p, const ge::overview::Frame& f, const gc::WayMap& m, const Trip& t) {
  const std::vector<sh::Vec3f>& at = t.played.trail;
  for (size_t i = 4; i < at.size(); i += 4) {
    const sh::Vec3f a = at[i - 4], b = at[i];
    const float dx = b.x - a.x, dy = b.y - a.y;
    if (dx * dx + dy * dy > 96 * 96) continue;  // carried
    const bool wet = sh::water_contents(m.world, a) != sh::kContentsEmpty;
    const sh::HullTrace under =
        sh::player_trace(m.world, a, a - sh::Vec3f{0, 0, 4}, m.way.body.mins, m.way.body.maxs);
    const gl::Rgba c = wet ? kWater : under.fraction < 1 ? kWalk : kAir;
    gl::draw_line(p, f.px(a.x), f.py(a.y), f.px(b.x), f.py(b.y), c, 2);
  }
  if (at.empty()) return;
  gl::draw_ring(p, f.px(at.front().x), f.py(at.front().y), 6, {255, 255, 255, 255});
  gl::fill_disc(p, f.px(at.back().x), f.py(at.back().y), 5,
                t.played.reached ? gl::Rgba{90, 230, 120, 255} : gl::Rgba{255, 0, 160, 255});
}

struct Level {
  std::string name;
  std::vector<uint8_t> bytes;
};

struct Games {
  cl::SearchPath files;
  const gc::content::Profile* content = nullptr;  // null: the sample
  std::vector<uint8_t> palette_store;
};

void run_level(gl::Lab& lab, const Level& level, Games& games, gl::LabTable& table) {
  std::string error;
  br::Map map;
  if (!br::read_bsp(level.bytes, &map, &error)) {
    lab.fail("se-way: " + level.name + ": " + error, "Pass a map of the game. Skill: brush.");
    return;
  }
  sh::MoveSettings set;
  if (map.family == br::Family::v38)
    gc::q2_plays(set);
  else
    gc::q1_plays(set);
  gc::WayMap m;
  gc::WayMapMode mode;
  mode.skill = static_cast<int>(lab.arg_num("skill"));
  mode.match = lab.arg_bool("match");
  if (!gc::way_map(map, sb::way_walker(set), &m, &error, mode)) {
    lab.fail("se-way: " + level.name + ": " + error, "Pass a Quake or a Quake II map.");
    return;
  }
  // Only from where a body has room to start.
  const auto room = [&](const gc::WayMap::Spot& s) {
    const sh::Vec3f at = stand(s);
    return !sh::player_trace(m.world, at, at, m.way.body.mins, m.way.body.maxs).startsolid;
  };
  // A level with nothing lying about: from start to start.
  bool items = false;
  for (const gc::WayMap::Spot& s : m.spots) items = items || !s.start;
  if (m.spots.size() < 2) {
    lab.fail("se-way: " + level.name + " has no two spots to go between",
             "Pass a map with a start and items.");
    return;
  }

  // The trips: from a start or an item to an item, spread evenly over the pairs.
  std::vector<Trip> trips;
  const size_t n = m.spots.size(), wanted = static_cast<size_t>(lab.arg_num("trips"));
  std::set<std::pair<size_t, size_t>> had;
  for (size_t i = 0; trips.size() < wanted && i < wanted * 8; i++) {
    Trip t;
    t.from = (i * 7) % n;
    t.to = (i * 13 + 5 + i / n) % n;
    if (t.from == t.to || (items && m.spots[t.to].start) || !room(m.spots[t.from]) ||
        !had.insert({t.from, t.to}).second)
      continue;
    trips.push_back(t);
  }

  if (trips.empty()) {
    lab.fail("se-way: " + level.name + ": no trip could be drawn", "Pass more --trips.");
    return;
  }

  sb::WayMemory memory(m.way.body);
  sb::WaySearch search(memory);
  const sb::WayLevel way = m.level();
  // The first look: from the first start to somewhere nothing leads, so all of it is looked at.
  const auto t0 = std::chrono::steady_clock::now();
  sb::WayGoal nowhere = sb::way_to_spot({1e6f, 1e6f, 1e6f});
  search.find(way, stand(m.spots[trips[0].from]), nowhere);
  const double first_ms = ms_since(t0);
  const size_t known = memory.known();

  const auto t1 = std::chrono::steady_clock::now();
  for (const Trip& t : trips) {
    const gc::WayMap::Spot& to = m.spots[t.to];
    search.find(way, stand(m.spots[t.from]), sb::way_to_box(to.lo, to.hi));
  }
  const double all_ms = ms_since(t1);
  const auto t2 = std::chrono::steady_clock::now();
  for (const Trip& t : trips) {
    const gc::WayMap::Spot& to = m.spots[t.to];
    search.find(way, stand(m.spots[t.from]), sb::way_to_box(to.lo, to.hi));
  }
  const double again_ms = ms_since(t2);

  // The made map of the same level.
  sb::NavGraph nav;
  double nav_ms = 0;
  if (lab.arg_bool("nav")) {
    const auto t3 = std::chrono::steady_clock::now();
    sb::build_nav(m.world, {}, set, sb::NavSettings{}, nav);
    nav_ms = ms_since(t3);
  }
  ge::ai::Search nav_search;

  int found = 0, reached = 0, at_once = 0, barred = 0, opened = 0, by_nav = 0, number = -1;
  const int only = static_cast<int>(lab.arg_num("trip"));
  std::set<int32_t> shut;
  for (Trip& t : trips) {
    if (++number != only && only >= 0) continue;
    const gc::WayMap::Spot& to = m.spots[t.to];
    const sh::Vec3f from = stand(m.spots[t.from]);
    const sb::WayGoal goal = sb::way_to_box(to.lo, to.hi);
    sb::WayPlaySettings how;
    how.trail = true;
    t.played = sb::way_play(search, way, m.way.body, m.world, set, from, goal, how);
    found += t.played.found ? 1 : 0;
    reached += t.played.reached ? 1 : 0;
    at_once += t.played.reached && t.played.asked == 1 ? 1 : 0;
    if (!t.played.found) {
      const sb::WayBars bars = sb::way_barred(way, m.way.body, from, goal);
      t.barred = bars.things;
      for (const int32_t thing : bars.things) shut.insert(thing);
      if (only >= 0)
        for (const int32_t thing : bars.things)
          lab.note("  barred by " + map.entities[static_cast<size_t>(thing)].get("model"));
      if (bars.reached && !bars.things.empty()) {
        // As he goes once whatever opens them has been done.
        barred++;
        for (const int32_t thing : bars.things) gc::way_map_door(m, thing, true);
        t.played = sb::way_play(search, m.level(), m.way.body, m.world, set, from, goal, how);
        for (const int32_t thing : bars.things) gc::way_map_door(m, thing, false);
        t.opened = t.played.reached;
        opened += t.opened ? 1 : 0;
      }
    }
    if (!nav.nodes.empty()) {
      const int32_t a = sb::nav_nearest(nav, from), b = sb::nav_nearest(nav, stand(to));
      t.by_nav = a >= 0 && b >= 0 && !sb::nav_route(nav, a, b, nav_search).nodes.empty();
      by_nav += t.by_nav ? 1 : 0;
    }
    if (lab.arg_bool("each") || only >= 0 || (t.played.found && !t.played.reached)) {
      char line[256];
      std::snprintf(
          line, sizeof line,
          "%s trip %d: %s at %.0f %.0f %.0f to %s at %.0f %.0f %.0f: %s, %d asked, way %.1f s, "
          "played %.1f s",
          level.name.c_str(), number, m.spots[t.from].name.c_str(), from.x, from.y, from.z,
          to.name.c_str(), to.lo.x, to.lo.y, to.lo.z,
          t.opened           ? "barred, reached with that door open"
          : t.played.reached ? "reached"
          : t.played.found   ? "NOT reached"
          : t.barred.empty() ? "no way"
                             : "barred",
          t.played.asked, t.played.way_s, static_cast<double>(t.played.played_s));
      lab.note(line);
      if (!t.played.reached && t.played.found && !t.played.trail.empty()) {
        const sh::Vec3f e = t.played.trail.back();
        std::snprintf(line, sizeof line, "    he ended at %.0f %.0f %.0f", e.x, e.y, e.z);
        lab.note(line);
      }
    }
  }
  if (only >= 0) {  // that trip's last way leg by leg, and where he was, step by step
    const sb::WayPlayed& p = trips[static_cast<size_t>(only) % trips.size()].played;
    char line[160];
    for (const sb::WayPace& s : p.last.steps) {
      std::snprintf(line, sizeof line, "  leg %-10s %.0f %.0f %.0f marks %x",
                    sb::way_gait_name(s.gait), s.at.x, s.at.y, s.at.z,
                    static_cast<unsigned>(s.marks));
      lab.note(line);
    }
    for (size_t i = 0; i < p.trail.size(); i += static_cast<size_t>(lab.arg_num("every"))) {
      std::snprintf(line, sizeof line, "  at %5.2f s: %.1f %.1f %.1f",
                    static_cast<double>(i) * 0.013, p.trail[i].x, p.trail[i].y, p.trail[i].z);
      lab.note(line);
    }
  }
  std::string doors;
  for (const int32_t thing : shut) {
    const br::Entity& e = map.entities[static_cast<size_t>(thing)];
    if (!doors.empty()) doors += ", ";
    doors += e.get("classname") + " " + e.get("model");
  }
  if (!doors.empty()) lab.note(level.name + ": shut off by " + doors);

  const std::string k = "way." + level.name;
  const double count = static_cast<double>(trips.size());
  lab.metric(k + ".trips", count, "count");
  lab.metric(k + ".found", found, "count");
  lab.metric(k + ".barred", barred, "count");
  lab.metric(k + ".reached-door-opened", opened, "count");
  lab.metric(k + ".reached", reached, "count");
  lab.metric(k + ".reached-first-asking", at_once, "count");
  lab.metric(k + ".places", static_cast<double>(known), "count");
  lab.metric(k + ".nav-routes", by_nav, "count");
  lab.metric(k + ".first-look-ms", first_ms, "ms", gl::Det::measured);
  lab.metric(k + ".trip-ms", all_ms / count, "ms", gl::Det::measured);
  lab.metric(k + ".trip-again-ms", again_ms / count, "ms", gl::Det::measured);
  lab.metric(k + ".nav-build-ms", nav_ms, "ms", gl::Det::measured);
  table.rows.push_back({level.name, std::to_string(trips.size()), std::to_string(found),
                        std::to_string(reached), std::to_string(at_once), std::to_string(barred),
                        std::to_string(opened), std::to_string(by_nav), std::to_string(known)});

  // From above.
  shooters_edge::livemap::Plate plate;
  std::span<const uint8_t> palette;
  if (games.content != nullptr) palette = cl::game_palette(games.files, games.palette_store);
  if (!shooters_edge::livemap::build_plate(
          level.bytes, level.name, palette, static_cast<int>(lab.arg_num("size")), &plate, &error,
          games.content != nullptr ? &games.files : nullptr, games.content)) {
    lab.fail("se-way: " + level.name + " from above: " + error, "Skill: map-design.");
    return;
  }
  gl::Picture p{plate.image.width, plate.image.height, plate.image.rgba};
  for (size_t i = 3; i < p.rgba.size(); i += 4) p.rgba[i] = 255;
  for (const Trip& t : trips) draw_trail(p, plate.frame, m, t);
  lab.shot({level.name,
            level.name + ": ways found and played with no bot map",
            "The map from above. Each line is a trip as the player's own move went it: yellow on "
            "the ground, red in the air, blue in water; a ring where it starts, a dot where it "
            "ends (green: got there; magenta: did not).",
            "lines along floors and stairs, red over gaps and down ledges, no magenta",
            {{"map", level.name}, {"trips", std::to_string(trips.size())}}},
           p);
}

void run(gl::Lab& lab) {
  Games games;
  std::vector<Level> levels;
  std::string error;
  const std::string folder = lab.arg("game");
  if (folder.empty()) {
    br::mapc::Source src;
    br::mapc::CompileReport rep;
    Level l;
    l.name = "sample";
    if (!br::mapc::read_plan(kSample, &src, &error) ||
        !br::mapc::compile_map(src, {}, &l.bytes, &rep, &error)) {
      lab.fail("se-way: the sample: " + error, "Fix the lab's sample. Skill: brush.");
      return;
    }
    levels.push_back(std::move(l));
  } else {
    const size_t cut = folder.find_last_of('/');
    const std::string base = cut == std::string::npos ? "." : folder.substr(0, cut);
    const std::string game = cut == std::string::npos ? folder : folder.substr(cut + 1);
    const pf::GameProfile* profile = pf::find_game(lab.arg("as"));
    if (profile == nullptr) {
      lab.fail("se-way: no game " + lab.arg("as"), "Pass --as=q1 or --as=q2.");
      return;
    }
    games.content = &pf::content_of(*profile);
    if (!cl::open_game_dir(base, game, games.files, error, *games.content)) {
      lab.fail("se-way: " + error, "Pass --game=<basedir>/<game folder>. Skill: shooter.");
      return;
    }
    std::stringstream names(lab.arg("map"));
    for (std::string name; std::getline(names, name, ',');) {
      std::vector<uint8_t> store;
      const std::span<const uint8_t> f = cl::find_file(games.files, "maps/" + name + ".bsp", store);
      if (f.empty()) {
        error = "se-way: no map ";
        error.append(name).append(" in ").append(folder);
        lab.fail(error, "Pass --map=<names under maps/>.");
        return;
      }
      levels.push_back({name, {f.begin(), f.end()}});
    }
  }
  gl::LabTable table{"ways found and played",
                     {"map", "trips", "way found", "played to the end", "at the first asking",
                      "barred", "reached with that door opened", "made nav has a route", "places"},
                     {}};
  for (const Level& l : levels) run_level(lab, l, games, table);
  lab.table(table);
}

const gl::LabSpec kSpec{
    "se-way",
    gl::LabKind::scenario,
    "game:shooters_edge",
    "kits/shooterbots/way.hpp, way_feet.hpp on classic maps "
    "(games/shooters_edge/classic/way_map.hpp)",
    "shooterbots",
    "On a real map with no bot map: which trips have a way, does the player's own move get to the "
    "end of it, what shuts the rest off, and what does finding it cost beside making a nav graph?",
    {
        {"game", "", "a game folder, <basedir>/<folder> (empty: the lab's own map)"},
        {"as", "q1", "whose folder it is: q1 or q2"},
        {"map", "e1m1", "with --game: maps by name, commas between"},
        {"trips", "40", "trips a map"},
        {"skill", "1", "whose things are there: 0 to 3"},
        {"match", "0", "1: the things of a match, not of a campaign"},
        {"nav", "1", "1: the made nav graph beside it"},
        {"each", "0", "1: a line for each trip, not only for those that failed"},
        {"trip", "-1", "one trip by its number, leg by leg (-1: all of them)"},
        {"every", "20", "with --trip: how many steps of the move between two of the places told"},
        {"size", "1400", "the picture's long side, px"},
    },
    "--trips=12 --size=700",
    run,
};
GE_LAB(kSpec);

}  // namespace
