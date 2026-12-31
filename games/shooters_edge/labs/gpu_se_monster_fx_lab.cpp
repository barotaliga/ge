// LAB `se-monster-fx`: THE MONSTERS' ATTACKS, CLASSIC BESIDE THE MODERN LOOK. A campaign
// on the listen server (client/listen/listen.hpp) with the packs' own single-player program, on a
// map the kind lives on. For each kind in `--kinds` its first monster with a clear way to it is
// found, and the player stood in front of it, unhurt (god mode) but seen, so it wakes and attacks
// (a monster that waits for the map's trigger, the boss, is woken first; the player stays at the
// map's start for it, since its pit is lava). The run is played once to find the moment its first
// shot leaves (a monster's missile appears, or a beam or a grenade), then again from the start,
// filmed from beside the line between them from a little before the shot to `--seconds` after it,
// every look side by side in one picture:
//
// - CLASSIC: the classic look (the classic specks of client/effects/world_fx.hpp and
// app/monster_fx.hpp's
//   `classic_tracer`).
// - MODERN: the modern look with r_missiles on (app/monster_fx.hpp; chosen from two variants
//   filmed this way side by side, the other dropped).
//
// Each kind gives a GIF of the two side by side, a sheet of moments, and the specks and lights
// each look threw. With `--game=<base>/<folder>` (a game folder of packs) it is the player's own
// maps, for PRIVATE pictures only. Without it the lab throws each kind's trail, glow and splash
// straight off app/monster_fx.hpp in each look and counts them: deterministic numbers that the
// smoke run checks everywhere.
//
// ge:summary Lab: each monster's attack filmed classic beside the modern look
// ge:keywords lab se-monster-fx monster-fx monsters attacks missile acid flame void lava laser
// ge:keywords flesh classic-vs-enhanced gif side-view r_missiles
// ge:skill shooter labs render
// ge:test tests/shooters_edge_monster_fx_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "bsp/map.hpp"
#include "camera/pose.hpp"
#include "camera/to_view.hpp"
#include "console/console.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "core/num_text.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/gif.hpp"
#include "lab/lab.hpp"
#include "lab/labs/explosion_scene.hpp"
#include "lab/png.hpp"
#include "quakec/file.hpp"
#include "quakec/vm.hpp"
#include "shooter/server.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/app/monster_fx.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/labs/attack_film.hpp"
#include "shooters_edge/server/rules_runner.hpp"
#include "shooters_edge/sim/qc_program.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace sv = shooters_edge::server;
namespace fx = shooters_edge::effects;
namespace gl = ge::lab;
namespace br = ge::bsp;
namespace sh = ge::shooter;
namespace es = ge::lab::explosion_scene;
namespace af = shooters_edge::attack_film;

constexpr float kFlGod = 64;     // the program's `flags` bit
constexpr int kMuzzleFlash = 2;  // its `effects` bits: a gun's flash, a body that lights up
constexpr int kBrightLight = 4;
constexpr int kLooks = 2;
const char* const kLookNames[kLooks] = {"classic", "modern"};

// A kind: its model's name (progs/<model>.mdl), the maps it is looked for on by default (the first
// that has one in the open at the game's skill), and the shot it throws as the lab names it.
struct Kind {
  const char* name;
  const char* model;
  const char* map;
  const char* shot;
  const char* shot_model;   // its shot's model ("": a beam or its gun's flash)
  float range = 0;          // units the player stands off (0: --range)
  float near = 96;          // units from it a shot is its own when it appears
  bool from_start = false;  // the player stays where the map starts him (the boss's pit is lava)
  // Struck by hand: the first and last frame of its swing (its model's), which begin the film
  // instead of a shot; -1: a shot does.
  int swing[2] = {-1, -1};
  bool bursts = false;  // killed half a second into it: its death is its attack (the spawn)
  bool rooted = false;  // kept where it stood: it would run in and strike before it threw
  // The thing its trigger wakes, where its model is not named after it or stands asleep.
  const char* waits = "";
};
constexpr Kind kKinds[] = {
    {"wizard", "wizard", "e1m3,e1m4,e1m5,e2m4,e3m5", "acid spit", "progs/w_spike.mdl"},
    {"hknight",
     "hknight",
     "e2m5,e2m3,e3m3,e3m6",
     "fire bolts",
     "progs/k_spike.mdl",
     0,
     96,
     false,
     {-1, -1},
     false,
     true},
    {"shalrath", "shalrath", "e4m7,e3m6,e4m6,e2m6", "void ball", "progs/v_spike.mdl"},
    {"enforcer", "enforcer", "e2m1,e3m1,e4m1", "laser", "progs/laser.mdl"},
    {"soldier", "soldier", "e1m1,e1m2", "shotgun", ""},
    {"zombie", "zombie", "e2m6,e1m3,e4m3", "flesh", "progs/zom_gib.mdl", 160},
    {"ogre", "ogre", "e1m2,e1m3,e1m4", "grenade", "progs/grenade.mdl"},
    {"shambler", "shambler", "e1m5,e1m8,e1m3,e2m6", "lightning", "", 0, 0, false, {65, 76}},
    {"boss", "boss", "e1m7", "lava ball", "progs/lavaball.mdl", 0, 320, true},  // from its hand
    {"knight", "knight", "e1m3,e1m5,e2m2,e2m3", "sword", "", 120, 0, false, {17, 52}},
    {"hknight-sword", "hknight", "e2m5,e2m3,e3m3", "sword", "", 90, 0, false, {112, 154}},
    {"ogre-saw", "ogre", "e1m2,e1m3,e1m4", "chainsaw", "", 90, 0, false, {33, 60}},
    {"demon", "demon", "e2m6,e2m4,e4m3,e3m5", "claws", "", 90, 0, false, {54, 68}},
    {"shambler-claws", "shambler", "e1m3,e1m5,e2m6,e1m8", "claws", "", 90, 0, false, {35, 64}},
    {"dog", "dog", "e1m1,e1m2,e2m1", "bite", "", 90, 0, false, {0, 7}},
    {"fish", "fish", "e4m4,e2m3,e4m7,e3m4", "bite", "", 60, 0, false, {0, 17}},
    {"tarbaby", "tarbaby", "e4m6,e4m7,e4m5", "burst", "", 160, 0, false, {50, 59}, true},
    // Hipnotic's (--game=<base>/hipnotic).
    {"scourge",
     "scor",
     "hip1m1,hip1m2,hip1m3",
     "nails",
     "progs/spike.mdl",
     0,
     96,
     false,
     {-1, -1},
     false,
     true},
    {"scourge-tail", "scor", "hip1m1,hip1m2,hip1m3", "tail", "", 90, 0, false, {20, 30}},
    {"gremlin", "grem", "hip2m3,hip2m1,hip3m4", "claws", "", 90, 0, false, {60, 83}},
    {"armagon",
     "armalegs",
     "hipend",
     "lasers",
     "progs/lasrspik.mdl",
     320,
     200,
     false,
     {-1, -1},
     false,
     false,
     "monsterarmagon"},
    // Rogue's (--game=<base>/rogue).
    {"lavaman", "lavaman", "r2m3", "lava", "progs/lavaball.mdl", 0, 200},
    {"wrath", "wrath", "r1m7,r2m4,r2m7,r2m1", "void ball", "progs/w_ball.mdl", 0, 160},
    {"overlord", "s_wrath", "r2m5,r1m7", "void ball", "progs/w_ball.mdl", 0, 160},
    {"mummy",
     "mummy",
     "r2m4",
     "flesh",
     "progs/zom_gib.mdl",
     160,
     96,
     false,
     {-1, -1},
     false,
     false,
     "monstermummy"},                                 // asleep in its tomb
    {"eel", "eel2", "r2m7,r2m1", "current", "", 60},  // its body lights as it charges
    {"swordsman", "sword", "r1m7,r2m7,r1m2", "sword", "", 120, 0, false, {9, 18}},
    {"dragon", "dragon", "r2m8", "fire", "progs/fireball.mdl", 0, 400, true},
};

std::string known_kinds() {
  std::string all;
  for (const Kind& c : kKinds) {
    if (!all.empty()) all += ", ";
    all += c.name;
  }
  return all;
}

std::string model_of(const cl::Listen& l, int e) {
  const sh::Edict& ed = l.server->sv.edicts[size_t(e)];
  if (ed.free || ed.modelindex <= 0 || ed.modelindex >= int(l.server->models.size())) return "";
  return l.server->models[size_t(ed.modelindex)];
}

std::vector<int> monsters_of(const cl::Listen& l, const std::string& model) {
  std::vector<int> out;
  for (int e = sh::kMaxClients + 1; e < l.server->sv.num_edicts; e++) {
    const sh::Edict& ed = l.server->sv.edicts[size_t(e)];
    if (ed.free) continue;
    // By its model alone: the boss never sets the monster flag and takes no blows.
    if (cl::field_named(l, e, "health") <= 0) continue;
    if (model_of(l, e) == "progs/" + model + ".mdl") out.push_back(e);
  }
  return out;
}

bool open_at(const cl::Listen& l, float x, float y, float z) {
  const float q[3] = {x, y, z};
  return br::hull_contents(l.map->bsp.map, q, 0, 0) != -2;  // not solid
}

// Nothing solid between two points (map units).
bool clear_line(const cl::Listen& l, sh::Vec3f a, sh::Vec3f b) {
  const float len =
      std::sqrt((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y) + (b.z - a.z) * (b.z - a.z));
  const int n = std::max(2, int(len / 4));  // a step of 4 units: no wall is thinner
  for (int i = 0; i <= n; i++) {
    const float u = float(i) / float(n);
    if (!open_at(l, a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u, a.z + (b.z - a.z) * u))
      return false;
  }
  return true;
}

// Where the player stands: `range` units off the monster along the first way (from the one it
// faces, turning out) with nothing solid on the line; his yaw toward it.
bool stand_off(const cl::Listen& l, sh::Vec3f at, float facing, float range, sh::Vec3f& out,
               float& yaw, bool film = false) {
  const af::Clear clear_to = [&l](sh::Vec3f a, sh::Vec3f b) { return clear_line(l, a, b); };
  float best = 1e9f;
  for (const int turn : {0, 1, -1, 2, -2, 3, -3, 4}) {
    const double a = (facing + turn * 30.0) * 3.14159265358979 / 180;
    const float dx = static_cast<float>(ge::core::libm::cos(a)),
                dy = static_cast<float>(ge::core::libm::sin(a));
    bool clear = true;
    for (float s = 24; s <= range + 24 && clear; s += 8)
      for (const float z : {0.f, 24.f, -16.f})
        clear = clear && open_at(l, at.x + dx * s, at.y + dy * s, at.z + z);
    if (!clear) continue;
    const sh::Vec3f p = {at.x + dx * range, at.y + dy * range, at.z};
    if (film) {  // the way with a wall nearest 100 units behind him, for a shot to land on
      const float open = af::wall_along(clear_to, p, static_cast<float>(facing + turn * 30.0), 640);
      const float off = std::abs(open - 100);
      if (off >= best) continue;
      best = off;
    }
    out = p;
    yaw = static_cast<float>(facing + turn * 30.0 + 180);
    if (!film) return true;
  }
  return best < 1e9f;
}

struct Setup {
  const cl::SearchPath* files = nullptr;
  const ge::quakec::Progs* progs = nullptr;
  float range = 256;
  double before = 0.4, seconds = 2.2, wait = 8;
  double look = 0.4, fov = 1.15;  // --look, --fov: the camera's aim and its field
  bool pass = false;              // --pass: the shot passes through the player
  bool reverse = false;           // --behind=monster: the camera behind the monster
  double back = 1.4;              // --back: with --film, s after it lands it looks back at him
  ge::gpu::Device* device = nullptr;
  std::vector<uint8_t> palette;
  shooters_edge::look::Picture looks[kLooks];
  uint32_t w = 400, h = 250;
  std::string map;    // --map, over each kind's own
  bool film = false;  // --film: the modern look alone, whole, from the attack's own cameras
};

struct Staged {
  cl::Listen l;
  int monster = -1;
  sh::Vec3f stand, at;
  sh::Vec3f act, land;  // the monster as its attack let go, and where its shot ended
  double lands = 0;     // and how long after it let go
  float yaw = 0, pitch = 0;
  bool rooted = false;
};

// Entity `e`'s own function in `field` (its `use`, its `th_die`) called with the player as `other`
// and `activator`, and as its enemy when it is to go `at_him`; false when it has none.
bool call_own(cl::Listen& l, int e, const char* field, bool at_him = false) {
  if (l.rules == nullptr) return false;
  sv::QcServer* s = sv::qc_of(*l.rules);
  if (s == nullptr) return false;
  namespace pg = ge::quakec;
  pg::Vm& vm = s->q.vm;
  const pg::Def* own = pg::find_field(*vm.progs, field);
  if (own == nullptr) return false;
  const auto fn = static_cast<int32_t>(*pg::entity_field(vm, e, own->offset));
  if (fn <= 0) return false;
  shooters_edge::sim::enter_qc(s->q, s->sv);
  const std::pair<const char*, int> seen[] = {{"self", e}, {"other", 1}, {"activator", 1}};
  for (const auto& [name, who] : seen)
    if (const pg::Def* g = pg::find_global(*vm.progs, name); g != nullptr)
      vm.globals[size_t(g->offset)] = static_cast<uint32_t>(pg::entity_value(vm, who));
  if (at_him)
    for (const char* foe : {"enemy", "goalentity"})
      if (const pg::Def* d = pg::find_field(*vm.progs, foe); d != nullptr)
        *pg::entity_field(vm, e, d->offset) = static_cast<uint32_t>(pg::entity_value(vm, 1));
  shooters_edge::sim::run_qc(s->q, fn);
  shooters_edge::sim::leave_qc(s->q);
  return true;
}

// A monster that waits for its trigger (a boss in its lava, no model until then; one filmed from
// the map's start) woken: the `use` of every `monster_<model>` thing, as the map's trigger would
// call it.
void wake_waiting(cl::Listen& l, const Kind& k) {
  const std::string wanted = std::string("monster") + k.model;
  for (int e = sh::kMaxClients + 1; e < l.server->sv.num_edicts; e++) {
    const sh::Edict& ed = l.server->sv.edicts[size_t(e)];
    if (ed.free || (ed.modelindex > 0 && !k.from_start && *k.waits == 0)) continue;
    std::string name(cl::string_field_named(l, e, "classname"));
    std::erase(name, '_');
    if (name == wanted || name == k.waits) call_own(l, e, "use");
  }
}

// The map started, the monster found and the player stood before it; false (noted) when none is.
bool stage(gl::Lab& lab, const Setup& s, const Kind& k, const std::string& map_name, Staged& g,
           bool quiet) {
  std::string error;
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(*s.files, map_name, error);
  cl::ListenOptions lo = shooters_edge::net::listen_options();
  lo.console.emplace_back("deathmatch 0");
  if (!map || !cl::listen_start(g.l, *s.progs, std::move(map), lo, error)) {
    lab.note(std::string("se-monster-fx: ") + k.name + ": " + error);
    return false;
  }
  wake_waiting(g.l, k);
  for (int i = 0; i < 40; i++) cl::listen_frame(g.l, {});
  for (const int e : monsters_of(g.l, k.model)) {
    const sh::Edict& ed = g.l.server->sv.edicts[size_t(e)];
    if (k.from_start) {
      g.monster = e;
      g.at = ed.origin;
      g.stand = g.l.server->sv.edicts[1].origin;
      g.yaw = static_cast<float>(ge::core::libm::atan2(g.at.y - g.stand.y, g.at.x - g.stand.x) *
                                 180.0 / 3.14159265358979);
      break;
    }
    // As high off the floor as the player's own middle, whatever its own is.
    const sh::Vec3f level = {ed.origin.x, ed.origin.y, ed.origin.z + ed.mins.z + 24};
    for (const float share : {1.f, 0.75f, 0.5f, 0.35f})
      if (stand_off(g.l, level, ed.angles.y, (k.range > 0 ? k.range : s.range) * share, g.stand,
                    g.yaw, s.film && k.swing[0] < 0)) {
        g.monster = e;
        g.at = ed.origin;
        break;
      }
    if (g.monster >= 0) break;
  }
  if (g.monster < 0) {
    if (quiet) return false;
    lab.note(std::string("se-monster-fx: ") + map_name + " has no " + k.name + " in the open (" +
             std::to_string(monsters_of(g.l, k.model).size()) + " there)");
    return false;
  }
  if (s.film) {  // the others gone, so nothing crosses the picture or fights beside it
    sh::Server& world = g.l.server->sv;
    for (int e = sh::kMaxClients + 1; e < world.num_edicts; e++)
      if (e != g.monster && !world.edicts[size_t(e)].free &&
          (world.edicts[size_t(e)].flags & sh::kFlagMonster) != 0)
        sh::free_edict(world, e);
  }
  const float range = static_cast<float>(ge::core::hypot(g.stand.x - g.at.x, g.stand.y - g.at.y));
  g.pitch = -static_cast<float>(ge::core::libm::atan2(g.at.z - (g.stand.z + 22), range) * 180.0 /
                                3.14159265358979);
  g.l.view = {g.pitch, g.yaw, 0};
  g.rooted = k.rooted;
  return true;
}

void hold(Staged& g) {
  sh::Edict& me = g.l.server->sv.edicts[1];
  me.flags |= static_cast<int>(kFlGod);
  me.origin = g.stand;
  me.velocity = {};
  cl::set_field_named(g.l, 1, "health", 100);
  if (!g.rooted) return;
  sh::Edict& him = g.l.server->sv.edicts[size_t(g.monster)];
  him.origin.x = g.at.x, him.origin.y = g.at.y;
}

// A monster that has not attacked by `kUrgedS` told to, by its own attack's function, and again
// every second: many wait for a path's end, for a sight of him or for luck. `i` counts the run's
// frames, so the film, which plays the probe again, urges it at the same ones.
void urge(Staged& g, const Kind& k, int i) {
  constexpr double kUrgedS = 4;
  const int second = int(std::lround(1 / cl::listen_tic(g.l)));
  if (i < int(kUrgedS) * second || i % second != 0) return;
  const char* const ways[] = {k.swing[0] >= 0 && !k.bursts ? "th_melee" : "th_missile",
                              k.swing[0] >= 0 && !k.bursts ? "th_missile" : "th_melee"};
  if (!call_own(g.l, g.monster, ways[0], true)) call_own(g.l, g.monster, ways[1], true);
}

// The player not solid, so a shot flies through him to land behind (`--pass`).
void step_aside(Staged& g) {
  cl::set_field_named(g.l, 1, "solid", 0);
  g.l.server->sv.edicts[1].solid = sh::kSolidNot;
  sh::link_edict(g.l.server->sv, 1, false);
}

// The first frame (after the staging) a shot of the monster's is out, or -1 within `wait` s.
int first_shot(const Setup& s, const Kind& k, Staged& g) {
  const double tic = cl::listen_tic(g.l);
  sh::MoveCmd cmd;
  cmd.msec = static_cast<uint8_t>(std::lround(tic * 1000));
  cmd.angles = {g.pitch, g.yaw, 0};
  const size_t effects0 = g.l.effects.size();
  for (int i = 0; i < int(s.wait / tic); i++) {
    hold(g);
    urge(g, k, i);
    cl::listen_frame(g.l, cmd);
    // Its own shot: one that appears near it (another monster's does not count).
    const sh::Vec3f me = g.l.server->sv.edicts[size_t(g.monster)].origin;
    for (int e = sh::kMaxClients + 1; e < g.l.server->sv.num_edicts; e++) {
      if (model_of(g.l, e) != k.shot_model) continue;
      const sh::Vec3f p = g.l.server->sv.edicts[size_t(e)].origin;
      if (ge::core::hypot3(p.x - me.x, p.y - me.y, p.z - me.z) < k.near) return i;
    }
    if (k.swing[0] >= 0) {
      const int frame = int(cl::field_named(g.l, g.monster, "frame"));
      if (frame >= k.swing[0] && frame <= k.swing[1]) return i;
      continue;
    }
    if (k.shot_model[0] == 0 &&
        (int(cl::field_named(g.l, g.monster, "effects")) & (kMuzzleFlash | kBrightLight)) != 0)
      return i;
    for (size_t j = effects0; j < g.l.effects.size(); j++)
      if (g.l.effects[j].kind == cl::EffectKind::beam && g.l.effects[j].entity == g.monster)
        return i;
  }
  return -1;
}

// The camera: off to one side of the line between the two (as far as the room lets), a little
// back from the player and up, seeing both, looking at a point a third of the way from him to the
// monster (`--look`; from the monster with `--behind=monster`), so the shot crosses the picture and
// lands short of the camera.
ge::camera::Pose side_camera(const Staged& g, double look_share, double fov, bool reverse) {
  sh::Vec3f eye = {g.stand.x, g.stand.y, g.stand.z + 22};
  sh::Vec3f aim = {g.at.x, g.at.y, g.at.z + 8};
  if (reverse) std::swap(eye, aim);
  const float dx = aim.x - eye.x, dy = aim.y - eye.y;
  const float len = std::max(1.f, std::sqrt(dx * dx + dy * dy));
  const float fx_ = dx / len, fy = dy / len, sx = -fy, sy = fx_;
  // None clear: over his shoulder, at his eye.
  sh::Vec3f cam = {eye.x - fx_ * 8, eye.y - fy * 8, eye.z + 4};
  if (!clear_line(g.l, cam, aim)) cam = eye;
  bool found = false;
  for (const float side : {160.f, 128.f, 96.f, 72.f, 48.f, 24.f})
    for (const float back : {48.f, 16.f, 96.f, -32.f})
      for (const float sign : {1.f, -1.f}) {
        if (found) break;
        const sh::Vec3f c = {eye.x - fx_ * back + sx * side * sign,
                             eye.y - fy * back + sy * side * sign, eye.z + 24};
        if (clear_line(g.l, c, eye) && clear_line(g.l, c, aim)) {
          cam = c;
          found = true;
        }
      }
  const float u = static_cast<float>(look_share);
  const sh::Vec3f look = {eye.x + (aim.x - eye.x) * u, eye.y + (aim.y - eye.y) * u,
                          eye.z + (aim.z - eye.z) * u};
  const double ex = look.x - cam.x, ey = look.y - cam.y, ez = look.z - cam.z;
  ge::camera::Pose pose;
  pose.eye = cl::engine_point(cam);
  pose.yaw = cl::engine_heading(
      static_cast<float>(ge::core::libm::atan2(ey, ex) * 180 / 3.14159265358979));
  pose.pitch = cl::engine_pitch(static_cast<float>(
      -ge::core::libm::atan2(ez, std::sqrt(ex * ex + ey * ey)) * 180 / 3.14159265358979));
  pose.fov_y = fov;
  return pose;
}

// Plays on from the first shot (`first_shot`'s frame) until that shot is gone or `seconds` are
// over: where the monster stood as it let go, and where the shot was last seen (else the player).
void follow_shot(const Setup& s, const Kind& k, Staged& g) {
  g.act = g.l.server->sv.edicts[size_t(g.monster)].origin;
  g.land = {g.stand.x, g.stand.y, g.stand.z + 12};
  if (k.shot_model[0] == 0) return;
  int shot = -1;
  float near = 1e9f;
  for (int e = sh::kMaxClients + 1; e < g.l.server->sv.num_edicts; e++) {
    if (model_of(g.l, e) != k.shot_model) continue;
    const float d = sh::length(g.l.server->sv.edicts[size_t(e)].origin - g.act);
    if (d < near) near = d, shot = e;
  }
  if (shot < 0) return;
  sh::MoveCmd cmd;
  cmd.msec = static_cast<uint8_t>(std::lround(cl::listen_tic(g.l) * 1000));
  cmd.angles = {g.pitch, g.yaw, 0};
  for (int i = 0; i < int(4 / cl::listen_tic(g.l)); i++) {
    if (model_of(g.l, shot) != k.shot_model) return;
    g.land = g.l.server->sv.edicts[size_t(shot)].origin;
    g.lands = i * cl::listen_tic(g.l);
    if (s.pass) step_aside(g);
    hold(g);
    cl::listen_frame(g.l, cmd);
  }
}

// THE FILM (`--film=1`): the modern look alone at the picture's own size, 30 frames a second, each
// a PNG to be joined outside: close on the monster while it winds up and lets go, beside the place
// its shot lands while it flies in, then on the monster again. The player is in the picture.
void film_attack(gl::Lab& lab, const Setup& s, const Kind& k, const std::string& map_name,
                 Staged& g, int shot_at) {
  if (s.device == nullptr) return;
  const af::Clear clear = [&g](sh::Vec3f a, sh::Vec3f b) { return clear_line(g.l, a, b); };
  const bool thrown = k.swing[0] < 0;
  const sh::Vec3f mid = {(g.act.x + g.stand.x) / 2, (g.act.y + g.stand.y) / 2, g.act.z + 14};
  const sh::Edict& him = g.l.server->sv.edicts[size_t(g.monster)];
  const af::Frame framed = af::frame_of(him.mins.z, him.maxs.z);
  const sh::Vec3f body = {g.act.x, g.act.y, g.act.z + framed.mid};
  const float span = static_cast<float>(ge::core::hypot(g.act.x - g.stand.x, g.act.y - g.stand.y));
  const ge::camera::Pose near_it =
      thrown ? af::beside_camera(clear, g.act, g.stand, body, body, framed.far, 55, 14, 0.95)
             : af::beside_camera(clear, g.act, g.stand, mid, body,
                                 std::max({105.f, framed.far, span * 0.6f}), 90, 20, 0.95);
  const std::string_view shot = k.shot_model;  // one that bursts is seen from outside its smoke
  const bool bursts = shot == "progs/lavaball.mdl" || shot == "progs/v_spike.mdl" ||
                      shot == "progs/missile.mdl" || shot == "progs/grenade.mdl";
  const ge::camera::Pose landing = af::beside_camera(clear, g.land, g.act, g.land, g.act,
                                                     bursts ? 210.f : 105.f, 60, 22, 1.0, &g.stand);
  std::string error;
  const cl::WorldDrawPtr drawn = cl::create_world_draw(*s.device, *s.files, *g.l.map, s.w, s.h,
                                                       wgpu::TextureFormat::RGBA8Unorm, s.looks[1],
                                                       {}, error, {g.l.server->models, {}, {}});
  if (!drawn) {
    lab.note("se-monster-fx: no pictures: " + error);
    return;
  }
  ge::gpu::Target out = ge::gpu::create_target(*s.device, "se-monster-fx.film", s.w, s.h);
  const double tic = cl::listen_tic(g.l);
  cl::ViewState shown;
  cl::FxState state;
  cl::FxFrame frame;
  state.palette = s.palette;
  state.on = cl::fx_switches(s.looks[1]);
  state.models = &cl::world_models(*drawn);
  sh::MoveCmd cmd;
  cmd.msec = static_cast<uint8_t>(std::lround(tic * 1000));
  cmd.angles = {g.pitch, g.yaw, 0};
  const int start = std::max(0, shot_at - int(af::kLeadS / tic));
  const int end = shot_at + int(af::runs_for(s.seconds, g.lands, s.back) / tic);
  double t = 0, last = 0, next = -1;
  int shots = 0;
  af::Follow follow;
  af::Cost cost;
  bool flashed = false;
  sh::Vec3f he = g.act;
  for (int i = 0; i <= end; i++) {
    if (i > shot_at && s.pass) step_aside(g);
    if (k.bursts && i == shot_at + int(0.5 / tic)) {
      sh::Edict& dying = g.l.server->sv.edicts[size_t(g.monster)];
      dying.health = -10;
      dying.touch = sh::kNoFunc;  // it dies in the air: a landing would send it off again
      if (!call_own(g.l, g.monster, "th_die"))
        lab.note(std::string("se-monster-fx: ") + k.name + " has no death of its own to call");
    }
    hold(g);
    if (i <= shot_at) urge(g, k, i);
    cl::listen_frame(g.l, cmd);
    t += tic;
    if (i == start) next = t;
    // A gun's flash stands for one of the server's frames, and not every one is drawn: it is held
    // for the next that is.
    const auto lit = static_cast<int>(cl::field_named(g.l, g.monster, "effects"));
    flashed = flashed || (lit & kMuzzleFlash) != 0;
    if (i >= start ? t + 1e-9 < next : i % 3 != 0) continue;
    if (flashed)
      cl::set_field_named(g.l, g.monster, "effects", static_cast<float>(lit | kMuzzleFlash));
    flashed = false;
    next += 1 / af::kFps;
    cl::frame_view(g.l, shown, 1, t, t - last);
    cl::step_fx(g.l, shown, state, t, t - last, frame);
    if (i >= start) {
      ge::render::FrameView view = cl::frame_view(g.l, shown, 0, t, 0);
      const double since = (i - shot_at) * tic;
      if (!him.free) he = him.origin;
      const sh::Vec3f aim =
          thrown ? sh::Vec3f{he.x, he.y, he.z + framed.mid}
                 : sh::Vec3f{(he.x + g.stand.x) / 2, (he.y + g.stand.y) / 2, he.z + framed.mid};
      const ge::camera::Pose close = af::followed(follow, near_it, aim, 1 / af::kFps);
      const bool there = thrown && af::at_landing(since, g.lands, s.back);
      ge::camera::to_frame_view(there ? landing : close, view);
      view.time_s = t;
      af::no_tint(frame);
      if (frame.has_self) frame.models.push_back(frame.self);
      cost.begin();
      cl::draw_world(*s.device, *drawn, view, frame, nullptr, t - last, {}, out.view);
      const ge::gpu::Image img = ge::gpu::read_now(*s.device, out);
      cost.end();
      lab.attach(af::frame_name(k.name, shots++),
                 gl::encode_png(gl::Picture{int(img.width), int(img.height), img.rgba}),
                 gl::Det::measured);
    }
    last = t;
  }
  cost.report(lab, k.name);
  lab.note(std::string("se-monster-fx: ") + k.name + " filmed on " + map_name + ": " +
           std::to_string(shots) + " frames");
}

void film(gl::Lab& lab, const Setup& s, const Kind& k) {
  // The first of its maps where one stands in the open and attacks.
  std::string map_name;
  int shot_at = -1;
  sh::Vec3f act{}, land{};
  double lands = 0;
  const std::string maps = s.map.empty() ? k.map : s.map;
  for (size_t a = 0; a < maps.size() && shot_at < 0;) {
    const size_t b = std::min(maps.find(',', a), maps.size());
    map_name = maps.substr(a, b - a);
    a = b + 1;
    const bool last = a >= maps.size();
    Staged probe;
    if (!stage(lab, s, k, map_name, probe, !last)) continue;
    shot_at = first_shot(s, k, probe);
    if (shot_at < 0) {
      const sh::Vec3f he = probe.l.server->sv.edicts[size_t(probe.monster)].origin;
      std::string said = std::string("se-monster-fx: on ") + map_name + " the " + k.name;
      said += " did not: its frame ";
      said += std::to_string(int(cl::field_named(probe.l, probe.monster, "frame"))) + ", ";
      said += std::to_string(int(sh::length(he - probe.stand))) + " units off; near it:";
      for (int e = sh::kMaxClients + 1; e < probe.l.server->sv.num_edicts; e++) {
        const std::string m = model_of(probe.l, e);
        const sh::Vec3f there = probe.l.server->sv.edicts[size_t(e)].origin;
        if (e != probe.monster && m.starts_with("progs/") && sh::length(there - he) < 400)
          said += " " + m;
      }
      lab.note(said);
    }
    if (shot_at < 0 || !s.film) continue;
    follow_shot(s, k, probe);
    act = probe.act;
    land = probe.land;
    lands = probe.lands;
  }
  if (shot_at < 0) {
    lab.note(std::string("se-monster-fx: no ") + k.name + " attacked within " +
             ge::core::num::to_fixed(s.wait, 0) + " s on " + maps);
    return;
  }
  Staged g;
  if (!stage(lab, s, k, map_name, g, false)) return;
  if (s.film) {
    g.act = act;  // the run is the same again
    g.land = land;
    g.lands = lands;
    film_attack(lab, s, k, map_name, g, shot_at);
    return;
  }
  const double tic = cl::listen_tic(g.l);
  std::string error;
  cl::WorldDrawPtr drawn[kLooks];
  ge::gpu::Target out;
  for (int v = 0; v < kLooks && s.device != nullptr; ++v) {
    drawn[v] = cl::create_world_draw(*s.device, *s.files, *g.l.map, s.w, s.h,
                                     wgpu::TextureFormat::RGBA8Unorm, s.looks[v], {}, error,
                                     {g.l.server->models, {}, {}});
    if (!drawn[v]) {
      lab.note("se-monster-fx: no pictures: " + error);
      return;
    }
  }
  if (s.device != nullptr) out = ge::gpu::create_target(*s.device, "se-monster-fx.final", s.w, s.h);
  cl::ViewState shown;
  cl::FxState state[kLooks];
  cl::FxFrame frame[kLooks];
  for (int v = 0; v < kLooks; ++v) state[v].palette = s.palette;
  sh::MoveCmd cmd;
  cmd.msec = static_cast<uint8_t>(std::lround(tic * 1000));
  cmd.angles = {g.pitch, g.yaw, 0};
  const ge::camera::Pose cam = side_camera(g, s.look, s.fov, s.reverse);
  const int start = std::max(0, shot_at - int(s.before / tic));
  const int end = shot_at + int(s.seconds / tic);
  double t = 0, next_draw = -1;
  double births[kLooks] = {0, 0}, lights[kLooks] = {0, 0};
  std::vector<gl::Picture> gif;
  std::vector<std::vector<gl::Picture>> moments;
  for (int i = 0; i <= end; i++) {
    // Not solid once the shot is out (`--pass`), so it flies through him to land behind.
    if (i > shot_at && s.pass) step_aside(g);
    hold(g);
    if (i <= shot_at) urge(g, k, i);
    cl::listen_frame(g.l, cmd);
    t += tic;
    cl::frame_view(g.l, shown, 1, t, tic);
    for (int v = 0; v < kLooks; ++v) {
      state[v].on = cl::fx_switches(s.looks[v]);
      state[v].models = drawn[v] ? &cl::world_models(*drawn[v]) : nullptr;
      cl::step_fx(g.l, shown, state[v], t, tic, frame[v]);
      if (i >= start) {
        births[v] += double(frame[v].births.size());
        lights[v] += double(frame[v].lights.size());
      }
    }
    if (i < start || s.device == nullptr) continue;
    if (next_draw < 0) next_draw = t;
    // Every look drawn each frame so its particles fly; kept at 25 frames a second.
    std::vector<gl::Picture> row;
    ge::render::FrameView view = cl::frame_view(g.l, shown, 0, t, 0);
    ge::camera::to_frame_view(cam, view);
    view.time_s = t;
    for (int v = 0; v < kLooks; ++v) {
      // Seen from beside him, not through his eyes: no hurt's flash on the picture.
      for (double& c : frame[v].blend) c = 0;
      for (double& c : frame[v].blend_dry) c = 0;
      cl::draw_world(*s.device, *drawn[v], view, frame[v], nullptr, tic, {}, out.view);
      if (t + 1e-9 < next_draw) continue;
      const ge::gpu::Image img = ge::gpu::read_now(*s.device, out);
      row.push_back(gl::Picture{int(img.width), int(img.height), img.rgba});
    }
    if (row.size() != size_t(kLooks)) continue;
    next_draw += 1.0 / 25;
    std::vector<std::string> names(kLookNames, kLookNames + kLooks);
    gif.push_back(es::sheet_of(row, names, kLooks));
    moments.push_back(row);
  }
  const std::string id = k.name;
  for (int v = 0; v < kLooks; ++v) {
    std::string look = id;
    look += v == 0 ? ".classic" : ".modern";
    lab.metric(look + ".specks", births[v], "count", gl::Det::measured);
    lab.metric(look + ".lights", lights[v], "count", gl::Det::measured);
  }
  if (gif.empty()) return;
  // The sheet: four moments, each look a column.
  std::vector<gl::Picture> sheet;
  std::vector<std::string> names;
  const size_t n = moments.size();
  for (size_t m = 0; m < 4; ++m) {
    const size_t i =
        std::min(n - 1, size_t(s.before * 25) + m * (n - 1 - size_t(s.before * 25)) / 4);
    for (int v = 0; v < kLooks; ++v) {
      sheet.push_back(moments[i][size_t(v)]);
      names.push_back(std::string(kLookNames[v]) + "  " +
                      ge::core::num::to_fixed(double(i) / 25 - s.before, 2) + " s");
    }
  }
  lab.shot({id + ".sheet",
            std::string(k.name) + ": " + k.shot,
            "The " + std::string(k.name) + "'s " + k.shot + " on " + map_name +
                ", from beside the line of fire: the classic look beside the modern "
                "look, at moments after the shot leaves.",
            "the shot's trail, its light on the walls and the splash where it lands",
            {{"map", map_name}}},
           es::sheet_of(sheet, names, kLooks), gl::Det::measured);
  lab.attach(id + ".gif", gl::encode_gif_frames(gif, 4), gl::Det::measured);
}

// Without a game folder: each kind's trail, glow and splash thrown straight off monster_fx in
// every look, counted (deterministic).
void numbers(gl::Lab& lab) {
  gl::LabTable table{"Each kind's specks over a 2 m flight and its splash, by look",
                     {"kind", "classic", "modern", "glow (modern)"},
                     {}};
  for (const fx::MonsterShot k :
       {fx::MonsterShot::acid, fx::MonsterShot::flame, fx::MonsterShot::void_ball,
        fx::MonsterShot::lava, fx::MonsterShot::laser, fx::MonsterShot::flesh}) {
    const std::string name = fx::monster_shot_name(k);
    int counts[kLooks] = {0, 0};
    for (int v = 0; v < kLooks; ++v) {
      fx::Particles out;
      for (int step = 0; step < 20; ++step) {
        const double from[3] = {0.1 * step, 1, 0}, to[3] = {0.1 * (step + 1), 1, 0};
        if (v == 0) fx::classic_tracer(k, from, to, step, uint32_t(step + 1), {}, &out);
      }
      if (v > 0) {
        const double p[3] = {2, 1, 0}, n[3] = {-1, 0, 0}, d[3] = {1, 0, 0};
        std::vector<ge::render::Blast> blasts;
        fx::monster_splash(k, p, n, d, 0, 7, 0, &blasts, &out);
      }
      counts[v] = int(out.size());
      lab.metric(name + "." + (v == 0 ? "classic" : "modern") + ".specks", counts[v], "count");
    }
    fx::Light light;
    const double p[3] = {0, 1, 0}, d[3] = {1, 0, 0};
    const bool glows = fx::monster_glow(k, p, d, 1, 0, &light);
    table.rows.push_back({name, std::to_string(counts[0]), std::to_string(counts[1]),
                          glows ? ge::core::num::to_fixed(light.radius, 1) + " m" : "none"});
  }
  lab.table(table);
}

void run(gl::Lab& lab) {
  const std::string folder = lab.arg("game");
  if (folder.empty()) {
    numbers(lab);
    return;
  }
  std::string error;
  cl::SearchPath files;
  const size_t cut = folder.find_last_of('/');
  const std::string base = cut == std::string::npos ? "." : folder.substr(0, cut);
  const std::string game = cut == std::string::npos ? folder : folder.substr(cut + 1);
  if (!cl::open_game_dir(base, game, files, error)) {
    lab.fail("se-monster-fx: " + error, "Pass --game=<base>/<game folder>. Skill: shooter.");
    return;
  }
  ge::quakec::Progs progs;
  {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = cl::find_file(files, "progs.dat", store);
    if (!ge::quakec::load_progs(bytes.data(), bytes.size(), progs, error,
                                ge::quakec::every_form())) {
      lab.fail("se-monster-fx: the pack's progs.dat: " + error,
               "Pass a game folder whose packs hold a progs.dat. Skill: quakec.");
      return;
    }
  }
  Setup s;
  {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> pal = cl::find_file(files, "gfx/palette.lmp", store);
    s.palette.assign(pal.begin(), pal.end());
  }
  s.files = &files;
  s.progs = &progs;
  s.map = lab.arg("map");
  s.range = static_cast<float>(lab.arg_num("range"));
  s.seconds = lab.arg_num("seconds");
  s.wait = lab.arg_num("wait");
  s.look = std::clamp(lab.arg_num("look"), -1.0, 1.0);
  s.fov = std::clamp(lab.arg_num("fov"), 0.2, 2.0);
  s.pass = lab.arg("pass") == "1";
  s.film = lab.arg("film") == "1";
  s.back = lab.arg_num("back");
  s.reverse = lab.arg("behind") == "monster";
  if (const auto size = lab.arg_nums("size"); size.size() == 2 && size[0] >= 64 && size[1] >= 64) {
    s.w = static_cast<uint32_t>(size[0]);
    s.h = static_cast<uint32_t>(size[1]);
  }
  std::unique_ptr<ge::gpu::Device> device =
      ge::gpu::create_device({.label = "se-monster-fx", .validation = 1});
  if (!device) lab.note("no GPU device: no pictures (install Mesa's Vulkan drivers; skill: gpu)");
  s.device = device.get();
  for (int v = 0; v < kLooks; ++v) {
    ge::console::Console con;
    shooters_edge::look::add_picture_cvars(con, s.looks[v]);
    if (v == 0) con.execute("vid_classic 1");
    con.execute(lab.arg("cvars"));
    con.execute(lab.cvars());
  }
  const std::string list = lab.arg("kinds");
  for (size_t a = 0; a < list.size();) {
    const size_t b = std::min(list.find(',', a), list.size());
    const std::string name = list.substr(a, b - a);
    a = b + 1;
    const Kind* k = nullptr;
    for (const Kind& c : kKinds)
      if (name == c.name) k = &c;
    if (k == nullptr) {
      lab.note("se-monster-fx: no kind " + name + " (" + known_kinds() + ")");
      continue;
    }
    film(lab, s, *k);
  }
}

const gl::LabSpec kSpec{
    "se-monster-fx",
    gl::LabKind::picture,
    "game:shooters_edge",
    "the monsters' missiles, spit and splashes in the classic and the modern look "
    "(app/monster_fx.hpp, client/effects/world_fx.hpp's monster_missiles, r_missiles)",
    "shooter",
    "Do the monsters' attacks read as modern effects? Each kind's first shot filmed from the side "
    "on a real map, the classic look beside the modern look.",
    {
        {"game", "", "a game folder (<base>/<folder>); empty: each kind's numbers alone"},
        {"map", "", "with --game: the map for every kind; empty: each kind's own"},
        {"kinds", "wizard,hknight,shalrath,enforcer,soldier,zombie,ogre,shambler",
         "with --game: the monsters by name"},
        {"range", "256", "units from the monster the player stands"},
        {"seconds", "2.2", "seconds filmed after the shot"},
        {"wait", "8", "seconds the monster is given to attack"},
        {"look", "0.4",
         "where the camera looks: the share of the way from the player to the "
         "monster (0.7: close on the shot as it leaves; below 0: behind him)"},
        {"fov", "1.15", "the camera's vertical field, radians (0.6: a close-up)"},
        {"pass", "0", "1: the shot passes through the player and lands on what is behind him"},
        {"behind", "player",
         "whose side the camera stands behind: player, or monster (to see "
         "where a shot lands with --pass=1)"},
        {"size", "400,250", "with --game: each look's width and height in pixels"},
        {"film", "0",
         "1: the modern look alone, whole, 30 PNGs a second, close on the monster and then where "
         "its shot lands"},
        {"back", "1.4", "with --film: seconds after it lands the film looks back at the monster"},
        {"cvars", "", "with --game: picture cvars for every look (vid_classic ...)"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
