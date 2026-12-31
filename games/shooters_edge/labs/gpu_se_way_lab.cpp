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

#include "bsp/compile/compile.hpp"
#include "bsp/compile/plan.hpp"
#include "bsp/read.hpp"
#include "core/num_text.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "shooterbots/nav.hpp"
#include "shooterbots/way_play.hpp"
#include "shooters_edge/classic/way_map.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/games/q1/defs/q1_move.hpp"
#include "shooters_edge/games/q2/defs/q2_step.hpp"
#include "shooters_edge/livemap/live_map.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace {

namespace br = ge::bsp;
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

// One map while its trips are gone.
struct Course {
  gl::Lab& lab;
  const std::string& name;
  const br::Map& map;
  gc::WayMap& m;
  const sh::MoveSettings& set;
  sb::WaySearch& search;
  std::vector<Trip> trips;
  std::set<int32_t> shut;  // the doors that shut a trip off
  int found = 0, reached = 0, at_once = 0, barred = 0, opened = 0, by_nav = 0;
};

// From a start or an item to an item, spread evenly over the pairs; only from where a body has
// room.
std::vector<Trip> draw_trips(const gc::WayMap& m, size_t wanted) {
  const auto room = [&](const gc::WayMap::Spot& s) {
    const sh::Vec3f at = stand(s);
    return !sh::player_trace(m.world, at, at, m.way.body.mins, m.way.body.maxs).startsolid;
  };
  // A level with nothing lying about: from start to start.
  bool items = false;
  for (const gc::WayMap::Spot& s : m.spots) items = items || !s.start;
  std::vector<Trip> trips;
  const size_t n = m.spots.size();
  std::set<std::pair<size_t, size_t>> had;
  for (size_t i = 0; n > 1 && trips.size() < wanted && i < wanted * 8; i++) {
    Trip t;
    t.from = (i * 7) % n;
    t.to = (i * 13 + 5 + i / n) % n;
    if (t.from == t.to || (items && m.spots[t.to].start) || !room(m.spots[t.from]) ||
        !had.insert({t.from, t.to}).second)
      continue;
    trips.push_back(t);
  }
  return trips;
}

// The time all the trips take to find, one after the other.
double search_ms(Course& c) {
  const sb::WayLevel way = c.m.level();
  const auto t = std::chrono::steady_clock::now();
  for (const Trip& trip : c.trips) {
    const gc::WayMap::Spot& to = c.m.spots[trip.to];
    c.search.find(way, stand(c.m.spots[trip.from]), sb::way_to_box(to.lo, to.hi));
  }
  return ms_since(t);
}

// Finds a trip's way and plays it; one that a door shuts off again with that door opened, as he
// goes once whatever opens it has been done.
void go(Course& c, Trip& t) {
  const gc::WayMap::Spot& to = c.m.spots[t.to];
  const sh::Vec3f from = stand(c.m.spots[t.from]);
  const sb::WayGoal goal = sb::way_to_box(to.lo, to.hi);
  sb::WayPlaySettings how;
  how.trail = true;
  const auto play = [&] {
    return sb::way_play(c.search, c.m.level(), c.m.way.body, c.m.world, c.set, from, goal, how);
  };
  t.played = play();
  c.found += t.played.found ? 1 : 0;
  c.reached += t.played.reached ? 1 : 0;
  c.at_once += t.played.reached && t.played.asked == 1 ? 1 : 0;
  if (t.played.found) return;
  const sb::WayBars bars = sb::way_barred(c.m.level(), c.m.way.body, from, goal);
  t.barred = bars.things;
  c.shut.insert(bars.things.begin(), bars.things.end());
  if (!bars.reached || bars.things.empty()) return;
  c.barred++;
  for (const int32_t thing : bars.things) gc::way_map_door(c.m, thing, true);
  t.played = play();
  for (const int32_t thing : bars.things) gc::way_map_door(c.m, thing, false);
  t.opened = t.played.reached;
  c.opened += t.opened ? 1 : 0;
}

const char* outcome(const Trip& t) {
  if (t.opened) return "barred, reached with that door open";
  if (t.played.reached) return "reached";
  if (t.played.found) return "NOT reached";
  return t.barred.empty() ? "no way" : "barred";
}

void tell(const Course& c, const Trip& t, int number) {
  const gc::WayMap::Spot& to = c.m.spots[t.to];
  const sh::Vec3f from = stand(c.m.spots[t.from]);
  char line[256];
  std::snprintf(line, sizeof line,
                "%s trip %d: %s at %.0f %.0f %.0f to %s at %.0f %.0f %.0f: %s, %d asked, way %.1f "
                "s, played %.1f s",
                c.name.c_str(), number, c.m.spots[t.from].name.c_str(), from.x, from.y, from.z,
                to.name.c_str(), to.lo.x, to.lo.y, to.lo.z, outcome(t), t.played.asked,
                t.played.way_s, static_cast<double>(t.played.played_s));
  c.lab.note(line);
  if (t.played.reached || !t.played.found || t.played.trail.empty()) return;
  const sh::Vec3f e = t.played.trail.back();
  std::snprintf(line, sizeof line, "    he ended at %.0f %.0f %.0f", e.x, e.y, e.z);
  c.lab.note(line);
}

// One trip's last way leg by leg, and where he was, step by step.
void tell_steps(const Course& c, const Trip& t, size_t every) {
  char line[160];
  for (const int32_t thing : t.barred)
    c.lab.note("  barred by " + c.map.entities[static_cast<size_t>(thing)].get("model"));
  for (const sb::WayPace& s : t.played.last.steps) {
    std::snprintf(line, sizeof line, "  leg %-10s %.0f %.0f %.0f marks %x",
                  sb::way_gait_name(s.gait), s.at.x, s.at.y, s.at.z,
                  static_cast<unsigned>(s.marks));
    c.lab.note(line);
  }
  const std::vector<sh::Vec3f>& trail = t.played.trail;
  for (size_t i = 0; i < trail.size(); i += std::max<size_t>(every, 1)) {
    std::snprintf(line, sizeof line, "  at %5.2f s: %.1f %.1f %.1f", static_cast<double>(i) * 0.013,
                  trail[i].x, trail[i].y, trail[i].z);
    c.lab.note(line);
  }
}

void draw(const Course& c, const Level& level, Games& games) {
  shooters_edge::livemap::Plate plate;
  std::span<const uint8_t> palette;
  std::string error;
  if (games.content != nullptr) palette = cl::game_palette(games.files, games.palette_store);
  if (!shooters_edge::livemap::build_plate(
          level.bytes, level.name, palette, static_cast<int>(c.lab.arg_num("size")), &plate, &error,
          games.content != nullptr ? &games.files : nullptr, games.content)) {
    c.lab.fail("se-way: " + level.name + " from above: " + error, "Skill: map-design.");
    return;
  }
  gl::Picture p{plate.image.width, plate.image.height, plate.image.rgba};
  for (size_t i = 3; i < p.rgba.size(); i += 4) p.rgba[i] = 255;
  for (const Trip& t : c.trips) draw_trail(p, plate.frame, c.m, t);
  c.lab.shot({level.name,
              level.name + ": ways found and played with no bot map",
              "The map from above. Each line is a trip as the player's own move went it: yellow on "
              "the ground, red in the air, blue in water; a ring where it starts, a dot where it "
              "ends (green: got there; magenta: did not).",
              "lines along floors and stairs, red over gaps and down ledges, no magenta",
              {{"map", level.name}, {"trips", std::to_string(c.trips.size())}}},
             p);
}

void run_level(gl::Lab& lab, const Level& level, Games& games, gl::LabTable& table) {
  std::string error;
  br::Map map;
  if (!br::read_bsp(level.bytes, &map, &error)) {
    lab.fail("se-way: " + level.name + ": " + error, "Pass a map of the game. Skill: bsp.");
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
    lab.fail("se-way: " + level.name + ": " + error, "next: pass a Quake or a Quake II map.");
    return;
  }
  sb::WayMemory memory(m.way.body);
  sb::WaySearch search(memory);
  Course c{lab, level.name, map, m, set, search, {}, {}};
  c.trips = draw_trips(m, static_cast<size_t>(lab.arg_num("trips")));
  if (c.trips.empty()) {
    lab.fail("se-way: " + level.name + ": no trip could be drawn",
             "next: pass a map with a start and items, or more --trips.");
    return;
  }

  // The first look: from the first start to somewhere nothing leads, so all of it is looked at.
  const auto t0 = std::chrono::steady_clock::now();
  search.find(m.level(), stand(m.spots[c.trips[0].from]), sb::way_to_spot({1e6f, 1e6f, 1e6f}));
  const double first_ms = ms_since(t0);
  const size_t known = memory.known();
  const double all_ms = search_ms(c), again_ms = search_ms(c);

  // The made map of the same level.
  sb::NavGraph nav;
  double nav_ms = 0;
  if (lab.arg_bool("nav")) {
    const auto t3 = std::chrono::steady_clock::now();
    sb::build_nav(m.world, {}, set, sb::NavSettings{}, nav);
    nav_ms = ms_since(t3);
  }
  ge::ai::Search nav_search;

  const int only = static_cast<int>(lab.arg_num("trip"));
  int number = -1;
  for (Trip& t : c.trips) {
    if (++number != only && only >= 0) continue;
    go(c, t);
    if (!nav.nodes.empty()) {
      const int32_t a = sb::nav_nearest(nav, stand(m.spots[t.from])),
                    b = sb::nav_nearest(nav, stand(m.spots[t.to]));
      t.by_nav = a >= 0 && b >= 0 && !sb::nav_route(nav, a, b, nav_search).nodes.empty();
      c.by_nav += t.by_nav ? 1 : 0;
    }
    if (lab.arg_bool("each") || only >= 0 || (t.played.found && !t.played.reached))
      tell(c, t, number);
    if (only >= 0) tell_steps(c, t, static_cast<size_t>(lab.arg_num("every")));
  }
  std::string doors;
  for (const int32_t thing : c.shut) {
    const br::Entity& e = map.entities[static_cast<size_t>(thing)];
    if (!doors.empty()) doors += ", ";
    doors += e.get("classname") + " " + e.get("model");
  }
  if (!doors.empty()) lab.note(level.name + ": shut off by " + doors);

  const std::string k = "way." + level.name;
  const double count = static_cast<double>(c.trips.size());
  const std::pair<const char*, double> counts[] = {{".trips", count},
                                                   {".found", c.found},
                                                   {".barred", c.barred},
                                                   {".reached-door-opened", c.opened},
                                                   {".reached", c.reached},
                                                   {".reached-first-asking", c.at_once},
                                                   {".places", static_cast<double>(known)},
                                                   {".nav-routes", c.by_nav}};
  for (const auto& [what, value] : counts) lab.metric(k + what, value, "count");
  const std::pair<const char*, double> times[] = {{".first-look-ms", first_ms},
                                                  {".trip-ms", all_ms / count},
                                                  {".trip-again-ms", again_ms / count},
                                                  {".nav-build-ms", nav_ms}};
  for (const auto& [what, value] : times) lab.metric(k + what, value, "ms", gl::Det::measured);
  std::vector<std::string> row{level.name};
  for (const int n : {static_cast<int>(c.trips.size()), c.found, c.reached, c.at_once, c.barred,
                      c.opened, c.by_nav, static_cast<int>(known)})
    row.push_back(std::to_string(n));
  table.rows.push_back(row);
  draw(c, level, games);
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
      lab.fail("se-way: the sample: " + error, "Fix the lab's sample. Skill: bsp.");
      return;
    }
    levels.push_back(std::move(l));
  } else {
    const size_t cut = folder.find_last_of('/');
    const std::string base = cut == std::string::npos ? "." : folder.substr(0, cut);
    const std::string game = cut == std::string::npos ? folder : folder.substr(cut + 1);
    const pf::GameProfile* profile = pf::find_game(lab.arg("as"));
    if (profile == nullptr) {
      lab.fail("se-way: no game " + lab.arg("as"), "next: pass --as=q1 or --as=q2.");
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
        lab.fail(error, "next: pass --map=<names under maps/>.");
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
