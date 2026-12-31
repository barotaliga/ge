// LAB `se-q2-ctf`: QUAKE II'S CAPTURE THE FLAG ON OUR SERVER (games/q2/server/q2_ctf.hpp). One
// round is staged and pictured as a player of the red side sees it: the menu a newcomer picks his
// side from, his base with its flag and a mate, the blue player who has just taken it, the
// scoreboard once red has brought blue's home, the four techs, and the grapple with its hook in a
// wall.
//
// Without `--game` the round is played on a hall built here and each moment is a plan of what the
// bar's program draws, with the captures, points and stats as deterministic metrics, so CI needs no
// game data. With `--game=<folder>` (holding `baseq2` and `ctf`) it is played on `--map` by the
// window's listen server and drawn over the player's view as the window draws it: PRIVATE pictures.
//
// ge:summary Lab: Quake II capture the flag: menu, carrier, scoreboard, techs, grapple
// ge:keywords lab se-q2-ctf q2-ctf capture-the-flag flag carrier scoreboard team-menu
// ge:keywords q2-techs grapple
// ge:skill shooter labs
// ge:test tests/shooters_edge_q2_ctf_test.cpp
#include <cmath>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/games/q2/client/q2_bar.hpp"
#include "shooters_edge/games/q2/defs/q2_pack.hpp"
#include "shooters_edge/games/q2/server/q2_bar.hpp"
#include "shooters_edge/games/q2/server/q2_ctf.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_items.hpp"
#include "shooters_edge/games/q2/server/q2_map.hpp"
#include "shooters_edge/games/q2/server/q2_screens.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/labs/q2_bar_plan.hpp"
#include "shooters_edge/net/module_listen.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "ui/draw.hpp"
#include "ui/raster.hpp"

namespace {

namespace br = ge::bsp;
namespace cl = shooters_edge::client;
namespace gc = ge::classic;
namespace gl = ge::lab;
namespace ls = ge::lab::liquid_scene;
namespace pf = shooters_edge::profiles;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
using sv::CtfSide;

struct Moment {
  const char* id;
  const char* title;
  const char* look_for;
};
constexpr Moment kMoments[] = {
    {"menu", "A newcomer picks his side",
     "the inventory's box with Join Red Team lit between arrows, Join Blue Team, Chase Camera, and "
     "how many play on each"},
    {"base", "The red base",
     "the red flag on its stand, a red mate beside it, and at the right edge both flags at home "
     "with 0 captures each, a frame round the red one"},
    {"carrier", "Blue has the red flag",
     "a blue player with the red flag on his back, red's flag at the right edge shown as taken, "
     "and "
     "his name under the crosshair"},
    {"scores", "The scoreboard after a capture",
     "two columns: red with 1 capture and its players' points, blue with none"},
    {"techs", "The four techs by the flag",
     "the four techs lying round the flag's stand, and the Power Amplifier's picture on the bar: "
     "he holds that one"},
    {"grapple", "The grapple, its hook in the far wall",
     "the cable from his gun's side to the hook past the flag, its links end to end"},
};

enum Player : uint8_t { kMe, kMate, kFoe, kPlayers };
constexpr const char* kNames[kPlayers] = {"Ana", "Bea", "Cy"};
constexpr float kHull[3] = {16, 24, 32};  // a player's half width, his feet and head off his middle

void move_to(sv::Q2Player& p, sh::Vec3f at) {
  const float c[3] = {at.x, at.y, at.z};
  for (int k = 0; k < 3; k++) {
    p.move.origin[k] = static_cast<int32_t>(std::ceil(c[k] * 8));
    p.move.velocity[k] = 0;
    p.move.delta_angles[k] = 0;  // he looks where the lab says, not turned as he spawned
  }
  p.forced = false;
  p.on_ground = true;  // the two who send no commands are never told
}

// Where a player stands `far` units from `at` along `yaw`, on the floor; false when a wall is
// between or nothing is under him.
bool beside(const sv::Q2Server& s, sh::Vec3f at, double yaw, float far, sh::Vec3f& out) {
  const double a = yaw * 3.14159265358979 / 180;
  const sh::Vec3f mins{-kHull[0], -kHull[0], -kHull[1]}, maxs{kHull[0], kHull[0], kHull[2]};
  constexpr float kLevel = 40;  // on the flag's own floor, not down its stairs
  const sh::Vec3f from{at.x, at.y, at.z + 24};
  const sh::Vec3f to{from.x + far * static_cast<float>(ge::core::libm::cos(a)),
                     from.y + far * static_cast<float>(ge::core::libm::sin(a)), from.z};
  if (sv::map_trace(s, from, mins, maxs, to, sh::kSqSolid).fraction < 1) return false;
  const auto down = sv::map_trace(s, to, mins, maxs, {to.x, to.y, to.z - 80}, sh::kSqSolid);
  if (down.fraction >= 1) return false;
  out = {to.x, to.y, to.z + (-80) * static_cast<float>(down.fraction)};
  return std::abs(out.z - at.z) < kLevel;
}

// The view from `from` onto the middle of what stands at `to`.
sh::Vec3f aim_at(sh::Vec3f from, sh::Vec3f to) {
  namespace lm = ge::core::libm;
  constexpr double kDegrees = 180 / 3.14159265358979;
  const double dx = double(to.x) - from.x, dy = double(to.y) - from.y;
  const double dz = double(to.z) - (double(from.z) + 22);
  return {static_cast<float>(-lm::atan2(dz, ge::core::hypot(dx, dy)) * kDegrees),
          static_cast<float>(lm::atan2(dy, dx) * kDegrees), 0};
}

// He stands off the red flag where the way is clear, looking at it; a mate and the foe at its
// sides.
struct Places {
  sh::Vec3f me, mate, foe, aim;
};
bool find_places(const sv::Q2Server& s, float range, Places& p) {
  const int base = s.ctf.base[0];
  if (base < 0) return false;
  const sv::Q2Entity& flag = s.entities[size_t(base)];
  for (const float far : {range, range * 0.75f, range * 0.5f})
    for (int turn = 0; turn < 24; turn++) {
      const double yaw = double(flag.angles.y) + turn * 15;
      if (!beside(s, flag.origin, yaw, far, p.me)) continue;
      if (!beside(s, flag.origin, yaw + 80, 64, p.mate)) continue;
      if (!beside(s, flag.origin, yaw - 50, 72, p.foe)) continue;
      p.aim = aim_at(p.me, flag.origin);
      return true;
    }
  return false;
}

void take(sv::Q2Server& s, int slot, CtfSide flag) {
  sv::ctf_touch(
      s, slot,
      sv::sq_item(flag == CtfSide::red ? "item_flag_team1" : "item_flag_team2", gc::Q2Pack::ctf),
      nullptr);
}

// What he holds down as the frames run.
uint8_t buttons_of(int m) { return m == 5 ? sh::kButtonAttack : 0; }

// Moment `m`, from the one before it; `step` runs a frame of the rules.
template <typename Step>
bool stage(sv::RulesRunner& r, sv::Q2Server& s, int m, float range, Places& at, Step step) {
  if (m == 0) return true;  // he has just come
  if (m == 1) {
    for (int i = kMate; i < kPlayers; i++) r.connect(i, kNames[i], false, false);
    r.client_command(kMe, "team red");
    r.client_command(kMate, "team red");
    r.client_command(kFoe, "team blue");
    if (!find_places(s, range, at)) return false;
  } else if (m == 2) {
    take(s, kFoe, CtfSide::red);
    at.aim = aim_at(at.me, at.foe);
  } else if (m == 3) {
    sv::ctf_let_go(s, kFoe);  // he drops it, red brings it back and blue's own with it
    for (sv::Q2Drop& d : s.drops) {
      if (!d.live || !sv::ctf_flag_item(d.item)) continue;
      sv::ctf_touch(s, kMate, d.item, &d);
      d.live = false;
    }
    take(s, kMe, CtfSide::blue);
    take(s, kMe, CtfSide::red);
    r.client_command(kMe, "score");
  } else if (m == 4) {
    r.client_command(kMe, "score");  // the scoreboard away
    const sh::Vec3f flag = s.entities[size_t(s.ctf.base[0])].origin;
    at.aim = aim_at(at.me, flag);
    for (sv::Q2Drop& d : s.drops) d.live = false;
    const float side[4][2] = {{36, 36}, {36, -36}, {-36, 36}, {-36, -36}};
    for (int k = 0; k < 4; k++) {
      const std::string name = "item_tech" + std::to_string(k + 1);
      sv::fight_drop_at(s, {flag.x + side[k][0], flag.y + side[k][1], flag.z + 8}, name.c_str());
    }
    s.players[kMe].body.counts[sv::sq_item("item_tech2", gc::Q2Pack::ctf)] = 1;
  } else {
    r.client_command(kMe, "use Grapple");
  }
  const int frames = m == 5 ? 160 : 40;  // the grapple's coming up, and the hook's way
  for (int i = 0; i < frames; i++) {
    move_to(s.players[kMe], at.me);
    move_to(s.players[kMate], at.mate);
    move_to(s.players[kFoe], at.foe);
    step();
  }
  return true;
}

void report(gl::Lab& lab, const sv::Q2Server& s, const Moment& m) {
  const std::string id = m.id;
  const int16_t* st = s.world.clients[kMe].numbers.stats;
  lab.metric(id + ".red-captures", s.ctf.captures[0], "count");
  lab.metric(id + ".hook", double(int(s.players[kMe].grapple.hook)), "count");
  lab.metric(id + ".blue-captures", s.ctf.captures[1], "count");
  for (int i = 0; i < kPlayers; i++)
    lab.metric(id + "." + kNames[i] + "-points", double(s.players[i].frags), "count");
  for (const int k : {17, 19, 22, 23, 26}) {
    const int v = st[k];
    lab.note(id + ": stat " + std::to_string(k) + " = " +
             (v > 0 && size_t(v) < s.world.images.size() ? s.world.images[size_t(v)] : "-"));
  }
}

br::Entity entity(const char* classname, const char* origin) {
  br::Entity e;
  e.pairs = {{"classname", classname}, {"origin", origin}, {"angle", "0"}};
  return e;
}

std::shared_ptr<const br::Map> hall(std::string& error) {
  br::BrushWorld w;
  w.models.resize(1);
  const float lo[3] = {-1024, -512, -16}, hi[3] = {1024, 512, 0};
  w.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/floor"));
  w.entities.push_back(entity("info_player_deathmatch", "0 0 24"));
  w.entities.push_back(entity("info_player_team1", "-700 100 24"));
  w.entities.push_back(entity("info_player_team2", "700 100 24"));
  w.entities.push_back(entity("item_flag_team1", "-800 0 24"));
  w.entities.push_back(entity("item_flag_team2", "800 0 24"));
  std::vector<uint8_t> bytes;
  auto map = std::make_shared<br::Map>();
  if (!br::write_brush_world(w, &bytes, &error) || !br::read_bsp(bytes, map.get(), &error))
    return nullptr;
  return map;
}

constexpr const char* kNoPlace = "no place to stand by the red flag on this map";
constexpr const char* kNoPlaceNext = "Pass a --map with item_flag_team1 (q2ctf1). Skill: shooter.";

void run_plans(gl::Lab& lab, int w, int h) {
  std::string error;
  sv::Q2ServerOptions o;
  o.pack = gc::Q2Pack::ctf;
  sv::RulesRunner r = sv::q2_runner(sv::make_q2_server(o));
  r.console("deathmatch 1");
  sv::MapSpec spec;
  spec.name = "hall";
  spec.brushes = hall(error);
  if (!spec.brushes || !r.start(spec, error)) {
    lab.fail(error, "The hall should start. Skill: shooter.");
    return;
  }
  uint32_t sequence = 0;
  uint8_t held = 0;
  const auto step = [&] {
    sh::Packet pk;
    pk.client = kMe;
    pk.sequence = ++sequence;
    for (sh::MoveCmd& c : pk.cmds) c.buttons = held;
    pk.cmds[0].msec = pk.cmds[1].msec = pk.cmds[2].msec = 13;
    r.frame(&pk, 1);
  };
  r.connect(kMe, kNames[kMe], false, false);
  for (int i = 0; i < 10; i++) step();
  sv::Q2Server& s = *sv::q2_of(r);
  Places at;
  for (int m = 0; m < int(std::size(kMoments)); m++) {
    held = buttons_of(m);
    if (!stage(r, s, m, 200, at, step)) {
      lab.fail(kNoPlace, kNoPlaceNext);
      return;
    }
    report(lab, s, kMoments[m]);
    cl::Q2Bar bar;
    bar.now = 0.15;
    cl::run_q2_bar(bar, s.world, kMe, s.frame_number, w, h);
    lab.metric(std::string(kMoments[m].id) + ".drawn", double(bar.ops.size()), "count");
    lab.shot({std::string(kMoments[m].id) + "-plan",
              std::string(kMoments[m].title) + " (plan)",
              "What the bar's program draws for this moment, as boxes named by picture.",
              kMoments[m].look_for,
              {{"moment", kMoments[m].id}}},
             shooters_edge::labs::q2_bar_plan(bar.ops, w, h));
  }
}

void run(gl::Lab& lab) {
  const auto size = lab.arg_nums("size");
  const int w = size.size() > 0 ? static_cast<int>(size[0]) : 640;
  const int h = size.size() > 1 ? static_cast<int>(size[1]) : 480;
  if (lab.arg("game").empty()) {
    run_plans(lab, w, h);
    return;
  }
  std::string error;
  const pf::GameProfile& game = *pf::find_game("q2");
  const cl::GameAdapter& adapter = cl::adapter_of(game);
  cl::SearchPath files;
  if (!cl::open_game_dir(lab.arg("game"), "ctf", files, error, pf::content_of(game))) {
    lab.fail(error, "Pass --game=<the folder holding baseq2 and ctf>. Skill: shooter.");
    return;
  }
  auto device = ge::gpu::create_device({.label = "se-q2-ctf", .validation = 1});
  if (!device) {
    if (ls::gpu_required())
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    lab.note("No GPU adapter on this machine: no pictures.");
    return;
  }
  static const ge::quakec::Progs progs = [] {
    ge::quakec::Progs p;
    std::string why;
    cl::baseline_progs(p, why);
    return p;
  }();
  const std::string map_name = lab.arg("map");
  cl::ListenOptions opt = shooters_edge::net::game_listen_options("q2");
  opt.console = {"deathmatch 1"};
  opt.files = &files;  // the game folder: its rules play
  cl::Listen l;
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, map_name, error);
  if (!map || !cl::listen_start(l, progs, std::move(map), opt, error)) {
    lab.fail(error, "Check --map names a map in the game's packs. Skill: shooter.");
    return;
  }
  constexpr double kTic = 0.013;
  double t = 0;
  uint8_t held = 0;
  const auto step = [&] {
    sh::MoveCmd cmd;
    cmd.msec = 13;
    cmd.angles = l.view;
    cmd.buttons = held;
    cl::listen_frame(l, cmd);
    t += kTic;
  };
  for (int i = 0; i < 40; i++) step();
  sv::Q2Server& s = *sv::q2_of(*l.rules);
  const auto look = [&] {
    shooters_edge::look::Picture p;
    p.classic = lab.arg("look") != "modern";
    return p;
  }();
  const cl::ModelLoad load{l.server->models, {}, {}};
  cl::WorldDrawPtr frame =
      cl::create_world_draw(*device, files, *l.map, uint32_t(w), uint32_t(h),
                            wgpu::TextureFormat::RGBA8Unorm, look, {}, error, load, adapter);
  if (!frame) {
    lab.fail(error, "Read the gpu: lines above. Skill: render.");
    return;
  }
  ge::gpu::Target out =
      ge::gpu::create_target(*device, "se-q2-ctf.final", uint32_t(w), uint32_t(h));
  cl::ViewState shown;
  cl::FxState fx_state;
  fx_state.models = &cl::world_models(*frame);
  Places at;
  for (int m = 0; m < int(std::size(kMoments)); m++) {
    held = buttons_of(m);
    if (!stage(*l.rules, s, m, static_cast<float>(lab.arg_num("range")), at, [&] {
          if (m > 0) l.view = at.aim;
          step();
        })) {
      lab.fail(kNoPlace, kNoPlaceNext);
      return;
    }
    report(lab, s, kMoments[m]);
    cl::FxFrame fx;
    cl::frame_view(l, shown, 1, t, kTic);
    cl::step_fx(l, shown, fx_state, t + 1.0, 0, fx);
    const ge::render::FrameView v = cl::frame_view(l, shown, 0, t, 0);
    cl::draw_world(*device, *frame, v, fx, nullptr, 0, {}, out.view);
    const ge::gpu::Image img = ge::gpu::read_now(*device, out);
    ge::ui::Image canvas;
    canvas.width = int(img.width);
    canvas.height = int(img.height);
    canvas.rgba = img.rgba;
    cl::Q2Bar bar;
    bar.files = &files;
    bar.now = 0.15;
    cl::run_q2_bar(bar, s.world, kMe, s.frame_number, w, h);
    ge::ui::DrawList dl;
    dl.begin(w, h);
    if (!cl::draw_q2_bar(dl, bar, cl::q2_bar_scale(bar, w, h)))
      lab.fail(std::string(kMoments[m].id) + ": the bar drew nothing",
               "Check the packs hold pics/i_ctf1.pcx. Skill: ui.");
    ge::ui::render(dl, canvas);
    lab.shot({kMoments[m].id,
              kMoments[m].title,
              "Our Quake II server's capture the flag on " + map_name +
                  ", as the window draws it in the game's own pictures.",
              kMoments[m].look_for,
              {{"map", map_name}, {"moment", kMoments[m].id}}},
             gl::Picture{canvas.width, canvas.height, canvas.rgba}, gl::Det::measured);
  }
  cl::listen_stop(l);
  ls::checked(lab, static_cast<int>(device->errors.load()),
              static_cast<int>(device->pipelines_after_load));
}

const gl::LabSpec kSpec{
    "se-q2-ctf",
    gl::LabKind::picture,
    "game:shooters_edge",
    "Quake II's capture the flag on our server: games/q2/server/q2_ctf*.cpp",
    "shooter",
    "Does a round of capture the flag look and score as a player of it expects: the menu, the "
    "flags, the carrier, the bar and the scoreboard?",
    {{"size", "640,480", "the screen's width and height, px"},
     {"game", "", "the folder holding baseq2 and ctf (empty: a hall, plans only)"},
     {"map", "q2ctf1", "the map to play (with --game)"},
     {"range", "220", "how far from the flag the player stands, units"},
     {"look", "classic", "classic or modern (with --game)"}},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
