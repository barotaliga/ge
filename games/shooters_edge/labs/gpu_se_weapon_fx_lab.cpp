// LAB `se-weapon-fx`: EVERY WEAPON'S EFFECTS IN THE GAME'S OWN FRAME, CLASSIC BESIDE ENHANCED. The
// baseline mod as a listen server on a map, the player handed every weapon and its ammunition,
// stood where `--at` says, firing each weapon in turn at the wall ahead; the frame drawn as the
// window draws it (client/world_draw.hpp, the effects of client/world_fx.hpp, the weapon in hand)
// in the classic look and in the modern look with the classic-enhance switches on (the enhanced
// weapon effects of app/weapon_fx.hpp: the layered blast, the rocket's flame and smoke, the bolt,
// the hits), at moments after the first shot (`--times`, ms; a launcher's after its blast,
// `--blast-times`, and in flight after its shot, `--flight-times`: the rocket's motor lighting the
// room as it goes), from the eye and, with `--side`, from a second camera beside the line of fire.
// `--sweep` swings a held weapon's aim across the wall while it fires and holds it still after
// (the bolt's burnt line, then the wall melting where it stays).
//
// The default map is the fixture halls (kits/brush's sample, a deathmatch spot facing the far
// wall, two torches), so its pictures may go anywhere. `--game=<folder>` (a game folder of packs,
// `--map=<name>`) draws the player's own maps with the packs' own weapons in hand, for PRIVATE
// pictures only. The births each look
// threw, the explosions and beams drawn are deterministic metrics; the pictures are measured.
// `--mod-effects=1` adds, after the weapons, a mod's own effects by names no classic effect has
// (the server's pointparticles and trailparticles events) drawn from the lab's book of them.
// `--hand-lerp=0` draws the held weapon's frames stepped (r_lerpmodels 0), to film a nailgun's
// turn both ways.
//
// ge:summary Lab: every weapon's muzzle, rounds, hits, blasts and bolt in the game's frame
// ge:keywords lab se-weapon-fx weapon-effects explosion rocket-trail lightning bolt beam hits
// ge:keywords shotgun nailgun grenade rocket arc classic-vs-enhanced before-after side-view
// ge:keywords mod-effects pointparticles trailparticles sweep burn-line melt spent-shells cases
// ge:skill render shooter labs
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "brush/map.hpp"
#include "brush/read.hpp"
#include "brush/write.hpp"
#include "camera/pose.hpp"
#include "camera/to_view.hpp"
#include "console/console.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/client/game_adapter.hpp"
#include "shooters_edge/client/held.hpp"
#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/client/present.hpp"
#include "shooters_edge/client/view.hpp"
#include "shooters_edge/client/world_draw.hpp"
#include "shooters_edge/client/world_fx.hpp"
#include "shooters_edge/labs/staged.hpp"
#include "shooters_edge/menu/quality.hpp"
#include "shooters_edge/q1/client/qw_adapter.hpp"
#include "shooters_edge/q1/net/qw_client.hpp"
#include "shooters_edge/q1/net/qw_game.hpp"
#include "shooters_edge/server/messages.hpp"
#include "shooters_edge/view/weapons.hpp"
#include "vfs/pak.hpp"

namespace {

namespace gl = ge::lab;
namespace cl = shooters_edge::client;
namespace sh = ge::shooter;
namespace ls = ge::lab::liquid_scene;

constexpr double kTic = 0.013;  // a server frame, s (77 Hz, as the window's)

// `--mod-effects`: a mod's own effects by names no classic effect has, as its `particles/*.fx`
// would define them (map units): a fountain of sparks it throws with pointparticles and a ribbon
// of embers it lays with trailparticles.
constexpr const char* kModEffects = R"(# The lab's mod: its own effects, in map units.
effect spark_fountain
  light 160 0.4 0.8 1 0.3
  burst 60
    box 2
    along 160 260
    speed 10 60
    life 0.6 1.2
    size 1.5 2.5
    colour 0.4 0.8 1 0.9 1 1
    cool 0.6 0.3
    streak 0.04
    bounce 0.3

effect spark_trail
  trail 3
    box 1
    rise 4 16
    life 0.5 0.9
    size 1.5 2.5
    colour 1 0.5 0.1 1 0.8 0.3
    cool 0.3 0.25
    fall -10
)";

ge::brush::Entity entity(std::initializer_list<std::pair<std::string, std::string>> pairs) {
  ge::brush::Entity e;
  for (const auto& p : pairs) e.pairs.push_back(p);
  return e;
}

// The halls with a deathmatch spot facing the far wall and two wall torches.
bool halls_pack(std::vector<uint8_t>& out, std::string& error) {
  ge::brush::Fixture f = ge::brush::sample_fixture();
  f.entities.push_back(
      entity({{"classname", "info_player_deathmatch"}, {"origin", "128 192 40"}, {"angle", "0"}}));
  f.entities.push_back(entity(
      {{"classname", "light_torch_small_walltorch"}, {"origin", "24 120 136"}, {"light", "200"}}));
  f.entities.push_back(entity(
      {{"classname", "light_torch_small_walltorch"}, {"origin", "488 264 136"}, {"light", "200"}}));
  std::vector<uint8_t> bsp;
  if (!ge::brush::write_bsp(f, ge::brush::Family::v29, &bsp, &error)) return false;
  return ge::vfs::write_pak({{"maps/halls.bsp", bsp}}, &out, &error);
}

// A weapon: its name in --weapons, its impulse (its rank) and the frames the trigger is held.
struct Gun {
  const char* name;
  int impulse;
  int hold;
};
constexpr Gun kGuns[] = {{"shotgun", 2, 1},  {"double", 3, 1},  {"spiker", 4, 60}, {"heavy", 5, 60},
                         {"grenades", 6, 1}, {"rockets", 7, 1}, {"arc", 8, 120}};

// x,y,z,yaw,pitch (map units, degrees: pitch positive down) into `out`; false when not five.
bool place_of(const std::string& text, float out[5]) {
  return std::sscanf(text.c_str(), "%f,%f,%f,%f,%f", &out[0], &out[1], &out[2], &out[3], &out[4]) ==
         5;
}

// The view moved to half a metre above where the cases lie (their middle), on the side the view
// was on, and turned down at them: a pair dropped at the feet and a spray across a room both seen
// close. Unchanged while there are none.
void aim_at_cases(const cl::Cases& cases, double t, ge::render::FrameView& v) {
  double mid[3] = {0, 0, 0};
  int n = 0;
  for (const cl::FlownCase& c : cases.about) {
    double at[3], way[3];
    ge::render::casing_at(c.flight.record, t - c.born_s, at, way);
    for (int k = 0; k < 3; ++k) mid[k] += at[k];
    ++n;
  }
  if (n == 0) return;
  for (double& m : mid) m /= n;
  double ax = v.eye[0] - mid[0], az = v.eye[2] - mid[2];
  double len = std::sqrt(ax * ax + az * az);
  if (len < 0.2)
    ax = -ge::core::libm::sin(v.heading), az = -ge::core::libm::cos(v.heading), len = 1;
  v.eye[0] = mid[0] + ax / len * 0.55;
  v.eye[2] = mid[2] + az / len * 0.55;
  v.eye[1] = mid[1] + 0.5;
  const double dx = mid[0] - v.eye[0], dy = mid[1] - v.eye[1], dz = mid[2] - v.eye[2];
  v.heading = ge::core::libm::atan2(dx, dz);
  v.pitch = ge::core::libm::atan2(dy, std::sqrt(dx * dx + dz * dz));
}

void run(gl::Lab& lab) {
  const auto size = lab.arg_nums("size");
  const uint32_t w = size.size() > 0 ? static_cast<uint32_t>(size[0]) : 960;
  const uint32_t h = size.size() > 1 ? static_cast<uint32_t>(size[1]) : 540;
  std::string error;
  cl::SearchPath files;
  const std::string folder = lab.arg("game");
  std::string map_name = lab.arg("map");
  if (folder.empty()) {
    std::vector<uint8_t> pak;
    if (!halls_pack(pak, error) || !cl::add_archive(files, "pak0.pak", std::move(pak), error)) {
      lab.fail(error, "Read the reason above. Skill: brush.");
      return;
    }
    map_name = "halls";
  } else {
    const size_t cut = folder.find_last_of('/');
    const std::string base = cut == std::string::npos ? "." : folder.substr(0, cut);
    const std::string game = cut == std::string::npos ? folder : folder.substr(cut + 1);
    if (!cl::open_game_dir(base, game, files, error)) {
      lab.fail(error, "Pass a game folder of packs (--game=<install>/id1). Skill: shooter.");
      return;
    }
  }
  if (!shooters_edge::labs::stage_asked(lab, files)) return;
  ge::progs::Progs progs;
  if (!cl::baseline_progs(progs, error)) {
    lab.fail(error, "Read the reason above. Skill: shooter.");
    return;
  }
  // The target's network outlives the window's match, which says goodbye on it when it stops.
  ge::net::SimNetwork net = ge::net::make_sim_network(1, {});
  ge::net::Transport port, guest_port;
  shooters_edge::net::QwClientEnd guest;
  cl::Listen l;
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, map_name, error);
  // `--target`: a still client to shoot at, joining over a simulated network as a player would,
  // held in the lobby's warmup for the run.
  const bool target = lab.arg_num("target") > 0;
  cl::ListenOptions options = shooters_edge::net::listen_options();
  for (std::string rest = lab.arg("server"); !rest.empty();) {
    const size_t cut = std::min(rest.find(';'), rest.size());
    options.console.push_back(rest.substr(0, cut));
    rest.erase(0, cut + 1);
  }
  if (target) {
    options.lobby = true;
    options.lobby_settings.countdown_s = 1e6;
    ge::net::open_sim_transport(port, net, ge::net::sim_address(0, 27500));
    options.transport = &port;
  }
  if (!map || !cl::listen_start(l, progs, std::move(map), options, error)) {
    lab.fail(error, "The map should load under the baseline mod. Skill: shooter.");
    return;
  }
  // The lobby opens with the player on its screen, not in the map: he joins the warmup to spawn.
  if (target) cl::listen_lobby(l, "warmup");
  auto device = ge::gpu::create_device({.label = "se-weapon-fx", .validation = 1});
  if (!device && ls::gpu_required()) {
    lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
             "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
  }
  // The weapons in hand: a game folder's own (its packs' first-person models), else ours.
  std::vector<ge::viewmodel::HeldModel> weapons;
  bool at_eye = false;
  if (!folder.empty())
    at_eye = cl::load_held_set(cl::qw_adapter(), files, {}, weapons);
  else if (!shooters_edge::view::load_weapon_models(lab.arg("models"), weapons, &error))
    lab.note("no weapon is drawn: " + error);
  // The two looks: classic (or --before's cvars) and modern with --cvars on it.
  const char* kLooks[2] = {lab.arg("before").empty() ? "classic" : "before", "enhanced"};
  shooters_edge::look::Picture looks[2];
  ge::console::Console con[2];
  for (int k = 0; k < 2; ++k) {
    shooters_edge::look::add_picture_cvars(con[k], looks[k]);
    shooters_edge::menu::add_quality(con[k]);  // the quality table, as the window holds it
  }
  // The classic side is the game as first made: r_quality 0, which sets vid_classic 1 and holds
  // every quality row at its first level (the pack's own textures, the software renderer's light).
  // vid_classic 1 alone keeps the cache's enhanced textures, and with them the 3D card's light.
  con[0].execute(lab.arg("before").empty() ? "r_quality 0" : lab.arg("before"));
  // gl_flashblend is the game's own setting (q1_cvars.cpp), not the picture's: set here.
  looks[0].flash_blend = lab.arg("flash-blend") == "1";
  con[1].execute(lab.arg("cvars"));
  con[1].execute(lab.cvars());
  cl::WorldDrawPtr world[2];
  ge::gpu::Target out;
  if (device) {
    for (int k = 0; k < 2; ++k) {
      world[k] =
          cl::create_world_draw(*device, files, *l.map, w, h, wgpu::TextureFormat::RGBA8Unorm,
                                looks[k], weapons, error, {l.server->models, {}, {}},
                                // A game folder: its own world (the software look's palette and
                                // colourmap, the classic light), as the game's window draws it.
                                folder.empty() ? cl::home_adapter() : cl::qw_adapter());
      if (!world[k]) {
        lab.fail(error, "Read the gpu: lines above. Skill: render.");
        return;
      }
    }
    out = ge::gpu::create_target(*device, "se-weapon-fx.final", w, h);
  } else {
    lab.note("No GPU adapter on this machine: no pictures.");
  }

  cl::ViewState shown;
  cl::FxState fx_state[2];
  ge::particles::Book mod_book;  // --mod-effects: the mod's own (kModEffects)
  const bool mod_effects = lab.arg("mod-effects") == "1";
  if (mod_effects) {
    if (!ge::particles::parse_effects(kModEffects, "lab/mod.fx", mod_book, error)) {
      lab.fail("the lab's mod effects did not read: " + error, "Fix kModEffects. Skill: render.");
      return;
    }
    for (cl::FxState& f : fx_state) f.book = &mod_book;
  }
  cl::FxFrame fx[2];
  cl::HeldFire held_fire[2];
  for (cl::HeldFire& f : held_fire)
    if (!cl::load_held_fire(
            f, &error,
            at_eye ? cl::qw_adapter().game->held_weapons : std::span<const std::string_view>{}))
      lab.note("no muzzle fire: " + error);
  cl::HeldState held;
  held.hand.at_eye = at_eye;
  {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> pal = cl::find_file(files, "gfx/palette.lmp", store);
    for (cl::FxState& f : fx_state) f.palette.assign(pal.begin(), pal.end());
  }
  shooters_edge::view::ViewSettings view_settings;
  view_settings.lerp = lab.arg("hand-lerp") != "0";  // r_lerpmodels: the held weapon's frames
  shooters_edge::view::HandFrame hand;
  double t = 0;
  double births[2] = {0, 0}, blasts[2] = {0, 0}, beams[2] = {0, 0};
  size_t cases_most[2] = {0, 0};  // the most spent shells out at once (they fade by the end)

  float at[5] = {0, 0, 0, 0, 0}, side[5] = {0, 0, 0, 0, 0};
  // The halls' spot, looking down the hall at the floor 9 m ahead, by default.
  bool placed =
      place_of(lab.arg("at").empty() && folder.empty() ? "128,192,24,0,8" : lab.arg("at"), at);
  bool has_side = place_of(lab.arg("side"), side);
  // The spent shells' camera: placed below, then turned on the cases at each picture.
  const bool shells_side = lab.arg("side") == "shells";
  auto& player = l.server->sv.edicts[1];
  // The aim's turn off `at` while a held weapon fires (`--sweep`), degrees.
  float turn_yaw = 0, turn_pitch = 0;
  const auto stand = [&] {
    if (!placed) return;
    player.origin = {at[0], at[1], at[2]};
    player.velocity = {};
    l.view.x = at[4] + turn_pitch;
    l.view.y = at[3] + turn_yaw;
  };
  // --sweep=degrees,ms[,hold ms]: a held weapon's aim swept across the wall, from half the
  // degrees to one side to half to the other (dipping a little in the middle) over the ms, then
  // held still where it ended for the hold.
  const std::vector<double> sweep = lab.arg_nums("sweep");
  const double sweep_deg = sweep.size() > 0 ? sweep[0] : 0;
  const double sweep_ms = sweep.size() > 1 ? std::max(sweep[1], 1.0) : 1000;
  const double sweep_hold_ms = sweep.size() > 2 ? sweep[2] : 0;
  const auto aim_turn = [&](double ms) {
    if (sweep_deg == 0) return;
    const double u = std::clamp(ms / sweep_ms, 0.0, 1.0);
    turn_yaw = static_cast<float>(sweep_deg * (0.5 - u));
    turn_pitch = static_cast<float>(0.12 * sweep_deg * ge::core::libm::sin(ge::core::kPi * u));
  };
  const bool god = lab.arg("god") == "1";
  // Every weapon and its ammunition (rules/common_decl.hpp's W_ bits and the ammo fields).
  const auto arm = [&] {
    cl::set_field_named(l, 1, "items", 1 + 2 + 4 + 8 + 16 + 32 + 64 + 4096);
    cl::set_field_named(l, 1, "ammo_shells", 100);
    cl::set_field_named(l, 1, "ammo_nails", 200);
    cl::set_field_named(l, 1, "ammo_rockets", 100);
    cl::set_field_named(l, 1, "ammo_cells", 200);
    // --god: the player takes no harm (and so no hit's flash on the screen), as the classic
    // game's god mode leaves him.
    if (god) cl::set_field_named(l, 1, "takedamage", 0);
  };
  // One server frame with `cmd`, its effects in both looks, each drawn so the particles fly.
  // The target: the still player stood where `target_at` says (between the player and the wall),
  // facing him, unarmed and never dying.
  sh::Vec3f target_at{};
  float target_yaw = 0;
  bool target_placed = false;
  const auto hold_target = [&] {
    if (!target_placed) return;
    for (int e = 2; e <= static_cast<int>(sh::kMaxClients); ++e) {
      auto& bot = l.server->sv.edicts[static_cast<size_t>(e)];
      if (bot.free) continue;
      bot.origin = target_at;
      bot.velocity = {};
      bot.angles = {0, target_yaw, 0};
      bot.v_angle = {0, target_yaw, 0};
      bot.health = 999;
      cl::set_field_named(l, e, "health", 999);
      cl::set_field_named(l, e, "items", 4096);
      cl::set_field_named(l, e, "weapon", 4096);
      for (const char* ammo : {"ammo_shells", "ammo_nails", "ammo_rockets", "ammo_cells"})
        cl::set_field_named(l, e, ammo, 0);
      break;
    }
  };
  // --draw-all 0 (the smoke run): only the pictures are drawn, the frames between them stepped.
  const bool draw_all = lab.arg("draw-all") != "0";
  const auto frame = [&](sh::MoveCmd cmd, bool draw) {
    stand();
    arm();
    hold_target();
    if (target && l.match) ge::net::sim_advance(net, ge::server::server_next_us(*l.match));
    cl::listen_frame(l, cmd);
    if (target && l.match && guest.transport != nullptr)
      shooters_edge::net::client_tick(guest, l.match->now_us);
    t += kTic;
    cl::frame_view(l, shown, 1, t, kTic);
    hand = cl::step_held(l, shown, held, view_settings, weapons, t, kTic);
    for (int k = 0; k < 2; ++k) {
      fx_state[k].on = cl::fx_switches(looks[k]);
      fx_state[k].models = device ? &cl::world_models(*world[k]) : nullptr;  // the bodies' skins
      cl::step_fx(l, shown, fx_state[k], t, kTic, fx[k]);
      if (hand.flashing)
        fx[k].lights.push_back(shooters_edge::effects::muzzle_light(hand.flash.position));
      cl::fire_held(held_fire[k], hand, fx_state[k].on.muzzles, t, fx[k]);
      cl::held_cases(fx_state[k], held_fire[k], hand, t, fx[k]);
      cases_most[k] = std::max(cases_most[k], fx_state[k].cases.about.size());
      births[k] += static_cast<double>(fx[k].births.size());
      if (device && draw && draw_all) {
        const ge::render::FrameView view = cl::frame_view(l, shown, 0, t, 0);
        cl::draw_world(*device, *world[k], view, fx[k], &hand, kTic, {}, out.view);
      }
    }
  };
  // The moment's pictures: each look from the eye, and from the side camera.
  const auto picture = [&](const std::string& id, const std::string& what) {
    for (int k = 0; k < 2; ++k) {
      blasts[k] += static_cast<double>(fx[k].puffs.size());
      beams[k] += static_cast<double>(fx[k].beams.size());
    }
    if (!device) {  // the same ids, so the digest is one on every row
      for (int cam = 0; cam < (has_side ? 2 : 1); ++cam)
        for (const char* look : kLooks) {
          const std::string name = id + (cam == 1 ? "-side-" : "-") + look;
          gl::Picture none =
              gl::create_picture(static_cast<int>(w), static_cast<int>(h), {40, 40, 48});
          gl::draw_text(none, 4, 4, "NO GPU ADAPTER", {230, 230, 230});
          lab.shot({name, name, "", "", {}}, none, gl::Det::measured);
        }
      return;
    }
    for (int cam = 0; cam < (has_side ? 2 : 1); ++cam) {
      ge::render::FrameView view = cl::frame_view(l, shown, 0, t, 0);
      if (cam == 1) {
        ge::camera::Pose pose;
        pose.eye = cl::engine_point({side[0], side[1], side[2]});
        pose.yaw = cl::engine_heading(side[3]);
        pose.pitch = cl::engine_pitch(side[4]);
        pose.fov_y = 1.2;
        ge::camera::to_frame_view(pose, view);
        view.time_s = t;
        if (shells_side) aim_at_cases(fx_state[1].cases, t, view);
      }
      for (int k = 0; k < 2; ++k) {
        cl::FxFrame still = fx[k];
        still.births.clear();  // thrown already, flown by the frames above
        cl::draw_world(*device, *world[k], view, still, cam == 0 ? &hand : nullptr, 0, {},
                       out.view);
        const ge::gpu::Image img = ge::gpu::read_now(*device, out);
        const std::string name = id + (cam == 1 ? "-side-" : "-") + kLooks[k];
        lab.shot({name,
                  name,
                  what + " In the " + kLooks[k] + " look" +
                      (cam == 1 ? ", from beside the line of fire." : ", from the eye."),
                  "the weapon's fire, its rounds, what they hit and what they leave",
                  {{"map", map_name}, {"at", lab.arg("at")}}},
                 gl::Picture{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba},
                 gl::Det::measured);
      }
    }
  };

  for (int i = 0; i < 90; i++) frame({}, true);  // the spawn and the fall to the floor
  births[0] = births[1] = 0;  // the spawn's ash (client/warps.hpp): not the weapons' own
  // No --at: from where the player stands, the way whose wall is nearest kAimAt units off at the
  // eye's height (a target near enough to see the hits, far enough to see the rounds fly); no
  // --side: a camera beside the line of fire, back from its middle, looking at the far end.
  const sh::Hull& hull = l.map->bsp.world.models[0].hulls[0];
  // The map read for its point tree, where a thrown thing that fell through it lies (29's code).
  constexpr int32_t kSolid = -2;
  ge::brush::Map points;
  const bool points_read = ge::brush::read_bsp(l.map->file, &points, &error);
  constexpr float kAimAt = 320, kEyeZ = 22;
  if (!placed) {
    // A PLAIN WALL: from the spawn or a few steps off it, the way whose wall a 3x3 grid of parallel
    // rays (96 units across, 64 tall) meets as one flat face square to the line of fire, nearest
    // kAimAt units off; a counter, a console or a doorway breaks the grid and is passed over.
    struct Aim {
      sh::Vec3f from;
      int yaw = 0;
      float dist = 0, score = 1e9f;
    };
    Aim best;
    const sh::Vec3f spawn = player.origin;
    for (const float dx : {0.0f, 96.0f, -96.0f})
      for (const float dy : {0.0f, 96.0f, -96.0f}) {
        const sh::Vec3f eye = {spawn.x + dx, spawn.y + dy, spawn.z + kEyeZ};
        if (sh::point_contents(hull, eye) != sh::kContentsEmpty) continue;
        if (sh::trace_hull(hull, {spawn.x, spawn.y, eye.z}, eye).fraction < 1) continue;
        for (int a = 0; a < 360; a += 10) {
          const double r = a * ge::core::kPi / 180;
          const float cx = static_cast<float>(ge::core::libm::cos(r)),
                      cy = static_cast<float>(ge::core::libm::sin(r));
          bool flat = true;
          float lo = 1e9f, hi = -1e9f;
          sh::Vec3f n0{};
          for (int i = 0; i < 9 && flat; ++i) {
            const int col = i % 3 - 1, row = i / 3 - 1;
            const float across = static_cast<float>(col) * 48, up = static_cast<float>(row) * 32;
            const sh::Vec3f o = {eye.x - cy * across, eye.y + cx * across, eye.z + up};
            const sh::HullTrace tr =
                sh::trace_hull(hull, o, {o.x + 2048 * cx, o.y + 2048 * cy, o.z});
            if (tr.startsolid || tr.fraction >= 1) {
              flat = false;
              break;
            }
            const sh::Vec3f n = tr.plane.normal;
            if (i == 0) n0 = n;
            flat = n.x * n0.x + n.y * n0.y + n.z * n0.z > 0.999f && n.x * cx + n.y * cy < -0.9f;
            lo = std::min(lo, tr.fraction * 2048);
            hi = std::max(hi, tr.fraction * 2048);
          }
          if (!flat || hi - lo > 24 || lo < 160) continue;
          const float score = std::abs(lo - kAimAt) + (dx != 0 || dy != 0 ? 40.0f : 0.0f);
          if (score < best.score) best = {{eye.x, eye.y, spawn.z}, a, lo, score};
        }
      }
    if (best.score < 1e9f) {
      at[0] = best.from.x, at[1] = best.from.y, at[2] = best.from.z;
      at[3] = static_cast<float>(best.yaw);
      lab.note("aimed at a plain wall: yaw " + std::to_string(best.yaw) + ", " +
               std::to_string(int(best.dist)) + " units off, from " + std::to_string(int(at[0])) +
               "," + std::to_string(int(at[1])) + "," + std::to_string(int(at[2])));
    } else {  // none plain: the wall nearest kAimAt units off from the spawn
      const sh::Vec3f eye = {spawn.x, spawn.y, spawn.z + kEyeZ};
      float near = 1e9f;
      for (int a = 0; a < 360; a += 10) {
        const double r = a * ge::core::kPi / 180;
        const sh::Vec3f to = {eye.x + 2048 * static_cast<float>(ge::core::libm::cos(r)),
                              eye.y + 2048 * static_cast<float>(ge::core::libm::sin(r)), eye.z};
        const float d = sh::trace_hull(hull, eye, to).fraction * 2048;
        if (d > 200 && std::abs(d - kAimAt) < near) {
          near = std::abs(d - kAimAt);
          at[3] = static_cast<float>(a);
        }
      }
      at[0] = spawn.x, at[1] = spawn.y, at[2] = spawn.z;
      lab.note("no plain wall in reach: aimed at the wall nearest " + std::to_string(int(kAimAt)) +
               " units off, yaw " + std::to_string(int(at[3])));
    }
    at[4] = static_cast<float>(lab.arg_num("pitch"));
    placed = true;
  }
  if (!has_side) {
    const double r = at[3] * ge::core::kPi / 180;
    const float fx_ = static_cast<float>(ge::core::libm::cos(r)),
                fy = static_cast<float>(ge::core::libm::sin(r));
    const sh::Vec3f eye = {at[0], at[1], at[2] + kEyeZ};
    const float reach =
        sh::trace_hull(hull, eye, {eye.x + 2048 * fx_, eye.y + 2048 * fy, eye.z}).fraction * 2048;
    // `--side-along` of the way to the wall: 0.35 (back, seeing the line of fire, looking at its
    // far end); 0.6 and on, CLOSE: in front of the wall where the rounds land, kCloseU back from it
    // and to one side, looking at it.
    const auto along = static_cast<float>(lab.arg_num("side-along"));
    const bool close = along >= 0.6f;
    constexpr float kCloseU = 96;
    const double tilt = static_cast<double>(at[4]) * ge::core::kPi / 180;
    const sh::Vec3f wall = {eye.x + fx_ * reach, eye.y + fy * reach,
                            eye.z - reach * static_cast<float>(ge::core::libm::tan(tilt))};
    // Closer still from 0.9 on: a hand's length from the wall, the marks' own detail.
    const float back =
        close ? std::min(along >= 0.9f ? kCloseU / 2 : kCloseU, reach * 0.6f) : reach * (1 - along);
    const sh::Vec3f mid = {wall.x - fx_ * back, wall.y - fy * back,
                           wall.z + (close ? 8.0f : 24.0f)};
    // As far to the side as the room lets, up to 112 units (48 close), either side.
    const float reach_out = close ? (along >= 0.9f ? 16.0f : 48.0f) : 112.0f;
    sh::Vec3f cam = mid;
    float room = 0;
    for (const float sign : {1.0f, -1.0f}) {
      const sh::Vec3f wide = {mid.x + sign * fy * reach_out, mid.y - sign * fx_ * reach_out, mid.z};
      const sh::HullTrace tr = sh::trace_hull(hull, mid, wide);
      const float got = tr.fraction * reach_out - 12;
      if (got > room) {
        room = got;
        cam = {mid.x + sign * fy * got, mid.y - sign * fx_ * got, mid.z};
      }
    }
    const sh::Vec3f look =
        close ? wall : sh::Vec3f{eye.x + fx_ * reach * 0.9f, eye.y + fy * reach * 0.9f, eye.z - 8};
    const double dx = look.x - cam.x, dy = look.y - cam.y, dz = look.z - cam.z;
    side[0] = cam.x, side[1] = cam.y, side[2] = cam.z;
    side[3] = static_cast<float>(ge::core::libm::atan2(dy, dx) * 180 / ge::core::kPi);
    side[4] = static_cast<float>(-ge::core::libm::atan2(dz, std::sqrt(dx * dx + dy * dy)) * 180 /
                                 ge::core::kPi);
    has_side = close || room > 24;
  }
  if (shells_side) {
    // The spent shells' camera: over the player's right shoulder, looking down at the floor
    // ahead and to his right where his gun throws its cases (inside his own box: never a wall).
    const double r = at[3] * ge::core::kPi / 180;
    const float cx = static_cast<float>(ge::core::libm::cos(r)),
                cy = static_cast<float>(ge::core::libm::sin(r));
    const sh::Vec3f look = {at[0] + cy * 34 + cx * 30, at[1] - cx * 34 + cy * 30, at[2] - 24};
    const sh::Vec3f cam = {at[0] + cy * 12 - cx * 8, at[1] - cx * 12 - cy * 8, at[2] + 30};
    const double dx = look.x - cam.x, dy = look.y - cam.y, dz = look.z - cam.z;
    side[0] = cam.x, side[1] = cam.y, side[2] = cam.z;
    side[3] = static_cast<float>(ge::core::libm::atan2(dy, dx) * 180 / ge::core::kPi);
    side[4] = static_cast<float>(-ge::core::libm::atan2(dz, std::sqrt(dx * dx + dy * dy)) * 180 /
                                 ge::core::kPi);
    has_side = true;
  }
  if (target) {
    // Two thirds of the way to the wall the player faces, on the floor under that point.
    const double r = at[3] * ge::core::kPi / 180;
    const float cx = static_cast<float>(ge::core::libm::cos(r)),
                cy = static_cast<float>(ge::core::libm::sin(r));
    const sh::Vec3f eye = {at[0], at[1], at[2] + kEyeZ};
    const float reach =
        sh::trace_hull(hull, eye, {eye.x + 2048 * cx, eye.y + 2048 * cy, eye.z}).fraction * 2048;
    target_at = {at[0] + cx * reach * 0.6f, at[1] + cy * reach * 0.6f, at[2]};
    target_yaw = at[3] + 180;
    ge::net::open_sim_transport(guest_port, net, ge::net::sim_address(1, 27001));
    shooters_edge::net::ClientConfig cc;
    cc.name = "target";
    cc.files = {"skins/base.pcx"};
    cc.qport = 1001;
    shooters_edge::net::client_start(guest, guest_port, ge::net::sim_address(0, 27500), cc,
                                     static_cast<double>(l.match->now_us) / 1e6);
    for (int i = 0; i < 1500 && guest.stage != shooters_edge::net::ClientStage::active; i++)
      frame({}, false);  // the target joins
    if (guest.stage != shooters_edge::net::ClientStage::active)
      lab.fail("the target never joined the window's match",
               "next: run tests/shooters_edge_lobby_test.cpp. Skill: net.");
    shooters_edge::net::client_command(guest, "warmup");  // off the lobby's screen, onto the map
    target_placed = true;
    for (int i = 0; i < 40; i++) frame({}, true);  // stood
  }
  std::vector<double> times;
  for (double v : lab.arg_nums("times")) times.push_back(v);
  if (times.empty()) times = {40, 200, 600};
  std::vector<double> blast_times;
  for (double v : lab.arg_nums("blast-times")) blast_times.push_back(v);
  if (blast_times.empty()) blast_times = {30, 150, 400, 1200};
  std::vector<double> flight_times;  // a launcher's moments in flight, after its shot
  for (double v : lab.arg_nums("flight-times")) flight_times.push_back(v);
  const std::string asked = "," + lab.arg("weapons") + ",";
  for (const Gun& gun : kGuns) {
    if (lab.arg("weapons") != "all" &&
        asked.find(std::string(",") + gun.name + ",") == std::string::npos)
      continue;
    l.impulse = gun.impulse;
    for (int i = 0; i < 50; i++) frame({}, true);  // the switch, and the last weapon's smoke gone
    for (int i = 0; i < 120; i++) frame({}, true);
    turn_yaw = turn_pitch = 0;
    sh::MoveCmd fire;
    fire.buttons = sh::kButtonAttack;
    // The moments after the first shot; a launcher's after its blast instead (--blast-times).
    const bool blasts_ = gun.impulse == 6 || gun.impulse == 7;
    const std::vector<double>& when = blasts_ ? blast_times : times;
    const size_t blasts_before = l.explosions.size();
    double from_ms = 0;
    bool started = !blasts_;
    size_t next = 0, flown = blasts_ ? 0 : flight_times.size();
    // A held weapon swept (--sweep) fires for the sweep and its hold.
    const bool swept = sweep_deg != 0 && gun.hold > 1;
    const int hold =
        swept ? static_cast<int>((sweep_ms + sweep_hold_ms) / (kTic * 1000)) + 1 : gun.hold;
    for (int i = 0; next < when.size() && i < 2000; i++) {
      if (swept) aim_turn(i * kTic * 1000);
      frame(i < hold ? fire : sh::MoveCmd{}, true);
      const double ms = (i + 1) * kTic * 1000;
      // In flight: the moments after the shot, while nothing has gone off yet.
      if (!started && flown < flight_times.size() && ms + 1e-6 >= flight_times[flown]) {
        char label[64];
        std::snprintf(label, sizeof label, "%s-flight-%04d", gun.name,
                      static_cast<int>(flight_times[flown]));
        picture(label, std::string("The ") + gun.name + " " +
                           std::to_string(int(flight_times[flown])) +
                           " ms after its shot, in flight.");
        flown++;
      }
      if (!started && l.explosions.size() > blasts_before) {
        started = true;
        from_ms = ms - kTic * 1000;
      }
      if (started && ms - from_ms + 1e-6 >= when[next]) {
        char label[64];
        std::snprintf(label, sizeof label, "%s-%04d", gun.name, static_cast<int>(when[next]));
        picture(label, std::string("The ") + gun.name + " " + std::to_string(int(when[next])) +
                           (blasts_ ? " ms after its blast." : " ms after its first shot."));
        next++;
      }
    }
    // A launcher's thrown things at its last moment, each look's, inside the level's solid: fallen
    // through a floor where the frame never drew it (flung out of the view over another floor).
    // Measured: the GPU flew them.
    if (blasts_ && device && points_read) {
      for (int k = 0; k < 2; ++k) {
        double sunk = 0;
        for (const ge::render::Particle& q : cl::world_particles(*device, *world[k])) {
          if (q.age >= q.life || q.fall <= 0.5f) continue;
          // The map's point tree (hull 0), not a player's clip hull.
          const float in_map[3] = {float(q.p[0] / ge::brush::kUnitM),
                                   float(q.p[2] / ge::brush::kUnitM),
                                   float(q.p[1] / ge::brush::kUnitM)};
          if (ge::brush::hull_contents(points, in_map, 0, 0) == kSolid) {
            sunk++;
          }
        }
        const std::string named = kLooks[k];
        lab.metric(named + "." + gun.name + "-sunk", sunk, "particles", gl::Det::measured);
      }
    }
  }
  // A MOD'S OWN EFFECTS: what its pointparticles and trailparticles send (the server's events),
  // a fountain on the floor ahead, thrown up and toward the eye every few
  // frames, and a ribbon laid across the view between the eye and the wall, swinging as it goes.
  if (mod_effects) {
    namespace sv = shooters_edge::server;
    const double r = at[3] * ge::core::kPi / 180;
    const float cx = static_cast<float>(ge::core::libm::cos(r)),
                cy = static_cast<float>(ge::core::libm::sin(r));
    const sh::Vec3f eye = {at[0], at[1], at[2] + kEyeZ};
    const float reach =
        sh::trace_hull(hull, eye, {eye.x + 2048 * cx, eye.y + 2048 * cy, eye.z}).fraction * 2048;
    const sh::Vec3f foot = {eye.x + cx * reach * 0.3f, eye.y + cy * reach * 0.3f, at[2] - 24};
    sh::Vec3f last{};
    for (int i = 0; i < 160; i++) {
      if (i % 12 == 0) {
        sv::NetEvent ev;
        ev.kind = sv::EventKind::point_effect;
        ev.to = 1;
        ev.origin = foot;
        ev.values[0] = -cx * 0.3f, ev.values[1] = -cy * 0.3f, ev.values[2] = 1;
        ev.values[3] = 1;
        ev.text = "spark_fountain";
        l.server->out.events.push_back(ev);
      }
      const double swing = ge::core::libm::sin(i * 0.08);
      const float across = static_cast<float>(swing) * 56, along = reach * 0.2f;
      const sh::Vec3f now = {eye.x + cx * along - cy * across, eye.y + cy * along + cx * across,
                             eye.z + static_cast<float>(ge::core::libm::cos(i * 0.05)) * 10};
      if (i > 0) {
        sv::NetEvent ev;
        ev.kind = sv::EventKind::trail_effect;
        ev.to = 1;
        ev.origin = last;
        ev.values[0] = now.x, ev.values[1] = now.y, ev.values[2] = now.z;
        ev.text = "spark_trail";
        l.server->out.events.push_back(ev);
      }
      last = now;
      frame({}, true);
      if (i == 60 || i == 159) {
        char label[64];
        std::snprintf(label, sizeof label, "mod-effects-%03d", i);
        picture(label,
                "A mod's own effects: a fountain of sparks (pointparticles) on the floor "
                "and a ribbon of embers (trailparticles) swinging across the view.");
      }
    }
    const auto named = std::count_if(l.effects.begin(), l.effects.end(), [](const cl::Effect& e) {
      return e.kind == cl::EffectKind::named || e.kind == cl::EffectKind::named_trail;
    });
    lab.metric("mod-effects", static_cast<double>(named), "count");
  }
  for (int k = 0; k < 2; ++k) {
    lab.metric(std::string(kLooks[k]) + ".births", births[k], "particles");
    lab.metric(std::string(kLooks[k]) + ".blasts-drawn", blasts[k], "count");
    lab.metric(std::string(kLooks[k]) + ".beams-drawn", beams[k], "count");
  }
  for (int k = 0; k < 2; ++k) {
    lab.metric(std::string(kLooks[k]) + ".marks", ge::detail::live_count(fx_state[k].marks),
               "count");
    lab.metric(std::string(kLooks[k]) + ".mark-verts", static_cast<double>(fx[k].burns.size()),
               "vertices");
    lab.metric(std::string(kLooks[k]) + ".wounds", static_cast<double>(fx_state[k].wounds.size()),
               "count");
    // The most spent shells lying or flying at once (r_shells): a case rests, then fades, so
    // the count at the end can be nought though the pictures show them. Measured.
    lab.metric(std::string(kLooks[k]) + ".cases", static_cast<double>(cases_most[k]), "count",
               gl::Det::measured);
  }
  lab.metric("explosions", static_cast<double>(l.explosions.size()), "count");
  lab.metric("effects", static_cast<double>(l.effects.size()), "count");
  lab.metric("weapons.pack", at_eye ? 1 : 0, "");
  if (device)
    ls::checked(lab, static_cast<int>(device->errors.load()),
                static_cast<int>(device->pipelines_after_load));
  else
    ls::checked(lab, 0, 0);
}

const gl::LabSpec kSpec{
    "se-weapon-fx",
    gl::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/app/weapon_fx and client/world_fx (the weapons' effects in the frame)",
    "render",
    "Does each weapon's fire, its rounds, its hits, its blast and its bolt read as the classic "
    "game's and look modern in the enhanced look?",
    {{"size", "960,540", "the frame's width and height, px"},
     {"models", "games/shooters_edge/content/models/view", "the held weapons' folder"},
     {"game", "", "a game folder of packs (private pictures); empty: the fixture halls"},
     {"map", "start", "with --game: the map's name"},
     {"at", "",
      "x,y,z,yaw,pitch: where the player stands (map units; pitch down positive); "
      "empty: the spawn, aimed at the wall nearest 360 units off"},
     {"side", "",
      "x,y,z,yaw,pitch: a second camera; shells: low beside the player, on the floor where his "
      "gun throws its spent shells; empty: beside the line of fire"},
     {"side-along", "0.35",
      "with no --side: how far toward the wall the side camera stands, 0..0.9"},
     {"pitch", "2",
      "with no --at: the aim's pitch, degrees down (15: the floor a few metres ahead)"},
     {"weapons", "all",
      "the weapons fired, ',' between: shotgun double spiker heavy grenades "
      "rockets arc"},
     {"times", "40,200,600", "the moments pictured after the first shot, ms"},
     {"blast-times", "30,150,400,1200", "the launchers' moments, after the first blast, ms"},
     {"flight-times", "", "the launchers' moments in flight, after the shot, ms (none: none)"},
     {"sweep", "",
      "degrees,ms[,hold ms]: a held weapon (the arc) swept across the wall over the ms and held "
      "still after for the hold, firing all the while (its burnt line and the melt); empty: still"},
     {"cvars", "", "the enhanced side's cvars, as the console takes them"},
     {"target", "0", "1: a still player stood in the line of fire, facing the player (its wounds)"},
     {"server", "",
      "the server's console lines before the map, ';' between (sv_flamethrower 1: the arc's slot "
      "throws fire)"},
     {"before", "", "the left side's cvars in the modern look instead of the classic look"},
     {"mod-effects", "0",
      "1: after the weapons, a mod's own effects (pointparticles, trailparticles) by its book"},
     {"god", "0", "1: the player takes no harm from his own blasts (no hit's flash on the screen)"},
     {"flash-blend", "0",
      "1: the left side's moment's lights drawn as glowing discs (gl_flashblend 1), not lighting "
      "the walls"},
     {"hand-lerp", "1",
      "0: the held weapon's frames shown as stepped, each held (r_lerpmodels 0); 1: blended"},
     {"draw-all", "1",
      "1: every frame drawn in both looks, so the particles fly; 0: only the pictures drawn"}},
    "off",  // no smoke run: tests/shooters_edge_weapon_fx_test.cpp holds what it checks
    run,
};
GE_LAB(kSpec);

}  // namespace
