// LAB `se-q3-world`: A QUAKE III ARENA MAP DRAWN BY THE WINDOW'S OWN WORLD FRAME
// (client/world/world_draw.hpp, client/world/world_materials.hpp), in both looks: the classic
// picture
// (`r_quality` 0: the map's materials stage by stage, shown in the window's surface) and the
// modern look (the BSP renderer's frame with the flames, fog, mirrors and the map's own sky
// played over it). The world is made the way the window makes it (`create_world_draw` in the
// look in force) and every frame comes out of `draw_world`, so what the lab shows is what a
// player sees.
//
// What it measures: with `--orig` (a folder of the game's own frames and the eyes they were
// taken from, porting/parity/q3-look/shots.sh) each view's classic picture against the game's
// frame, the share of pixels within 4 levels; without, the map's first player starts (or `--eyes`)
// in both looks side by side. For each look: how long the world took to make, what the materials
// drew (runs, the sky's faces, fog passes, a portal's view) and the frame's mean level. A look's
// first view is drawn again with the other look asked for (`look-crossed`: the world keeps its own
// and is asked for again) and, in the modern look, with `r_skies` turned and turned back
// (`skies-back`: as it was). `--cvars="r_quality 5"` sets the modern picture as the console would.
//
// Without `--basedir` it runs on a set built in memory (classic/content/q3_set_fixture.hpp): a
// map of the sample halls with a scripted flame and a mirror, so it runs anywhere.
//
// `--things=1` stages a frame's scene in each view of the classic picture: the map's own items
// where its entities put them, two figures ahead of the eye (one carrying the quad), and a rocket
// in flight between them with the light it casts. `--things=2` adds a frame's effects: the rocket
// comes in over a quarter of a second (the frames before are drawn first), so its smoke hangs
// behind it; a ball of fire, bullets' flashes and a plasma's ring on the walls the eye faces, a
// rail from the first figure with its ring, a bolt from the second's lightning gun to the first's
// body, blood, the flash of a teleport, and a shotgun's pellets on a wall. The shots end on the
// first of the earlier frames, so each has left its mark by the frame that is kept; a shadow lies
// under each figure. A body burst a second and a half before lies or flies in pieces with their
// drips and stains, and the score for it rises over the first figure. `--things=3`: the two
// figures alone near the eye, firing shotgun and machine gun, their shells flying and lying.
//
// `--rules=1` (the default) runs the game's own rules to each view's moment, as the game's frame
// was staged: the map started, a player let in and set where the view stands, the level's clock
// run to the view's. The frame then carries what the rules hold: every door, lift and platform
// where its path has it at that moment, and (with `--things=0`) the items lying in the map,
// sorted as the client sorts a snapshot. `--rules=0` draws the map alone, its doors at rest.
//
// `--figure=<name>` with `--act` is A FIGURE DOING SOMETHING IN THE GAME, seen from behind as the
// game's own third-person frame sees it (`--orig`: porting/parity/q3-look/shots.sh's `clip`
// frames). The rules' own player is set down (`--from`), stands, then is sent the commands `--act`
// names (the game's own words: `+forward`, `+back`, `+moveleft`, `+moveright`, `+moveup`,
// `+movedown`, `+speed`, `+button3`, `+attack`, `weapon <n>`, `kill`; `-moveup` lets the jump key
// go once it is off the ground; `wait` asks nothing; words before a `|` are given as it is set
// down) for about `--act-ms`, a command every 13 ms. Each of those moments is a frame the window
// draws, the figure made from the player's own state as a client makes it; the last is kept and
// scored, the figure moved to where the game's frame had it (how far that is, and the clips the
// rules had it play, are metrics). The game's frame does not say when the figure began: `--legs-ms`
// and `--torso-ms` say how far into its clip each part is (the q3-look lab finds them), and the run
// is timed to them: standing frames in front bring the legs there, the time at it is corrected for
// the torso (`legs-ahead`, `torso-ahead`), then the rules' frames are moved against the commands
// (`frames-ahead`).
//
// ge:summary Lab: a Quake III map through the window's world frame, classic picture and modern look
// ge:keywords lab se-q3-world q3 v46 world-draw window classic-picture quality-0 modern-look
// ge:keywords pixel-match within-4-levels original-frame material-over own-sky create_world_draw
// ge:keywords things figures items shots staged-scene effects smoke rail bolt burst
// ge:keywords figure-act third-person clip legs torso rules-player
// ge:keywords rules movers doors lifts platforms placed-by-the-rules
// ge:skill render bsp classic labs
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <numbers>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/trace.hpp"
#include "camera/pose.hpp"
#include "camera/to_view.hpp"
#include "console/console.hpp"
#include "core/libm/libm.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "lab/png.hpp"
#include "lab/raster.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/classic/classic_mode.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/gen3_map_switches.hpp"
#include "shooters_edge/classic/own_arsenal.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/demo_fx.hpp"
#include "shooters_edge/client/demos/demo_video.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/figures/own_body.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/remix/both_palettes.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/world/own_maps_job.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/client/world/world_materials.hpp"
#include "shooters_edge/games/q3/client/q3_adapter.hpp"
#include "shooters_edge/games/q3/client/q3_cvars.hpp"
#include "shooters_edge/games/q3/client/q3_demo_fx.hpp"
#include "shooters_edge/games/q3/client/q3_effects.hpp"
#include "shooters_edge/games/q3/client/q3_game_screen.hpp"
#include "shooters_edge/games/q3/client/q3_scene.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/defs/q3_player_entity.hpp"
#include "shooters_edge/games/q3/defs/q3_set_fixture.hpp"
#include "shooters_edge/games/q3/defs/q3_state.hpp"
#include "shooters_edge/games/q3/defs/q3_trajectory.hpp"
#include "shooters_edge/games/q3/labs/gpu_q3_arena_stage.hpp"
#include "shooters_edge/games/q3/labs/gpu_q3_figure_stage.hpp"
#include "shooters_edge/games/q3/net/q3_packs.hpp"
#include "shooters_edge/games/q3/net/q3_space.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"
#include "shooters_edge/games/q3/server/q3_server.hpp"
#include "shooters_edge/labs/gpu_world_views.hpp"
#include "shooters_edge/menu/quality.hpp"
#include "shooters_edge/server/rules_runner.hpp"
#include "ui/draw.hpp"
#include "vfs/zip.hpp"

namespace {

// A standing player's eye over the origin, where a view is taken from.
constexpr float kStandingEye = ge::classic::kQ3ViewStand;

namespace cc = ge::classic::content;
namespace cl = shooters_edge::client;
namespace gl = ge::lab;
namespace ls = ge::lab::liquid_scene;
namespace lm = ge::classic::labs;
using gl::Det;

// A map's eye (map units, degrees, pitch down) as the world's frame takes it: a camera's pose
// through the camera's own seam, at the frame's own near plane.
ge::render::FrameView frame_view(const ge::bsp::app::MaterialView& eye, double seconds,
                                 cl::OwnBodyCut* body = nullptr) {
  if (body == nullptr) return lm::frame_view(eye, seconds);
  ge::render::FrameView view;
  view.time_s = seconds;
  ge::camera::Pose pose = lm::eye_pose(eye);
  // v_body: the eye moved as a head on its neck, the figure below it cut at the neck.
  *body = cl::place_own_body(cl::own_body_build("q3"), pose);
  ge::camera::to_frame_view(pose, view);
  return view;
}

// A FRAME'S SCENE STAGED FOR A VIEW: every item of the map where its entity lies, a figure 150
// units ahead of the eye facing it with the rocket launcher, one to its left carrying the quad
// and firing the machine gun, and a rocket flying across between them and the eye. The three
// are entities `first` and the two after: a view's own, so no figure is taken for one that
// stood in the view before. `lead_ms`: the frame is this long before `time_ms`, the rocket that
// much earlier on its way. `world` (null: none): the frame's effects are staged too, on the
// walls it answers for. A body is burst apart `kBurstMs` before the frame that is kept, so its
// pieces have landed, dripped and stained the floor by then; the shots strike `kStruckMs` before.
constexpr int32_t kStruckMs = 250, kBurstMs = 1500;

cl::Q3Scene staged(const ge::bsp::Map& map, const lm::View& v, int32_t time_ms, int32_t first,
                   int32_t lead_ms, ge::bsp::BrushTracer* world, bool shells = false) {
  namespace gc = ge::classic;
  cl::Q3Scene scene;
  scene.time_ms = time_ms - lead_ms;
  int32_t entity = 64;
  bool flags = false;  // the map lays a flag out
  for (const ge::bsp::Entity& e : map.entities) {
    const int32_t row = gc::q3_find_item(e.get("classname"));
    flags = flags || e.get("classname") == "team_CTF_redflag";
    float at[3] = {0, 0, 0};
    if (row == 0 || std::sscanf(e.get("origin").c_str(), "%f %f %f", &at[0], &at[1], &at[2]) != 3)
      continue;
    cl::Q3SceneItem item;
    item.entity = entity++;
    item.item = row;
    item.origin = {at[0], at[1], at[2]};
    scene.items.push_back(item);
  }
  const float yaw = v.eye.yaw * (std::numbers::pi_v<float> / 180.0f);
  const float ahead[2] = {float(ge::core::libm::cos(double(yaw))),
                          float(ge::core::libm::sin(double(yaw)))},
              left[2] = {-ahead[1], ahead[0]};
  const auto stood = [&](float out, float aside) {
    return ge::shooter::Vec3f{v.origin[0] + ahead[0] * out + left[0] * aside,
                              v.origin[1] + ahead[1] * out + left[1] * aside, v.origin[2]};
  };
  cl::Q3SceneFigure one;
  one.entity = first;
  one.client = 0;
  one.origin = stood(150, -30);
  one.pose.view = {0, v.eye.yaw + 180, 0};
  one.pose.now_ms = time_ms;
  one.weapon = gc::kQ3RocketLauncher;
  if (shells) {
    // The shells alone: both stand near the eye, the first side on with the shotgun, a round
    // a second.
    one.origin = stood(110, -30);
    one.pose.view[1] = v.eye.yaw + 90;
    one.weapon = gc::kQ3Shotgun;
    one.firing = true;
    one.fired_ms = (lead_ms + 500) % 1000;  // half a second before the kept frame: no flash
    one.flash_ms = one.fired_ms;
  }
  if (flags) {
    // On a map with flags the first carries the red one and is typing; the second has just
    // won an award.
    one.powers = 1 << gc::kQ3PowerRedFlag;
    one.marks = gc::kQ3EfTalk;
  }
  scene.figures.push_back(one);
  cl::Q3SceneFigure two = one;
  two.entity = first + 1;
  two.client = 1;
  two.origin = stood(190, 60);
  two.pose.view = {0, v.eye.yaw + 150, 0};
  two.weapon = gc::kQ3Machinegun;
  two.powers = 1 << gc::kQ3PowerQuad;
  two.firing = true;
  // A round every tenth of a second, counted back from the kept frame: its shell is thrown on
  // the frame the round leaves.
  two.fired_ms = two.flash_ms = lead_ms % 100;
  if (shells) two.origin = stood(90, 40), two.powers = 0;
  if (flags) two.marks = gc::kQ3EfAwardImpressive;
  if (world != nullptr) {
    // With the effects it turns the lightning gun on the first figure.
    two.weapon = gc::kQ3LightningGun;
    two.pose.view[1] = float(ge::core::libm::atan2(double(one.origin.y - two.origin.y),
                                                   double(one.origin.x - two.origin.x)) *
                             (180.0 / std::numbers::pi));
  }
  scene.figures.push_back(two);
  if (shells) {
    // And the viewer, the plasma gun in their hands (r_viewmodel, r_viewmodel_x).
    cl::Q3SceneFigure own;
    own.entity = first + 3;
    own.client = 2;
    own.own = true;
    own.origin = stood(0, 0);
    own.pose.view = {v.eye.pitch, v.eye.yaw, 0};
    own.pose.now_ms = time_ms;
    own.weapon = gc::kQ3PlasmaGun;
    scene.figures.push_back(own);
    return scene;
  }
  if (lead_ms <= kStruckMs) {
    cl::Q3SceneShot rocket;
    rocket.entity = first + 2;
    rocket.weapon = gc::kQ3RocketLauncher;
    rocket.owner = first;
    rocket.origin = stood(90, 20 - 0.9f * float(lead_ms));
    rocket.origin[2] += 12;
    rocket.velocity = {left[0] * 900, left[1] * 900, 0};
    rocket.launch = rocket.velocity;
    rocket.angles = {0, v.eye.yaw + 90, 0};
    scene.shots.push_back(rocket);
  }
  if (world != nullptr && lead_ms <= kBurstMs) {
    // Someone burst apart between the eye and the figures; the drawer throws the pieces on the
    // frame the burst is new and keeps them from there.
    ge::shooter::Vec3f burst_at = stood(110, 60);
    burst_at.z += 8;
    scene.effects.push_back({.kind = cl::Q3EffectKind::gibs,
                             .fresh = lead_ms == kBurstMs,
                             .born_ms = time_ms - kBurstMs,
                             .age = float(kBurstMs - lead_ms) / 5000.0f,
                             .at = burst_at});
  }
  // The shots end `kStruckMs` before the frame that is kept: on that earlier frame their bursts
  // are new and stamp their marks, on the kept one they are that far through their lives.
  if (world == nullptr || (lead_ms != 0 && lead_ms != kStruckMs)) return scene;
  const bool struck_now = lead_ms != 0;
  // The score for it, over the first figure's head.
  scene.effects.push_back({.kind = cl::Q3EffectKind::plum,
                           .fresh = struck_now,
                           .owner = 0,
                           .number = 25,
                           .born_ms = time_ms - kStruckMs,
                           .age = struck_now ? 0 : float(kStruckMs) / 4000.0f,
                           .at = {one.origin.x, one.origin.y, one.origin.z + 40}});

  // Where a line from the eye, `turn` degrees to its left and `rise` up, first meets a wall.
  struct Wall {
    bool met = false;
    ge::shooter::Vec3f at{}, facing{};
  };
  const ge::shooter::Vec3f eye{v.eye.eye[0], v.eye.eye[1], v.eye.eye[2]};
  const auto wall = [&](float turn, float rise) {
    const double to = double(v.eye.yaw + turn) * (std::numbers::pi / 180.0);
    const float far[3] = {eye.x + 4096 * float(ge::core::libm::cos(to)),
                          eye.y + 4096 * float(ge::core::libm::sin(to)), eye.z + 4096 * rise};
    const float from[3] = {eye.x, eye.y, eye.z}, point[3] = {0, 0, 0};
    const ge::bsp::Trace hit = world->trace(from, far, point, point, gc::kQ3Solid);
    Wall w;
    w.met = hit.fraction < 1;
    w.at = {hit.end[0], hit.end[1], hit.end[2]};
    w.facing = {hit.plane.n[0], hit.plane.n[1], hit.plane.n[2]};
    return w;
  };
  const auto burst = [&](const Wall& w, int32_t weapon, bool ball, int32_t life_ms, cl::Q3Mark mark,
                         float mark_radius) {
    if (!w.met) return;
    scene.effects.push_back({.kind = cl::Q3EffectKind::burst,
                             .mark = mark,
                             .fresh = struck_now,
                             .ball = ball,
                             .weapon = weapon,
                             .born_ms = time_ms - kStruckMs,
                             .mark_radius = mark_radius,
                             .age = struck_now ? 0 : float(kStruckMs) / float(life_ms),
                             .at = w.at,
                             .facing = w.facing});
  };
  const Wall fire = wall(14, 0.05f);
  burst(fire, gc::kQ3RocketLauncher, true, 1000, cl::Q3Mark::burn, 64);
  if (fire.met && !struck_now) {
    scene.lights.push_back({.entity = first + 3,
                            .origin = ge::shooter::mad(fire.at, 16, fire.facing),
                            .colour = {1, 0.75f, 0},
                            .reach = 300});
  }
  for (int n = 0; n < 4; ++n) {
    burst(wall(-8 - 2.5f * float(n), 0.02f * float(n % 3)), gc::kQ3Machinegun, false, 600,
          cl::Q3Mark::bullet, 8);
  }
  burst(wall(30, 0.1f), gc::kQ3PlasmaGun, false, 600, cl::Q3Mark::energy, 16);
  // The first figure's rail, from its gun to the wall over the eye's right shoulder.
  const Wall railed = wall(-24, 0.12f);
  burst(railed, gc::kQ3Railgun, false, 600, cl::Q3Mark::hole, 24);
  // In its shooter's colours: a blue core, the hole it leaves in cyan.
  if (railed.met) scene.effects.back().colour = {0, 0, 1}, scene.effects.back().colour2 = {0, 1, 1};
  if (struck_now) return scene;
  if (railed.met) {
    scene.effects.push_back({.kind = cl::Q3EffectKind::rail,
                             .weapon = gc::kQ3Railgun,
                             .owner = 0,
                             .born_ms = time_ms - 100,
                             .colour = {0, 0, 1},
                             .colour2 = {0, 1, 1},
                             .age = 0.25f,
                             .at = {one.origin.x, one.origin.y, one.origin.z + 26},
                             .to = railed.at});
  }
  // The second's bolt, the way it looks: at the first, whose body cuts it short.
  const double looks = double(two.pose.view[1]) * (std::numbers::pi / 180.0);
  const ge::shooter::Vec3f muzzle{two.origin.x, two.origin.y, two.origin.z + 26};
  scene.lines.push_back({.weapon = gc::kQ3LightningGun,
                         .owner = two.client,
                         .from = muzzle,
                         .to = {muzzle.x + 768 * float(ge::core::libm::cos(looks)),
                                muzzle.y + 768 * float(ge::core::libm::sin(looks)), muzzle.z}});
  // Blood on the first figure's chest, the flash of someone arriving beyond them.
  scene.effects.push_back(
      {.kind = cl::Q3EffectKind::blood,
       .born_ms = time_ms - 150,
       .age = 0.3f,
       .at = {one.origin.x - 18 * ahead[0], one.origin.y - 18 * ahead[1], one.origin.z + 20}});
  scene.effects.push_back({.kind = cl::Q3EffectKind::flash,
                           .born_ms = time_ms - 150,
                           .age = 0.3f,
                           .at = stood(240, -110)});
  // A shotgun's shot, new this frame: its pellets from beside the eye into the wall on its
  // left.
  scene.effects.push_back({.kind = cl::Q3EffectKind::spread,
                           .fresh = true,
                           .weapon = gc::kQ3Shotgun,
                           .born_ms = time_ms,
                           .at = eye});
  for (int n = 0; n < 6; ++n) {
    const Wall struck = wall(42 + 1.7f * float(n), 0.03f * float(n % 3) - 0.02f);
    if (!struck.met) continue;
    scene.lines.push_back({.weapon = gc::kQ3Shotgun,
                           .owner = -1,
                           .from = eye,
                           .to = ge::shooter::mad(struck.at, -8, struck.facing)});
  }
  return scene;
}

// THE GAME'S OWN RULES STOOD AT A VIEW, as the game's frame of it was staged: the map started, a
// player let in and set where the view stands with nothing able to hurt him, his commands sent
// until the level's clock reaches `at_ms`. What the rules hold then is what a frame of the game
// carries: each brush model where its path has it at that moment (`movers`, a model list's
// entry `1 + N` for inline model N: `inline_names`), and the rest through the client's own
// sorter of a snapshot (`scene`: the items lying in the map).
struct Stood {
  cl::Q3Scene scene;
  std::vector<cl::Placed> movers;
  std::vector<std::string> models;  // the models the rules numbered, by number
  std::string swaps;                // the map materials the rules swapped ("from=to:time@" each)
};

std::vector<std::string> inline_names(const ge::bsp::Map& map, const std::string& name) {
  std::vector<std::string> names = {"", name};
  for (size_t n = 1; n < map.models.size(); ++n) names.push_back("*" + std::to_string(n));
  return names;
}

bool rules_stood(const ge::bsp::Map& map, const lm::View& v, int32_t at_ms, int32_t game_type,
                 bool team_arena, Stood& out, std::string& error) {
  namespace gc = ge::classic;
  namespace sv = shooters_edge::server;
  const sv::RulesRunner rules = sv::q3_runner(sv::make_q3_server({}));
  rules.connect(0, "eye", false, false);
  sv::MapSpec spec;
  spec.name = v.map;
  spec.brushes = std::shared_ptr<const ge::bsp::Map>(std::shared_ptr<void>(), &map);
  sv::q3_of(rules)->game.set.game_type = game_type;
  sv::q3_of(rules)->game.set.team_arena = team_arena;
  if (!rules.start(spec, error)) return false;
  sv::Q3Server& s = *sv::q3_of(rules);
  sv::Q3Ent& player = s.game.ents[0];
  sv::Q3Client& seat = s.game.clients[0];
  if (seat.pers.connected != sv::Q3Connected::yes) {
    error = "the rules let no player in";
    return false;
  }
  // Set there, not sent: no flash, no throw, nobody killed.
  const ge::shooter::Vec3f at{v.origin[0], v.origin[1], v.origin[2]};
  sv::q3_unlink(s.game.space, player);
  gc::q3_put(seat.ps.origin, at);
  gc::q3_put(seat.ps.velocity, {});
  seat.ps.entity_flags ^= gc::kQ3EfTeleportBit;
  player.flags |= sv::kQ3FlGodMode | sv::kQ3FlNoTarget;
  gc::q3_player_to_entity(seat.ps, player.s, true);
  player.r.origin = at;
  sv::q3_link(s.game.space, player);
  // The frame the view's moment falls in: the rules' last one at or before it.
  const int32_t step = 1000 / std::max(s.fps, 1);
  ge::shooter::Packet packet;
  packet.client = 0;
  for (int host = 0; s.time_ms + step <= at_ms && host < 20000; ++host) {
    ++packet.sequence;
    for (ge::shooter::MoveCmd& c : packet.cmds) c.msec = 13;
    rules.frame(&packet, 1);
  }
  out = {};
  out.scene.time_ms = at_ms;
  out.scene.game_type = game_type;
  out.swaps = s.game.config[sv::kQ3CsShaderState];
  for (int32_t n = 1; n < gc::kQ3MaxEntities; ++n) {
    const sv::Q3Ent& e = s.game.ents[n];
    if (!e.in_use || !e.r.linked || (e.s.flags & gc::kQ3EfNoDraw) != 0 ||
        (e.r.sv_flags & sv::kQ3SvNoClient) != 0)
      continue;
    if (e.s.solid != sv::kQ3SolidBrushModel) {
      cl::q3_scene_add(out.scene, e.s);
      continue;
    }
    if (e.s.model <= 0 || size_t(e.s.model) >= map.models.size()) continue;
    cl::Placed mover;
    mover.entity = n;
    mover.modelindex = 1 + e.s.model;
    mover.origin = gc::q3_at(e.s.pos, at_ms);
    mover.angles = gc::q3_at(e.s.apos, at_ms);
    out.movers.push_back(mover);
    // What rides it: its second model, a prop where the brushes stand.
    if (e.s.model2 > 0)
      out.scene.props.push_back(
          {.entity = n, .model = e.s.model2, .origin = mover.origin, .angles = mover.angles});
  }
  out.models.assign(size_t(sv::kQ3MaxModels), std::string());
  for (size_t i = 1; i < out.models.size(); ++i)
    out.models[i] = s.game.config[size_t(sv::kQ3CsModels) + i];
  return true;
}

// WHAT A FIGURE IS TOLD TO DO, in the game's own words for it (`+forward`, `+speed`, `weapon 1`,
// `kill`, a `;` between them), as the commands a client would send while those keys are down.
// Words before a `|` are given as he is set down instead: `give <item>`, `weapon <n>` and
// `g_knockback <n>`.
struct Act {
  int8_t forward = 0, right = 0, up = 0;
  int32_t buttons = 0;
  int32_t weapon = 0;                           // the weapon asked for; 0: the one in his hands
  int32_t first_weapon = 0;                     // the one asked for as he is set down
  std::vector<std::vector<std::string>> typed;  // what he types as he is set down
  float knockback = -1;                         // the rules' knockback; under 0: left alone
  bool kill = false;
  bool up_let_go = false;  // the jump key is let go 88 ms on (8 of the game's frames)
  bool any = false;        // something is asked of him
  int32_t ms = 0;          // how long before the kept frame the first frame of it is
  bool placed = false;     // `from` holds where he is set down; else where the view has him
  ge::shooter::Vec3f from{};
  bool turned = false;  // `pitch` and `yaw` hold where he looks; else where the view does
  float pitch = 0, yaw = 0;
  // How far into its clip each part is to be in the kept frame, ms (0: no matter).
  int32_t legs_ms = 0, torso_ms = 0;
  int32_t game_type = 0;    // the game the rules play
  bool team_arena = false;  // with Team Arena's rules
  // Host frames run before his first command. The rules' own frames come every 50 ms of the
  // host's clock and his commands every 13, so this moves the one against the other: how long
  // after he fires the rules' next frame comes, which the game's frame does not say either.
  int32_t frames_ahead = 0;
  bool marks = false;  // the marks his hits leave are kept (`--shared=1` draws them)
};

bool act_of(const std::string& line, Act& act, std::string& error) {
  namespace gc = ge::classic;
  const size_t bar = line.find('|');
  const auto worded = [](const std::string& text) {
    std::vector<std::string> out;
    std::istringstream words(text);
    for (std::string word; words >> word;) out.push_back(word);
    return out;
  };
  if (bar != std::string::npos) {
    std::istringstream first(line.substr(0, bar));
    for (std::string one; std::getline(first, one, ';');) {
      const std::vector<std::string> words = worded(one);
      if (words.empty()) continue;
      if (words[0] == "give" && words.size() > 1) {
        act.typed.push_back(words);
      } else if (words[0] == "weapon" && words.size() == 2) {
        act.first_weapon = std::atoi(words[1].c_str());
      } else if (words[0] == "g_knockback" && words.size() == 2) {
        act.knockback = float(std::atof(words[1].c_str()));
      } else {
        error = "'" + words[0] + "' is nothing a figure is given as it is set down";
        return false;
      }
    }
  }
  std::string text = bar == std::string::npos ? line : line.substr(bar + 1);
  std::replace(text.begin(), text.end(), ';', ' ');
  std::istringstream words(text);
  bool walking = false;
  for (std::string word; words >> word;) {
    if (word == "wait") continue;  // nothing asked
    if (word == "-moveup") {       // the jump key let go once he is off the ground
      act.up_let_go = true;
      continue;
    }
    act.any = true;
    if (word == "+forward") {
      act.forward = 127;
    } else if (word == "+back") {
      act.forward = -127;
    } else if (word == "+moveright") {
      act.right = 127;
    } else if (word == "+moveleft") {
      act.right = -127;
    } else if (word == "+moveup") {
      act.up = 127;
    } else if (word == "+movedown") {
      act.up = -127;
    } else if (word == "+speed") {
      walking = true;
    } else if (word == "+attack") {
      act.buttons |= gc::kQ3ButtonAttack;
    } else if (word == "+button2") {
      act.buttons |= gc::kQ3ButtonUseHoldable;
    } else if (word == "+button3") {
      act.buttons |= gc::kQ3ButtonGesture;
    } else if (word == "kill") {
      act.kill = true;
    } else if (word == "weapon" && words >> act.weapon) {
      continue;
    } else {
      error = "'" + word + "' is nothing a figure is told here";
      return false;
    }
  }
  if (walking) {  // the walk key: half the push, and the button that says so
    act.buttons |= gc::kQ3ButtonWalking;
    act.forward = int8_t(act.forward / 127 * 64);
    act.right = int8_t(act.right / 127 * 64);
    act.up = int8_t(act.up / 127 * 64);
  }
  return true;
}

// What the rules had the figure doing at the kept frame.
struct Acted {
  int32_t legs = 0, torso = 0, move_dir = 0;  // the clips' numbers, their restart marks off
  float apart = 0;                            // from where the game's frame had him, units
};

// THE RULES' OWN PLAYER DOING `act`, A FRAME A COMMAND: the map started, the player set down
// looking the view's way, standing until `act.ms` before `at_ms`, then at it, a command every
// tick of the server's (one cut short so a command ends where he starts, the last so it ends on
// the frame). Every frame from the one before he starts is kept: what the rules hold then, and
// his figure from his own state. The last has him where the view does.
bool rules_acted(const ge::bsp::Map& map, const lm::View& v, int32_t at_ms, const Act& act,
                 std::vector<Stood>& frames, Acted& acted, std::string& error) {
  namespace gc = ge::classic;
  namespace sv = shooters_edge::server;
  const sv::RulesRunner rules = sv::q3_runner(sv::make_q3_server({}));
  rules.connect(0, "eye", false, false);
  sv::MapSpec spec;
  spec.name = v.map;
  spec.brushes = std::shared_ptr<const ge::bsp::Map>(std::shared_ptr<void>(), &map);
  sv::q3_of(rules)->game.set.game_type = act.game_type;
  sv::q3_of(rules)->game.set.team_arena = act.team_arena;
  if (!rules.start(spec, error)) return false;
  sv::Q3Server& s = *sv::q3_of(rules);
  sv::Q3Ent& player = s.game.ents[0];
  sv::Q3Client& seat = s.game.clients[0];
  if (seat.pers.connected != sv::Q3Connected::yes) {
    error = "the rules let no player in";
    return false;
  }
  const ge::shooter::Vec3f end{v.origin[0], v.origin[1], v.origin[2]};
  const ge::shooter::Vec3f at = act.placed ? act.from : end;
  sv::q3_unlink(s.game.space, player);
  gc::q3_put(seat.ps.origin, at);
  gc::q3_put(seat.ps.velocity, {});
  seat.ps.entity_flags ^= gc::kQ3EfTeleportBit;
  for (int32_t& turned : seat.ps.delta_angles) turned = 0;  // a command's angles are his view
  player.flags |= sv::kQ3FlNoTarget;
  gc::q3_player_to_entity(seat.ps, player.s, true);
  player.r.origin = at;
  sv::q3_link(s.game.space, player);
  if (act.knockback >= 0) s.game.set.knockback = act.knockback;
  if (!act.typed.empty()) s.game.set.cheats = true;
  for (const std::vector<std::string>& line : act.typed) {
    const std::vector<std::string_view> words(line.begin(), line.end());
    sv::q3_client_typed(s.game, 0, words);
  }

  gc::Q3Command cmd{};
  // Where he looks while he lives: a dead one's view is the rules' own.
  cmd.angles[0] = gc::q3_angle_to_short(act.turned ? act.pitch : v.eye.pitch) & 0xffff;
  cmd.angles[1] = gc::q3_angle_to_short(act.turned ? act.yaw : v.eye.yaw) & 0xffff;
  const int32_t tick = std::max(1, int32_t(std::lround(s.sv.set.mintic * 1000)));
  const int32_t seen = act.any ? at_ms - act.ms : at_ms;  // the first frame of it
  const int32_t let_go = seen + 912;                      // the trigger is let go here
  int32_t now = s.time_ms;
  if (seen - tick <= now) {
    error = "the figure would start before the rules' first frame";
    return false;
  }
  for (int32_t k = 0; k < act.frames_ahead; ++k) rules.frame(nullptr, 0);
  bool killed = false;
  const auto command_to = [&](int32_t to, bool acting) {
    rules.frame(nullptr, 0);
    const int32_t pitch = cmd.angles[0], yaw = cmd.angles[1];
    cmd = gc::Q3Command{};
    cmd.server_time = to;
    cmd.angles[0] = pitch, cmd.angles[1] = yaw;
    cmd.weapon = uint8_t(act.first_weapon != 0 ? act.first_weapon : seat.ps.weapon);
    if (acting) {
      cmd.forward_move = act.forward, cmd.right_move = act.right;
      cmd.up_move = act.up_let_go && to > seen + 88 ? int8_t(0) : act.up;
      cmd.buttons = to > let_go ? act.buttons & ~gc::kQ3ButtonAttack : act.buttons;
      if (act.weapon != 0) cmd.weapon = uint8_t(act.weapon);
      if (act.kill && !killed) {
        const std::string_view word = "kill";
        sv::q3_client_typed(s.game, 0, {&word, 1});
        killed = true;
      }
    }
    sv::q3_client_command_arrived(s.game, 0, cmd);
    now = to;
  };
  // What the rules' events leave to be seen, alive across the frames, and each entity's event
  // as last seen. The game's frames are taken with marks off while the figure is at it, so a
  // burst here leaves none either. What a dying player throws lands by the rules' dice, so it
  // is no part of a frame held to the game's.
  std::vector<cl::Q3LiveEffect> live;
  std::vector<int32_t> last_event(size_t(gc::kQ3MaxEntities), 0);
  bool any_kept = false;
  const auto kept = [&]() -> bool {
    Stood frame;
    frame.scene.time_ms = now;
    frame.scene.game_type = s.game.set.game_type;
    for (int32_t n = 1; n < gc::kQ3MaxEntities; ++n) {
      const sv::Q3Ent& e = s.game.ents[n];
      if (!e.in_use) {
        last_event[size_t(n)] = 0;
        continue;
      }
      const bool only_event = e.s.type >= gc::kQ3KindEvents;
      const int32_t mark = only_event ? e.s.type : e.s.event;
      if (mark != 0 && mark != last_event[size_t(n)] && any_kept) {
        cl::Q3EffectAsk left;
        left.event = only_event ? e.s.type - gc::kQ3KindEvents : e.s.event & ~gc::kQ3EventBits;
        left.parm = e.s.event_parm, left.weapon = e.s.weapon;
        left.client = e.s.client, left.other = e.s.other_entity, left.count = e.s.time;
        left.at = gc::q3_at(e.s.pos, now);
        left.far = {e.s.origin2[0], e.s.origin2[1], e.s.origin2[2]};
        left.viewer = 0;
        cl::q3_effects_start(left, now, live);
      }
      last_event[size_t(n)] = mark;
      if (!e.r.linked || (e.s.flags & gc::kQ3EfNoDraw) != 0 ||
          (e.r.sv_flags & sv::kQ3SvNoClient) != 0 || (e.flags & sv::kQ3FlDroppedItem) != 0)
        continue;
      if (e.s.solid != sv::kQ3SolidBrushModel) {
        cl::q3_scene_add(frame.scene, e.s);
        continue;
      }
      if (e.s.model <= 0 || size_t(e.s.model) >= map.models.size()) continue;
      cl::Placed mover;
      mover.entity = n;
      mover.modelindex = 1 + e.s.model;
      mover.origin = gc::q3_at(e.s.pos, now);
      mover.angles = gc::q3_at(e.s.apos, now);
      frame.movers.push_back(mover);
    }
    // His figure as a client makes it of his own state, every command.
    gc::Q3PlayerState own = seat.ps;
    gc::Q3EntityState body{};
    gc::q3_player_to_entity(own, body, true);
    const size_t before = frame.scene.figures.size();
    cl::q3_scene_add(frame.scene, body);
    if (frame.scene.figures.size() == before) return false;
    // Seen from behind, he is a figure like any other.
    std::rotate(frame.scene.figures.begin(), frame.scene.figures.end() - 1,
                frame.scene.figures.end());
    frame.scene.figures.front().own = false;
    cl::q3_effects_show(live, now, frame.scene);
    cl::q3_scene_lines(frame.scene);  // a held bolt, a shotgun's pellets
    if (!act.marks)
      for (cl::Q3SceneEffect& effect : frame.scene.effects) effect.mark = cl::Q3Mark::none;
    any_kept = true;
    frames.push_back(std::move(frame));
    return true;
  };
  while (now + tick <= seen - tick) command_to(now + tick, false);
  if (now < seen - tick) command_to(seen - tick, false);
  bool made = kept();
  while (made && now < at_ms) {
    command_to(std::min(now + tick, at_ms), true);
    made = kept();
  }
  if (!made) {
    error = "the player's own state made no figure";
    return false;
  }
  cl::Q3SceneFigure& last = frames.back().scene.figures.front();
  acted.legs = seat.ps.legs_anim & ~gc::kQ3AnimToggle;
  acted.torso = seat.ps.torso_anim & ~gc::kQ3AnimToggle;
  acted.move_dir = seat.ps.movement_dir;
  acted.apart = ge::shooter::length(last.origin - end);
  last.origin = end;

  return true;
}

// THE WINDOW'S CLOCKS OVER FRAMES IT WILL DRAW. The drawer keeps a clock for each part of a
// figure and starts a part's new clip only when the frame that part was coming to has shown, so
// how far into its clip a part is in the last frame hangs on every frame drawn before it. This
// runs those clocks as the drawer does: over copies of the first frame at each of `before`,
// then over `frames` in turn.
ge::classic::Q3FigureMemory clocks_over(const ge::classic::Q3AnimTable& table,
                                        const std::vector<Stood>& frames,
                                        const std::vector<int32_t>& before) {
  namespace gc = ge::classic;
  const auto one_turn = [](float degrees) {
    return float(int32_t(double(degrees) * (65536.0 / 360.0)) & 65535) * (360.0f / 65536.0f);
  };
  gc::Q3FigureMemory memory;
  int32_t seen = 0;
  bool known = false;
  const auto drawn = [&](const Stood& frame, int32_t now) {
    gc::Q3FigureInput in = frame.scene.figures.front().pose;
    in.now_ms = now;
    in.frame_ms = known ? std::clamp(now - seen, 0, 1000) : 0;
    if (!known) {
      gc::q3_reset_part(table, memory.legs, in.legs_anim, now);
      gc::q3_reset_part(table, memory.torso, in.torso_anim, now);
      memory.legs_yaw.angle = memory.torso_yaw.angle = one_turn(in.view[1]);
      memory.torso_pitch.angle = one_turn(in.view[0]);
    }
    known = true;
    seen = now;
    gc::q3_pose_figure(table, in, memory);
  };
  for (const int32_t t : before) drawn(frames.front(), t);
  for (const Stood& frame : frames) drawn(frame, frame.scene.time_ms);
  return memory;
}

// How far ahead of `asked` a part is in its clip at `at_ms`, ms: a clip that goes round by its
// round, one that has run out as run out, one of a single frame never.
int32_t ahead_in_clip(const ge::classic::Q3AnimTable& table, const ge::classic::Q3PartClock& part,
                      int32_t at_ms, int32_t asked) {
  const int32_t which = part.playing & ~ge::classic::kQ3AnimToggle;
  if (asked <= 0 || which < 0 || which >= ge::classic::kQ3AnimCount) return 0;
  const ge::classic::Q3Clip& clip = table.clips[size_t(which)];
  const int32_t in = at_ms - (part.clip_from - clip.lead_ms);
  if (clip.repeat > 0) {
    const int32_t round = clip.repeat * clip.frame_ms;
    if (round <= clip.frame_ms) return 0;
    const int32_t past = ((in - asked) % round + round) % round;
    return past > round / 2 ? past - round : past;
  }
  if (clip.count <= 1) return 0;
  // Its last frame is all it shows from the moment that frame is reached.
  const int32_t whole = (clip.count - 1) * clip.frame_ms + clip.lead_ms;
  return std::min(in, whole) - std::min(asked, whole);
}

// When the standing frames in front of `frames` are drawn, the last of them `back` ms and a
// little more before the first: a frame of the standing clip apart, three of them at least.
std::vector<int32_t> stood_before(const ge::classic::Q3AnimTable& table,
                                  const std::vector<Stood>& frames, int32_t back, int32_t* round) {
  namespace gc = ge::classic;
  const int32_t rests = frames.front().scene.figures.front().pose.legs_anim & ~gc::kQ3AnimToggle;
  const gc::Q3Clip& clip = table.clips[size_t(std::clamp(rests, 0, gc::kQ3AnimCount - 1))];
  const int32_t apart = std::max(clip.frame_ms, 10);
  *round = std::max(apart, clip.repeat * clip.frame_ms);
  const int32_t first = frames.front().scene.time_ms;
  std::vector<int32_t> times;
  for (int32_t t = first - 3 * apart - back; t < first; t += apart) times.push_back(t);
  return times;
}

// What a figure's timing came to.
struct Timed {
  int32_t act_ms = 0;                       // how long it was at it
  int32_t back = 0;                         // the standing frames' place
  int32_t legs_ahead = 0, torso_ahead = 0;  // of what was asked, ms
  int32_t tries = 0;
  int32_t frames_ahead = 0;  // `Act::frames_ahead` as it was played
};

// THE FIGURE PLAYED SO ITS PARTS ARE WHERE THE GAME'S FRAME HAD THEM. The game's frame says
// which clips play and (by the look lab's fit) how far into each the parts were; when the
// figure began is known only roughly. So the rules play it, the window's clocks are run over
// the frames with the standing frames in front tried a millisecond apart through a round of
// the standing clip, and how long he has been at it is put right by what is still ahead or
// behind: by the torso when its clip tells (it starts a clip the frame it hears of it), else
// by the legs. Where a part waits on something the rules do on their own frames (a rocket's
// burst kills him), that still leaves the two parts apart, and the rules' frames are moved
// against his commands a host frame at a time until they are not (`Act::frames_ahead`).
// `frames` ends as every frame the window draws, the kept one last.
//
// What this cannot give back is the length of each command the game's player sent: the rules
// round a player's speed to whole units after every command, so a figure gaining speed in the
// air is a few units a second faster or slower by the commands' lengths alone, and leans by it.
bool rules_timed(const ge::bsp::Map& map, const ge::classic::Q3AnimTable& table, const lm::View& v,
                 int32_t at_ms, Act act, std::vector<Stood>& frames, Acted& acted, Timed& timed,
                 std::string& error) {
  namespace gc = ge::classic;
  constexpr int kTries = 8;
  std::vector<int32_t> before;
  // One run of `ms` at it, the standing frames placed as well as they can be.
  const auto played = [&](int32_t ms, std::vector<Stood>& out, Acted& did, Timed& when,
                          std::vector<int32_t>& stood) {
    Act now = act;
    now.ms = ms;
    out.clear();
    if (!rules_acted(map, v, at_ms, now, out, did, error)) return false;
    int32_t round = 0;
    stood_before(table, out, 0, &round);
    int32_t best = -1;
    for (int32_t back = 0; back < round; ++back) {
      const std::vector<int32_t> times = stood_before(table, out, back, &round);
      const gc::Q3FigureMemory clocks = clocks_over(table, out, times);
      const int32_t legs = ahead_in_clip(table, clocks.legs, at_ms, act.legs_ms);
      const int32_t torso = ahead_in_clip(table, clocks.torso, at_ms, act.torso_ms);
      const int32_t off = std::abs(legs) + std::abs(torso);
      if (best >= 0 && off >= best) continue;
      best = off;
      stood = times;
      when.back = back;
      when.legs_ahead = legs;
      when.torso_ahead = torso;
      if (off == 0) break;
    }
    when.act_ms = ms;
    return true;
  };
  // Four host frames are a rules frame and a little more: every place the two can stand.
  constexpr int32_t kAhead = 4;
  const int32_t nominal = act.ms;
  int32_t best = -1, best_ms = nominal, tries = 0;
  for (int32_t ahead = 0; ahead < kAhead; ++ahead) {
    Timed when;
    act.frames_ahead = ahead;
    act.ms = nominal;
    for (int k = 1;; ++k) {
      ++tries;
      if (!played(act.ms, frames, acted, when, before)) return false;
      const int32_t wrong = when.torso_ahead != 0 ? when.torso_ahead : when.legs_ahead;
      if (!act.any || wrong == 0 || k == kTries) break;
      act.ms = std::max(1, act.ms - wrong);
    }
    const int32_t off = std::abs(when.legs_ahead) + std::abs(when.torso_ahead);
    if (best < 0 || off < best) {
      best = off;
      best_ms = act.ms;
      timed = when;
      timed.frames_ahead = ahead;
    }
    if (best == 0 || !act.any) break;
  }
  if (act.frames_ahead != timed.frames_ahead || act.ms != best_ms) {
    act.frames_ahead = timed.frames_ahead;
    Timed again;
    if (!played(best_ms, frames, acted, again, before)) return false;
  }
  timed.tries = tries;
  std::vector<Stood> stood;
  for (const int32_t t : before) {
    stood.push_back(frames.front());
    stood.back().scene.time_ms = t;
  }
  frames.insert(frames.begin(), stood.begin(), stood.end());
  return true;
}

struct LookRun {
  const char* id;     // the shot's suffix and the metrics' prefix
  const char* word;   // the look's name: classic is vid_classic 1
  const char* title;  // in a caption
};
// The shared effects run over a figure's frames as the window runs them over a recording's
// (demo_fx.hpp): each frame's shots, hits and blasts taken off its scene and stepped.
struct SharedFx {
  SharedFx(const cl::SearchPath& files, const shooters_edge::look::Picture& look) {
    state.on = cl::fx_switches(look);
    std::vector<std::string> faults;
    cl::load_effects(files, book, faults);
    state.book = &book;
    cl::read_fx_palette(files, state.palette);
    state.palettes = cl::read_both_palettes(files);
    stream.module = cl::client_module("q3");
  }
  void step(const cl::Q3Scene& scene, const cl::LoadedMap* map, const cl::WorldModels& models,
            const ge::render::FrameView& view, double dt, cl::FxFrame& out) {
    shots.missiles.clear();
    cl::q3_scene_fx(scene, shots);
    state.models = &models;
    cl::demo_fx_scene(stream, shots, map, view, taken);
    cl::step_fx(taken, state, view.time_s, dt, out);
  }
  cl::DemoState stream;
  cl::DemoFx shots;
  cl::FxScene taken;
  cl::FxState state;
  ge::particles::Book book;
};

constexpr LookRun kLooks[2] = {{"classic", "classic", "THE CLASSIC PICTURE (QUALITY 0)"},
                               {"modern", "modern", "THE MODERN LOOK"}};

void run(gl::Lab& lab) {
  const std::string basedir = lab.arg("basedir");
  const std::string orig = lab.arg("orig");
  const std::string looks = lab.arg("look");
  std::string map_name = lab.arg("map");
  const auto w = uint32_t(lab.arg_num("width")), h = uint32_t(lab.arg_num("height"));
  const cc::Profile* content = cc::find_profile("q3");
  cl::SearchPath files, own;  // `own`: the game's files with none of the remix's under them
  cl::RemixFiles remix;
  std::string error;
  bool mounted = content != nullptr;
  if (mounted && basedir.empty()) {
    const auto set = cc::q3_set_fixture(error);
    mounted =
        !set.empty() && cc::add_archive(files, "pak0.pk3", ge::vfs::write_stored_zip(set), error);
    map_name = cc::kFixtureMap;
  } else if (mounted) {
    const std::string& game = lab.arg("game");
    mounted = cc::open_game_dir(basedir, game.empty() ? std::string(content->base_dir) : game,
                                files, error, *content);
  }
  // `--remix=<install>` with `--remix-game`: classic remix on, that install the other game's,
  // its files under this game's, and the staged figures and shots firing its weapons from the
  // slots (the server's `sv_wear`): drawn as their own.
  const shooters_edge::server::Q3Wear* wear = nullptr;
  if (mounted && !lab.arg("remix").empty() && !basedir.empty()) {
    cl::RemixState state;
    state.on = true;
    state.other = lab.arg("remix-game");
    state.other_basedir = lab.arg("remix");
    const std::string& game = lab.arg("game");
    mounted = cl::open_remix(remix, state, "q3", basedir,
                             game.empty() ? std::string(content->base_dir) : game, error);
    own = std::move(files);
    files = remix.files;
    wear = shooters_edge::server::q3_wear(state.other);
  } else if (lab.arg("remix-game") == ge::classic::kOwnThings) {
    wear = shooters_edge::server::q3_wear(ge::classic::kOwnThings);
  }
  if (!mounted) {
    lab.fail("se-q3-world: the files did not mount: " + error,
             "next: point --basedir at the folder that holds the game's own folder of packs");
    return;
  }

  std::vector<lm::View> views;
  if (!orig.empty()) {
    views = lm::views_of(lab, orig, map_name, kStandingEye);
    if (views.empty()) {
      lab.fail("se-q3-world: " + orig + " holds no view" +
                   (map_name.empty() ? std::string() : " of " + map_name),
               "next: write them with porting/parity/q3-look/shots.sh, or drop --map");
      return;
    }
    map_name = views.front().map;  // one map a run
    std::erase_if(views, [&](const lm::View& v) { return v.map != map_name; });
  }
  if (map_name.empty()) {
    lab.fail("se-q3-world: no map named", "next: pass --map=<name> (q3dm1), or --orig=<folder>");
    return;
  }
  const std::unique_ptr<cl::LoadedMap> map =
      remix.state.on ? cl::load_remixed_map(own, map_name, &remix, error)  // read as its game's
                     : cl::load_named_map(files, map_name, error);
  if (!map) {
    lab.fail("se-q3-world: " + error, "next: name a map the install holds (--map=q3dm1)");
    return;
  }
  if (map->bsp.map.family != ge::bsp::Family::v46) {
    lab.fail("se-q3-world: " + map_name + " is not a Quake III Arena map",
             "next: name one of the game's own maps (--map=q3dm1)");
    return;
  }
  if (!lab.arg("eyes").empty()) {
    // `--eyes=x,y,z,yaw,pitch;...`: the eye itself, the map's units, pitch > 0 down.
    std::istringstream each(lab.arg("eyes"));
    for (std::string one; std::getline(each, one, ';');) {
      lm::View v;
      double n[5] = {};
      if (std::sscanf(one.c_str(), "%lf,%lf,%lf,%lf,%lf", &n[0], &n[1], &n[2], &n[3], &n[4]) < 4) {
        lab.fail("se-q3-world: --eyes: cannot read " + one, "next: x,y,z,yaw,pitch;...");
        return;
      }
      v.map = map_name;
      v.id = map_name + "-eye-" + std::to_string(views.size());
      for (int k = 0; k < 3; ++k) v.eye.eye[k] = v.origin[k] = float(n[k]);
      v.origin[2] -= kStandingEye;  // the staged figures stand on the same floor
      v.eye_height = kStandingEye;
      v.eye.yaw = float(n[3]);
      v.eye.pitch = float(n[4]);
      views.push_back(std::move(v));
    }
  }
  if (views.empty())
    views = lm::starts_of(map->bsp.map, map_name, int(lab.arg_num("views")), kStandingEye);
  // `--pitch`: every view looks this far down (degrees), for the own body below the eye.
  if (!lab.arg("pitch").empty())
    for (lm::View& v : views) v.eye.pitch = float(lab.arg_num("pitch"));
  const double seconds = lab.arg_num("time");
  const std::string swaps = lab.arg("swaps");
  // A figure doing something in the game: the rules' own player, seen from behind.
  const std::string acting = lab.arg("figure");
  // A figure's whole line names its head, side and team too (james/default|*james/default|red|
  // Stroggs); its body's name alone wears the default skin.
  const std::string acting_line =
      acting.find('/') != std::string::npos ? acting : acting + "/default";
  const std::string acting_body = cc::q3_figure_ask_of(acting_line).model;
  Act act;
  ge::classic::Q3AnimTable clips;
  if (!acting.empty()) {
    if (!act_of(lab.arg("act"), act, error)) {
      lab.fail("se-q3-world: --act: " + error,
               "next: +forward, +back, +moveleft, +moveright, +moveup, +movedown, +speed, "
               "+button3, +attack, weapon <n> or kill, a ; between them");
      return;
    }
    act.ms = int32_t(lab.arg_num("act-ms"));
    act.marks = lab.arg_num("shared") != 0;
    act.game_type = int32_t(lab.arg_num("gametype"));
    act.team_arena = shooters_edge::net::q3_team_arena_folder(lab.arg("game"));
    act.legs_ms = int32_t(lab.arg_num("legs-ms"));
    act.torso_ms = int32_t(lab.arg_num("torso-ms"));
    if (!cc::open_q3_anim_table(files, acting_body, clips, error)) {
      lab.fail("se-q3-world: --figure=" + acting + " has no table of clips: " + error,
               "next: name a figure the files hold (--figure=sarge)");
      return;
    }
    float from[5];
    const int given = std::sscanf(lab.arg("from").c_str(), "%f %f %f %f %f", &from[0], &from[1],
                                  &from[2], &from[3], &from[4]);
    if (given >= 3) {
      act.placed = true;
      act.from = {from[0], from[1], from[2]};
    }
    if (given == 5) {
      act.turned = true;
      act.pitch = from[3], act.yaw = from[4];
    }
    const auto range = float(lab.arg_num("third-range")), angle = float(lab.arg_num("third-angle"));
    for (lm::View& v : views)
      lm::third_person_view(v.origin, v.eye.pitch, v.eye.yaw, range, angle,
                            v.original.width != 0 ? v.eye.eye : nullptr, &v.figure_eye,
                            v.eye_height, v.dead);
  }
  const bool things = acting.empty() && lab.arg_num("things") != 0;
  const bool shells = things && lab.arg_num("things") >= 3;
  const bool effects = things && lab.arg_num("things") == 2;
  // `--body=1` (with --things=3): the viewer's own body below the eye (v_body).
  const bool own_body = lab.arg_num("body") != 0;
  // The figures the staged scene shows, as a match names them: the second wears the first's
  // look when the files hold none of its own.
  const std::vector<std::string> figures =
      acting.empty() ? std::vector<std::string>{"sarge/default", "visor/default"}
                     : std::vector<std::string>{acting_line};
  const std::vector<std::string> figure_names = acting.empty()
                                                    ? std::vector<std::string>{"sarge", "visor"}
                                                    : std::vector<std::string>{acting_line};
  const std::vector<std::string> figure_skins(figure_names.size());

  // What the game's rules hold at each view's moment; a map they cannot play stays at rest.
  std::vector<Stood> stood(views.size());
  // With a figure acting: every frame of each view from the one before it starts.
  std::vector<std::vector<Stood>> played(views.size());
  std::vector<Acted> acted(views.size());
  std::vector<Timed> timed(views.size());
  bool by_rules = lab.arg_num("rules") != 0 || !acting.empty();
  // Doors and lifts named to the world and stood nowhere are left out of it.
  const bool bare = !by_rules && lab.arg_num("movers") == 0;
  for (size_t k = 0; by_rules && k < views.size(); ++k) {
    const double at_s = seconds > 0 ? seconds : views[k].eye.seconds;
    if (!acting.empty()) {
      if (rules_timed(map->bsp.map, clips, views[k], int32_t(at_s * 1000), act, played[k], acted[k],
                      timed[k], error)) {
        stood[k] = played[k].back();
        played[k].pop_back();
        continue;
      }
      lab.fail("se-q3-world: the game's rules did not play " + views[k].id + ": " + error,
               "next: read the reason; a map the rules cannot start has no figure to act in it");
      return;
    }
    if (rules_stood(map->bsp.map, views[k], int32_t(at_s * 1000), int32_t(lab.arg_num("gametype")),
                    shooters_edge::net::q3_team_arena_folder(lab.arg("game")), stood[k], error))
      continue;
    lab.note("The game's rules did not stand " + views[k].id + " (" + error +
             "): the map's doors and lifts are drawn at rest.");
    by_rules = false;
  }
  for (size_t k = 0; by_rules && k < views.size(); ++k) {
    if (lm::stage_arena(lab.arg("arena"), stood[k].scene, error)) continue;
    lab.fail("se-q3-world: --arena: " + error, "next: stage them with --figure, as blast:1200");
    return;
  }
  const std::vector<std::string> names = inline_names(map->bsp.map, map_name);

  std::vector<const LookRun*> runs;
  for (const LookRun& l : kLooks)
    if (looks == "both" || looks == l.word) runs.push_back(&l);
  if (runs.empty()) {
    lab.fail("se-q3-world: --look=" + looks + " names no look",
             "next: pass --look=classic, --look=modern or --look=both");
    return;
  }

  auto device = ge::gpu::create_device({.label = "se-q3-world", .validation = 1});
  if (!device) {
    if (ls::gpu_required())
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    lab.note("No GPU adapter on this machine: no pictures.");
    // The same shots in the same order as the device draws them: the digest hashes their ids.
    for (const LookRun* l : runs)
      for (const lm::View& v : views) {
        const std::string id = v.id + "-" + l->id;
        ls::placeholders(lab, {id.c_str()});
      }
    ls::checked(lab, 0, 0);
    return;
  }
  ge::gpu::Device& d = *device;
  ge::gpu::Target out = ge::gpu::create_target(d, "se-q3-world.final", w, h);

  gl::LabTable scores{"Each view's classic picture against the game's own frame",
                      {"view", "within 4 levels, %", "within 16 levels, %", "mean difference"},
                      {}};
  double worst = 100;
  double lit_classic = 0, lit_modern = 0;  // each look's mean level, with the things staged
  cl::Q3HudArt border_art;                 // the view's border, when --viewsize shrinks it
  border_art.files = &files;
  for (const LookRun* l : runs) {
    const std::string pre = std::string(l->id) + ".";
    shooters_edge::look::Picture picture;
    picture.classic = std::string_view(l->word) == "classic";
    // `--viewsize=80`: Quake III Arena's cg_viewsize, the view drawn smaller with its border.
    const int share = std::clamp(
        lab.arg("viewsize").empty() ? 100 : std::atoi(lab.arg("viewsize").c_str()), 30, 100);
    picture.view_size = share;
    // `--view-box="10 158 420 312"`: the view in a part of the screen, as a page asks for it.
    if (std::istringstream box(lab.arg("view-box")); !lab.arg("view-box").empty())
      box >> picture.view_box.x >> picture.view_box.y >> picture.view_box.w >> picture.view_box.h;
    picture.all_figures = lab.arg("remix-figures");  // classic remix's cr_player
    picture.own_things = lab.arg("remix-game") == ge::classic::kOwnThings;  // cr_items se
    // `--cvars="r_quality 5"`: the modern look's picture as the console sets it.
    ge::console::Console con;
    if (l == &kLooks[1]) {
      shooters_edge::look::add_picture_cvars(con, picture);
      shooters_edge::menu::add_quality(con);
      con.execute(lab.arg("cvars"));
      con.execute(lab.cvars());
    }
    // `--fx="cg_marks 0"`: the player's effect settings, in either look, and the map picture's
    // own (`r_drawworld 0`: its cheats allowed here).
    ge::console::Console said;
    said.cvars().set("sv_cheats", "1", ge::console::Source::code);
    cl::add_q3_fx_cvars(said.cvars(), picture.q3fx);
    ge::classic::add_gen3_map_cvars(said.cvars(), picture.q3fx);
    ge::classic::add_carrier_cvar(said.cvars(), picture.overhead);  // r_carrier_mark
    // The classic look is classic mode: what it holds (r_fire_speed) is at the original's.
    if (l == &kLooks[0]) ge::classic::hold_classic_mode(said.cvars(), true);
    said.execute(lab.arg("fx"));
    // `--shared=1`: the shared effects run over a figure's frames in the modern look, as in the
    // window. Without it, the game's own rockets, blasts, hits, blood, cases, muzzle and teleport
    // flashes: no shared effects loop runs to draw the enhanced ones (r_trails, r_explosions,
    // r_hits, r_blood, r_shells, r_muzzleflash_smoke, r_warps, r_decals' glowing melts, r_respawns'
    // holograms, r_beams' bolt, r_bubbles' bubbles) in their place, whatever the console above set;
    // nor the maps' own flares (r_flares), which go with the look asked for, not the world's.
    const bool shared = act.marks && l == &kLooks[1];
    if (!shared)
      picture.ce.trails = picture.ce.explosions = picture.ce.hits = picture.ce.blood =
          picture.ce.shells = picture.ce.muzzles = picture.ce.warps = picture.ce.decals =
              picture.ce.respawns = picture.ce.beams = picture.ce.bubbles = false;
    picture.ce.flares = false;
    const auto began = std::chrono::steady_clock::now();
    cl::ModelLoad models;
    if (things || !acting.empty()) models.figures = figures;
    if (by_rules || bare || cl::q3_worn_fx(wear)) models.names = names;
    if (by_rules && !stood.empty()) models.listed = stood.back().models;
    const auto tracer = std::make_unique<ge::bsp::BrushTracer>(map->bsp.map);
    cl::own_maps_at_once(true);  // a player's textures drawn whole in the first picture
    cl::WorldDrawPtr world =
        cl::create_world_draw(d, files, *map, w, h, wgpu::TextureFormat::RGBA8Unorm, picture, {},
                              error, models, cl::q3_adapter());
    if (!world) {
      std::string what = "se-q3-world: no world of ";
      what.append(map_name).append(" in the ").append(l->word).append(" look: ").append(error);
      lab.fail(what,
               "Read the gpu: lines above (games/shooters_edge/client/world/world_materials.cpp). "
               "Skill: render.");
      return;
    }
    // `--loaded="fog 0.03 0.4 0.4 0.4"`: typed once the map stands, so the fog is the player's.
    if (l == &kLooks[1]) con.execute(lab.arg("loaded"));
    lab.metric(pre + "world-made",
               std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count(), "s",
               Det::measured);
    double level = 0;
    int drawn = 0;
    for (const lm::View& v : views) {
      const std::string id = v.id + "-" + l->id;
      if (!lab.wants(id)) continue;
      const double at_s = seconds > 0 ? seconds : v.eye.seconds;
      cl::OwnBodyCut body;
      const ge::render::FrameView view = frame_view(acting.empty() ? v.eye : v.figure_eye, at_s,
                                                    shells && own_body ? &body : nullptr);
      const int32_t first = 1 + 4 * int32_t(&v - views.data());
      const Stood& held = stood[size_t(&v - views.data())];
      cl::Q3Scene scene = things ? staged(map->bsp.map, v, int32_t(at_s * 1000), first, 0,
                                          effects ? tracer.get() : nullptr, shells)
                                 : held.scene;
      scene.wear = wear;
      cl::FxFrame fx;
      fx.body = body;
      // The swaps asked for, else those the rules made.
      fx.material_swaps = !swaps.empty() || !by_rules ? std::string_view(swaps) : held.swaps;
      if (by_rules) fx.models = held.movers;
      if (things || !acting.empty()) {
        fx.q3_figures = figure_names;
        fx.q3_skins = figure_skins;
      }
      ge::ui::DrawList overlay;
      overlay.begin(int(w), int(h));
      cl::draw_q3_view_border(overlay, border_art, share, int(w), int(h));
      // A figure acting: every frame the rules played before the kept one, so the window's own
      // clock has run its clips from where the rules started them.
      SharedFx effects_of(files, picture);
      effects_of.stream.models.assign(models.names.begin(), models.names.end());
      const auto share_fx = [&](const cl::Q3Scene& s, const ge::render::FrameView& seen,
                                double dt) {
        if (shared || cl::q3_worn_fx(wear))
          effects_of.step(s, map.get(), cl::world_models(*world), seen, dt, fx);
      };
      for (const Stood& before : played[size_t(&v - views.data())]) {
        ge::render::FrameView seen = view;
        seen.time_s = double(before.scene.time_ms) * 0.001;
        share_fx(before.scene, seen, 0.013);
        fx.models = before.movers;
        fx.q3 = &before.scene;
        cl::draw_world(d, *world, seen, fx, nullptr, 0.013, overlay, out.view);
        // `--film=1`: every other frame of the act kept whole, to make a video of.
        const auto k = size_t(&before - played[size_t(&v - views.data())].data());
        if (lab.arg_num("film") != 0 && k % 2 == 0) {
          const ge::gpu::Image f = ge::gpu::read_now(d, out);
          lab.attach(id + "-" + std::to_string(1000 + k / 2).substr(1) + ".png",
                     gl::encode_png(gl::Picture{int(f.width), int(f.height), f.rgba}),
                     Det::measured);
        }
      }
      if (by_rules) {
        share_fx(scene, view, 0.013);
        fx.models = held.movers;
      }
      // The frames before it: a tenth of a second apart while only a burst body's pieces fly,
      // a twentieth from when the shots strike. What a missile or a piece leaves behind it is
      // made as it flies.
      const bool worn = cl::q3_worn_fx(wear);  // the shared effects' in every look
      for (int32_t lead = kBurstMs; (effects || shells) && lead > 0;
           lead -= lead > 300 ? 100 : 50) {
        cl::Q3Scene before = staged(map->bsp.map, v, int32_t(at_s * 1000), first, lead,
                                    effects ? tracer.get() : nullptr, shells);
        before.wear = wear;
        fx.q3 = &before;
        ge::render::FrameView earlier = view;
        earlier.time_s = at_s - double(lead) * 0.001;
        if (worn) effects_of.step(before, map.get(), cl::world_models(*world), earlier, 0.05, fx);
        cl::draw_world(d, *world, earlier, fx, nullptr, 1.0 / 20, overlay, out.view);
      }
      if (things && worn)
        effects_of.step(scene, map.get(), cl::world_models(*world), view, 0.05, fx);
      if (things || by_rules || bare) fx.q3 = &scene;
      for (const cl::Q3SceneFigure& figure : scene.figures) {  // what the window's step hands on
        cl::Placed at;
        at.origin = figure.origin;
        if (figure.own)
          fx.self = at, fx.has_self = true;
        else
          fx.game_bodies.push_back(at);
      }
      // Twice: the modern frame's history (its exposure, its temporal filter) settles on the eye.
      // --settle: the frames before, for what a view gathers over many (the panes' kept rooms).
      for (int left = l == &kLooks[0] ? 0 : int(lab.arg_num("settle")); left > 0; --left) {
        ge::render::FrameView earlier = view;
        earlier.time_s = at_s - double(left) / 30;
        cl::draw_world(d, *world, earlier, fx, nullptr, 1.0 / 30, overlay, out.view);
      }
      for (int pass = 0; pass < (l == &kLooks[0] ? 1 : 2); ++pass)
        cl::draw_world(d, *world, view, fx, nullptr, 1.0 / 60, overlay, out.view);
      ge::gpu::Image img = ge::gpu::read_now(d, out);
      const gl::Picture ours{int(img.width), int(img.height), std::move(img.rgba)};
      level += lm::brightness(ours);
      ++drawn;
      // The look crossed under the world (`r_quality` typed across 0 in the console): the window
      // is asked to make the world again, and the frame stays in the look the world was read
      // for until it has. Another game's map (classic remix) is never read for the classic look.
      if (drawn == 1 && map->from_game.empty()) {
        // Compared crisp: edges smoothed over time still settle from frame to frame, and that
        // drift is not the look's.
        const int smooth = std::exchange(picture.scale_smooth, 0);
        cl::draw_world(d, *world, view, fx, nullptr, 1.0 / 60, overlay, out.view);
        ge::gpu::Image still = ge::gpu::read_now(d, out);
        const gl::Picture crisp{int(still.width), int(still.height), std::move(still.rgba)};
        picture.classic = std::string_view(kLooks[l == &kLooks[0] ? 1 : 0].word) == "classic";
        cl::ReloadWatch watch;
        const bool early = cl::world_reload_due(watch, world.get(), false, false, 0);
        const bool loading =
            cl::world_reload_due(watch, world.get(), true, false, cl::kReloadSettle);
        const bool asked =
            !early && !loading &&
            cl::world_reload_due(watch, world.get(), false, false, cl::kReloadSettle);
        cl::draw_world(d, *world, view, fx, nullptr, 1.0 / 60, overlay, out.view);
        ge::gpu::Image again = ge::gpu::read_now(d, out);
        picture.classic = std::string_view(l->word) == "classic";
        picture.scale_smooth = smooth;
        const gl::Picture crossed{int(again.width), int(again.height), std::move(again.rgba)};
        double kept = 0, loose = 0, off = 0;
        lm::parted(crisp, crossed, &kept, &loose, &off);
        lab.metric(pre + "look-crossed.asked", asked ? 1 : 0, "0 or 1", Det::measured);
        lab.metric(pre + "look-crossed.within-4", kept, "%", Det::measured);
        if (kept < 99) {  // what it fell to, beside the frame it should have stayed
          gl::Picture pair =
              gl::create_picture(ours.width * 2 + 30, ours.height + 30, {24, 26, 30});
          gl::draw_text(pair, 10, 8, "THE WORLD'S OWN LOOK", {236, 236, 236});
          gl::draw_text(pair, 20 + ours.width, 8, "THE LOOK CHANGED UNDER IT", {236, 236, 236});
          ls::paste(pair, crisp, 10, 22);
          ls::paste(pair, crossed, 20 + ours.width, 22);
          lab.shot({id + "-crossed",
                    v.id + ": THE LOOK CHANGED UNDER THE WORLD",
                    "Left the frame in the look the world was read for, right the next frame "
                    "with the other look asked for.",
                    "The two the same: the world keeps its look until it is made again.",
                    {}},
                   pair, Det::measured);
        }
        if (!asked || kept < 99)
          lab.fail("se-q3-world: with the look changed under a world read for the " +
                       std::string(l->word) + " look, " + ls::fixed(kept, 2) +
                       "% of the frame stayed as it was and the world was " +
                       (asked ? "" : "not ") + "asked for again",
                   "A Quake III map is read for one look: draw_world keeps that look and "
                   "world_reload_due asks the window for the other "
                   "(client/world/reload_watch.hpp). Skill: "
                   "render.");
      }
      // `r_skies` turned under a map with a sky of its own: on, the engine's sky stands behind the
      // sky faces; off, the map's materials play theirs; and back again is the frame it was.
      // Not under worn weapons, whose specks fly on from one draw to the next.
      if (drawn == 1 && l == &kLooks[1] && !worn && !map->bsp.map.surfaces.empty()) {
        // Against a frame drawn just before it, not `ours`: a haze settles over many frames
        // (q3dm15's lava), and that drift is not the setting's.
        const auto after_two = [&] {
          for (int pass = 0; pass < 2; ++pass)
            cl::draw_world(d, *world, view, fx, nullptr, 1.0 / 60, overlay, out.view);
          ge::gpu::Image i = ge::gpu::read_now(d, out);
          return gl::Picture{int(i.width), int(i.height), std::move(i.rgba)};
        };
        const int smooth = std::exchange(picture.scale_smooth, 0);  // crisp, as above
        const gl::Picture before = after_two();
        const bool was = std::exchange(picture.ce.skies, !picture.ce.skies);
        const gl::Picture other = after_two();
        picture.ce.skies = was;
        const gl::Picture back = after_two();
        picture.scale_smooth = smooth;
        double kept = 0, loose = 0, off = 0;
        lm::parted(before, other, &kept, &loose, &off);
        lab.metric(pre + "skies-turned.within-4", kept, "%", Det::measured);
        lm::parted(before, back, &kept, &loose, &off);
        lab.metric(pre + "skies-back.within-4", kept, "%", Det::measured);
        if (kept < 99)
          lab.fail(
              "se-q3-world: with r_skies turned " + std::string(was ? "off and on" : "on and off") +
                  " again only " + ls::fixed(kept, 2) + "% of the frame of " + map_name +
                  " is as it was",
              "draw_world asks for the engine's sky or the map's own each frame "
              "(materials_engine_sky, client/world/world_materials.hpp): nothing of the other may "
              "stay. Skill: render.");
      }
      const std::vector<std::pair<std::string, std::string>> inputs = {
          {"map", v.map},
          {"look", l->word},
          {"eye", ls::fixed(v.eye.eye[0], 1) + " " + ls::fixed(v.eye.eye[1], 1) + " " +
                      ls::fixed(v.eye.eye[2], 1)},
          {"angles", ls::fixed(v.eye.pitch, 1) + " " + ls::fixed(v.eye.yaw, 1)}};
      const bool scored =
          l == &kLooks[0] && v.original.width == ours.width && v.original.height == ours.height;
      if (!scored) {
        lab.shot({id, v.id + ": " + l->title,
                  "The window's own frame of the map from this eye, in this look.",
                  l == &kLooks[0]
                      ? "the map as the game's own renderer drew it: its light, its flames and "
                        "glows, its sky"
                      : "the same room under the engine's light, with its flames, glows, fog "
                        "and sky still there",
                  inputs},
                 ours, Det::measured);
        continue;
      }
      double within4 = 0, within16 = 0, mean = 0;
      const gl::Picture apart = lm::parted(v.original, ours, &within4, &within16, &mean);
      worst = std::min(worst, within4);
      scores.rows.push_back(
          {v.id, ls::fixed(within4, 2), ls::fixed(within16, 2), ls::fixed(mean, 2)});
      lab.metric(v.id + ".within-4", within4, "%", Det::measured);
      if (!acting.empty()) {
        const Acted& did = acted[size_t(&v - views.data())];
        lab.metric(v.id + ".legs-clip", did.legs, "clip", Det::measured);
        lab.metric(v.id + ".torso-clip", did.torso, "clip", Det::measured);
        lab.metric(v.id + ".move-dir", did.move_dir, "eighths", Det::measured);
        lab.metric(v.id + ".apart", double(did.apart), "units", Det::measured);
        const Timed& when = timed[size_t(&v - views.data())];
        lab.metric(v.id + ".act-ms", when.act_ms, "ms", Det::measured);
        lab.metric(v.id + ".legs-ahead", when.legs_ahead, "ms", Det::measured);
        lab.metric(v.id + ".torso-ahead", when.torso_ahead, "ms", Det::measured);
        lab.metric(v.id + ".timing-tries", when.tries, "count", Det::measured);
        lab.metric(v.id + ".frames-ahead", when.frames_ahead, "count", Det::measured);
      }
      gl::Picture sheet = gl::create_picture(ours.width * 3 + 40, ours.height + 30, {24, 26, 30});
      gl::draw_text(sheet, 10, 8, "THE GAME'S OWN FRAME", {236, 236, 236});
      gl::draw_text(sheet, 20 + ours.width, 8, "THE WINDOW'S", {236, 236, 236});
      gl::draw_text(sheet, 30 + ours.width * 2, 8,
                    "APART: BLACK WITHIN 4, AMBER WITHIN 16, RED BEYOND", {236, 236, 236});
      ls::paste(sheet, v.original, 10, 22);
      ls::paste(sheet, ours, 20 + ours.width, 22);
      ls::paste(sheet, apart, 30 + ours.width * 2, 22);
      lab.shot({id, v.id + ": " + ls::fixed(within4, 1) + "% WITHIN 4 LEVELS",
                "Left the game's own frame from this eye, middle the window's at quality 0, "
                "right where they part.",
                "The right pane black: every pixel within 4 levels of the game's.", inputs},
               sheet, Det::measured);
    }
    const cl::MaterialsStats stats = cl::world_materials_stats(*world);
    lab.metric(pre + "runs", stats.runs, "count", Det::measured);
    lab.metric(pre + "sky-faces", stats.sky_faces, "count", Det::measured);
    lab.metric(pre + "fog-passes", stats.fog_passes, "count", Det::measured);
    lab.metric(pre + "textures-played", stats.played, "count", Det::measured);
    lab.metric(pre + "own-sky", stats.own_sky ? 1 : 0, "0 or 1", Det::measured);
    lab.metric(pre + "own-sun", stats.own_sun ? 1 : 0, "0 or 1", Det::measured);
    lab.metric(pre + "portal", stats.portal ? 1 : 0, "0 or 1", Det::measured);
    lab.metric(pre + "looked-through", stats.looked_through ? 1 : 0, "0 or 1", Det::measured);
    if (things) {
      lab.metric(pre + "things", stats.things, "meshes", Det::measured);
      lab.metric(pre + "things-lights", stats.things_lights, "count", Det::measured);
      lab.metric(pre + "stood-in", cl::world_wants_figures(*world) ? 1 : 0, "0 or 1",
                 Det::measured);
    }
    if (drawn != 0) lab.metric(pre + "mean-level", level / drawn, "0..255", Det::measured);
    if (drawn != 0 && things)
      (std::string_view(l->word) == "classic" ? lit_classic : lit_modern) = level / drawn;
    if (drawn != 0 && level / drawn < 2)
      lab.fail("se-q3-world: the " + std::string(l->word) + " look of " + map_name +
                   " is black (mean level " + ls::fixed(level / drawn, 2) + ")",
               "Check that the world took the 46 branch (client/world/world_materials.cpp's "
               "read_materials) and what materials_stats counts. Skill: render.");
  }
  // The things' light in the modern look against the classic picture's: the frames' mean levels.
  if (lit_classic > 0 && lit_modern > 0) {
    const double share = 100 * lit_modern / lit_classic;
    lab.metric("things-lit.modern-of-classic", share, "%", Det::measured);
    const double apart = lab.arg_num("hold-lit");
    if (apart > 0 && std::abs(share - 100) > apart)
      lab.fail("se-q3-world: with the things staged the modern look of " + map_name + " is at " +
                   ls::fixed(share, 1) + "% of the classic picture's mean level, more than " +
                   ls::fixed(apart, 0) + "% apart",
               "The game's lights reach the modern frame through client/world/world_materials.cpp "
               "(kThingsLightBoost, things_light): compare a wall beside a rocket in both "
               "looks. Skill: render.");
  }
  if (!scores.rows.empty()) {
    lab.table(scores, Det::measured);
    lab.metric("worst.within-4", worst, "%", Det::measured);
    const double hold = lab.arg_num("hold");
    if (worst < hold)
      lab.fail("se-q3-world: a view of " + map_name + " holds " + ls::fixed(worst, 2) +
                   "% of its pixels within 4 levels of the game's frame, under " +
                   ls::fixed(hold, 0) + "%",
               "Open that view's sheet: the right pane shows where it parts. The same view in "
               "the q3-look lab tells the renderer's share from the window's. Skill: classic.");
  }
  ls::checked(lab, int(d.errors.load()), 0);
}

const gl::LabSpec kSpec{
    "se-q3-world",
    gl::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/client/world/world_materials.hpp",
    "render",
    "Does the window's own world frame draw a Quake III Arena map as the game drew it at quality "
    "0, and keep its flames, fog, mirrors and sky in the modern look?",
    {{"basedir", "", "the install: the folder holding the game's packs (none: a set built here)"},
     {"game", "", "a mod's folder of the install read over the game's own (missionpack)"},
     {"swaps", "",
      "map materials swapped as the rules send them, from=to:time@ each "
      "(textures/ctf2/redteam01=team_icon/pagans_red:0@); none: with --rules, the rules' own"},
     {"map", "", "the map drawn (q3dm1); with --orig, only that map's views"},
     {"remix", "",
      "classic remix: the other game's install (its base folder's parent), its files under this "
      "game's"},
     {"remix-game", "",
      "with --remix: the other game (q1, q2), whose weapons the staged figures and shots fire "
      "from the slots, drawn as their own; se, with no --remix: our own"},
     {"remix-figures", "",
      "with --remix: the other game's figure every player is drawn as (cr_player): q1 Quake's, "
      "male Quake II's"},
     {"orig", "", "a folder of the game's own frames: <name>.png and <name>.json a view"},
     {"views", "2", "without --orig: how many of the map's player starts are drawn from"},
     {"eyes", "", "eyes to draw from instead: x,y,z,yaw,pitch;... (map units, pitch > 0 down)"},
     {"look", "both", "classic, modern or both"},
     {"cvars", "", "the modern look's cvars, as the console takes them (r_quality 5)"},
     {"settle", "0", "frames drawn before each view in the modern look, for the panes' rooms"},
     {"loaded", "", "console commands the modern look runs once its world is made (fog ...)"},
     {"viewsize", "100", "the game's cg_viewsize: the view's share of the screen, 30..100"},
     {"view-box", "",
      "the view drawn in a part of the screen, as a game's page asks (x y w h, pixels)"},
     {"fx", "",
      "the player's effect and map picture settings in either look (cg_marks 0; r_nocurves 1)"},
     {"time", "0", "the clock the materials are played at, s (0: each view's own)"},
     {"pitch", "", "every view looks this far down, degrees (none: as the view has it)"},
     {"body", "0",
      "with --things=3: the viewer's own body seen below the eye, cut at the neck (v_body)"},
     {"things", "0",
      "1: a staged scene in each view (the map's items, two figures, a rocket); 2: its effects "
      "too (smoke, bursts, a rail, a bolt, blood, a teleport's flash, pellets); 3: the two "
      "figures alone near the eye, firing the shotgun and the machine gun, their shells thrown"},
     {"rules", "1",
      "1: the game's own rules run to each view's moment with a player stood at it, and the "
      "frame carries what they hold (doors, lifts and platforms where they are then; with "
      "--things=0 the map's items too); 0: the map alone, its doors and lifts at rest"},
     {"movers", "1",
      "with --rules=0: 0 leaves the map's doors, lifts and buttons out, as the original draws it "
      "with its entities off (r_drawentities 0)"},
     {"gametype", "0",
      "the game the rules play (g_gametype): 0 free for all, 4 capture the flag (a flag stands "
      "in no other)"},
     {"shared", "0",
      "with --figure: 1: the modern look's shared effects run over his frames, as in the window "
      "(the rounds' strikes, trails, bolts, cases and marks); 0: the game's own"},
     {"film", "0",
      "with --figure: 1: every other frame of the act kept whole, <view>-<look>-<n>.png, to make a "
      "video of (`--act-ms` how long)"},
     {"figure", "",
      "a figure doing something in the game (sarge), or a whole figure's line with its head, side "
      "and team (james/default|*james/default|red|Stroggs): the rules' own player, seen from the "
      "eye the game puts behind a figure; --orig then holds its third-person frames"},
     {"act", "",
      "with --figure: what it is told, in the game's words (+forward; +speed, kill); words "
      "before a | are given as it is set down (give rocket launcher; weapon 5 | +attack)"},
     {"arena", "",
      "with --figure: Team Arena's blasts at it, each how long before the frame (blast:1200, "
      "hit:300, juiced:4000, obelisk:200)"},
     {"act-ms", "0", "about how long it has been at it when the frame is taken, ms"},
     {"from", "",
      "where it is set down before it starts, x y z, and where it looks, pitch yaw (none: as the "
      "view has it; a dead figure's view tells neither)"},
     {"legs-ms", "0",
      "how far into its clip its legs are in the frame, ms (the q3-look lab's legs-played): "
      "frames of it standing are drawn before, and --act-ms is put right, until they are; 0: no "
      "matter"},
     {"torso-ms", "0", "the same for its torso (torso-played)"},
     {"third-range", "40", "with --figure: how far behind the figure the eye stands, units"},
     {"third-angle", "0", "with --figure: the eye swung round the figure, degrees"},
     {"hold", "0", "fail when a scored view is under this share within 4 levels, %"},
     {"hold-lit", "0",
      "with --things: fail when the modern look's mean level is this far from the classic's, %"},
     {"width", "640", "the frame's width, px"},
     {"height", "480", "the frame's height, px"}},
    "--width=160 --height=120 --views=1 --things=2",
    run};
GE_LAB(kSpec);

}  // namespace
