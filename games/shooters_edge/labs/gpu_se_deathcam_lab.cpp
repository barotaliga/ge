// LAB `se-deathcam`: WHERE DO YOUR EYES GO WHEN YOU DIE? (v_deathcam, client/death_view.hpp). A
// campaign on the listen server (client/listen.hpp); the player, on `--health`, fires a rocket at
// the floor at his feet and dies by it, twice over:
//
// - DEATH: on 30 health the blast kills him: his body falls limp (v_ragdoll) under the blast.
// - GIB: on 1 health it gibs him: he becomes his head, thrown and spinning, and his pieces fly.
//
// Every server frame for `--seconds` after the shot: his health and model, his pieces and how fast
// each one turns (the rules' spin, degrees a second from its `avelocity`). With
// `--game=<base>/<folder>` (a game folder of packs, `--map` one of its maps), for PRIVATE pictures
// only, each death filmed at 30 frames a second three times, once at each `v_deathcam` (0 the
// classic view, 1 the eyes on the head kept level, 2 turning with the head), a sheet of moments
// with the three side by side and a GIF of each; and, measured off the frames drawn, how far the
// eye is from the head, how far the view rolls, and the limp body's spin (engine/ragdoll's
// `spin_of`) and the head's turn. Without `--game` it is the fixture halls (kits/brush): the
// numbers alone (no models, so no body and no pictures), so the smoke run checks the deaths.
//
// ge:summary Lab: the player killed and gibbed by his own rocket, his eyes at each v_deathcam
// ge:keywords lab se-deathcam v_deathcam death-camera head gib ragdoll spin avelocity tumble
// ge:keywords self-rocket death-view
// ge:skill camera shooter labs
// ge:test tests/shooters_edge_death_view_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "brush/map.hpp"
#include "brush/write.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "core/num_text.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/chart.hpp"
#include "lab/gif.hpp"
#include "lab/lab.hpp"
#include "lab/labs/explosion_scene.hpp"
#include "progs/file.hpp"
#include "ragdoll/head.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/client/death_view.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/client/present.hpp"
#include "shooters_edge/client/view.hpp"
#include "shooters_edge/client/world_draw.hpp"
#include "shooters_edge/client/world_fx.hpp"
#include "shooters_edge/q1/net/qw_game.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "vfs/pak.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gl = ge::lab;
namespace br = ge::brush;
namespace sh = ge::shooter;
namespace es = ge::lab::explosion_scene;

constexpr float kItRocketLauncher = 32;  // the program's `items` bit
constexpr double kRadToDeg = 180 / ge::core::kPi;

// The fixture halls with a start in the hall facing east, in a pack.
bool fixture_files(cl::SearchPath& files, std::string& error) {
  br::Fixture f = br::sample_fixture();
  br::Entity start;
  start.pairs = {{"classname", "info_player_start"}, {"origin", "96 192 40"}, {"angle", "0"}};
  f.entities.push_back(start);
  std::vector<uint8_t> map, pak;
  if (!br::write_bsp(f, br::Family::v29, &map, &error)) return false;
  if (!ge::vfs::write_pak({{"maps/halls.bsp", map}}, &pak, &error)) return false;
  return cl::add_archive(files, "pak0.pak", std::move(pak), error);
}

std::string model_of(const cl::Listen& l, int e) {
  const sh::Edict& ed = l.server->sv.edicts[size_t(e)];
  if (ed.free || ed.modelindex <= 0 || ed.modelindex >= int(l.server->models.size())) return "";
  return l.server->models[size_t(ed.modelindex)];
}

bool is_piece(const std::string& m) { return m.find("gib") != std::string::npos; }

// The length of a turn (a unit quaternion), degrees.
double turn_deg(const ge::core::Quat& q) {
  const double w = std::min(1.0, std::fabs(q.w));
  return 2 * ge::core::libm::acos(w) * kRadToDeg;
}

struct Row {
  double t = 0;
  float health = 0;
  std::string model;
  int pieces = 0;
  double piece_spin = 0;  // the pieces' mean spin, degrees a second (their avelocity)
  double head_spin = 0;   // his own entity's spin gibbed, degrees a second
};

// What the frames drawn at one v_deathcam measured.
struct Film {
  int mode = 0;
  std::vector<gl::Picture> frames;
  std::vector<double> t, eye_off, roll_deg, turn;  // a drawn frame each
  double body_spin = 0;  // the limp body's fastest spin, rad/s
  bool rode = false;     // the camera took the head
};

struct Shot {
  bool gib = false;
  std::vector<Row> rows;
  Film film[3];
  bool died = false;
};

struct Setup {
  const cl::SearchPath* files = nullptr;
  const ge::progs::Progs* progs = nullptr;
  std::string map;
  double seconds = 2.5;
  float pitch = 70;  // degrees down he fires at the floor
  ge::gpu::Device* device = nullptr;
  std::vector<uint8_t> palette;
  ge::particles::Book book;
  shooters_edge::look::Picture look;
  uint32_t w = 480, h = 300;
};

// One run of the death at `mode` (filmed when there is a device); `rows` filled on the first.
void die(gl::Lab& lab, const Setup& s, Shot& shot, int mode, bool count) {
  std::string error;
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(*s.files, s.map, error);
  cl::ListenOptions lo = shooters_edge::net::listen_options();
  lo.console.emplace_back("deathmatch 0");
  cl::Listen l;
  if (!map || !cl::listen_start(l, *s.progs, std::move(map), lo, error)) {
    lab.fail("se-deathcam: " + error, "Read the reason above. Skill: shooter.");
    return;
  }
  const double tic = cl::listen_tic(l);
  for (int i = 0; i < 40; i++) cl::listen_frame(l, {});
  sh::Edict& me = l.server->sv.edicts[1];
  const sh::Vec3f stand = me.origin;
  const float yaw = 0;
  cl::set_field_named(l, 1, "items", kItRocketLauncher);
  cl::set_field_named(l, 1, "ammo_rockets", 10);
  cl::set_field_named(l, 1, "currentammo", 10);
  l.view = {s.pitch, yaw, 0};
  sh::MoveCmd cmd;
  cmd.msec = static_cast<uint8_t>(std::lround(tic * 1000));
  cmd.angles = {s.pitch, yaw, 0};
  cmd.impulse = 7;  // the rocket launcher
  cl::ViewState shown;
  cl::FxState fx_state;
  fx_state.palette = s.palette;
  fx_state.book = &s.book;
  cl::FxFrame fx;
  double t = 0;
  const float health = shot.gib ? 1 : 30;
  for (int i = 0; i < 60; i++) {  // the launcher comes up; he stays put on his health
    me.origin = stand;
    me.velocity = {};
    me.health = health;
    cl::listen_frame(l, cmd);
    cmd.impulse = 0;
    t += tic;
    cl::frame_view(l, shown, 1, t, tic);
    cl::step_fx(l, shown, fx_state, t, tic, fx);
  }
  cl::WorldDrawPtr drawn;
  ge::gpu::Target out;
  if (s.device != nullptr) {
    drawn = cl::create_world_draw(*s.device, *s.files, *l.map, s.w, s.h,
                                  wgpu::TextureFormat::RGBA8Unorm, s.look, {}, error,
                                  {l.server->models, {}, {}});
    if (!drawn) lab.note("se-deathcam: no pictures: " + error);
    out = ge::gpu::create_target(*s.device, "se-deathcam.final", s.w, s.h);
  }
  if (drawn) fx_state.models = &cl::world_models(*drawn);
  Film& film = shot.film[mode];
  film.mode = mode;
  cl::DeathView dv;
  double next_draw = t, died_t = -1;
  const int steps = static_cast<int>(s.seconds / tic);
  for (int i = 0; i < steps; i++) {
    cmd.buttons = i == 0 ? sh::kButtonAttack : 0;
    cl::listen_frame(l, cmd);
    t += tic;
    cl::frame_view(l, shown, 1, t, tic);
    cl::step_fx(l, shown, fx_state, t, tic, fx);
    const float hp = static_cast<float>(cl::field_named(l, 1, "health"));
    if (hp <= 0 && died_t < 0) died_t = t;
    if (count) {
      Row r;
      r.t = (i + 1) * tic;
      r.health = hp;
      r.model = model_of(l, 1);
      double spin = 0;
      for (int e = sh::kMaxClients + 1; e < l.server->sv.num_edicts; e++) {
        if (!is_piece(model_of(l, e))) continue;
        const sh::Edict& p = l.server->sv.edicts[size_t(e)];
        r.pieces++;
        spin += std::sqrt(double(p.avelocity.x) * p.avelocity.x +
                          double(p.avelocity.y) * p.avelocity.y +
                          double(p.avelocity.z) * p.avelocity.z);
      }
      r.piece_spin = r.pieces > 0 ? spin / r.pieces : 0;
      r.head_spin = std::sqrt(double(me.avelocity.x) * me.avelocity.x +
                              double(me.avelocity.y) * me.avelocity.y +
                              double(me.avelocity.z) * me.avelocity.z);
      shot.rows.push_back(r);
    }
    if (count && shot.gib && i % 6 == 0) lab.note("DBG o " + std::to_string(me.origin.x) + "," + std::to_string(me.origin.y) + "," + std::to_string(me.origin.z) + " v " + std::to_string(me.velocity.z) + " own " + std::to_string(fx.own.origin.z) + " mi " + std::to_string(fx.own.modelindex) + " emt " + std::to_string(me.movetype) + " spc " + std::to_string(l.server->sv.set.single_player_clock) + " pm " + std::to_string(int(l.server->sv.set.playermove)));
    if (!drawn || t < next_draw) continue;
    next_draw += 1.0 / 30;
    ge::render::FrameView view = cl::frame_view(l, shown, 0, t, 0);
    const cl::WorldModels& wm = cl::world_models(*drawn);
    const cl::DeathScene death{.entity = fx.has_own ? fx.own.entity : 0,
                               .dead = fx.own_dead,
                               .own = fx.has_own ? &fx.own : nullptr,
                               .models = &wm,
                               .ragdolls = &wm.ragdolls};
    cl::FxFrame shown_fx = fx;
    if (cl::death_view_draws_own(mode, death)) shown_fx.models.push_back(fx.own);
    cl::death_view(dv, mode, death, t, view);
    // How far the eye is from his head, and the head's turn since death, before the draw steps the
    // body on.
    cl::RagdollHead head;
    double off = -1, turn = 0;
    if (death.entity > 0 && cl::ragdoll_head(wm.ragdolls, death.entity, head)) {
      off = ge::core::hypot3(view.eye[0] - head.eye.x, view.eye[1] - head.eye.y,
                             view.eye[2] - head.eye.z);
      turn = turn_deg(head.turn);
      for (const cl::Ragdoll& b : wm.ragdolls.bodies) {
        if (b.entity != death.entity) continue;
        const ge::core::Vec3 w = ge::ragdoll::spin_of(b.body);
        film.body_spin = std::max(film.body_spin, ge::core::hypot3(w.x, w.y, w.z));
      }
    } else if (dv.active && dv.gib) {
      const ge::core::Vec3 o = cl::engine_point(fx.own.origin);
      off = ge::core::hypot3(view.eye[0] - o.x, view.eye[1] - o.y, view.eye[2] - o.z);
      turn = std::max(turn_deg(dv.tumble),
                      turn_deg(ge::camera::turn_between(
                          dv.born, ge::core::from_euler(cl::engine_heading(fx.own.angles.y),
                                                        cl::engine_pitch(fx.own.angles.x),
                                                        fx.own.angles.z / kRadToDeg))));
    }
    cl::draw_world(*s.device, *drawn, view, shown_fx, nullptr, 1.0 / 30, {}, out.view);
    const ge::gpu::Image img = ge::gpu::read_now(*s.device, out);
    film.frames.push_back(gl::Picture{int(img.width), int(img.height), img.rgba});
    film.t.push_back(died_t < 0 ? 0 : t - died_t);
    film.roll_deg.push_back(view.roll * kRadToDeg);
    film.rode = film.rode || dv.active;
    film.eye_off.push_back(off);
    film.turn.push_back(turn);
  }
  if (count) shot.died = died_t >= 0;
}

void report(gl::Lab& lab, const Shot& shot, const std::string& map) {
  const std::string id = shot.gib ? "gib" : "death";
  float least = 1e9f;
  int pieces = 0;
  double piece_spin = 0, head_spin = 0;
  std::string last_model;
  for (const Row& r : shot.rows) {
    least = std::min(least, r.health);
    pieces = std::max(pieces, r.pieces);
    piece_spin = std::max(piece_spin, r.piece_spin);
    head_spin = std::max(head_spin, r.head_spin);
    last_model = r.model;
  }
  lab.metric(id + ".died", shot.died ? 1 : 0, "");
  lab.metric(id + ".least_health", least, "");
  lab.metric(id + ".gibbed", last_model.find("h_") != std::string::npos ? 1 : 0, "");
  lab.metric(id + ".pieces", pieces, "");
  lab.metric(id + ".piece_spin_dps", piece_spin, "deg/s");
  lab.metric(id + ".head_spin_dps", head_spin, "deg/s");
  if (shot.film[0].frames.empty()) return;
  for (const Film& f : shot.film) {
    const std::string m = id + ".deathcam" + std::to_string(f.mode);
    double near_off = -1, most_roll = 0, most_turn = 0;
    for (size_t i = 0; i < f.t.size(); i++) {
      if (f.t[i] >= 0.6 && f.eye_off[i] >= 0) near_off = std::max(near_off, f.eye_off[i]);
      most_roll = std::max(most_roll, std::fabs(f.roll_deg[i]));
      most_turn = std::max(most_turn, f.turn[i]);
    }
    lab.metric(m + ".eye_off_head_m", near_off, "m", gl::Det::measured);
    lab.metric(m + ".most_roll_deg", most_roll, "deg",
               gl::Det::measured);
    lab.metric(m + ".head_turn_deg", most_turn, "deg",
               gl::Det::measured);
    lab.metric(m + ".body_spin_rad_s", f.body_spin, "rad/s", gl::Det::measured);
  }
  // The sheet: a row a setting, six moments after the death across.
  std::vector<gl::Picture> sheet;
  std::vector<std::string> names;
  const double moments[] = {0, 0.2, 0.4, 0.8, 1.2, 2.0};
  for (const Film& f : shot.film) {
    for (const double at : moments) {
      size_t best = 0;
      for (size_t i = 0; i < f.t.size(); i++)
        if (std::fabs(f.t[i] - at) < std::fabs(f.t[best] - at)) best = i;
      sheet.push_back(gl::shrink(f.frames[std::min(best, f.frames.size() - 1)], 320));
      names.push_back("v_deathcam " + std::to_string(f.mode) + ", " +
                      ge::core::num::to_fixed(at, 1) + " s");
    }
    std::vector<gl::Picture> gif;
    for (const gl::Picture& p : f.frames) gif.push_back(gl::shrink(p, std::min(p.width, 640)));
    lab.attach(id + ".deathcam" + std::to_string(f.mode) + ".gif", gl::encode_gif_frames(gif, 3),
               gl::Det::measured);
  }
  lab.shot({id + ".sheet", id,
            shot.gib ? "His own rocket at his feet on 1 health: gibbed. A row a v_deathcam (0, 1, "
                       "2), moments after his death across."
                     : "His own rocket at his feet on 30 health: killed, falling limp. A row a "
                       "v_deathcam (0, 1, 2), moments after his death across.",
            shot.gib ? "0: the classic view; 1: on the flying head, level; 2: tumbling with it"
                     : "0: the classic view; 1: on the body's head, level; 2: turning with it",
            {{"map", map}}},
           es::sheet_of(sheet, names, 6), gl::Det::measured);
}

void run(gl::Lab& lab) {
  const std::string folder = lab.arg("game");
  std::string error;
  cl::SearchPath files;
  if (folder.empty()) {
    if (!fixture_files(files, error)) {
      lab.fail("se-deathcam: the fixture halls: " + error, "Read the reason above. Skill: brush.");
      return;
    }
  } else {
    const size_t cut = folder.find_last_of('/');
    const std::string base = cut == std::string::npos ? "." : folder.substr(0, cut);
    const std::string game = cut == std::string::npos ? folder : folder.substr(cut + 1);
    if (!cl::open_game_dir(base, game, files, error)) {
      lab.fail("se-deathcam: " + error, "Pass --game=<base>/<game folder>. Skill: shooter.");
      return;
    }
  }
  ge::progs::Progs progs;
  if (!folder.empty() && lab.arg("progs") != "campaign") {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = cl::find_file(files, "progs.dat", store);
    if (!ge::progs::load_progs(bytes.data(), bytes.size(), progs, error, ge::progs::every_form())) {
      lab.fail("se-deathcam: the pack's progs.dat: " + error,
               "Pass a game folder whose packs hold a progs.dat. Skill: progs.");
      return;
    }
  } else if (!shooters_edge::server::campaign_mod(progs, error)) {
    lab.fail("se-deathcam: the campaign: " + error, "Fix the campaign's rules. Skill: progs.");
    return;
  }
  Setup s;
  {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> pal = cl::find_file(files, "gfx/palette.lmp", store);
    s.palette.assign(pal.begin(), pal.end());
    std::vector<std::string> faults;
    cl::load_effects(files, s.book, faults);
    for (const std::string& f : faults) lab.note("particles: " + f);
  }
  s.files = &files;
  s.progs = &progs;
  s.map = folder.empty() ? "halls" : lab.arg("map");
  s.seconds = lab.arg_num("seconds");
  s.pitch = static_cast<float>(lab.arg_num("pitch"));
  if (const auto size = lab.arg_nums("size"); size.size() == 2 && size[0] >= 64 && size[1] >= 64) {
    s.w = static_cast<uint32_t>(size[0]);
    s.h = static_cast<uint32_t>(size[1]);
  }
  std::unique_ptr<ge::gpu::Device> device;
  if (!folder.empty()) {
    device = ge::gpu::create_device({.label = "se-deathcam", .validation = 1});
    if (!device) lab.note("no GPU device: no pictures (install Mesa's Vulkan drivers; skill: gpu)");
    s.device = device.get();
    ge::console::Console con;
    shooters_edge::look::add_picture_cvars(con, s.look);
    con.execute(lab.arg("cvars"));
    con.execute(lab.cvars());
  }
  for (const bool gib : {false, true}) {
    Shot shot;
    shot.gib = gib;
    // The server's run is the same each time: counted once, filmed at each setting.
    for (int mode = 0; mode < (s.device != nullptr ? 3 : 1); mode++)
      die(lab, s, shot, mode, mode == 0);
    report(lab, shot, s.map);
  }
}

const gl::LabSpec kSpec{
    "se-deathcam",
    gl::LabKind::scenario,
    "game:shooters_edge",
    "the death camera (client/death_view.hpp, v_deathcam) on the player's limp body (v_ragdoll) "
    "and on his head when gibbed, and the spin of what a blast throws",
    "camera",
    "Where do your eyes go when you die? The player killed and gibbed by his own rocket, "
    "filmed at v_deathcam 0, 1 and 2 on a real map, with the body's and the pieces' spin.",
    {
        {"game", "", "a game folder (<base>/<folder>); empty: the fixture halls, numbers only"},
        {"map", "e1m1", "with --game: the map"},
        {"progs", "", "with --game: campaign: our campaign program; else the packs' own progs.dat (the fixture: ours)"},
        {"pitch", "70", "degrees down he fires at the floor"},
        {"seconds", "2.5", "seconds read (and filmed) after the shot"},
        {"size", "480,300", "with --game: the film's width and height in pixels"},
        {"cvars", "", "with --game: picture cvars (vid_classic ...)"},
    },
    "--seconds=1.5",
    run,
};
GE_LAB(kSpec);

}  // namespace
