// LAB `se-q2-unit`: A UNIT OF QUAKE II'S CAMPAIGN PLAYED START TO END BY A SCRIPT
// (bot/q2/runs/q2_unit.hpp). A fighter plays Quake II's single-player game on its own rules from
// the unit's first map, finding each map's way out off its entities alone (the exit, else the
// button, key or trigger that opens the way, else a place not seen yet), through every level change
// of the unit until an exit leads out of it. God mode is on: the run is about the way through.
//
// THE TABLE, a map a row: how long he took and where its exit led; the keys on the map and the ones
// he took; the objectives and secrets the level counts and those found; the help messages; the
// monsters and those killed; the plan's steps done. THE PICTURES, a map each: the map on the live
// map's plate (livemap/route.hpp, as every campaign lab draws a run; the fixture's untextured
// halls outlined instead) with his track, the keys (green, ringed red once taken) and the exits.
// It links the live map, so it builds with the GPU, as Quake's campaign lab does.
//
// Without `--game` the unit is our own: three floored halls of brushes in a pack, so CI needs no
// game data and the run is a digest. The first is split by a wall whose door only opens for the
// blue key lying in the west; the second's door opens from a button and an objective lies past it;
// the third has a secret and the exit out of the unit. With `--game=<folder>` (the folder holding
// Quake II's base folder) the unit comes from its packs (`--first`, the full game's first map by
// default; `--first=base2$base1` starts on base2 as if arrived from base1), for PRIVATE pictures
// only. `--mod=xatrix` plays The Reckoning's rules over its maps from its own first map. Built on
// the release preset a map's run takes seconds, not the debug build's minutes.
//
// ge:summary Lab: a unit of Quake II played start to end by a script: exits, keys, objectives
// ge:keywords lab se-q2-unit q2 unit play-through scripted-playthrough run_q2_unit route-picture
// ge:keywords exit key trigger_key objective target_goal secret target_help way-through
// ge:skill shooter labs bots
// ge:test tests/shooters_edge_q2_unit_test.cpp
#include <algorithm>
#include <cstdio>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "bot/q2/runs/q2_unit.hpp"
#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "core/num_text.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/games/q2/defs/q2_move.hpp"
#include "shooters_edge/livemap/route.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "vfs/pak.hpp"

namespace gc = ge::classic;

namespace {

namespace gl = ge::lab;
namespace br = ge::bsp;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
namespace cl = shooters_edge::client;
namespace pf = shooters_edge::profiles;
namespace bt = shooters_edge::bots;
namespace lv = shooters_edge::livemap;

using Pairs = std::vector<std::pair<std::string, std::string>>;

// A hall 2048 by 1024 (x -1024..1024, y -512..512) split at x 0 by a wall with a doorway, the
// doorway shut by a door `door` names (none: left open), and `extra` entities; `extra_models` brush
// boxes, each an entity's model `*k` in order after the door's.
struct Hall {
  br::BrushWorld world;
  int models = 1;
  Hall() {
    world.models.resize(1);
    box(0, -1024, -512, -16, 1024, 512, 0);
    box(0, -1040, -512, -16, -1024, 512, 256);
    box(0, 1024, -512, -16, 1040, 512, 256);
    box(0, -1040, 512, -16, 1040, 528, 256);
    box(0, -1040, -528, -16, 1040, -512, 256);
    box(0, -8, -512, 0, 8, -64, 256);  // the dividing wall, the doorway at y -64..64
    box(0, -8, 64, 0, 8, 512, 256);
    box(0, -8, -64, 128, 8, 64, 256);  // above the doorway
  }
  void box(int model, float x0, float y0, float z0, float x1, float y1, float z1) {
    const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
    world.models[static_cast<size_t>(model)].push_back(
        br::box_brush(lo, hi, sh::kSqSolid, "world/wall"));
  }
  // A brush entity: a box as model `*k`, its pairs.
  void brush(float x0, float y0, float z0, float x1, float y1, float z1, Pairs pairs) {
    world.models.emplace_back();
    box(models, x0, y0, z0, x1, y1, z1);
    pairs.emplace_back("model", "*" + std::to_string(models++));
    put(std::move(pairs));
  }
  void put(Pairs pairs) {
    br::Entity e;
    e.pairs = std::move(pairs);
    world.entities.push_back(e);
  }
  bool write(std::vector<uint8_t>& out, std::string& error) {
    return br::write_brush_world(world, &out, &error);
  }
};

void start(Hall& h) {
  h.put({{"classname", "info_player_start"}, {"origin", "-800 0 24"}, {"angle", "0"}});
}

// The doorway's door, named `name`, sliding up out of the way.
void door(Hall& h, const char* name) {
  h.brush(-8, -64, 0, 8, 64, 128,
          {{"classname", "func_door"}, {"targetname", name}, {"angle", "-1"}, {"wait", "-1"}});
}

// A trigger box at x0..x1 across the hall's width firing `target` once.
void trigger(Hall& h, float x0, float x1, const char* target) {
  h.brush(x0, -512, 0, x1, 512, 96, {{"classname", "trigger_once"}, {"target", target}});
}

void exit_to(Hall& h, const char* map) {
  h.brush(900, -96, 0, 1000, 96, 96, {{"classname", "trigger_multiple"}, {"target", "out"}});
  h.put({{"classname", "target_changelevel"}, {"targetname", "out"}, {"map", map}});
}

bool unit(std::vector<uint8_t>& pak, std::string& error) {
  std::vector<uint8_t> a, b, c;
  {  // the first: the blue key in the west, the door its lock opens
    Hall h;
    start(h);
    h.put({{"classname", "key_blue_key"}, {"origin", "-600 400 24"}});
    door(h, "gate");
    h.brush(-120, -64, 0, -40, 64, 96, {{"classname", "trigger_multiple"}, {"target", "lock"}});
    h.put({{"classname", "trigger_key"},
           {"targetname", "lock"},
           {"item", "key_blue_key"},
           {"target", "gate"}});
    trigger(h, -400, -380, "first_help");
    h.put({{"classname", "target_help"},
           {"targetname", "first_help"},
           {"message", "Find the blue key."},
           {"spawnflags", "1"}});
    exit_to(h, "unit2");
    if (!h.write(a, error)) return false;
  }
  {  // the second: a button opens the door, an objective past it
    Hall h;
    start(h);
    door(h, "gate");
    h.brush(-500, 496, 32, -440, 512, 96,
            {{"classname", "func_button"}, {"target", "gate"}, {"angle", "90"}});
    trigger(h, 300, 320, "goal");
    h.put({{"classname", "target_goal"}, {"targetname", "goal"}});
    exit_to(h, "unit3");
    if (!h.write(b, error)) return false;
  }
  {  // the third: a secret, and the exit out of the unit
    Hall h;
    start(h);
    h.brush(-600, 300, 0, -500, 400, 96, {{"classname", "trigger_once"}, {"target", "found"}});
    h.put({{"classname", "target_secret"}, {"targetname", "found"}});
    exit_to(h, "*next");
    if (!h.write(c, error)) return false;
  }
  return ge::vfs::write_pak({{"maps/unit1.bsp", a}, {"maps/unit2.bsp", b}, {"maps/unit3.bsp", c}},
                            &pak, &error);
}

struct Loader {
  const cl::SearchPath* files = nullptr;
  std::vector<std::shared_ptr<const br::Map>> read;  // each map read, by the order asked
  std::vector<std::vector<uint8_t>> bytes;           // each map file's bytes, the same order
  bool keep = true;  // false: none kept (the gear's earlier maps, read once)
};

bool load(void* ctx, const std::string& name, sv::MapSpec& out, std::string& error) {
  Loader& l = *static_cast<Loader*>(ctx);
  std::unique_ptr<cl::LoadedMap> m = cl::load_named_map(*l.files, name, error);
  if (!m) return false;
  auto read = std::make_shared<br::Map>();
  if (!br::read_bsp(m->file, read.get(), &error)) return false;
  out = sv::MapSpec();
  out.name = name;
  out.brushes = read;
  if (l.keep) {
    l.read.push_back(read);
    l.bytes.push_back(std::move(m->file));
  }
  return true;
}

// The map from above with no plate to draw on (the fixture's halls, untextured): its floors
// outlined, his track, the keys and the exits.
gl::Picture sketch(const br::Map& map, const bt::UnitMap& um) {
  constexpr int kSize = 560, kPad = 24;
  gl::Picture p = gl::create_picture(kSize, kSize + 40, {18, 18, 22});
  if (map.models.empty()) return p;
  float lo[3], hi[3];
  for (int k = 0; k < 3; k++) {
    lo[k] = map.models[0].mins[k];
    hi[k] = map.models[0].maxs[k];
  }
  const float span = std::max({hi[0] - lo[0], hi[1] - lo[1], 1.0f});
  const auto px = [&](float x, float y) {
    return std::pair<double, double>{kPad + (x - lo[0]) / span * (kSize - 2 * kPad),
                                     kPad + (hi[1] - y) / span * (kSize - 2 * kPad)};
  };
  const float zspan = std::max(hi[2] - lo[2], 1.0f);
  for (const br::Surface& f : map.surfaces) {
    if (f.kind == br::SurfaceKind::sky) continue;
    for (uint32_t t = 0; t + 2 < f.count; t += 3) {
      const br::Vertex* v[3];
      for (int k = 0; k < 3; k++) v[k] = &map.vertices[map.indices[f.first + t + uint32_t(k)]];
      if (v[0]->nrm[2] < 0.7f) continue;  // floors only
      const float z = (v[0]->pos[2] - lo[2]) / zspan;
      const auto g = static_cast<uint8_t>(50 + 120 * std::clamp(z, 0.0f, 1.0f));
      for (int k = 0; k < 3; k++) {
        const auto [x0, y0] = px(v[k]->pos[0], v[k]->pos[1]);
        const auto [x1, y1] = px(v[(k + 1) % 3]->pos[0], v[(k + 1) % 3]->pos[1]);
        gl::draw_line(p, x0, y0, x1, y1, {g, g, static_cast<uint8_t>(g + 20)});
      }
    }
  }
  for (const sh::Vec3f& n : um.nodes) {  // where he could stand: the nav's nodes
    const auto [x, y] = px(n.x, n.y);
    gl::set_pixel(p, static_cast<int>(x), static_cast<int>(y), {70, 75, 90});
  }
  // His track yellow; a party's partners (`--partners`) each in a colour of their own.
  static const gl::Rgba kPartner[3] = {
      {90, 170, 255, 255}, {240, 90, 220, 255}, {120, 230, 120, 255}};
  for (size_t k = 0; k < um.party.size(); k++)
    for (size_t i = 1; i < um.party[k].size(); i++) {
      const auto [x0, y0] = px(um.party[k][i - 1].x, um.party[k][i - 1].y);
      const auto [x1, y1] = px(um.party[k][i].x, um.party[k][i].y);
      gl::draw_line(p, x0, y0, x1, y1, kPartner[k % 3], 1.5);
    }
  for (size_t i = 1; i < um.track.size(); i++) {
    const auto [x0, y0] = px(um.track[i - 1].x, um.track[i - 1].y);
    const auto [x1, y1] = px(um.track[i].x, um.track[i].y);
    gl::draw_line(p, x0, y0, x1, y1, {255, 210, 60}, 1.5);
  }
  for (const sh::Vec3f& e : um.exits) {
    const auto [x, y] = px(e.x, e.y);
    gl::fill_disc(p, x, y, 7, {70, 140, 255});
  }
  for (size_t k = 0; k < um.keys_at.size(); k++) {
    const auto [x, y] = px(um.keys_at[k].x, um.keys_at[k].y);
    gl::fill_disc(p, x, y, 5, {90, 220, 110});
    if (static_cast<int>(k) < um.keys_taken) {
      gl::draw_ring(p, x, y, 8, {255, 70, 70});
      gl::draw_ring(p, x, y, 9, {255, 70, 70});
    }
  }
  if (!um.track.empty()) {
    const auto [x, y] = px(um.track[0].x, um.track[0].y);
    gl::draw_ring(p, x, y, 6, {255, 255, 255});
  }
  gl::draw_line(p, 10, kSize + 14, 24, kSize + 14, {255, 210, 60}, 2.0);
  gl::draw_text(p, 30, kSize + 10, "HIS WAY", {220, 220, 220});
  gl::fill_disc(p, 100, kSize + 14, 5, {90, 220, 110});
  gl::draw_text(p, 110, kSize + 10, "KEY", {220, 220, 220});
  gl::fill_disc(p, 150, kSize + 14, 6, {70, 140, 255});
  gl::draw_text(p, 160, kSize + 10, "EXIT", {220, 220, 220});
  gl::draw_text(p, 12, kSize + 26,
                um.name + ": " + ge::core::num::to_fixed(um.seconds, 1) + " s, " +
                    (um.finished ? "out to " + um.next : um.end),
                {230, 230, 230});
  return p;
}

// The map from above on the live map's plate (its floors shaded by its own textures, its liquids,
// as every bot picture is drawn): his track, the party's, the exits and the keys (green, ringed
// red once taken). No plate (no palette, or a map that does not draw): the sketch.
gl::Picture overhead(const br::Map& map, const bt::UnitMap& um, std::span<const uint8_t> bytes,
                     std::span<const uint8_t> palette, const cl::SearchPath& files) {
  lv::Plate plate;
  std::string why;
  if (palette.empty() || bytes.empty() ||
      !lv::build_plate(bytes, um.name, palette, 1400, &plate, &why, &files))
    return sketch(map, um);
  lv::RouteMarks marks;
  const auto put = [](std::vector<std::array<float, 3>>& to, const std::vector<sh::Vec3f>& from) {
    for (const sh::Vec3f& v : from) to.push_back({v.x, v.y, v.z});
  };
  put(marks.track, um.track);
  for (const std::vector<sh::Vec3f>& t : um.party) {
    marks.party.emplace_back();
    put(marks.party.back(), t);
  }
  put(marks.exits, um.exits);
  const ge::ui::Image img = lv::draw_route(plate, marks);
  gl::Picture p;
  p.width = img.width;
  p.height = img.height;
  p.rgba = img.rgba;
  const double r = std::max(5.0, static_cast<double>(img.width) / 120.0);
  for (size_t k = 0; k < um.keys_at.size(); k++) {
    const double x = plate.frame.px(um.keys_at[k].x), y = plate.frame.py(um.keys_at[k].y);
    gl::fill_disc(p, x, y, r + 2, {20, 20, 20});
    gl::fill_disc(p, x, y, r, {90, 220, 110});
    if (static_cast<int>(k) < um.keys_taken)
      for (int ring = 0; ring < 3; ring++) gl::draw_ring(p, x, y, r + 3 + ring, {255, 70, 70});
  }
  return p;
}

void run(gl::Lab& lab) {
  const pf::GameProfile& game = *pf::find_game("q2");
  const ge::classic::content::Profile& content = pf::content_of(game);
  std::string error;
  cl::SearchPath files;
  const bool own = lab.arg("game").empty();
  std::string first = "unit1";
  gc::Q2Pack pack = gc::Q2Pack::base;
  if (own) {
    std::vector<uint8_t> pak;
    if (!unit(pak, error) || !cl::add_archive(files, "pak0.pak", std::move(pak), error)) {
      lab.fail(error, "The fixture unit should write and mount. Skill: bsp.");
      return;
    }
  } else {
    const std::string mod = lab.arg("mod");
    if (!cl::open_game_dir(lab.arg("game"), mod.empty() ? std::string(content.base_dir) : mod,
                           files, error, content)) {
      lab.fail(error, "Pass --game=<the folder holding " + std::string(content.base_dir) +
                          "/pak0.pak>. Skill: shooter.");
      return;
    }
    pack = gc::q2_pack_of_folder(mod);
    first = pack == gc::Q2Pack::base ? "base1" : std::string(gc::q2_pack_start_map(pack));
  }
  if (!lab.arg("first").empty()) first = lab.arg("first");
  // The game's palette, which the plate shades a map's own textures by (none: the sketch).
  std::vector<uint8_t> palette_store;
  const std::span<const uint8_t> palette = cl::game_palette(files, palette_store, content);
  Loader loader;
  loader.files = &files;
  bt::UnitOptions opt;
  opt.load = &load;
  opt.load_ctx = &loader;
  opt.first = first;
  opt.pack = pack;
  opt.maps = static_cast<int>(lab.arg_num("maps"));
  opt.map_seconds = lab.arg_num("seconds");
  opt.seed = static_cast<uint32_t>(lab.arg_num("seed"));
  opt.plan = !lab.arg("plan").empty();
  opt.frames = lab.arg("frames");
  opt.complete = !lab.arg("complete").empty();
  opt.ways = lab.arg("ways");
  opt.partners.assign(
      static_cast<size_t>(std::clamp(static_cast<int>(lab.arg_num("partners")), 0, 3)),
      ge::shooterbots::AimSkill::expert);
  opt.from = lab.arg("from");
  opt.beside = !lab.arg("beside").empty();
  opt.share_heals = lab.arg("share") != "0";
  opt.unstick = lab.arg("unstick") != "0";
  opt.swim_waits = lab.arg("swim-waits") != "0";
  opt.lift_turns = lab.arg("lift-turns") != "0";
  opt.god = lab.arg("god") != "0";
  // Gear on arrival: the campaign's maps in the order a playthrough first enters them, read off
  // the maps' level changes from its first map; the ones before this map's are the earlier maps.
  const std::string& gear = lab.arg("gear");
  if (gear != "new" && gear != "arrival") {
    lab.fail("se-q2-unit: --gear=" + gear + " is no gear",
             "Pass --gear=new (a new game's) or --gear=arrival (the earlier maps' pickups). "
             "Skill: bots.");
    return;
  }
  Loader scratch;  // the earlier maps, read for the gear alone
  scratch.files = &files;
  scratch.keep = false;
  opt.gear_ctx = &scratch;
  // EACH (`--each=1`): every map of the campaign on its own, in the order a playthrough first
  // enters it (read off the maps' level changes from its first map), as if arrived from the map
  // before it; else the one run from `first`.
  const bool each = lab.arg("each") == "1" && !own;
  const std::string start =
      pack == gc::Q2Pack::base ? "base1" : std::string(gc::q2_pack_start_map(pack));
  std::vector<std::string> order;
  if (!own && (each || gear == "arrival")) order = bt::q2_campaign_order(&load, &scratch, start);
  struct Run {
    std::string first;
    std::vector<std::string> before;  // the earlier maps (gear on arrival)
  };
  std::vector<Run> runs;
  const auto earlier = [&](const std::string& map) {
    const auto at = std::find(order.begin(), order.end(), map);
    return at == order.end() ? std::vector<std::string>{}
                             : std::vector<std::string>(order.begin(), at);
  };
  if (each) {
    for (const std::string& m : order) {
      const std::vector<std::string> b = earlier(m);
      runs.push_back(
          {b.empty() ? m : m + "$" + b.back(), gear == "arrival" ? b : std::vector<std::string>{}});
    }
    opt.maps = 1;
  } else {
    Run one{first, {}};
    if (gear == "arrival" && !own) {
      one.before = earlier(first.substr(0, first.find('$')));
      // Arrived from the map before it, unless `--first` names one.
      if (!one.before.empty() && first.find('$') == std::string::npos)
        one.first = first + "$" + one.before.back();
    }
    runs.push_back(one);
  }
  const gl::Det det = own ? gl::Det::deterministic : gl::Det::measured;
  gl::LabTable t;
  t.columns = {"map",     "time (s)", "led to",   "keys",      "objectives",
               "secrets", "helps",    "monsters", "steps done"};
  gl::LabTable g;
  g.title = "Gear on arrival (--gear=arrival): each earlier map's pickups, less its cost";
  g.columns = {"map",         "earlier map", "pickups",   "monster health",
               "damage held", "kept",        "gear after"};
  gl::LabTable h;
  h.title = "Helpers beside him (a person's stand-in)";
  h.columns = {"map",
               "time (s)",
               "near share",
               "farthest",
               "back to him",
               "gave way",
               "exits turned",
               "healed: his/helpers' in his need",
               "armour in his need",
               "left to him",
               "stranded leader/helper/pinned"};
  int keys = 0, keys_taken = 0, goals = 0, goals_found = 0, finished = 0, maps_played = 0;
  int killed = 0, monsters = 0, secrets_found = 0, secrets = 0;
  bool unit_done = false;
  std::string out_to;
  uint64_t digest = 1469598103934665603ull;
  std::vector<std::pair<std::string, std::string>> notes, tracks;  // map, line
  std::vector<std::pair<gl::Shot, gl::Picture>> shots;             // said last, as they always were
  for (const Run& run : runs) {
    opt.first = run.first;
    opt.before = run.before;
    loader.read.clear();
    loader.bytes.clear();
    const bt::UnitReport r = bt::run_q2_unit(opt);
    if (!r.ok) {
      lab.fail(r.error, "Read the reason above. Skill: bots.");
      return;
    }
    digest = runs.size() == 1 ? r.digest : (digest ^ r.digest) * 1099511628211ull;
    unit_done = unit_done || r.unit_done;
    out_to = r.out_to;
    if (!run.before.empty()) {
      for (const bt::GearLeg& l : r.gear)
        g.rows.push_back({run.first, l.map, std::to_string(l.pickups),
                          ge::core::num::to_fixed(l.monster_health, 0),
                          ge::core::num::to_fixed(l.capacity, 0),
                          ge::core::num::to_fixed(l.kept, 2), l.after});
      g.rows.push_back({run.first, "arrived", "", "", "", "", r.arrived});
      std::fprintf(stderr, "se-q2-unit: %s gear on arrival: %s\n", run.first.c_str(),
                   r.arrived.c_str());
    }
    for (const bt::UnitMap& m : r.maps) {
      t.rows.push_back(
          {m.name, ge::core::num::to_fixed(m.seconds, 1), m.finished && !m.back ? m.next : m.end,
           std::to_string(m.keys_taken) + " of " + std::to_string(m.keys),
           std::to_string(m.goals_found) + " of " + std::to_string(m.goals),
           std::to_string(m.secrets_found) + " of " + std::to_string(m.secrets),
           std::to_string(m.helps), std::to_string(m.killed) + " of " + std::to_string(m.monsters),
           std::to_string(m.way.steps_done)});
      std::fprintf(stderr, "se-q2-unit: %s done: out %s, kills %d/%d, secrets %d/%d, %.0f s, %s\n",
                   m.name.c_str(),
                   m.back       ? "back"
                   : m.finished ? "yes"
                                : "no",
                   m.killed, m.monsters, m.secrets_found, m.secrets, m.seconds, m.end.c_str());
      std::fflush(stderr);
      keys += m.keys;
      keys_taken += m.keys_taken;
      goals += m.goals;
      goals_found += m.goals_found;
      killed += m.killed;
      monsters += m.monsters;
      secrets_found += m.secrets_found;
      secrets += m.secrets;
      finished += m.finished && !m.back ? 1 : 0;
      maps_played++;
      if (opt.beside)
        h.rows.push_back(
            {m.name, ge::core::num::to_fixed(m.seconds, 1),
             ge::core::num::to_fixed(m.helper_near_share, 3),
             ge::core::num::to_fixed(m.helper_farthest, 0), std::to_string(m.helper_stays),
             std::to_string(m.helper_gave_way), std::to_string(m.helper_exits_turned),
             ge::core::num::to_fixed(m.leader_healed, 0) + "/" +
                 ge::core::num::to_fixed(m.helper_heal_needed, 0),
             ge::core::num::to_fixed(m.helper_armour_needed, 0),
             std::to_string(m.helper_left_items),
             std::to_string(m.leader_strand_kills) + "/" + std::to_string(m.helper_strand_kills) +
                 "/" + std::to_string(m.pinned_kills)});
      for (const std::string& line : m.plan) notes.emplace_back(m.name, line);
      if (!lab.arg("track").empty()) {
        // The track holds a point every 0.2 s (bot/q2/runs/q2_unit.hpp); --track=1 notes one a
        // second.
        const size_t every = static_cast<size_t>(std::max(1.0, lab.arg_num("track") * 5 + 0.5));
        for (size_t i = 0; i < m.track.size(); i += every)
          tracks.emplace_back(m.name, "track " +
                                          ge::core::num::to_fixed(0.2 * static_cast<double>(i), 1) +
                                          " s " + ge::core::num::to_fixed(m.track[i].x, 0) + " " +
                                          ge::core::num::to_fixed(m.track[i].y, 0) + " " +
                                          ge::core::num::to_fixed(m.track[i].z, 0));
      }
    }
    // The pictures now, each map's floors read for this run alone.
    for (size_t k = 0; k < r.maps.size() && k < loader.read.size(); k++) {
      const bt::UnitMap& m = r.maps[k];
      shots.emplace_back(
          gl::Shot{m.name,
                   m.name + (m.back       ? " left by the way back"
                             : m.finished ? " played through"
                                          : " not finished"),
                   m.name +
                       " from above as the live map draws it, with the way he took from "
                       "his start (a blue square): blue at the start to red at the end, or with "
                       "partners each bot in its own colour (red the first). The keys are green, "
                       "ringed red once taken, and the exits are gold rings.",
                   "a line from the blue square to a gold ring",
                   {{"map", m.name}, {"game", own ? "fixture" : "local packs"}}},
          overhead(*loader.read[k], m,
                   k < loader.bytes.size() ? std::span<const uint8_t>(loader.bytes[k])
                                           : std::span<const uint8_t>(),
                   palette, files));
    }
    loader.read.clear();
    loader.bytes.clear();
  }
  t.title = each ? "Each map of the campaign on its own"
                 : "The unit from " + first + (unit_done ? " out to " + out_to : ", not finished");
  if (each)
    t.rows.push_back({"all", "", std::to_string(finished) + " of " + std::to_string(maps_played),
                      std::to_string(keys_taken) + " of " + std::to_string(keys),
                      std::to_string(goals_found) + " of " + std::to_string(goals),
                      std::to_string(secrets_found) + " of " + std::to_string(secrets), "",
                      std::to_string(killed) + " of " + std::to_string(monsters), ""});
  lab.table(t, det);
  if (!g.rows.empty()) lab.table(g, det);
  if (opt.beside) lab.table(h, det);
  lab.metric("unit.done", unit_done ? 1 : 0, "bool", det);
  lab.metric("unit.maps", static_cast<double>(maps_played), "count", det);
  lab.metric("unit.exits_taken", finished, "count", det);
  lab.metric("unit.keys_taken", keys_taken, "count", det);
  lab.metric("unit.keys", keys, "count", det);
  lab.metric("unit.objectives_found", goals_found, "count", det);
  lab.metric("unit.objectives", goals, "count", det);
  lab.metric("unit.digest_low", static_cast<double>(digest & 0xffffffu), "hash", det);
  for (const auto* list : {&notes, &tracks})
    for (const auto& [map, line] : *list) {
      std::string note = map;
      note += ": ";
      note += line;
      lab.note(note);
    }
  if (own && (!unit_done || keys_taken != keys || goals_found != goals))
    lab.fail("the script did not play the fixture unit through: " + std::to_string(finished) +
                 " exits, " + std::to_string(keys_taken) + " of " + std::to_string(keys) +
                 " keys, " + std::to_string(goals_found) + " of " + std::to_string(goals) +
                 " objectives",
             "Run with --plan to see his changes of plan, then check shooterbots/way_through.cpp's "
             "steps for Quake II's words. Skill: bots.");
  for (auto& [spec, picture] : shots) lab.shot(spec, picture, det);
}

const gl::LabSpec kSpec{
    "se-q2-unit",
    gl::LabKind::drive,
    "game:shooters_edge",
    "bot/q2/runs/q2_unit.hpp: a unit of Quake II's campaign played start to end by a script on "
    "Quake II's own rules",
    "bots",
    "Can a script with nothing but each map's entities play a unit of Quake II's campaign from "
    "its first map to the exit out of it, taking every key and reaching every objective on the "
    "way?",
    {{"game", "", "the folder holding Quake II's base folder (none: a fixture unit of three)"},
     {"mod", "", "with --game: a mission pack's folder beside the base one (xatrix: its rules)"},
     {"first", "",
      "the unit's first map (default unit1; base1 with --game, the pack's own with --mod)"},
     {"maps", "12", "at most this many maps entered"},
     {"seconds", "600", "a map's time before it is called unfinished, s"},
     {"plan", "", "any value: note every change of the script's plan"},
     {"track", "",
      "seconds: note where he was every so often (0.2 at the finest), to read beside --plan"},
     {"frames", "",
      "a file: every member's line five times a second added to its end (where he is, his keys, "
      "his pilot's reason, his next nodes), to see what holds someone"},
     {"complete", "", "any value: the 100% run (every monster and secret, then the exit)"},
     {"partners", "0",
      "0..3 partners beside him in co-op, the map's work split among them "
      "(bot/brain/party.hpp); each partner's track in its own colour"},
     {"each", "0",
      "with --game, 1: every map of the campaign on its own, in the order a playthrough first "
      "enters it (read off the maps' level changes), as if arrived from the map before it"},
     {"gear", "new",
      "with --game, arrival: the map entered with the gear a playthrough brings "
      "(arrival_gear.hpp: the earlier maps' pickups, less their monsters' cost and 20% more); "
      "new: a new game's"},
     {"from", "",
      "the map he comes to --first from, where the spot after its $ does not name it "
      "(city2$city2NL: "
      "city1), so that he does not go back to it"},
     {"beside", "",
      "any value: he plays as a person would and the partners are helpers beside him (a hosted "
      "game's `addbot helper`: leashed to him, the exit his); a table of how they kept to him"},
     {"seed", "1", "the bots' own seed: a map is judged on several"},
     {"god", "1", "0: the party mortal (hurt, healed and killed as people are), not in god mode"},
     {"share", "1",
      "with --beside, 0: the helpers take health and armour as a bot alone does, not leaving it "
      "to him when he needs it more (the before of party.hpp `party_leave_items`)"},
     {"unstick", "1",
      "with --beside, 0: a helper stranded far from everyone stays where he is, never asking for "
      "a new start (the before of party.hpp `party_stranded`)"},
     {"ways", "",
      "with --complete, the maps' charts: a folder of <map>.way files in place of the ones "
      "compiled in, or off"},
     {"swim-waits", "1",
      "0: a bot in the water swims on into a lift parked over the node it swims to, never "
      "waiting clear of it (the before of the pilot's `swim_waits`)"},
     {"lift-turns", "1",
      "0: a party's members crowd a lift at once, never taking it one at a time (the before of "
      "party.hpp `party_lift_turns`)"}},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
