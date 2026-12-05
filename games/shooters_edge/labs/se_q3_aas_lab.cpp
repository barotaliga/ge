// LAB `se-q3-aas`: QUAKE III ARENA'S BOT MAP READ (q3/server/q3_aas.hpp), the map its own bots plan
// and move by. With `--pack` and `--map`, the map's `maps/<map>.aas` from the player's pack: its
// lumps counted, its checksum against the map file's, every way between areas by what it asks of a
// bot, the area of every spawn point (where a player is put, 9 units above it), and the ways drawn
// from above over the map's floors, one colour per kind of way, with the longest route between two
// spawn points walked way by way over them. Every route between two spawn points is timed as a bot
// times it (q3/server/q3_aas_route.hpp). Without a pack, a small bot map of two rooms is written,
// read back and asked the same, so the smoke run needs no game data.
//
// ge:summary Lab: Quake III Arena's bot map (.aas) read from a pack, its ways drawn from above
// ge:keywords lab q3 aas bot-map se-q3-aas reachability travel-type spawn-areas plan-view
// ge:keywords routes travel-time
// ge:skill bots shooter labs
// ge:test tests/shooters_edge_q3_aas_test.cpp
#include <array>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "brush/map.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "shooters_edge/labs/q3_lab_maps.hpp"
#include "shooters_edge/q3/server/q3_aas.hpp"
#include "shooters_edge/q3/server/q3_aas_move.hpp"
#include "shooters_edge/q3/server/q3_aas_route.hpp"
#include "shooters_edge/q3/server/q3_bot_settings.hpp"
#include "shooters_edge/server/md4.hpp"

namespace {

namespace gl = ge::lab;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
namespace lb = shooters_edge::labs;

// Each kind of way: its name and its colour on the plan.
struct Kind {
  sv::Q3Travel travel;
  const char* name;
  gl::Rgba colour;
};
constexpr std::array<Kind, 19> kKinds = {{
    {sv::Q3Travel::invalid, "invalid", {120, 120, 120, 255}},
    {sv::Q3Travel::walk, "walk", {70, 130, 200, 255}},
    {sv::Q3Travel::crouch, "crouch", {120, 90, 200, 255}},
    {sv::Q3Travel::barrier_jump, "barrier jump", {240, 200, 60, 255}},
    {sv::Q3Travel::jump, "jump", {250, 150, 50, 255}},
    {sv::Q3Travel::ladder, "ladder", {160, 120, 80, 255}},
    {sv::Q3Travel::walk_off_ledge, "walk off ledge", {130, 200, 120, 255}},
    {sv::Q3Travel::swim, "swim", {60, 200, 220, 255}},
    {sv::Q3Travel::water_jump, "water jump", {120, 230, 230, 255}},
    {sv::Q3Travel::teleport, "teleport", {230, 90, 230, 255}},
    {sv::Q3Travel::elevator, "elevator", {250, 250, 250, 255}},
    {sv::Q3Travel::rocket_jump, "rocket jump", {240, 70, 60, 255}},
    {sv::Q3Travel::bfg_jump, "bfg jump", {150, 250, 90, 255}},
    {sv::Q3Travel::grapple, "grapple", {200, 200, 120, 255}},
    {sv::Q3Travel::double_jump, "double jump", {250, 180, 120, 255}},
    {sv::Q3Travel::ramp_jump, "ramp jump", {250, 210, 150, 255}},
    {sv::Q3Travel::strafe_jump, "strafe jump", {250, 230, 180, 255}},
    {sv::Q3Travel::jump_pad, "jump pad", {255, 230, 0, 255}},
    {sv::Q3Travel::func_bob, "func bob", {180, 180, 255, 255}},
}};

const Kind* kind_of(sv::Q3Travel t) {
  for (const Kind& k : kKinds)
    if (k.travel == t) return &k;
  return nullptr;
}

// Two rooms side by side, a walk each way: what the smoke run reads.
sv::Q3Aas two_rooms() {
  sv::Q3Aas a;
  a.boxes = {{sv::kQ3AasPresenceStand, 0, {-15, -15, -24}, {15, 15, 32}}};
  a.corners = {{0, -64, 0}, {0, 64, 0}};
  a.planes = {{{1, 0, 0}, 0, 0}};
  a.edges = {{{0, 0}}, {{0, 1}}};
  a.edge_index = {1};
  a.faces = {{}, {0, sv::kQ3AasFaceSolid, 1, 0, 2, 1}};
  a.face_index = {1, -1};
  a.areas = {{},
             {1, 1, 0, {-128, -64, 0}, {0, 64, 64}, {-64, 0, 0}},
             {2, 1, 1, {0, -64, 0}, {128, 64, 64}, {64, 0, 0}}};
  a.settings = {{},
                {0, sv::kQ3AasGrounded, sv::kQ3AasPresenceStand, 1, 0, 1, 1},
                {0, sv::kQ3AasGrounded, sv::kQ3AasPresenceStand, 1, 1, 1, 2}};
  const auto walk = static_cast<int32_t>(sv::Q3Travel::walk);
  a.ways = {
      {}, {2, 1, 1, {-1, 0, 0}, {1, 0, 0}, walk, 10}, {1, -1, 1, {1, 0, 0}, {-1, 0, 0}, walk, 10}};
  a.nodes = {{}, {0, {-2, -1}}};
  a.clusters = {{}, {2, 2, 0, 0}};
  return a;
}

void run(gl::Lab& lab) {
  const std::string pack = lab.arg("pack"), name = lab.arg("map");
  std::vector<uint8_t> file, bsp;
  std::string error;
  std::shared_ptr<const ge::brush::Map> map;
  if (pack.empty()) {
    file = sv::q3_aas_bytes(two_rooms());
  } else {
    const auto read = lb::pack_reader(pack);
    std::string bytes;
    if (!read("maps/" + name + ".aas", bytes)) {
      lab.fail("the pack " + pack + " holds no maps/" + name + ".aas",
               "next: pass --map=<a map of that pack that has a bot map, such as q3dm17>");
      return;
    }
    file.assign(bytes.begin(), bytes.end());
    if (read("maps/" + name + ".bsp", bytes)) bsp.assign(bytes.begin(), bytes.end());
    sv::MapSpec spec;
    if (!lb::match_map(lab, spec)) return;
    map = spec.brushes;
  }
  sv::Q3Aas aas;
  if (!sv::q3_aas_read(file, aas, error)) {
    lab.fail("the bot map does not read: " + error,
             "next: read q3_aas_read (q3/server/q3_aas.cpp) at the lump named. Skill: bots.");
    return;
  }
  const std::string shown = pack.empty() ? std::string("two rooms") : name;

  gl::LabTable lumps{"the bot map of " + shown + ", lump by lump", {"lump", "records"}, {}};
  const auto row = [&](const char* what, size_t n) {
    lumps.rows.push_back({what, std::to_string(n)});
    lab.metric(std::string("lumps.") + what, static_cast<double>(n), "records");
  };
  row("areas", aas.areas.size());
  row("ways", aas.ways.size());
  row("faces", aas.faces.size());
  row("nodes", aas.nodes.size());
  row("planes", aas.planes.size());
  row("clusters", aas.clusters.size());
  row("portals", aas.portals.size());
  lab.table(lumps);
  lab.metric("version", aas.version, "version");
  if (!bsp.empty()) {
    const bool same = static_cast<int32_t>(sv::md4_word(bsp)) == aas.map_checksum;
    lab.metric("checksum-matches-map", same ? 1 : 0, "flag");
    if (!same)
      lab.fail("the bot map of " + name + " was made for another version of the map",
               "next: compare its checksum with md4_word of the map file. Skill: bots.");
  }

  // The ways by what they ask of a bot.
  std::array<int, sv::kQ3TravelKinds> count{};
  int unknown = 0;
  for (size_t i = 1; i < aas.ways.size(); ++i) {  // way 0 holds nothing
    const sv::Q3AasWay& w = aas.ways[i];
    const int k = static_cast<int>(sv::q3_travel_of(w));
    if (k >= 0 && k < sv::kQ3TravelKinds && kind_of(sv::q3_travel_of(w)) != nullptr)
      ++count[static_cast<size_t>(k)];
    else
      ++unknown;
  }
  gl::LabTable ways{"the ways between areas by what they ask of a bot", {"way", "count"}, {}};
  for (const Kind& k : kKinds) {
    const int n = count[static_cast<size_t>(k.travel)];
    if (n == 0) continue;
    ways.rows.push_back({k.name, std::to_string(n)});
    std::string key = k.name;
    for (char& c : key)
      if (c == ' ') c = '-';
    lab.metric("ways." + key, n, "ways");
  }
  lab.table(ways);
  lab.metric("ways.unknown-kind", unknown, "ways");
  if (unknown > 0)
    lab.fail(std::to_string(unknown) + " ways are of a kind the bots do not know",
             "next: read the kinds in q3/server/q3_aas.hpp (Q3Travel). Skill: bots.");

  // The spawn points' areas: a bot map that misses one cannot route a bot from it.
  std::vector<sh::Vec3f> spawns;
  if (map != nullptr) {
    for (const ge::brush::Entity& e : map->entities) {
      if (e.get("classname") != "info_player_deathmatch") continue;
      const std::string& at = e.get("origin");
      char* end = nullptr;
      const float x = std::strtof(at.c_str(), &end);
      const float y = std::strtof(end, &end);
      const float z = std::strtof(end, &end);
      spawns.push_back({x, y, z + 9});  // a player is put 9 units above his spawn point
    }
  } else {
    spawns = {{-64, 0, 24}, {64, 0, 24}};
  }
  int placed = 0;
  for (const sh::Vec3f p : spawns)
    if (sv::q3_aas_area_at(aas, p) > 0) ++placed;
  lab.metric("spawns", static_cast<double>(spawns.size()), "spawns");
  lab.metric("spawns-in-an-area", placed, "spawns");
  if (placed != static_cast<int>(spawns.size()))
    lab.fail(std::to_string(spawns.size() - static_cast<size_t>(placed)) + " of " +
                 std::to_string(spawns.size()) + " spawn points lie in no area of the bot map",
             "next: read q3_aas_area_at (q3/server/q3_aas.cpp). Skill: bots.");

  // Routes between every two spawn points, as a bot with the default kinds of way times them, and
  // the longest of them walked way by way.
  sv::Q3AasRoutes routes = sv::q3_aas_routes(aas);
  int found = 0, asked = 0, longest = 0;
  size_t from_at = 0, to_at = 0;
  double total = 0;
  for (size_t i = 0; i < spawns.size(); ++i) {
    for (size_t j = 0; j < spawns.size(); ++j) {
      if (i == j) continue;
      ++asked;
      int32_t time = 0, way = 0;
      const int32_t from = sv::q3_aas_area_at(aas, spawns[i]),
                    to = sv::q3_aas_area_at(aas, spawns[j]);
      if (!sv::q3_aas_route(routes, from, &spawns[i], to, sv::q3tfl::kDefault, time, way)) continue;
      ++found;
      total += time;
      if (time > longest) {
        longest = time;
        from_at = i;
        to_at = j;
      }
    }
  }
  lab.metric("routes.asked", asked, "routes");
  lab.metric("routes.found", found, "routes");
  lab.metric("routes.mean-time", found > 0 ? total / found / 100 : 0, "s");
  lab.metric("routes.longest-time", longest / 100.0, "s");
  lab.metric("routes.tables", static_cast<double>(routes.area_tables.size()), "tables");
  if (found != asked)
    lab.fail(std::to_string(asked - found) + " of " + std::to_string(asked) +
                 " routes between spawn points were not found",
             "next: read q3_aas_route (q3/server/q3_aas_route.cpp). Skill: bots.");
  // The longest route, way by way: the place a bot heads for after each.
  std::vector<sh::Vec3f> walked;
  if (found > 0) {
    int32_t area = sv::q3_aas_area_at(aas, spawns[from_at]);
    const int32_t goal = sv::q3_aas_area_at(aas, spawns[to_at]);
    sh::Vec3f at = spawns[from_at];
    walked.push_back(at);
    for (int step = 0; step < 512 && area != goal; ++step) {
      int32_t time = 0, way = 0;
      if (!sv::q3_aas_route(routes, area, &at, goal, sv::q3tfl::kDefault, time, way)) break;
      const sv::Q3AasWay& w = aas.ways[static_cast<size_t>(way)];
      walked.push_back(w.start);
      walked.push_back(w.end);
      at = w.end;
      area = w.area;
    }
    walked.push_back(spawns[to_at]);
    lab.metric("routes.longest-ways", static_cast<double>(walked.size() / 2), "ways");
    if (area != goal)
      lab.fail("the longest route did not reach its goal when walked way by way",
               "next: read q3_aas_route (q3/server/q3_aas_route.cpp). Skill: bots.");
  }

  // The bots' foresight on the bot map: every spawn point stood on, and every walking way run
  // from its start towards its end until the body enters the way's area.
  const sv::Q3AasPhysics physics = sv::q3_aas_physics_from(sv::q3_bot_settings());
  int grounded = 0;
  for (const sh::Vec3f p : spawns)
    grounded += sv::q3_aas_on_ground(aas, nullptr, physics, p, sv::kQ3AasPresenceStand, -1);
  lab.metric("foresight.spawns-on-ground", grounded, "spawns");
  int walks = 0, reached = 0;
  for (size_t i = 1; i < aas.ways.size(); ++i) {
    const sv::Q3AasWay& w = aas.ways[i];
    if (sv::q3_travel_of(w) != sv::Q3Travel::walk) continue;
    ++walks;
    sv::Q3AasMoveAsk ask;
    ask.origin = w.start;
    ask.origin.z += 1;
    sh::Vec3f dir{w.end.x - w.start.x, w.end.y - w.start.y, 0};
    sh::normalize(dir);
    ask.wish = dir * 400;
    ask.wish_frames = ask.frames = 20;
    ask.stop = sv::q3se::kEnterArea;
    ask.stop_area = w.area;
    sv::Q3AasMove move;
    if (sv::q3_aas_predict(aas, nullptr, sv::Q3AasWorld{}, physics, ask, move) &&
        move.stopped_by == sv::q3se::kEnterArea)
      ++reached;
  }
  lab.metric("foresight.walks", walks, "ways");
  lab.metric("foresight.walks-reached", reached, "ways");

  if (map == nullptr) return;
  // The ways from above: each from its start to its end, in its kind's colour.
  lb::Plan plan = lb::plan_of(*map);
  for (int pass = 0; pass < 2; ++pass) {  // walks first, so the rarer kinds sit on top
    for (const sv::Q3AasWay& w : aas.ways) {
      const Kind* k = kind_of(sv::q3_travel_of(w));
      if (k == nullptr || (k->travel == sv::Q3Travel::walk) != (pass == 0)) continue;
      gl::draw_line(plan.picture, plan.px(w.start.x), plan.py(w.start.y), plan.px(w.end.x),
                    plan.py(w.end.y), k->colour);
    }
  }
  for (const sh::Vec3f p : spawns)
    gl::draw_ring(plan.picture, plan.px(p.x), plan.py(p.y), 5, {255, 255, 255, 255});
  int x = 8;
  for (const Kind& k : kKinds) {
    if (count[static_cast<size_t>(k.travel)] == 0) continue;
    gl::draw_text(plan.picture, x, 6, k.name, k.colour, 1);
    x += 8 * static_cast<int>(std::string(k.name).size()) + 14;
  }
  for (size_t k = 1; k < walked.size(); ++k)
    gl::draw_line(plan.picture, plan.px(walked[k - 1].x) + 1, plan.py(walked[k - 1].y),
                  plan.px(walked[k].x) + 1, plan.py(walked[k].y), {255, 255, 255, 255});
  lab.shot(
      {"ways",
       "THE BOT MAP OF " + name + ", FROM ABOVE",
       "Every way a bot can take from one area of the bot map into the next, drawn from its "
       "start to its end over the map's floors, one colour per kind. White rings are the "
       "spawn points, the white line the longest route between two of them, way by way.",
       "walks covering every floor, jumps and drops at the ledges, jump pads and teleporters "
       "where the map has them",
       {{"areas", std::to_string(aas.areas.size())}, {"ways", std::to_string(aas.ways.size())}}},
      plan.picture);
}

const gl::LabSpec kSpec{
    "se-q3-aas",
    gl::LabKind::picture,
    "game:shooters_edge",
    "Quake III Arena's bot map read from a pack: its lumps, its ways, its spawn points' areas",
    "bots",
    "Does the bot map read whole and checked, made for this map, with every spawn point in an "
    "area and the ways of every kind the map needs?",
    {{"pack", "", "a pack of the game's (pak0.pk3) to read the map and its bot map from"},
     {"map", "q3dm17", "the map read with --pack"}},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
