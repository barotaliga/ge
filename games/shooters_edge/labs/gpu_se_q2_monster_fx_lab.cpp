// LAB `se-q2-monster-fx`: QUAKE II'S MONSTERS' OWN ATTACKS, CLASSIC BESIDE MODERN. What only
// Quake II's monsters do (their shots draw as the player's weapons', keyed by the shot's kind):
// a parasite's draining tongue, a medic's cable on a corpse it raises, and the flash of a monster's
// gun as its shot leaves (app/monster_fx.hpp's cables and flashes, sent by the server as named line
// effects). On the window's listen server, for each kind in `--kinds` its first monster with a
// clear way to it is found on one of its maps, and the player stood before it, kept alive; a
// medic is given a corpse (the nearest other monster, killed). The run is played once to find the
// frame its attack is first sent, then again from the start, filmed from beside the line between
// them from a little before to `--seconds` after, the classic look beside the modern one: a GIF
// and a sheet of moments.
//
// With `--game=<folder>` (the folder holding Quake II's base folder) it is the player's own
// maps, for PRIVATE pictures only. With `--mod=xatrix` (The Reckoning's folder beside the base
// one) the pack's rules play and its kinds are filmed on its maps: the three guards, the gekk's
// spit, the repair bot's bolt, the beta gladiator's phalanx, the beta brain's lasers, the heat
// rockets of the iron maiden and of boss5; a kind whose shot carries no flash (spit, plasma) is
// caught by the first missile it fires, a laser by its beam. The models the pictures can draw
// (the atlas's monsters and figures) are counted into the digest. Without it each
// cable and flash is thrown straight off app/monster_fx.hpp and counted: deterministic numbers the
// smoke run checks everywhere.
//
// ge:summary Lab: Quake II's monsters' drain, cable and gun flashes filmed, classic beside modern
// ge:keywords lab se-q2-monster-fx q2 monsters parasite drain medic cable monster-flash
// ge:keywords classic-vs-enhanced gif side-view r_missiles xatrix reckoning gekk fixbot gladb
// ge:skill shooter labs render
// ge:test tests/shooters_edge_monster_fx_test.cpp
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "bsp/trace.hpp"
#include "camera/pose.hpp"
#include "camera/to_view.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "core/num_text.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/gif.hpp"
#include "lab/lab.hpp"
#include "lab/labs/explosion_scene.hpp"
#include "lab/png.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/app/monster_fx.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance_switches.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q2/defs/q2_monster_kinds.hpp"
#include "shooters_edge/games/q2/server/q2_combat.hpp"
#include "shooters_edge/games/q2/server/q2_map.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/labs/attack_film.hpp"
#include "shooters_edge/net/module_listen.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace gc = ge::classic;

namespace {

namespace cl = shooters_edge::client;
namespace fx = shooters_edge::effects;
namespace gl = ge::lab;
namespace pf = shooters_edge::profiles;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
namespace es = ge::lab::explosion_scene;
namespace af = shooters_edge::attack_film;

constexpr int kLooks = 2;
const char* const kLookNames[kLooks] = {"classic", "modern"};
constexpr double kTic = 0.013;

// A kind: its classname, the maps it is looked for on (the first with one in the open), what the
// lab calls its attack and the named effect that marks it ("te_monster_flash": any gun's).
struct Kind {  // NOLINT(clang-analyzer-optin.performance.Padding): a few rows, written in order
  const char* name;
  const char* classname;
  const char* maps;
  const char* attack;
  const char* effect;   // nullptr: its first missile, or its first blow on the player, marks it
  bool corpse = false;  // a medic: given a corpse to raise
  bool pack = false;    // The Reckoning's (`--mod=xatrix`)
  float far = 1;        // the player stood this many times `--range` off (a big one, a beam's)
  bool big = false;     // filmed over the player's shoulder: from beside its gun it fills the frame
  // Struck by hand: the first and last frame of its swing, which begin the film; -1: a shot does.
  int swing[2] = {-1, -1};
  bool gz = false;                // Ground Zero's (`--mod=rogue`)
  const char* instead = nullptr;  // put in this one's place on the map: it has none in the open
};
constexpr Kind blow(const char* name, const char* classname, const char* maps, const char* attack,
                    int first, int last, float far = 0.3f) {
  Kind k{name, classname, maps, attack, nullptr};
  k.far = far;
  k.swing[0] = first;
  k.swing[1] = last;
  return k;
}
constexpr Kind packs_blow(Kind k, bool gz) {
  (gz ? k.gz : k.pack) = true;
  return k;
}
constexpr Kind gz_shot(const char* name, const char* classname, const char* maps,
                       const char* attack, const char* effect, float far = 1, bool big = false) {
  Kind k{name, classname, maps, attack, effect};
  k.far = far;
  k.big = big;
  k.gz = true;
  return k;
}
constexpr Kind kKinds[] = {
    {"parasite", "monster_parasite", "base3,train,jail2,ware2,fact2", "draining tongue",
     "te_parasite_attack"},
    {"medic", "monster_medic", "jail2,jail3,hangar1,city1,lab", "cable on a corpse",
     "te_medic_cable_attack", true},
    {"soldier", "monster_soldier", "base1,base3,train,bunk1", "shotgun flash", "te_monster_flash"},
    {"infantry", "monster_infantry", "base1,base2,base3,train", "machinegun flash",
     "te_monster_flash"},
    {"tank", "monster_tank", "jail2,jail3,jail4,security", "rockets' flash", "te_monster_flash"},
    {"gladiator", "monster_gladiator", "jail1,jail2,mine1,mine2", "rail's flash",
     "te_monster_flash"},
    {"ripper-guard", "monster_soldier_ripper", "xware,xintell,xreactor,xmoon1",
     "ion ripper's flash", "te_monster_flash", false, true},
    {"hyper-guard", "monster_soldier_hypergun", "xhangar1,xhangar2,outbase,xcompnd1",
     "blue hyperblaster's flash", "te_monster_flash", false, true},
    {"laser-guard", "monster_soldier_lasergun", "xhangar2,outbase,xhangar1,industry", "laser beam",
     nullptr, false, true, 1.5f},
    {"gekk", "monster_gekk", "xswamp,badlands,xcompnd2", "spit", nullptr, false, true},
    {"fixbot", "monster_fixbot", "xcompnd1,xreactor", "bolt", nullptr, false, true},
    {"gladb", "monster_gladb", "xmoon1,xmoon2,xship", "phalanx rounds", nullptr, false, true, 1.5f},
    {"brain-beta", "monster_brain", "xcompnd2", "eyes' lasers", nullptr, false, true},
    {"chick-heat", "monster_chick_heat", "refinery", "heat rockets' flash", "te_monster_flash",
     false, true},
    {"boss5", "monster_boss5", "industry,xintell", "rockets' and guns' flash", "te_monster_flash",
     false, true, 1, true},
    {"soldier-blaster", "monster_soldier_light", "base1,base2,base3,mintro", "blaster",
     "te_monster_flash"},
    {"gunner", "monster_gunner", "mine1,hangar2,waste1,power2", "chaingun and grenades",
     "te_monster_flash"},
    {"flyer", "monster_flyer", "jail1,train,space,strike", "bolts", "te_monster_flash"},
    {"hover", "monster_hover", "city1,mine1,hangar2", "bolts", "te_monster_flash"},
    {"floater", "monster_floater", "city2,mine4,waste3,space", "bolt", "te_monster_flash"},
    {"chick", "monster_chick", "power1,cool1,city3,lab,power2", "rockets", "te_monster_flash"},
    {"commander", "monster_tank_commander", "city2,city1", "blaster", "te_monster_flash", false,
     false, 1, true},
    {"supertank", "monster_supertank", "power1,security", "guns and rockets", "te_monster_flash",
     false, false, 1, true},
    {"hornet", "monster_boss2", "hangar2,biggun,space", "guns and rockets", "te_monster_flash",
     false, false, 1.2f, true},
    {"jorg",
     "monster_jorg",
     "power1",
     "guns",
     "te_monster_flash",
     false,
     false,
     1.2f,
     true,
     {-1, -1},
     false,
     "monster_supertank"},
    {"makron",
     "monster_makron",
     "power1",
     "great ball",
     "te_monster_flash",
     false,
     false,
     0.75f,
     true,
     {-1, -1},
     false,
     "monster_supertank"},
    blow("berserk", "monster_berserk", "bunk1,power2,mintro,city2", "blade and club", 76, 95),
    blow("brain", "monster_brain", "hangar2,city2,fact1,lab", "tentacles and hands", 53, 87),
    blow("mutant", "monster_mutant", "jail5,mine1,mine2,mine3", "claws", 0, 14),
    blow("chick-slash", "monster_chick", "power1,cool1,power2,city3", "slash", 32, 47),
    blow("gladiator-claw", "monster_gladiator", "power2,city1,mine1,cool1", "claw", 29, 45),
    blow("infantry-fist", "monster_infantry", "train,ware2,jail2,base2", "fist", 199, 206),
    blow("flyer-blades", "monster_flyer", "jail1,train,space,strike", "wing blades", 79, 95),
    blow("floater-claws", "monster_floater", "city2,mine4,waste3,space", "claws", 45, 103),
    blow("shark", "monster_flipper", "train,strike,hangar1", "bite", 0, 19),
    packs_blow(blow("gekk-claws", "monster_gekk", "xswamp,badlands,xcompnd2", "claws", 45, 89),
               false),
    packs_blow(blow("stalker-claws", "monster_stalker", "rware2,rbase2,rware1", "claws", 53, 65),
               true),
    gz_shot("stalker", "monster_stalker", "rware2,rbase2,rware1", "bolt", "te_monster_flash"),
    gz_shot("daedalus", "monster_daedalus", "rbase1,rware2,rware1", "bolts", "te_monster_flash"),
    gz_shot("turret", "monster_turret", "rbase1,rbase2,rammo1", "bolts", nullptr),
    gz_shot("medic-commander", "monster_medic_commander", "rbase1,rbase2,rammo1", "bolts",
            "te_monster_flash"),
    gz_shot("carrier", "monster_carrier", "rhangar1", "guns and rockets", "te_monster_flash", 1.5f,
            true),
    gz_shot("widow", "monster_widow", "rboss", "beam", nullptr, 1.2f, true),
    gz_shot("widow2", "monster_widow2", "rboss", "beams and tongue", nullptr, 1.2f, true),
};

void pack(int32_t v[3], sh::Vec3f p) {
  const float c[3] = {p.x, p.y, p.z};
  for (int k = 0; k < 3; k++) v[k] = static_cast<int16_t>(std::lround(c[k] * 8));
}

struct Setup {
  const cl::SearchPath* files = nullptr;
  const cl::GameAdapter* adapter = nullptr;
  ge::gpu::Device* device = nullptr;
  shooters_edge::look::Picture looks[kLooks];
  float range = 320;
  double before = 0.4, seconds = 2.2, wait = 10;
  uint32_t w = 400, h = 250;
  std::string map;    // --map, over each kind's own
  bool pack = false;  // --mod=xatrix: the pack's rules play (its files the search path)
  bool gz = false;    // --mod=rogue: Ground Zero's
  bool film = false;  // --film: the modern look alone, whole, from the attack's own cameras
  double back = 1.4;  // --back: with --film, s after it lands it looks back at the monster
};

struct Staged {
  cl::Listen l;
  int monster = -1;  // its entity in the server's list
  sh::Vec3f stand, at;
  sh::Vec3f act, land;           // the monster as its attack let go, and where its shot ended
  double lands = 0;              // and how long after it let go
  sh::Vec3f shot_from, shot_to;  // the first attack's line, where the camera frames it
  float yaw = 0, pitch = 0;
};

const ge::quakec::Progs& progs() {
  static const ge::quakec::Progs p = [] {
    ge::quakec::Progs q;
    std::string why;
    cl::baseline_progs(q, why);
    return q;
  }();
  return p;
}

// Nothing solid between two points (map units), neither of them inside a wall.
bool clear_line(const cl::Listen& l, sh::Vec3f a, sh::Vec3f b) {
  ge::bsp::BrushTracer tracer(l.map->bsp.map);
  const float from[3] = {a.x, a.y, a.z}, to[3] = {b.x, b.y, b.z}, zero[3] = {0, 0, 0};
  const ge::bsp::Trace t = tracer.trace(from, to, zero, zero, sh::kSqSolid);
  return t.fraction >= 1 && !t.start_solid && !t.all_solid;  // nor from inside a wall
}

// Where the player stands: `range` units off the monster along the first clear way (from the one
// it faces, turning out); his yaw toward it.
bool stand_off(const cl::Listen& l, sh::Vec3f at, float facing, float range, sh::Vec3f& out,
               float& yaw, bool film = false) {
  const af::Clear clear_to = [&l](sh::Vec3f a, sh::Vec3f b) { return clear_line(l, a, b); };
  float best = 1e9f;
  for (const int turn : {0, 1, -1, 2, -2, 3, -3, 4, -4, 5, -5, 6}) {
    const double a = (facing + turn * 30.0) * 3.14159265358979 / 180;
    const float dx = static_cast<float>(ge::core::libm::cos(a)),
                dy = static_cast<float>(ge::core::libm::sin(a));
    const sh::Vec3f p = {at.x + dx * range, at.y + dy * range, at.z};
    bool clear = true;
    for (const float z : {0.f, 24.f, -16.f})
      clear = clear && clear_line(l, {at.x, at.y, at.z + z}, {p.x, p.y, p.z + z});
    if (!clear) continue;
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

constexpr float kCorpseU = 150;    // a medic's corpse: this far from it,
constexpr float kCorpseTurn = 60;  // this far round from the way to the player

// The player kept where he was stood, alive.
void hold(Staged& g) {
  sv::Q2Server* s = sv::q2_of(*g.l.rules);
  sv::Q2Player& p = s->players[0];
  pack(p.move.origin, g.stand);
  for (int32_t& v : p.move.velocity) v = 0;
  p.body.health = 100;
}

bool stage(gl::Lab& lab, const Setup& s, const Kind& k, const std::string& map_name, Staged& g,
           bool quiet) {
  std::string error;
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(*s.files, map_name, error);
  cl::ListenOptions opt = shooters_edge::net::game_listen_options("q2");
  opt.console = {"deathmatch 0"};
  if (s.pack || s.gz) opt.files = s.files;  // the game folder: a mission pack's plays its rules
  if (map && k.instead != nullptr)
    for (ge::bsp::Entity& e : map->bsp.map.entities)
      for (auto& [key, value] : e.pairs)
        if (key == "classname" && value == k.instead) value = k.classname;
  if (!map || !cl::listen_start(g.l, progs(), std::move(map), opt, error)) {
    lab.note(std::string("se-q2-monster-fx: ") + k.name + ": " + error);
    return false;
  }
  for (int i = 0; i < 20; i++) cl::listen_frame(g.l, {});
  sv::Q2Server* sq = sv::q2_of(*g.l.rules);
  if (sq == nullptr) return false;
  int found = 0;
  for (const sv::Q2Monster& m : sq->monsters) {
    const sv::Q2Entity& e = sq->entities[size_t(m.entity)];
    if (m.dead || m.waiting || e.classname != k.classname) continue;
    found++;
    // As high off the floor as the player's own middle, whatever its own is (a big one's its feet).
    const sh::Vec3f level = {e.origin.x, e.origin.y, e.origin.z + e.mins.z + 24};
    for (const float share : {1.f, 0.75f, 0.5f})
      if (stand_off(g.l, level, e.angles.y, s.range * k.far * share, g.stand, g.yaw,
                    s.film && k.swing[0] < 0)) {
        g.monster = m.entity;
        g.at = e.origin;
        break;
      }
    if (g.monster >= 0) break;
  }
  if (g.monster < 0) {
    if (!quiet)
      lab.note(std::string("se-q2-monster-fx: ") + map_name + " has no " + k.name +
               " in the open (" + std::to_string(found) + " there)");
    return false;
  }
  int corpse = -1;
  if (k.corpse) {  // the nearest other monster, laid dead to one side of the medic for it to raise
    float best_d = 1e9f;
    for (const sv::Q2Monster& m : sq->monsters) {
      if (m.entity == g.monster || m.dead || m.waiting) continue;
      if (gc::roster::kKinds[m.kind].end != gc::roster::End::corpse) continue;
      const float d = sh::length(sq->entities[size_t(m.entity)].origin - g.at);
      if (d < best_d) {
        best_d = d;
        corpse = m.entity;
      }
    }
    sh::Vec3f lies;
    float way = 0;
    if (corpse < 0 || !stand_off(g.l, g.at, g.yaw + 180 + kCorpseTurn, kCorpseU, lies, way)) {
      if (!quiet)
        lab.note(std::string("se-q2-monster-fx: no room for a corpse by the medic on ") + map_name);
      g.monster = -1;
      return false;
    }
    sv::Q2Entity& dead = sq->entities[size_t(corpse)];
    dead.origin = lies;
    for (int blow = 0; blow < 2 && dead.health > 0; blow++)  // dead, not thrown apart: one that
      sv::map_damage(*sq, corpse, 0, dead.health / 2 + 1);   // has seen no one takes it doubled
  }
  if (s.film)  // the others gone, so nothing crosses the picture or fights beside it
    for (sv::Q2Monster& m : sq->monsters) {
      if (m.entity == g.monster || m.entity == corpse || m.dead || m.waiting) continue;
      m.waiting = true;
      sq->entities[size_t(m.entity)].hidden = true;
      sq->entities[size_t(m.entity)].box = false;
    }
  const float range = static_cast<float>(ge::core::hypot(g.stand.x - g.at.x, g.stand.y - g.at.y));
  g.pitch = -static_cast<float>(ge::core::libm::atan2(g.at.z - (g.stand.z + 22), range) * 180.0 /
                                3.14159265358979);
  g.l.view = {g.pitch, g.yaw, 0};
  return true;
}

// The model frame the monster shows.
int shown_frame(const Staged& g) {
  for (const sv::Q2Monster& m : sv::q2_of(*g.l.rules)->monsters)
    if (m.entity == g.monster) return m.pose.frame;
  return -1;
}

// One still asleep 3 s in (an ambusher facing off, a repair bot at work) is woken by a blow of 1
// from the player: at frame `i` of every run of it, so that each run is the same again.
void wake(const Staged& g, int i) {
  if (i != int(3 / kTic)) return;
  sv::Q2Server* sq = sv::q2_of(*g.l.rules);
  for (const sv::Q2Monster& m : sq->monsters)
    if (m.entity == g.monster && m.enemy < 0) {
      sv::map_damage(*sq, g.monster, 0, 1);
      return;
    }
}

// The frame (after the staging) its attack is first sent near it, or -1 within `wait` s.
int first_attack(const Setup& s, const Kind& k, Staged& g) {
  sh::MoveCmd cmd;
  cmd.msec = 13;
  cmd.angles = {g.pitch, g.yaw, 0};
  sv::Q2Server* sq = sv::q2_of(*g.l.rules);
  std::vector<uint8_t> was(std::size(sq->missiles));
  for (int i = 0; i < int(s.wait / kTic); i++) {
    const size_t first = g.l.effects.size();
    for (size_t j = 0; j < was.size(); j++) was[j] = sq->missiles[j].live ? 1 : 0;
    hold(g);
    cl::listen_frame(g.l, cmd);
    const sh::Vec3f me = sq->entities[size_t(g.monster)].origin;
    wake(g, i);
    if (k.swing[0] >= 0) {
      const int frame = shown_frame(g);
      if (frame >= k.swing[0] && frame <= k.swing[1]) return i;
      continue;
    }
    if (k.effect == nullptr) {  // no flash: its first missile, or its first blow (a laser)
      g.shot_to = {g.stand.x, g.stand.y, g.stand.z + 22};
      for (size_t j = 0; j < was.size(); j++) {
        const sv::Q2Missile& m = sq->missiles[j];
        if (was[j] != 0 || !m.live || m.from != g.monster) continue;
        g.shot_from = m.origin;
        return i;
      }
      for (const sv::Q2Monster& m : sq->monsters)  // a laser: its beam shown
        if (m.entity == g.monster && !m.beam_heal && m.beam_until > sq->level_time) {
          g.shot_from = m.beam_from[0];
          g.shot_to = m.beam_to[0];
          return i;
        }
      if (sq->players[0].body.health < 100) {
        g.shot_from = {me.x, me.y, me.z + 16};
        return i;
      }
      continue;
    }
    for (size_t j = std::min(first, g.l.effects.size()); j < g.l.effects.size(); j++) {
      const cl::Effect& e = g.l.effects[j];
      if (!e.name.starts_with(k.effect)) continue;
      if (e.kind != cl::EffectKind::named_trail) continue;
      if (e.entity != g.monster && sh::length(e.at - me) >= 96) continue;
      g.shot_from = e.at;
      g.shot_to = e.end;
      return i;
    }
  }
  return -1;
}

// Room round a point: nothing solid within `r` along each axis, so the camera is not in a wall.
bool roomy(const cl::Listen& l, sh::Vec3f c, float r) {
  for (const sh::Vec3f d : {sh::Vec3f{r, 0, 0}, sh::Vec3f{-r, 0, 0}, sh::Vec3f{0, r, 0},
                            sh::Vec3f{0, -r, 0}, sh::Vec3f{0, 0, r}, sh::Vec3f{0, 0, -r}})
    if (!clear_line(l, c, c + d)) return false;
  return true;
}

// The camera: off to one side of the attack's line (from the monster to where it ends), a little
// back and up, with room round it, looking at the line's middle; failing that, over the player's
// shoulder; a `big` one from beside the player, looking at its gun.
ge::camera::Pose side_camera(const Staged& g, bool big) {
  const sh::Vec3f eye = {g.stand.x, g.stand.y, g.stand.z + 22};
  const sh::Vec3f a = g.shot_from, b = g.shot_to;
  const sh::Vec3f mid = {(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, (a.z + b.z) * 0.5f};
  float dx = a.x - b.x, dy = a.y - b.y;
  float len = std::sqrt(dx * dx + dy * dy);
  if (len < 1) {
    dx = a.x - eye.x;
    dy = a.y - eye.y;
    len = std::max(1.f, std::sqrt(dx * dx + dy * dy));
  }
  const float fx_ = dx / len, fy = dy / len, sx = -fy, sy = fx_;
  sh::Vec3f cam = {eye.x - fx_ * 24, eye.y - fy * 24, eye.z + 8};
  if (!clear_line(g.l, cam, mid)) cam = eye;
  // A big one: from beside the player, off the line its shots fly down (they burst on him, and
  // from his shoulder the blast filled the frame), where it stands whole in view.
  bool found = false;
  for (const float side : {192.f, 128.f, 96.f})
    for (const float back : {64.f, 0.f})
      for (const float sign : {1.f, -1.f}) {
        if (!big || found) break;
        const sh::Vec3f c = {eye.x - fx_ * back + sx * side * sign,
                             eye.y - fy * back + sy * side * sign, eye.z + 32};
        if (roomy(g.l, c, 16) && clear_line(g.l, c, a) && clear_line(g.l, c, eye)) {
          cam = c;
          found = true;
        }
      }
  if (big) found = true;  // none: from his shoulder
  const float reach = std::max(len, 64.f);
  for (const float side : {reach, reach * 0.6f, 192.f, 128.f, 96.f, 64.f})
    for (const float back : {0.3f, 0.0f, 0.6f})
      for (const float up : {32.f, 64.f, 8.f})
        for (const float sign : {1.f, -1.f}) {
          if (found) break;
          const sh::Vec3f c = {mid.x - fx_ * back * side + sx * side * sign,
                               mid.y - fy * back * side + sy * side * sign, mid.z + up};
          if (roomy(g.l, c, 16) && clear_line(g.l, c, a) && clear_line(g.l, c, b) &&
              clear_line(g.l, c, mid)) {
            cam = c;
            found = true;
          }
        }
  const sh::Vec3f look = found && !big ? mid : a;
  const double ex = look.x - cam.x, ey = look.y - cam.y, ez = look.z - cam.z;
  ge::camera::Pose pose;
  pose.eye = cl::engine_point(cam);
  pose.yaw = cl::engine_heading(
      static_cast<float>(ge::core::libm::atan2(ey, ex) * 180 / 3.14159265358979));
  pose.pitch = cl::engine_pitch(static_cast<float>(
      -ge::core::libm::atan2(ez, std::sqrt(ex * ex + ey * ey)) * 180 / 3.14159265358979));
  pose.fov_y = 1.15;
  return pose;
}

// Plays on from the first attack until its missile is gone: where the monster stood as it let go,
// and where the missile was last seen (a bullet or a beam: its line's end).
void follow_shot(Staged& g) {
  sv::Q2Server* sq = sv::q2_of(*g.l.rules);
  g.act = sq->entities[size_t(g.monster)].origin;
  g.land = {g.stand.x, g.stand.y, g.stand.z + 12};
  int shot = -1;
  for (size_t j = 0; j < std::size(sq->missiles); j++)
    if (sq->missiles[j].live && sq->missiles[j].from == g.monster) shot = int(j);
  if (shot < 0) return;
  sh::MoveCmd cmd;
  cmd.msec = 13;
  cmd.angles = {g.pitch, g.yaw, 0};
  for (int i = 0; i < int(4 / kTic); i++) {
    const sv::Q2Missile& m = sq->missiles[size_t(shot)];
    if (!m.live || m.from != g.monster) return;
    g.land = m.origin;
    g.lands = i * kTic;
    hold(g);
    cl::listen_frame(g.l, cmd);
  }
}

// THE FILM (`--film=1`): the modern look alone at the picture's own size, 30 frames a second, each
// a PNG to be joined outside: close on the monster while it winds up and lets go, beside the place
// its shot lands while it flies in, then on the monster again. The player is in the picture.
void film_attack(gl::Lab& lab, const Setup& s, const Kind& k, const std::string& map_name,
                 Staged& g, int shot_at) {
  const af::Clear clear = [&g](sh::Vec3f a, sh::Vec3f b) { return clear_line(g.l, a, b); };
  const bool thrown = k.swing[0] < 0;
  const bool held = k.corpse || (k.effect != nullptr && std::string_view(k.effect).starts_with(
                                                            "te_parasite"));  // a line between two
  const sv::Q2Entity& him = sv::q2_of(*g.l.rules)->entities[size_t(g.monster)];
  const af::Frame framed = af::frame_of(him.mins.z, him.maxs.z);
  const sh::Vec3f end = k.corpse ? g.shot_to : g.stand;
  const sh::Vec3f mid = {(g.act.x + end.x) / 2, (g.act.y + end.y) / 2, g.act.z + 14};
  const sh::Vec3f body = {g.act.x, g.act.y, g.act.z + framed.mid};
  const float span = static_cast<float>(ge::core::hypot(g.act.x - end.x, g.act.y - end.y));
  const ge::camera::Pose near_it =
      held ? af::beside_camera(clear, g.act, end, mid, body, std::max(120.f, span * 0.62f), 90, 24,
                               1.0)
      : thrown ? af::beside_camera(clear, g.act, g.stand, body, body, framed.far, 55, 14, 0.95)
               : af::beside_camera(clear, g.act, g.stand, mid, body, std::max(110.f, framed.far),
                                   90, 20, 0.95);
  const ge::camera::Pose landing =
      af::beside_camera(clear, g.land, g.act, g.land, g.act, 160, 60, 22, 1.0, &g.stand);
  std::string error;
  const cl::WorldDrawPtr drawn = cl::create_world_draw(
      *s.device, *s.files, *g.l.map, s.w, s.h, wgpu::TextureFormat::RGBA8Unorm, s.looks[1], {},
      error, {g.l.server->models, {}, {}}, *s.adapter);
  if (!drawn) {
    lab.note("se-q2-monster-fx: no pictures: " + error);
    return;
  }
  ge::gpu::Target out = ge::gpu::create_target(*s.device, "se-q2-monster-fx.film", s.w, s.h);
  cl::ViewState shown;
  cl::FxState state;
  cl::FxFrame frame;
  state.on = cl::fx_switches(s.looks[1]);
  state.models = &cl::world_models(*drawn);
  sh::MoveCmd cmd;
  cmd.msec = 13;
  cmd.angles = {g.pitch, g.yaw, 0};
  const int start = std::max(0, shot_at - int(af::kLeadS / kTic));
  const int end_at = shot_at + int(af::runs_for(s.seconds, g.lands, s.back) / kTic);
  double t = 0, last = 0, next = -1;
  int shots = 0;
  af::Follow follow;
  af::Cost cost;
  for (int i = 0; i <= end_at; i++) {
    hold(g);
    cl::listen_frame(g.l, cmd);
    wake(g, i);
    t += kTic;
    if (i == start) next = t;
    if (i >= start ? t + 1e-9 < next : i % 3 != 0) continue;
    next += 1 / af::kFps;
    cl::frame_view(g.l, shown, 1, t, t - last);
    cl::step_fx(g.l, shown, state, t, t - last, frame);
    if (i >= start) {
      ge::render::FrameView view = cl::frame_view(g.l, shown, 0, t, 0);
      const double since = (i - shot_at) * kTic;
      const bool there = thrown && !held && af::at_landing(since, g.lands, s.back);
      const sh::Vec3f he = sv::q2_of(*g.l.rules)->entities[size_t(g.monster)].origin;
      const sh::Vec3f aim =
          thrown ? sh::Vec3f{he.x, he.y, he.z + framed.mid}
                 : sh::Vec3f{(he.x + g.stand.x) / 2, (he.y + g.stand.y) / 2, he.z + framed.mid};
      const ge::camera::Pose close =
          held ? near_it : af::followed(follow, near_it, aim, 1 / af::kFps);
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
  lab.note(std::string("se-q2-monster-fx: ") + k.name + " filmed on " + map_name + ": " +
           std::to_string(shots) + " frames");
  cl::listen_stop(g.l);
}

void film(gl::Lab& lab, const Setup& s, const Kind& k) {
  std::string map_name;
  int shot_at = -1;
  sh::Vec3f shot_from{}, shot_to{}, act{}, land{};
  double lands = 0;
  const std::string maps = s.map.empty() ? k.maps : s.map;
  for (size_t a = 0; a < maps.size() && shot_at < 0;) {
    const size_t b = std::min(maps.find(',', a), maps.size());
    map_name = maps.substr(a, b - a);
    a = b + 1;
    Staged probe;
    if (!stage(lab, s, k, map_name, probe, a < maps.size())) {
      cl::listen_stop(probe.l);
      continue;
    }
    shot_at = first_attack(s, k, probe);
    if (shot_at < 0)
      for (const sv::Q2Monster& m : sv::q2_of(*probe.l.rules)->monsters)
        if (m.entity == probe.monster) {
          const sh::Vec3f o = sv::q2_of(*probe.l.rules)->entities[size_t(m.entity)].origin;
          lab.note(std::string("se-q2-monster-fx: on ") + map_name + " the " + k.name +
                   " did not: its frame " + std::to_string(m.pose.frame) + ", its enemy " +
                   std::to_string(m.enemy) + (m.dead ? ", dead, " : ", ") +
                   std::to_string(int(sh::length(o - probe.stand))) + " units off");
        }
    shot_from = probe.shot_from;
    shot_to = probe.shot_to;
    if (shot_at >= 0 && s.film) {
      follow_shot(probe);
      act = probe.act;
      land = probe.land;
      lands = probe.lands;
    }
    cl::listen_stop(probe.l);
  }
  if (shot_at < 0) {
    lab.note(std::string("se-q2-monster-fx: no ") + k.name + " attacked within " +
             ge::core::num::to_fixed(s.wait, 0) + " s on " + maps);
    return;
  }
  Staged g;
  if (!stage(lab, s, k, map_name, g, false)) return;
  g.shot_from = shot_from;  // the run is the same again, so the probe's line is this run's
  g.shot_to = shot_to;
  if (s.film) {
    g.act = act;
    g.land = land;
    g.lands = lands;
    film_attack(lab, s, k, map_name, g, shot_at);
    return;
  }
  std::string error;
  cl::WorldDrawPtr drawn[kLooks];
  for (int v = 0; v < kLooks; ++v) {
    drawn[v] = cl::create_world_draw(*s.device, *s.files, *g.l.map, s.w, s.h,
                                     wgpu::TextureFormat::RGBA8Unorm, s.looks[v], {}, error,
                                     {g.l.server->models, {}, {}}, *s.adapter);
    if (!drawn[v]) {
      lab.note("se-q2-monster-fx: no pictures: " + error);
      cl::listen_stop(g.l);
      return;
    }
  }
  {  // what the pictures can draw: in the digest, so a model left out of the atlas moves it
    const cl::WorldModels& wm = cl::world_models(*drawn[0]);
    size_t monsters = 0;
    for (const cl::ModelKind& mk : wm.kinds) monsters += mk.is == cl::ModelKind::Is::alias;
    lab.metric(std::string(k.name) + ".models.drawn", wm.has_morph ? 1 : 0, "count");
    lab.metric(std::string(k.name) + ".models.alias", double(monsters), "count");
    lab.metric(std::string(k.name) + ".models.figures", double(wm.figures.size()), "count");
  }
  ge::gpu::Target out = ge::gpu::create_target(*s.device, "se-q2-monster-fx.final", s.w, s.h);
  cl::ViewState shown;
  cl::FxState state[kLooks];
  cl::FxFrame frame[kLooks];
  sh::MoveCmd cmd;
  cmd.msec = 13;
  cmd.angles = {g.pitch, g.yaw, 0};
  // A big one (boss5's hull) is filmed over the player's shoulder: from beside its gun it fills
  // the frame.
  const ge::camera::Pose cam = side_camera(g, k.big);
  // The framing in the digest (the pictures are not: each GPU draws its own bits): where the
  // camera stands, to a tenth of a metre, and where it looks, to the degree.
  lab.metric(std::string(k.name) + ".camera.x", std::round(double(cam.eye.x) * 10) / 10, "m");
  lab.metric(std::string(k.name) + ".camera.y", std::round(double(cam.eye.y) * 10) / 10, "m");
  lab.metric(std::string(k.name) + ".camera.z", std::round(double(cam.eye.z) * 10) / 10, "m");
  lab.metric(std::string(k.name) + ".camera.yaw", std::round(cam.yaw * 180 / 3.14159265358979),
             "deg");
  const int start = std::max(0, shot_at - int(s.before / kTic));
  const int end = shot_at + int(s.seconds / kTic);
  double t = 0, next_draw = -1;
  double births[kLooks] = {0, 0}, lights[kLooks] = {0, 0}, fires[kLooks] = {0, 0};
  std::vector<gl::Picture> gif;
  std::vector<std::vector<gl::Picture>> moments;
  for (int i = 0; i <= end; i++) {
    hold(g);
    cl::listen_frame(g.l, cmd);
    wake(g, i);
    t += kTic;
    cl::frame_view(g.l, shown, 1, t, kTic);
    for (int v = 0; v < kLooks; ++v) {
      state[v].on = cl::fx_switches(s.looks[v]);
      state[v].models = &cl::world_models(*drawn[v]);
      cl::step_fx(g.l, shown, state[v], t, kTic, frame[v]);
      if (i >= start) {
        births[v] += double(frame[v].births.size());
        lights[v] += double(frame[v].lights.size());
        fires[v] += double(frame[v].flames.size());
      }
    }
    if (i < start) continue;
    if (next_draw < 0) next_draw = t;
    std::vector<gl::Picture> row;
    ge::render::FrameView view = cl::frame_view(g.l, shown, 0, t, 0);
    ge::camera::to_frame_view(cam, view);
    view.time_s = t;
    for (int v = 0; v < kLooks; ++v) {
      for (double& c : frame[v].blend) c = 0;  // seen from beside him: no hurt's flash
      for (double& c : frame[v].blend_dry) c = 0;
      cl::draw_world(*s.device, *drawn[v], view, frame[v], nullptr, kTic, {}, out.view);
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
  cl::listen_stop(g.l);
  for (int v = 0; v < kLooks; ++v) {
    std::string key = k.name;
    key += v == 0 ? ".classic" : ".modern";
    lab.metric(key + ".specks", births[v], "count", gl::Det::measured);
    lab.metric(key + ".lights", lights[v], "count", gl::Det::measured);
    lab.metric(key + ".fires", fires[v], "count", gl::Det::measured);
  }
  if (gif.empty()) return;
  std::vector<gl::Picture> sheet;
  std::vector<std::string> names;
  const size_t n = moments.size();
  const auto lead = size_t(s.before * 25);
  for (const size_t after :
       {size_t(0), size_t(2), size_t(5), size_t(15)}) {  // frames at 25 a second
    const size_t i = std::min(n - 1, lead + after);
    for (int v = 0; v < kLooks; ++v) {
      sheet.push_back(moments[i][size_t(v)]);
      names.push_back(std::string(kLookNames[v]) + "  " +
                      ge::core::num::to_fixed(double(i) / 25 - s.before, 2) + " s");
    }
  }
  std::string caption = "The ";
  caption += k.name;
  caption += "'s " + std::string(k.attack) + " on " + map_name +
             ", from beside the line between it and the player: the classic look beside the "
             "modern look, at moments after it begins.";
  lab.shot({std::string(k.name) + ".sheet",
            std::string(k.name) + ": " + k.attack,
            caption,
            "the cable or the flash, its light on the walls",
            {{"map", map_name}}},
           es::sheet_of(sheet, names, kLooks), gl::Det::measured);
  lab.attach(std::string(k.name) + ".gif", gl::encode_gif_frames(gif, 4), gl::Det::measured);
}

// Without a game folder: each classic cable and each flash thrown straight off monster_fx, counted.
void numbers(gl::Lab& lab) {
  const double from[3] = {0, 1, 0}, to[3] = {3, 1, 0}, dir[3] = {1, 0, 0};
  for (const fx::Cable c : {fx::Cable::drain, fx::Cable::heal}) {
    const std::string name = c == fx::Cable::drain ? "drain" : "heal";
    fx::Particles classic;
    fx::classic_cable(c, from, to, 1, &classic);
    lab.metric(name + ".classic.specks", double(classic.size()), "count");
  }
  for (const char* id : {"blaster", "gun", "rocket", "rail", "bfg"}) {
    const fx::Flash f = fx::flash_of(std::string("te_monster_flash.") + id);
    fx::Particles sparks;
    fx::flash_sparks(f, from, dir, 1, &sparks);
    ge::render::MuzzleFire fire;
    std::string key = "flash.";
    key += id;
    lab.metric(key + ".sparks", double(sparks.size()), "count");
    lab.metric(key + ".fire", fx::flash_fire(f, from, dir, 1, 0, &fire) ? 1 : 0, "count");
  }
}

void run(gl::Lab& lab) {
  if (lab.arg("game").empty()) {
    numbers(lab);
    return;
  }
  std::string error;
  const pf::GameProfile& game = *pf::find_game("q2");
  const ge::classic::content::Profile& content = pf::content_of(game);
  cl::SearchPath files;
  const std::string mod = lab.arg("mod");
  const bool pack = gc::q2_pack_of_folder(mod) == gc::Q2Pack::reckoning;
  const bool gz = gc::q2_pack_of_folder(mod) == gc::Q2Pack::ground_zero;
  if (!mod.empty() && !pack && !gz) {
    lab.fail("--mod=" + mod + " is not a pack this lab films",
             "Pass --mod=xatrix (The Reckoning), --mod=rogue (Ground Zero) or leave it out. "
             "Skill: shooter.");
    return;
  }
  if (!cl::open_game_dir(lab.arg("game"), mod.empty() ? std::string(content.base_dir) : mod, files,
                         error, content)) {
    lab.fail(error, "Pass --game=<the folder holding " + std::string(content.base_dir) +
                        "/pak0.pak>. Skill: shooter.");
    return;
  }
  auto device = ge::gpu::create_device({.label = "se-q2-monster-fx", .validation = 1});
  if (!device) {
    lab.note("No GPU adapter on this machine: no pictures (install Mesa's Vulkan drivers).");
    return;
  }
  Setup s;
  s.files = &files;
  s.adapter = &cl::adapter_of(game);
  s.device = device.get();
  s.map = lab.arg("map");
  s.pack = pack;
  s.gz = gz;
  s.film = lab.arg("film") == "1";
  s.back = lab.arg_num("back");
  s.range = static_cast<float>(lab.arg_num("range"));
  s.seconds = lab.arg_num("seconds");
  s.wait = lab.arg_num("wait");
  if (const auto size = lab.arg_nums("size"); size.size() == 2 && size[0] >= 64 && size[1] >= 64) {
    s.w = static_cast<uint32_t>(size[0]);
    s.h = static_cast<uint32_t>(size[1]);
  }
  for (int v = 0; v < kLooks; ++v) {
    s.looks[v].classic = std::string_view(kLookNames[v]) == "classic";
    if (v == 0)
      for (const ge::classic::SwitchSpec& sw : ge::classic::switches())
        s.looks[v].ce.*sw.field = false;
  }
  std::string list = lab.arg("kinds");
  if (list.empty()) {  // every kind the game plays: the base's, and with the pack its own
    for (const Kind& c : kKinds)
      if ((pack || !c.pack) && (gz || !c.gz))
        list += (list.empty() ? "" : ",") + std::string(c.name);
  }
  for (size_t a = 0; a < list.size();) {
    const size_t b = std::min(list.find(',', a), list.size());
    const std::string name = list.substr(a, b - a);
    a = b + 1;
    const Kind* k = nullptr;
    for (const Kind& c : kKinds)
      if (name == c.name) k = &c;
    if (k == nullptr) {
      std::string all;
      for (const Kind& c : kKinds) {
        if (!all.empty()) all += ", ";
        all += c.name;
      }
      std::string why = "se-q2-monster-fx: no kind ";
      why += name;
      why += " (";
      why += all;
      why += ")";
      lab.note(why);
      continue;
    }
    if (k->pack && !pack) {
      lab.note(std::string("se-q2-monster-fx: ") + k->name +
               " is The Reckoning's: pass --mod=xatrix to film it");
      continue;
    }
    if (k->gz && !gz) {
      lab.note(std::string("se-q2-monster-fx: ") + k->name +
               " is Ground Zero's: pass --mod=rogue to film it");
      continue;
    }
    film(lab, s, *k);
  }
}

const gl::LabSpec kSpec{
    "se-q2-monster-fx",
    gl::LabKind::picture,
    "game:shooters_edge",
    "Quake II's monsters' own attacks in the classic and the modern look (app/monster_fx.hpp's "
    "cables and flashes, client/effects/world_fx.cpp, the server's named line effects)",
    "shooter",
    "Do Quake II's monster-only attacks read as modern effects? A parasite's drain, a medic's "
    "cable and the monsters' gun flashes filmed from the side on real maps, classic beside modern.",
    {
        {"game", "", "the folder holding Quake II's base folder; empty: the numbers alone"},
        {"map", "", "with --game: the map for every kind; empty: each kind's own"},
        {"mod", "",
         "with --game: a mission pack's folder beside the base one (xatrix: The Reckoning's "
         "rules, and its kinds filmed on its maps; rogue: Ground Zero's)"},
        {"kinds", "",
         "with --game: the monsters by name (empty: every kind the game plays; an unknown one "
         "lists "
         "them)"},
        {"film", "0",
         "1: the modern look alone, whole, 30 PNGs a second, close on the monster and then where "
         "its shot lands"},
        {"back", "1.4", "with --film: seconds after it lands the film looks back at the monster"},
        {"range", "320", "units from the monster the player stands"},
        {"seconds", "2.2", "seconds filmed after the attack begins"},
        {"wait", "10", "seconds the monster is given to attack"},
        {"size", "400,250", "with --game: each look's width and height in pixels"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
