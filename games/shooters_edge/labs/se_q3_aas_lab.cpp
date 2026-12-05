// LAB `se-q3-aas`: QUAKE III ARENA'S BOT MAP READ (q3/server/q3_aas.hpp), the map its own bots plan
// and move by. With `--pack` and `--map`, the map's `maps/<map>.aas` from the player's pack: its
// lumps counted, its checksum against the map file's, every way between areas by what it asks of a
// bot, the area of every spawn point (on the floor below where a player is put), and the ways drawn
// from above over the map's floors, one colour per kind of way, with the longest route between two
// spawn points walked way by way over them. Every route between two spawn points is timed as a bot
// times it (q3/server/q3_aas_route.hpp), foreseen walks are run (q3_aas_move.hpp), and a bot is
// sent from every spawn point to every other on foot by the bots' own moving (q3_bot_move.hpp), its
// hands run through the game's player move over the map's brushes, its track drawn. Without a pack,
// a small bot map of two rooms is written, read back and asked the same, so the smoke run needs no
// game data.
//
// ge:summary Lab: Quake III Arena's bot map read from a pack, its ways drawn, bots moved across it
// ge:keywords lab q3 aas bot-map se-q3-aas reachability travel-type spawn-areas plan-view
// ge:keywords routes travel-time bot-move bots-moving q3_bot_move_to_goal
// ge:skill bots shooter labs
// ge:test tests/shooters_edge_q3_aas_test.cpp
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "brush/map.hpp"
#include "brush/trace.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "shooters_edge/labs/q3_lab_maps.hpp"
#include "shooters_edge/q3/defs/q3_move.hpp"
#include "shooters_edge/q3/defs/q3_move_scenarios.hpp"
#include "shooters_edge/q3/defs/q3_player_entity.hpp"
#include "shooters_edge/q3/server/q3_aas.hpp"
#include "shooters_edge/q3/server/q3_aas_move.hpp"
#include "shooters_edge/q3/server/q3_aas_route.hpp"
#include "shooters_edge/q3/server/q3_bot_hands.hpp"
#include "shooters_edge/q3/server/q3_bot_move.hpp"
#include "shooters_edge/q3/server/q3_bot_settings.hpp"
#include "shooters_edge/q3/server/q3_brush_collide.hpp"
#include "shooters_edge/server/md4.hpp"

namespace {

namespace gl = ge::lab;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
namespace gc = ge::classic;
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

// The bot map's questions of the world answered by the map's brushes: a box's line and a point's
// contents, the world's entity when the line meets a brush.
sv::Q3AasWorld bot_world(sv::Q3Collide& collide) {
  sv::Q3AasWorld w;
  w.context = &collide;
  w.contents = [](void* ctx, sh::Vec3f p) {
    const auto& c = *static_cast<sv::Q3Collide*>(ctx);
    return c.contents(c.ctx, p, 0, {}, {});
  };
  w.trace = [](void* ctx, sh::Vec3f from, sh::Vec3f mins, sh::Vec3f maxs, sh::Vec3f to, int32_t,
               int32_t mask, sv::Q3AasWorldHit& hit) {
    const auto& c = *static_cast<sv::Q3Collide*>(ctx);
    const gc::Q3Trace t = c.sweep(c.ctx, from, to, mins, maxs, 0, {}, {}, mask);
    hit.start_solid = t.start_solid;
    hit.all_solid = t.all_solid;
    hit.fraction = t.fraction;
    hit.end = t.end;
    hit.entity = t.fraction < 1 || t.start_solid ? sv::kQ3AasWorldEntity : sv::kQ3AasNoEntity;
  };
  return w;
}

// A bot's body: the game's player move over the map's brushes.
class Body {
 public:
  Body(sv::Q3Collide& collide, sh::Vec3f at) : ps_(gc::q3_spawn_state(at)) {
    world_.ctx = &collide;
    world_.trace = [](void* ctx, sh::Vec3f a, sh::Vec3f mins, sh::Vec3f maxs, sh::Vec3f b, int32_t,
                      int32_t mask) {
      const auto& c = *static_cast<sv::Q3Collide*>(ctx);
      gc::Q3Trace t = c.sweep(c.ctx, a, b, mins, maxs, 0, {}, {}, mask);
      if (t.fraction < 1 || t.start_solid) t.entity = gc::kQ3EntityWorld;  // the map's own
      return t;
    };
    world_.contents = [](void* ctx, sh::Vec3f p, int32_t) {
      const auto& c = *static_cast<sv::Q3Collide*>(ctx);
      return c.contents(c.ctx, p, 0, {}, {});
    };
  }
  sh::Vec3f origin() const { return vec(ps_.origin); }
  sh::Vec3f velocity() const { return vec(ps_.velocity); }
  bool grounded() const { return ps_.ground_entity != gc::kQ3EntityNone; }
  // One think's hands: two server frames.
  void play(const sv::Q3BotHands& hands) {
    const bool jump = hands.actions & (sv::q3act::kJump | sv::q3act::kDelayedJump);
    const bool crouch = hands.actions & sv::q3act::kCrouch && !jump;
    // The move relative to the view's yaw (and its pitch when the hands move up or down), the
    // bots' top speed of 400 a full key press.
    sh::Vec3f facing = hands.view;
    if (hands.dir.z == 0) facing.x = 0;
    facing.z = 0;
    const float turn[3] = {facing.x, facing.y, facing.z};
    const sh::ViewAxes axes = gc::q3_view_axes(turn);
    const sh::Vec3f forward = axes.forward, right = axes.right;
    const float press = hands.speed * 127 / 400;
    gc::Q3Command c{};
    for (int k = 0; k < 3; ++k)
      c.angles[k] = (gc::q3_angle_to_short(hands.view[k]) - ps_.delta_angles[k]) & 65535;
    c.forward_move = clamp_press(sh::dot(forward, hands.dir) * press);
    c.right_move = clamp_press(sh::dot(right, hands.dir) * press);
    float rise = std::abs(forward.z) * hands.dir.z * press;
    if (jump) rise += 127;
    if (crouch) rise -= 127;
    c.up_move = clamp_press(rise);
    c.weapon = static_cast<uint8_t>(gc::kQ3Machinegun);
    for (int frame = 0; frame < 2; ++frame) {
      c.server_time = ps_.command_time + 50;
      gc::Q3Move m{};
      m.cmd = c;
      gc::q3_move(ps_, m, world_);
    }
  }

 private:
  static sh::Vec3f vec(const float v[3]) { return {v[0], v[1], v[2]}; }
  static int8_t clamp_press(float v) {
    return static_cast<int8_t>(v > 127 ? 127 : v < -127 ? -127 : static_cast<int>(v));
  }
  gc::Q3PlayerState ps_{};
  gc::Q3World world_{};
};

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

  // The spawn points' areas, on the floor below each: a bot map that misses one cannot route a
  // bot from it.
  std::vector<sh::Vec3f> spawns;
  if (map != nullptr) {
    for (const ge::brush::Entity& e : map->entities) {
      if (e.get("classname") != "info_player_deathmatch") continue;
      const std::string& at = e.get("origin");
      char* end = nullptr;
      const float x = std::strtof(at.c_str(), &end);
      const float y = std::strtof(end, &end);
      const float z = std::strtof(end, &end);
      // A player is put 9 units above the spawn point and falls to the floor below: where the
      // bot map's standing body comes down is where a bot starts.
      const sh::Vec3f put{x, y, z + 9};
      const sv::Q3AasHit fall =
          sv::q3_aas_trace(aas, put, {x, y, z - 256}, sv::kQ3AasPresenceStand, nullptr, -1);
      spawns.push_back(fall.start_solid || fall.fraction >= 1 ? put : fall.end);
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
    const size_t ways_walked = walked.size() / 2;  // each way adds its start and end
    lab.metric("routes.longest-ways", static_cast<double>(ways_walked), "ways");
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

  // Bots moving over a map: from every spawn point to every other, a bot thinks ten times a second
  // and its hands become two 50 ms commands of the game's own player move over the map's brushes.
  // The kinds of way that need the rest of the game (teleporters, jump pads, movers, weapon jumps)
  // are left out.
  constexpr int32_t kOnFoot = sv::q3tfl::kWalk | sv::q3tfl::kCrouch | sv::q3tfl::kBarrierJump |
                              sv::q3tfl::kJump | sv::q3tfl::kWalkOffLedge | sv::q3tfl::kAir;
  constexpr int kMostThinks = 400;  // 40 seconds
  const sv::Q3BotSettings settings = sv::q3_bot_settings();
  std::unique_ptr<ge::brush::BrushTracer> tracer;
  sv::Q3Collide collide;
  if (map != nullptr) {
    tracer = std::make_unique<ge::brush::BrushTracer>(*map);
    collide = sv::q3_brush_collide(*tracer);
  }
  struct Track {
    std::vector<sh::Vec3f> at;
    bool reached = false;
  };
  std::vector<Track> tracks;
  int moved = 0, arrived = 0, thinks = 0;
  for (size_t i = 0; i < spawns.size(); ++i) {
    for (size_t j = 0; j < spawns.size(); ++j) {
      const int32_t goal_area = sv::q3_aas_area_at(aas, spawns[j]);
      int32_t time = 0, way = 0;
      if (map == nullptr || i == j ||
          !sv::q3_aas_route(routes, sv::q3_aas_area_at(aas, spawns[i]), &spawns[i], goal_area,
                            kOnFoot, time, way))
        continue;
      ++moved;
      sv::Q3BotLib bots = sv::q3_bot_lib(aas, settings, sv::q3_bot_models(*map));
      bots.world = bot_world(collide);
      sv::Q3BotMoveState ms;
      sv::Q3BotGoal goal;
      goal.origin = spawns[j];
      goal.area = goal_area;
      Track track;
      Body body(collide, spawns[i]);
      for (int n = 0; n < kMostThinks && !track.reached; ++n) {
        track.at.push_back(body.origin());
        sv::Q3BotMoveInit init;
        init.origin = body.origin();
        init.velocity = body.velocity();
        init.think_time = 0.1f;
        init.flags = body.grounded() ? sv::q3mfl::kOnGround : 0;
        sv::q3_bot_move_begin(ms, init);
        const sv::Q3BotMoveResult r = sv::q3_bot_move_to_goal(bots, ms, &goal, kOnFoot);
        sv::Q3BotHands& hands = bots.hands[0];
        if (r.flags & sv::q3mr::kMovementView)
          hands.view = r.view;
        else if (hands.speed > 0)
          hands.view = gc::q3_to_angles(hands.dir);
        body.play(hands);
        sv::q3_bot_hands_reset(hands);
        bots.time += 0.1f;
        ++thinks;
        track.reached = sv::q3_aas_area_at(aas, body.origin()) == goal_area;
      }
      track.at.push_back(body.origin());
      arrived += track.reached;
      tracks.push_back(std::move(track));
    }
  }
  lab.metric("moving.routes", moved, "routes");
  lab.metric("moving.arrived", arrived, "routes");
  lab.metric("moving.mean-time", moved > 0 ? thinks / 10.0 / moved : 0, "s");
  if (arrived < moved)
    lab.fail(std::to_string(moved - arrived) + " of " + std::to_string(moved) +
                 " bots moving on foot did not reach the spawn point they were sent to",
             "next: run the lab with --map=" + shown +
                 " and read the moves picture's red ends; the moving is q3_bot_move_to_goal "
                 "(q3/server/q3_bot_move.cpp). Skill: bots.");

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

  // The bots' tracks over the same floors: green where a bot reached its goal, red where not.
  lb::Plan moves = lb::plan_of(*map);
  for (const Track& t : tracks) {
    const gl::Rgba colour = t.reached ? gl::Rgba{90, 230, 120, 255} : gl::Rgba{255, 70, 60, 255};
    for (size_t k = 1; k < t.at.size(); ++k)
      gl::draw_line(moves.picture, moves.px(t.at[k - 1].x), moves.py(t.at[k - 1].y),
                    moves.px(t.at[k].x), moves.py(t.at[k].y), colour);
    if (!t.reached)
      gl::draw_ring(moves.picture, moves.px(t.at.back().x), moves.py(t.at.back().y), 4, colour);
  }
  for (const sh::Vec3f p : spawns)
    gl::draw_ring(moves.picture, moves.px(p.x), moves.py(p.y), 5, {255, 255, 255, 255});
  lab.shot({"moves",
            "BOTS MOVING ON FOOT ACROSS " + name,
            "A bot sent from every spawn point (white rings) to every other by the bots' own "
            "moving, its hands turned into the game's commands and run through the game's own "
            "player move over the map's brushes, walking, jumping, crouching and dropping only. "
            "Green tracks reached their goal; "
            "red ones end in a ring where the bot stood when it gave up or the time ran out.",
            "green tracks following the routes over every floor, few or no red rings",
            {{"routes", std::to_string(moved)}, {"arrived", std::to_string(arrived)}}},
           moves.picture);
}

const gl::LabSpec kSpec{
    "se-q3-aas",
    gl::LabKind::picture,
    "game:shooters_edge",
    "Quake III Arena's bot map read from a pack: its lumps, its ways, its spawn points' areas",
    "bots",
    "Does the bot map read whole and checked, made for this map, with every spawn point in an "
    "area and the ways of every kind the map needs, and do bots moved by it reach every spawn "
    "point on foot?",
    {{"pack", "", "a pack of the game's (pak0.pk3) to read the map and its bot map from"},
     {"map", "q3dm17", "the map read with --pack"}},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
