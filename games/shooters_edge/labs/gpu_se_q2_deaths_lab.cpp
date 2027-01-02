// LAB `se-q2-deaths`: QUAKE II'S MONSTERS FALLING DEAD, ANIMATED BESIDE FALLEN. On the window's
// listen server, for each kind in `--kinds` its first monster with a clear way to it is found on
// one of its maps and the player stood `--range` units off it, kept alive. A second later the
// monster is shot dead from where the player stands: its blood thrown where the round went in and
// the killing blow along the round's way, as the server sends both for a hitscan kill. Its death
// is filmed from beside the line between them, the dying animation (`v_ragdoll 0`) beside the
// fallen body (`v_ragdoll 1`, client/figures/fallen.hpp: the limbs swept through the map's
// brushes): a GIF and a sheet of moments.
//
// With `--game=<folder>` (the folder holding Quake II's base folder) it is the player's own maps,
// for PRIVATE pictures only. Without it, the lab has nothing to film and says so: the fallen body
// over a map of brushes is held by tests/shooters_edge_fallen_test.cpp.
//
// Run: `make lab LAB=se-q2-deaths ARGS="--game=<folder> --kinds=soldier,infantry"`.
//
// `--remix=<folder> --remix-game=rtcw --map=<map> --kinds=ai_soldier` films another game's monsters
// lent to Quake II's rules (`cr_monsters`; the sample's rows, labs/lent_monsters_sample.hpp, when
// its module lends none), and `--alive=<s>` how it hunts him that long before the shot.
//
// ge:summary Lab: Quake II's monsters shot dead, the dying animation filmed beside the fallen body
// ge:keywords se-q2-deaths ragdoll v_ragdoll fallen-body death quake2 monster gif side-view
// ge:skill shooter labs assets
// ge:test tests/shooters_edge_fallen_test.cpp
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "bot/q2/squad_q2.hpp"
#include "bot/squad/company.hpp"
#include "bsp/trace.hpp"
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
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q2/server/q2_event.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_map.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/labs/fallen_notes.hpp"
#include "shooters_edge/labs/lent_monsters_sample.hpp"
#include "shooters_edge/net/module_listen.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gl = ge::lab;
namespace pf = shooters_edge::profiles;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
namespace es = ge::lab::explosion_scene;

constexpr int kLooks = 2;
const char* const kLookNames[kLooks] = {"animated", "fallen"};
constexpr double kTic = 0.013;

struct Kind {
  const char* name;
  const char* classname;
  const char* maps;  // looked for on these, the first with one in the open
};
constexpr Kind kKinds[] = {
    {"soldier", "monster_soldier", "base1,base2,base3,train,bunk1"},
    {"infantry", "monster_infantry", "base1,base2,base3,train"},
    {"gunner", "monster_gunner", "base2,base3,train,bunk1"},
    {"berserker", "monster_berserk", "jail1,jail2,jail4,ware1"},
    {"parasite", "monster_parasite", "base3,train,jail2,ware2,fact2"},
    {"gladiator", "monster_gladiator", "jail1,jail2,mine1,mine2"},
    // A player's body: a sebot companion joining as `addbot` starts one, held where it stands at
    // the player's start until the shot.
    {"player", "", "base1,base2,base3"},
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
  float range = 192;
  double seconds = 2.5;
  int run = -1;      // `--run`: which of its deaths a monster dies (-1: the game's pick)
  double again = 0;  // `--again`: s after the kill its body is shot apart (0: left alone)
  uint32_t w = 400, h = 250;
  std::string map;                        // --map, over each kind's own
  const cl::RemixFiles* remix = nullptr;  // --remix: the game whose monsters stand on it
  double kill_at = 0.4;                   // --alive: after the staging, the shot that kills it
};

struct Staged {
  shooters_edge::net::Company company;  // a player's body: the sebot companion's network
  cl::Listen l;
  int monster = -1;  // its entity in the server's list
  int slot = -1;     // a player's body: the companion's slot (`monster` then unused)
  sh::Vec3f stand, at;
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
  return t.fraction >= 1 && !t.start_solid && !t.all_solid;
}

// Where the player stands: `range` units off the monster along the first clear way, turning out
// from the one it faces; his yaw toward it.
bool stand_off(const cl::Listen& l, sh::Vec3f at, float facing, float range, sh::Vec3f& out,
               float& yaw) {
  for (const int turn : {0, 1, -1, 2, -2, 3, -3, 4, -4, 5, -5, 6}) {
    const double a = (facing + turn * 30.0) * 3.14159265358979 / 180;
    const float dx = static_cast<float>(ge::core::libm::cos(a)),
                dy = static_cast<float>(ge::core::libm::sin(a));
    const sh::Vec3f p = {at.x + dx * range, at.y + dy * range, at.z};
    bool clear = true;
    for (const float z : {0.f, 24.f, -16.f})
      clear = clear && clear_line(l, {at.x, at.y, at.z + z}, {p.x, p.y, p.z + z});
    if (!clear) continue;
    out = p;
    yaw = static_cast<float>(facing + turn * 30.0 + 180);
    return true;
  }
  return false;
}

sh::Vec3f origin_of(const sv::Q2Player& p) {
  return {float(p.move.origin[0]) / 8, float(p.move.origin[1]) / 8, float(p.move.origin[2]) / 8};
}

// The victim's place now: the monster's, or the companion's.
sh::Vec3f victim_at(const Staged& g) {
  const sv::Q2Server* sq = sv::q2_of(*g.l.rules);
  if (g.slot >= 0) return origin_of(sq->players[size_t(g.slot)]);
  return sq->entities[size_t(g.monster)].origin;
}

bool victim_dead(const Staged& g) {
  const sv::Q2Server* sq = sv::q2_of(*g.l.rules);
  if (g.slot >= 0) return !sq->players[size_t(g.slot)].alive;
  return sq->entities[size_t(g.monster)].health <= 0;
}

// The player kept where he stands, unhurt; before the shot (`before`) a companion victim kept
// where it was set, unhurt too.
void hold(Staged& g, bool before) {
  sv::Q2Server* s = sv::q2_of(*g.l.rules);
  sv::Q2Player& p = s->players[0];
  pack(p.move.origin, g.stand);
  for (int32_t& v : p.move.velocity) v = 0;
  p.body.health = 100;
  if (g.slot < 0 || !before) return;
  sv::Q2Player& c = s->players[size_t(g.slot)];
  pack(c.move.origin, g.at);
  for (int32_t& v : c.move.velocity) v = 0;
  c.body.health = 100;
}

bool stage(gl::Lab& lab, const Setup& s, const Kind& k, const std::string& map_name, Staged& g,
           bool quiet) {
  std::string error;
  std::unique_ptr<cl::LoadedMap> map =
      s.remix != nullptr ? cl::load_remixed_map(*s.files, map_name, s.remix, error)
                         : cl::load_named_map(*s.files, map_name, error);
  cl::ListenOptions opt = shooters_edge::net::game_listen_options("q2");
  opt.console = {"deathmatch 0"};
  if (k.classname[0] == 0)  // a player's body: a sebot companion joins over the network
    shooters_edge::net::company_open(g.company, shooters_edge::net::squad_q2(), *s.files, opt);
  if (!map || !cl::listen_start(g.l, progs(), std::move(map), opt, error)) {
    lab.note(std::string("se-q2-deaths: ") + k.name + ": " + error);
    return false;
  }
  for (int i = 0; i < 20; i++) shooters_edge::net::company_frame(g.company, g.l, {});
  sv::Q2Server* sq = sv::q2_of(*g.l.rules);
  if (sq == nullptr) return false;
  if (k.classname[0] == 0) {  // a player's body: a companion at the player's start
    if (!shooters_edge::net::company_add(g.company, g.l, "expert", "escort", error) ||
        !shooters_edge::net::company_wait(g.company, g.l) ||
        shooters_edge::net::company_seat(g.company, 0)->c->slot() != 1) {
      lab.note("se-q2-deaths: " + map_name + ": the companion did not join: " + error);
      return false;
    }
    const sh::Vec3f start = origin_of(sq->players[0]);
    const float facing = sq->players[0].view_angles.y;
    for (const float share : {1.f, 0.75f, 0.5f})
      if (g.slot < 0 && stand_off(g.l, start, facing, s.range * share, g.stand, g.yaw)) {
        g.slot = 1;
        g.monster = 0;
        g.at = start;
      }
  }
  for (const sv::Q2Monster& m : sq->monsters) {
    if (g.slot >= 0) break;
    const sv::Q2Entity& e = sq->entities[size_t(m.entity)];
    if (m.dead || m.waiting || e.classname != k.classname) continue;
    for (const float share : {1.f, 0.75f, 0.5f})
      if (stand_off(g.l, e.origin, e.angles.y, s.range * share, g.stand, g.yaw)) {
        g.monster = m.entity;
        g.at = e.origin;
        break;
      }
    if (g.monster >= 0) break;
  }
  if (g.monster < 0) {
    if (!quiet) lab.note(std::string("se-q2-deaths: ") + map_name + " has no " + k.name);
    return false;
  }
  const float range = static_cast<float>(ge::core::hypot(g.stand.x - g.at.x, g.stand.y - g.at.y));
  g.pitch = -static_cast<float>(ge::core::libm::atan2(g.at.z - (g.stand.z + 22), range) * 180.0 /
                                3.14159265358979);
  g.l.view = {g.pitch, g.yaw, 0};
  return true;
}

// The shot that kills it: the round's blood where it went in (as a hitscan kill sends it) and a
// blow past its health along the round's way, not enough to throw it apart.
void kill(Staged& g, int run) {
  sv::Q2Server* sq = sv::q2_of(*g.l.rules);
  const sh::Vec3f me = victim_at(g);
  const sh::Vec3f eye = {g.stand.x, g.stand.y, g.stand.z + 22};
  const sh::Vec3f in = {me.x, me.y, me.z + 8};
  sh::Vec3f way = in - eye;
  way = way * (1 / std::max(1e-3f, sh::length(way)));
  sv::NetEvent ev;
  ev.kind = sv::EventKind::point_effect;
  ev.to = 0xffffffffu;  // every client
  ev.origin = in;
  ev.values[0] = -way.x;
  ev.values[1] = -way.y;
  ev.values[2] = -way.z;
  ev.text = "te_blood";
  sv::event(*sq, std::move(ev));
  if (g.slot >= 0) {  // the world's blow (no friendly fire rule), past its health
    const int left = int(sq->players[size_t(g.slot)].body.health);
    sv::fight_hurt(*sq, g.slot, -1, way, left + 10, 0, sv::kSqByHurt, 1);
    return;
  }
  // A monster that has not seen him takes twice a round, which must not throw it apart.
  const int32_t& health = sq->entities[size_t(g.monster)].health;
  for (int i = 0; i < 8 && health > 0; i++)
    sv::map_damage(*sq, g.monster, 0, health / 2 + 6, way, false, &in);
  for (sv::Q2Monster& m : sq->monsters)
    if (m.entity == g.monster && run >= 0) m.death_run = run;
}

// The body, or one still dying, shot apart where it lies.
void shoot_apart(const Staged& g) {
  if (g.slot >= 0) return;
  sh::Vec3f way = victim_at(g) - g.stand;
  way = way * (1 / std::max(1e-3f, sh::length(way)));
  sv::map_damage(*sv::q2_of(*g.l.rules), g.monster, 0, 200, way, false, nullptr);
}

// From the side of the line between the player and the monster, a little up, with room round it.
ge::camera::Pose side_camera(const Staged& g) {
  const sh::Vec3f eye = {g.stand.x, g.stand.y, g.stand.z + 22};
  const sh::Vec3f mid = {(eye.x + g.at.x) * 0.5f, (eye.y + g.at.y) * 0.5f, g.at.z};
  float dx = g.at.x - eye.x, dy = g.at.y - eye.y;
  const float len = std::max(1.f, std::sqrt(dx * dx + dy * dy));
  dx /= len;
  dy /= len;
  const float sx = -dy, sy = dx;
  sh::Vec3f cam = eye;
  bool found = false;
  for (const float side : {112.f, 96.f, 144.f, 64.f})
    for (const float up : {40.f, 64.f, 16.f})
      for (const float sign : {1.f, -1.f}) {
        if (found) break;
        const sh::Vec3f c = {mid.x + sx * side * sign, mid.y + sy * side * sign, mid.z + up};
        if (clear_line(g.l, c, g.at) && clear_line(g.l, c, mid) &&
            clear_line(g.l, c, c + sh::Vec3f{0, 0, -16})) {
          cam = c;
          found = true;
        }
      }
  const sh::Vec3f look = found ? sh::Vec3f{g.at.x, g.at.y, g.at.z - 8} : g.at;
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

void film(gl::Lab& lab, const Setup& s, const Kind& k) {
  Staged g;
  std::string map_name;
  const std::string maps = s.map.empty() ? k.maps : s.map;
  for (size_t a = 0; a < maps.size() && g.monster < 0;) {
    const size_t b = std::min(maps.find(',', a), maps.size());
    map_name = maps.substr(a, b - a);
    a = b + 1;
    if (!stage(lab, s, k, map_name, g, a < maps.size())) cl::listen_stop(g.l);
  }
  if (g.monster < 0) return;
  std::string error;
  cl::WorldDrawPtr drawn[kLooks];
  for (int v = 0; v < kLooks; ++v) {
    drawn[v] =
        cl::create_world_draw(*s.device, s.remix != nullptr ? s.remix->files : *s.files, *g.l.map,
                              s.w, s.h, wgpu::TextureFormat::RGBA8Unorm, s.looks[v], {}, error,
                              {g.l.server->models, {}, {}}, *s.adapter);
    if (!drawn[v]) {
      lab.note("se-q2-deaths: no pictures: " + error);
      cl::listen_stop(g.l);
      return;
    }
  }
  for (const std::string& b : shooters_edge::labs::makeup_notes(cl::world_models(*drawn[1])))
    lab.note(b);
  ge::gpu::Target out = ge::gpu::create_target(*s.device, "se-q2-deaths.final", s.w, s.h);
  cl::ViewState shown;
  cl::FxState state[kLooks];
  cl::FxFrame frame[kLooks];
  sh::MoveCmd cmd;
  cmd.msec = 13;
  cmd.angles = {g.pitch, g.yaw, 0};
  ge::camera::Pose cam;
  const int kill_at = int(s.kill_at / kTic);
  const double lead_s = std::max(0.2, s.kill_at - 0.4);  // filmed before the shot
  const int start = kill_at - int(lead_s / kTic);
  const int end = kill_at + int(s.seconds / kTic);
  double t = 0, next_draw = -1;
  std::vector<gl::Picture> gif;
  std::vector<std::vector<gl::Picture>> moments;
  shooters_edge::labs::FallenNotes fallen;
  for (int i = 0; i <= end; i++) {
    if (i == kill_at) kill(g, s.run);
    if (s.again > 0 && i == kill_at + int(s.again / kTic)) shoot_apart(g);
    hold(g, i < kill_at);
    shooters_edge::net::company_frame(g.company, g.l, cmd);
    t += kTic;
    cl::frame_view(g.l, shown, 1, t, kTic);
    for (int v = 0; v < kLooks; ++v) {
      state[v].on = cl::fx_switches(s.looks[v]);
      state[v].models = &cl::world_models(*drawn[v]);
      cl::step_fx(g.l, shown, state[v], t, kTic, frame[v]);
    }
    if (i < start) continue;
    if (i == start) {  // framed where it stands now: awake, it may have walked
      g.at = victim_at(g);
      cam = side_camera(g);
    }
    if (next_draw < 0) next_draw = t;
    std::vector<gl::Picture> row;
    ge::render::FrameView view = cl::frame_view(g.l, shown, 0, t, 0);
    ge::camera::to_frame_view(cam, view);
    view.time_s = t;
    for (int v = 0; v < kLooks; ++v) {
      for (double& c : frame[v].blend) c = 0;
      for (double& c : frame[v].blend_dry) c = 0;
      cl::draw_world(*s.device, *drawn[v], view, frame[v], nullptr, kTic, {}, out.view);
      if (s.looks[v].ce.ragdolls)
        shooters_edge::labs::note_fallen(cl::world_models(*drawn[v]).fallen.bodies, fallen);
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
  lab.metric(std::string(k.name) + ".dead", victim_dead(g) ? 1 : 0, "count", gl::Det::measured);
  shooters_edge::labs::report_fallen(lab, k.name, fallen);
  cl::listen_stop(g.l);
  if (gif.empty()) return;
  std::vector<gl::Picture> sheet;
  std::vector<std::string> names;
  const size_t n = moments.size();
  const auto lead = size_t(lead_s * 25);
  for (const size_t at : {lead / 2, lead, lead + 8, lead + 20, lead + 50}) {
    const size_t i = std::min(n - 1, at);
    for (int v = 0; v < kLooks; ++v) {
      sheet.push_back(moments[i][size_t(v)]);
      names.push_back(std::string(kLookNames[v]) + "  " +
                      ge::core::num::to_fixed(double(i) / 25 - lead_s, 2) + " s");
    }
  }
  lab.shot({std::string(k.name) + ".sheet",
            std::string("The ") + k.name + " shot dead",
            std::string("The ") + k.name + " on " + map_name +
                " shot dead from where the player stands, filmed from beside: its dying "
                "animation (v_ragdoll 0) beside the fallen body (v_ragdoll 1), at moments after "
                "the shot.",
            "the body falling the round's way and lying on the floor, not in it",
            {{"map", map_name}}},
           es::sheet_of(sheet, names, kLooks), gl::Det::measured);
  lab.attach(std::string(k.name) + ".gif", gl::encode_gif_frames(gif, 4), gl::Det::measured);
}

void run(gl::Lab& lab) {
  if (lab.arg("game").empty()) {
    lab.note(
        "se-q2-deaths: nothing to film without --game (the fallen body over a map of brushes "
        "is held by tests/shooters_edge_fallen_test.cpp)");
    return;
  }
  std::string error;
  const pf::GameProfile& game = *pf::find_game("q2");
  const ge::classic::content::Profile& content = pf::content_of(game);
  cl::SearchPath files;
  if (!cl::open_game_dir(lab.arg("game"), std::string(content.base_dir), files, error, content)) {
    lab.fail(error, "Pass --game=<the folder holding " + std::string(content.base_dir) +
                        "/pak0.pak>. Skill: shooter.");
    return;
  }
  auto device = ge::gpu::create_device({.label = "se-q2-deaths", .validation = 1});
  if (!device) {
    lab.note("No GPU adapter on this machine: no pictures (install Mesa's Vulkan drivers).");
    return;
  }
  Setup s;
  s.files = &files;
  s.adapter = &cl::adapter_of(game);
  s.device = device.get();
  s.map = lab.arg("map");
  s.range = static_cast<float>(lab.arg_num("range"));
  s.seconds = lab.arg_num("seconds");
  s.run = static_cast<int>(lab.arg_num("run"));
  s.again = lab.arg_num("again");
  if (const auto size = lab.arg_nums("size"); size.size() == 2 && size[0] >= 64 && size[1] >= 64) {
    s.w = static_cast<uint32_t>(size[0]);
    s.h = static_cast<uint32_t>(size[1]);
  }
  s.kill_at = std::max(0.4, lab.arg_num("alive"));
  cl::RemixFiles remix;
  const std::string other = lab.arg("remix-game");
  if (!lab.arg("remix").empty()) {
    if (other == "rtcw" && sv::lent_monsters(other) == nullptr)
      sv::lend_monsters(other, &shooters_edge::labs::kSampleLentMonsters);
    cl::RemixState state;
    state.on = true;
    state.other = other;
    state.other_basedir = lab.arg("remix");
    if (!cl::open_remix(remix, state, "q2", lab.arg("game"), std::string(content.base_dir),
                        error)) {
      lab.fail("se-q2-deaths: " + error, "Pass --remix=<that game's folder>. Skill: shooter.");
      return;
    }
    remix.monsters = other;
    s.remix = &remix;
  }
  for (int v = 0; v < kLooks; ++v) {
    ge::console::Console con;  // the runner's --cvars, on both looks
    shooters_edge::look::add_picture_cvars(con, s.looks[v]);
    con.execute(lab.cvars());
    s.looks[v].classic = false;
    s.looks[v].living = 0;  // the lamps' own light takes minutes to work out in software
    s.looks[v].ce.ragdolls = v == 1;
  }
  const std::string list = lab.arg("kinds");
  for (size_t a = 0; a < list.size();) {
    const size_t b = std::min(list.find(',', a), list.size());
    const std::string name = list.substr(a, b - a);
    a = b + 1;
    const Kind* k = nullptr;
    for (const Kind& c : kKinds)
      if (name == c.name) k = &c;
    std::string lent = "lent/";
    lent.append(other).append("/").append(name);
    const Kind of_theirs{name.c_str(), lent.c_str(), s.map.c_str()};
    if (k == nullptr && s.remix != nullptr) k = &of_theirs;
    if (k == nullptr) {
      lab.note("se-q2-deaths: no kind " + name +
               " (soldier, infantry, gunner, berserker, parasite, gladiator, player)");
      continue;
    }
    film(lab, s, *k);
  }
}

const gl::LabSpec kSpec{
    "se-q2-deaths",
    gl::LabKind::picture,
    "game:shooters_edge",
    "Quake II's monsters shot dead: the dying animation beside the fallen body (v_ragdoll, "
    "client/figures/fallen.hpp over a map's brushes)",
    "shooter",
    "Does a Quake II monster shot dead fall the way the round pushed it, and lie on the "
    "floor? Filmed from the side on real maps, animated beside fallen.",
    {
        {"game", "", "the folder holding Quake II's base folder; empty: nothing to film"},
        {"map", "", "with --game: the map for every kind; empty: each kind's own"},
        {"kinds", "soldier,infantry",
         "with --game: the monsters by name (soldier, infantry, gunner, berserker, parasite, "
         "gladiator) and player (a companion seated by addbot, shot where it stands)"},
        {"remix", "", "with --game: another game's folder, its monsters on the map (cr_monsters)"},
        {"remix-game", "rtcw",
         "with --remix: that game's id; --kinds then takes its names (ai_soldier) and --map is "
         "needed"},
        {"alive", "0.4", "seconds the monster is left alive before the shot, filmed too"},
        {"range", "192", "units from the monster the player stands"},
        {"seconds", "2.5", "seconds filmed after the shot"},
        {"run", "-1",
         "which of its deaths it dies, from 0 (the soldier's 0 shoots twice more, the infantry's 1 "
         "fires a burst); -1: the game's pick"},
        {"again", "0", "seconds after the kill the body is shot apart; 0: left alone"},
        {"size", "400,250", "with --game: each look's width and height in pixels"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
