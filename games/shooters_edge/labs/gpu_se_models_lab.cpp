// LAB `se-models`: THE THINGS ON A MAP AS THE WINDOW DRAWS THEM. A map under the baseline mod as
// a listen server, its items dropped to the floor, then each kind of thing it placed seen from a
// little way off in both looks, drawn as the window draws them (client/world/world_draw.hpp with
// client/world/world_models.hpp): the ARMOUR, a HEALTH box, an AMMO box, a WEAPON lying about, a
// TORCH or a FLAME (static: the server forgot them), and the view from the spawn. Then the
// player WARPING (client/view/warps.hpp, client/effects/world_fx.hpp, labs/warp_film.hpp): blown in
// as ash from ahead of him at three moments, then crumbling into ash the wind takes at three; and
// the player with a rocket's glow beside him (the dynamic lights on the models). The armour and the
// weapon also COMING BACK (r_respawns): taken, then their last half second as a blue hologram
// filling in to solid.
//
// With `--pak` (a pack holding the map, its models and `gfx/palette.lmp`) it is the pack's own
// map (`--map`, default e1m1); without one, the fixture halls (kits/bsp) with the fixture
// model (kits/morph) under the names the mod asks for (`--models=iqm`: the test limb as a
// skeletal model instead, assets/iqm.hpp), so the loader and the passes run on any machine. The
// models loaded by kind and the things placed by kind are deterministic metrics; the pictures are
// measured (each adapter rasterises its own way).
//
// ge:summary Lab: the window's models on a map (armour, health, ammo, weapons, flames), both looks
// ge:keywords lab se-models world-models items armour health ammo weapons flames torches statics
// ge:keywords classic modern vid_classic pak warp spawn-effect teleport-effect dust ash iqm
// ge:keywords skeletal-model respawn-hologram r_respawns item-respawn
// ge:skill shooter render labs
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "assets/image.hpp"
#include "assets/iqm.hpp"
#include "assets/test_model.hpp"
#include "assets/tga.hpp"
#include "bsp/app/draw_data.hpp"
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "console/console.hpp"
#include "core/libm/libm.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/explosion_scene.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "morph/write.hpp"
#include "shooter/trace.hpp"
#include "shooters_edge/app/effects.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/client/world/world_models.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/games/q1/server/qc_world.hpp"
#include "shooters_edge/labs/gpu_se_models.hpp"
#include "shooters_edge/labs/warp_film.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "shooters_edge/server/rules_world.hpp"
#include "vfs/pak.hpp"

namespace {

namespace gl = ge::lab;
namespace cl = shooters_edge::client;
namespace sh = ge::shooter;
namespace br = ge::bsp;
namespace ba = ge::bsp::app;
namespace ls = ge::lab::liquid_scene;
namespace es = ge::lab::explosion_scene;
namespace lm = ge::core::libm;
namespace models_lab = shooters_edge::labs::models_lab;

ge::bsp::Entity entity(std::initializer_list<std::pair<std::string, std::string>> pairs) {
  ge::bsp::Entity e;
  for (const auto& p : pairs) e.pairs.push_back(p);
  return e;
}

// The halls with a thing of each kind on the floor, the fixture model under every name they
// ask for, and a palette of our own ramps, in a pack.
bool fixture_pack(bool skeletal, std::vector<uint8_t>& out, std::string& error) {
  br::Fixture f = br::sample_fixture();
  f.entities.push_back(
      entity({{"classname", "info_player_deathmatch"}, {"origin", "64 192 40"}, {"angle", "0"}}));
  f.entities.push_back(entity({{"classname", "item_armor2"}, {"origin", "160 160 24"}}));
  f.entities.push_back(entity({{"classname", "weapon_rocketlauncher"}, {"origin", "200 224 24"}}));
  f.entities.push_back(
      entity({{"classname", "light_flame_large_yellow"}, {"origin", "232 160 24"}}));
  std::vector<uint8_t> bsp;
  if (!br::write_bsp(f, br::Family::v29, &bsp, &error)) return false;
  // `--models=iqm`: the test limb as a skeletal model (a metre tall, 40 units) under every name,
  // its `skin` material's picture beside it, so the window's skeletal path draws in its place.
  const std::vector<uint8_t> model =
      skeletal ? ge::assets::write_iqm(ge::assets::make_test_model(), {.metres = 0.025})
               : ge::morph::write_model(ge::morph::sample_model());
  std::vector<uint8_t> palette(768);
  for (int i = 0; i < 256; ++i) {
    const int ramp = i / 16, v = (i % 16) * 16 + 8;
    const int tint[16][3] = {{1, 1, 1}, {3, 2, 1}, {2, 2, 3}, {1, 3, 1}, {3, 1, 1}, {3, 3, 1},
                             {1, 2, 3}, {3, 2, 2}, {2, 3, 2}, {2, 1, 3}, {3, 3, 2}, {2, 2, 2},
                             {1, 1, 3}, {3, 1, 2}, {2, 3, 3}, {3, 2, 3}};
    for (int k = 0; k < 3; ++k)
      palette[size_t(i) * 3 + size_t(k)] = uint8_t(std::min(255, v * tint[ramp][k] / 3));
  }
  std::vector<std::pair<std::string, std::vector<uint8_t>>> files = {{"maps/halls.bsp", bsp},
                                                                     {"gfx/palette.lmp", palette}};
  for (const char* name :
       {"progs/armor.mdl", "progs/g_rock2.mdl", "progs/flame2.mdl", "progs/player.mdl"})
    files.push_back({name, model});
  if (skeletal) {
    ge::assets::Image skin{16, 16, {}};
    for (int y = 0; y < 16; ++y)
      for (int x = 0; x < 16; ++x) {
        const bool band = (y / 4) % 2 == 0;
        skin.rgba.insert(skin.rgba.end(), {uint8_t(band ? 200 : 60), uint8_t(band ? 120 : 70),
                                           uint8_t(band ? 40 : 160), 255});
      }
    files.push_back({"progs/skin.tga", ge::assets::encode_tga(skin, true)});
  }
  return ge::vfs::write_pak(files, &out, &error);
}

// What a thing is, by its model's name.
const char* kind_of(const std::string& name) {
  if (name.find("armor") != std::string::npos) return "armour";
  if (name.rfind("maps/b_bh", 0) == 0) return "health";
  if (name.rfind("maps/b_", 0) == 0) return "ammo";
  if (name.rfind("progs/g_", 0) == 0) return "weapon";
  if (name.find("flame") != std::string::npos) return "flame";
  if (name == "progs/s_light.spr") return "globe";
  if (name == "progs/s_bubble.spr") return "bubbles";
  if (name.find("quaddama") != std::string::npos) return "quad";
  if (name.find("invulner") != std::string::npos) return "shield";
  if (name.find("player") != std::string::npos) return "player";
  return "other";
}

struct Subject {
  const char* id;
  const char* title;
  const char* caption;
  const char* look_for;
};
constexpr Subject kSubjects[] = {
    {"armour", "THE ARMOUR",
     "The nearest armour the map places, from a little way off and above, lit by the floor "
     "under it.",
     "the armour's vest standing on the floor, its colour the skin's"},
    {"health", "A HEALTH BOX", "A health box (an item of brush faces) on the floor.",
     "a box with its painted cross, lit as the floor round it"},
    {"ammo", "AN AMMO BOX", "An ammunition crate on the floor.", "a crate, lit as the floor"},
    {"weapon", "A WEAPON LYING ABOUT", "A weapon the map places, turning where it lies.",
     "the gun on the floor, not floating, not sunk"},
    {"flame", "A TORCH OR A FLAME",
     "A torch on its wall or a flame in its bowl: a static thing the server forgot at spawn.",
     "the flame's bright fullbright texels, the stick or the bowl lit by the wall"},
    {"globe", "A GLOBE LAMP",
     "A globe lamp where the map hangs one: the pack's flare sprite in the classic look; in the "
     "enhanced look the engine's flare in its place (classic-enhance's replacement table, "
     "r_flares), a soft added glow, its light the map's own.",
     "the classic's flat sprite beside a round warm glow fading to nothing, no square edge"},
    {"bubbles", "BUBBLES UNDER WATER",
     "Air bubbles rising from a water's floor (the campaign's air_bubbles: pass "
     "--progs=campaign): the pack's bubble sprite in the classic "
     "look; in the enhanced look the engine's bubbles in its place (r_bubbles), each a clear "
     "ball wobbling off its path as it rises.",
     "the classic's flat sprite beside small clear balls with a bright rim and a highlight"},
    {"quad", "THE QUAD DAMAGE",
     "The quad's pickup where the map puts it, turning, its blue glow on the floor round it.",
     "the rune turning over the floor, the floor lit blue round it"},
    {"shield", "THE SHIELD",
     "The shield's pickup (no damage taken for 30 s), turning, its red glow round it.",
     "the pentagram turning over the floor, lit red round it"},
    {"player", "ANOTHER PLAYER",
     "The player as another player sees him, his shirt in colour 4 and his pants in colour 12 "
     "(the palette's rows), lit by the floor under him.",
     "the figure standing on the floor, the shirt and the pants in two different colours"},
    {"powered", "A PLAYER WITH BOTH POWERS",
     "The same player holding the quad and the shield: the glow of each round him, blue and red, "
     "and the screen tinted as his own would be.",
     "the walls and the floor round him lit purple-pink, the figure lit by it"},
};

}  // namespace

namespace {

void run(gl::Lab& lab) {
  const auto size = lab.arg_nums("size");
  const uint32_t w = size.size() > 0 ? static_cast<uint32_t>(size[0]) : 960;
  const uint32_t h = size.size() > 1 ? static_cast<uint32_t>(size[1]) : 540;
  const int settle = static_cast<int>(lab.arg_num("settle"));
  std::string error;
  cl::SearchPath files;
  ge::quakec::Progs progs;
  const bool own = lab.arg("pak").empty();
  std::string map_name = own ? "halls" : lab.arg("map");
  if (own) {
    std::vector<uint8_t> pak;
    const std::string& kind = lab.arg("models");
    if (kind != "mdl" && kind != "iqm") {
      lab.fail("--models=" + kind + " is not a model kind the fixture holds",
               "next: pass --models=mdl or --models=iqm. Skill: shooter.");
      return;
    }
    if (!fixture_pack(kind == "iqm", pak, error) ||
        !cl::add_archive(files, "pak0.pak", std::move(pak), error)) {
      lab.fail(error, "Read the fixture writers' refusal above. Skill: shooter.");
      return;
    }
  } else {
    ge::bsp::app::Pack pack;
    if (!ge::bsp::app::read_pack(lab.arg("pak"), &pack, &error) ||
        !cl::add_archive(files, lab.arg("pak"), std::move(pack.bytes), error)) {
      lab.fail(error, "Pass --pak=<a pack with maps, progs and gfx/palette.lmp>. Skill: shooter.");
      return;
    }
  }
  // The baseline mod (its arena), or `--progs`: a program of ours by name (the campaign, whose
  // set pieces the arena removes: air bubbles), played as a single game.
  cl::ListenOptions opt = shooters_edge::net::listen_options();
  if (const std::string& which = lab.arg("progs"); !which.empty()) {
    if (!shooters_edge::server::own_mod(which, progs, error)) {
      lab.fail("se-models: " + error, "next: pass --progs=campaign. Skill: quakec.");
      return;
    }
    opt.console = {"deathmatch 0"};
    opt.files = &files;
  } else if (!cl::baseline_progs(progs, error)) {
    lab.fail(error, "The baseline mod should compile. Skill: quakec.");
    return;
  }
  cl::Listen l;
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, map_name, error);
  if (!map || !cl::listen_start(l, progs, std::move(map), opt, error)) {
    lab.fail(error, "Check --map names a map in the pack. Skill: shooter.");
    return;
  }
  using models_lab::kTic;
  double t = 0;
  for (int i = 0; i < 120; i++) {  // the items drop to the floor; the player spawns
    cl::listen_frame(l, {});
    t += kTic;
  }
  br::Map world;
  if (!br::read_bsp(l.map->file, &world, &error)) {
    lab.fail(error, "The map read for the server should read again. Skill: bsp.");
    return;
  }

  const shooters_edge::models::LightProbe probe = shooters_edge::models::make_probe(world);
  // What the server placed, by kind; the first of each kind is a subject.
  std::vector<cl::Placed> placed;
  cl::place_models(l, placed);
  constexpr size_t kPlayer = 9, kPowered = 10, kKindCount = 11;
  double placed_by[kKindCount] = {};
  const char* kKinds[kKindCount] = {"armour",  "health", "ammo",   "weapon", "flame",  "globe",
                                    "bubbles", "quad",   "shield", "player", "powered"};
  std::vector<std::vector<const cl::Placed*>> of_kind(kKindCount);
  for (const cl::Placed& p : placed) {
    const std::string kind = kind_of(l.server->models[size_t(p.modelindex)]);
    for (size_t k = 0; k < kPlayer; k++) {
      if (kind != kKinds[k]) continue;
      placed_by[k]++;
      of_kind[k].push_back(&p);
    }
  }
  // The player as another player sees him, in colours of his own (row 4 over row 12).
  cl::Placed me;
  {
    const cl::PlayerState ps = cl::player_state(l);
    const sh::Edict& ed = l.server->sv.edicts[size_t(ps.entity)];
    me.entity = ps.entity;
    me.modelindex = ed.modelindex;
    me.origin = ed.origin;
    me.angles = {0, ed.angles.y, 0};
    me.top = 4;
    me.bottom = 12;
    of_kind[kPlayer] = {&me};
    of_kind[kPowered] = {&me};
  }
  for (size_t k = 0; k < kPlayer; k++)
    lab.metric(std::string("placed.") + kKinds[k], placed_by[k], "count");
  lab.metric("placed.statics", double(l.server->statics.size()), "count");
  lab.metric("models.listed", double(l.server->models.size()), "count");

  auto device = ge::gpu::create_device({.label = "se-models", .validation = 1});
  if (!device && ls::gpu_required()) {
    lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
             "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
  }
  shooters_edge::look::Picture look;
  {
    ge::console::Console con;
    shooters_edge::look::add_picture_cvars(con, look);
    con.execute(lab.arg("cvars"));
    con.execute(lab.cvars());  // the runner's --cvars, after the lab's own (`ge lab pair`)
    for (const auto& p : con.problems()) lab.note("--cvars: " + p.what);
  }
  cl::WorldDrawPtr frame;
  ge::gpu::Target out;
  const cl::ModelLoad load{l.server->models, {}, {}};
  if (device) {
    frame = cl::create_world_draw(*device, files, *l.map, w, h, wgpu::TextureFormat::RGBA8Unorm,
                                  look, {}, error, load);
    if (!frame) {
      lab.fail(error, "Read the gpu: lines above. Skill: render.");
      return;
    }
    out = ge::gpu::create_target(*device, "se-models.final", w, h);
    // The map's lights, and those whose source shows (draw_data.hpp's PointLight::seen): only
    // they throw a figure's shadow.
    const auto lights = cl::world_lights(*frame);
    lab.metric("map-lights", double(lights.size()), "count", gl::Det::measured);
    lab.metric("map-lights-seen",
               double(std::count_if(lights.begin(), lights.end(),
                                    [](const ba::PointLight& pl) { return pl.seen; })),
               "count", gl::Det::measured);
  } else {
    lab.note("No GPU adapter on this machine: no pictures.");
  }

  cl::ViewState shown;
  cl::FxState fx_state;
  cl::FxFrame fx;
  cl::frame_view(l, shown, 1, t, kTic);
  cl::step_fx(l, shown, fx_state, t, kTic, fx);
  // The effects' clock a second on, past the player's spawn (its sparks and flash, warps.hpp), so
  // the views below show the things alone; the warp's own view stages it.
  using models_lab::kFxSettle;
  cl::step_fx(l, shown, fx_state, t + kFxSettle, 0, fx);
  // A free spot `dist` units from `at` toward the eye, `up` units above it: the eight ways round
  // tried in turn, the first whose line to the thing crosses no wall.
  // The server's own sweep (brush models alone block), a box of `r` units each way.
  const auto open_line = [&](sh::Vec3f a, sh::Vec3f b, float r) {
    const sh::HullTrace tr =
        sh::trace_move(l.server->sv, a, {-r, -r, -r}, {r, r, r}, b, sh::kTraceNoMonsters, -1);
    return !tr.startsolid && !tr.allsolid && tr.fraction >= 1;
  };
  const auto eye_for = [&](const sh::Vec3f& at, float dist, float up, float out_eye[3],
                           float lift = 16) {
    for (int k = 0; k < 8; k++) {
      const double a = k * 0.785398163397448;
      const sh::Vec3f e{at.x + float(dist * lm::cos(a)), at.y + float(dist * lm::sin(a)),
                        at.z + up};
      // The eye clear of the walls by a margin, its line to the thing's middle clear.
      if (open_line(e, e, 16) && open_line(e, {at.x, at.y, at.z + lift}, 0)) {
        out_eye[0] = e.x;
        out_eye[1] = e.y;
        out_eye[2] = e.z;
        return true;
      }
    }
    return false;
  };
  const auto shoot = [&](const std::string& id, const std::string& title,
                         const std::string& caption, const std::string& look_for,
                         ge::render::FrameView view) {
    for (const char* lk : {"classic", "modern"}) {
      const std::string shot_id = id + "-" + lk;
      if (!device) {
        ls::placeholders(lab, {shot_id.c_str()});
        continue;
      }
      look.classic = std::string_view(lk) == "classic";
      cl::draw_world(*device, *frame, view, fx, nullptr, 0, {}, out.view);
      const ge::gpu::Image img = ge::gpu::read_now(*device, out);
      lab.shot({shot_id,
                title + " (" + lk + ")",
                caption,
                look_for,
                {{"map", map_name}, {"look", lk}, {"size", lab.arg("size")}}},
               gl::Picture{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba},
               gl::Det::measured);
    }
  };
  // The player warping in and out where he stands, as another player sees it
  // (labs/warp_film.hpp): blown in as ash, then crumbling into it.
  const auto shoot_warps = [&](const ge::render::FrameView& view, const cl::Placed& figure) {
    for (const char* lk : {"classic", "modern"}) {
      const std::string shot_id = std::string("warp-") + lk;
      if (!device) {
        ls::placeholders(lab, {shot_id.c_str()});
        continue;
      }
      look.classic = std::string_view(lk) == "classic";
      shooters_edge::labs::WarpFilm film;
      shooters_edge::labs::WarpTake take;
      std::vector<uint8_t> palette_store;  // the original's specks in the pack's own colours
      take.palette = cl::find_file(files, "gfx/palette.lmp", palette_store);
      take.figure = figure;
      take.enhanced = std::string(lk) == "modern";  // the classic look: the original
      take.moments = {0.15, 0.35, 0.55};
      take.seed = 11;
      shooters_edge::labs::film_warp(*device, *frame, out, view, fx, nullptr, take, film);
      take.arriving = false;
      take.moments = {0.2, 0.4, 0.6};
      take.seed = 12;
      shooters_edge::labs::film_warp(*device, *frame, out, view, fx, nullptr, take, film);
      lab.shot({shot_id,
                std::string("THE PLAYER WARPING (") + lk + ")",
                "Above, a player arriving (a spawn, a respawn, a teleport's far end) at 150, 350 "
                "and 550 ms: ash blown in from ahead of him, each flake landing where his body "
                "appears, his face and head first, the band at the cut grey as ash. Below, leaving "
                "(a teleport's near end) at 200, 400 and 600 ms: crumbling from his back, the ash "
                "streaming behind him on the wind. The classic look (and r_warps 0) shows the "
                "original: the teleport's fog at his feet, the figure there or gone at once.",
                "modern: grey flakes converging on a partly formed figure, whole soon after; then "
                "the figure eaten away from behind, flakes drifting off behind it. classic: the "
                "figure whole at once in the fog, then gone with the fog",
                {{"map", map_name}, {"look", lk}, {"size", lab.arg("size")}}},
               es::sheet_of(film.pics, film.names, 3), gl::Det::measured);
    }
  };
  // AN ITEM COMING BACK (r_respawns, shooters_edge/classic/enhance/hologram.hpp): the item taken as
  // the rules take it (its model hidden, its think set for its return) at each moment of its last
  // half second, the window's own path from the rules' world's `back_in` to the drawn hologram;
  // then back, solid. Each moment drawn over a few frames so the see-through pattern resolves.
  const auto shoot_respawn = [&](const std::string& id, const std::string& what,
                                 ge::render::FrameView view, int entity) {
    const std::string shot_id = "respawn-" + id;
    if (!device) {
      ls::placeholders(lab, {shot_id.c_str()});
      return;
    }
    shooters_edge::server::QcServer* qc = shooters_edge::server::qc_of(*l.rules);
    if (qc == nullptr) return;
    const float index = cl::field_named(l, entity, "modelindex");
    look.classic = false;
    fx_state.on.respawns = true;
    l.owed = 0;  // the picture on the state's own clock
    std::vector<gl::Picture> pics;
    std::vector<std::string> names;
    std::vector<gl::Picture> film;
    constexpr double kLefts[] = {0.5, 0.4, 0.3, 0.2, 0.1, 0.0};
    int returning = 0;
    for (const double left : kLefts) {
      const bool back = left <= 0;
      cl::set_field_named(l, entity, "modelindex", back ? index : 0.0f);
      cl::set_field_named(l, entity, "nextthink", back ? 0.0f : float(l.server->sv.time + left));
      shooters_edge::server::fill_world(*qc, qc->world, false);
      const double at = t + kFxSettle + (0.5 - left);
      cl::step_fx(l, shown, fx_state, at, 0, fx);
      for (const cl::Placed& m : fx.models) returning += m.entity == entity && m.holo_blue > 0;
      for (int f = 0; f < 8; f++) {  // the see-through pattern resolved over a few frames
        view.frame = uint64_t{1000} + uint64_t(f);
        view.time_s = at;
        cl::draw_world(*device, *frame, view, fx, nullptr, 0, {}, out.view);
      }
      const ge::gpu::Image img = ge::gpu::read_now(*device, out);
      const gl::Picture pic{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba};
      pics.push_back(pic);
      names.push_back(back ? "back" : std::to_string(std::lround(left * 1000)) + " ms left");
    }
    fx_state.on.respawns = false;
    lab.metric("respawn." + id + ".hologram-frames", returning, "count");
    lab.shot({shot_id,
              "AN ITEM COMING BACK: " + what,
              "The " + id +
                  " taken, at 500, 400, 300, 200 and 100 ms before it comes back, then back: drawn "
                  "where it will lie as a blue hologram, fully see-through at first and filling "
                  "in, its blue light turning to the room's over the last third, until it is the "
                  "solid item (r_respawns, the modern look). Off, it appears at once.",
              "nothing at 500 ms, a faint blue ghost of the item filling in and turning solid, "
              "the last picture the plain item in the room's light; no jump between the last two",
              {{"map", map_name}, {"look", "modern"}, {"size", lab.arg("size")}}},
             es::sheet_of(pics, names, 3), gl::Det::measured);
  };
  ge::render::FrameView base = cl::frame_view(l, shown, 0, t, 0);
  shoot("spawn", "FROM THE SPAWN", "The player's eyes where he spawned, looking the way he faces.",
        "whatever stands in view drawn on the floor, the HUD-less frame", base);
  for (size_t k = 0; k < kKindCount; k++) {
    const Subject& s = kSubjects[k];
    // The first of the kind with a clear view of it; a brush item's origin is its corner.
    float e[3];
    sh::Vec3f aim;
    // The best lit of the kind with a clear view of it (a lit room, not a secret's corner); a
    // brush item's origin is its corner.
    bool found = false;
    float best = -1;
    const cl::Placed* chosen = nullptr;
    for (const cl::Placed* p : of_kind[k]) {
      const bool box = l.server->models[size_t(p->modelindex)].rfind("maps/", 0) == 0;
      sh::Vec3f c = p->origin;
      if (box) c = {c.x + 16, c.y + 16, c.z};
      float ce[3], rgb[3] = {0, 0, 0};
      const bool figure = k >= kPlayer;
      // A globe on its wall and a bubble in the water are seen at their own middle, a little
      // further off; the rest stand on a floor.
      const bool hung = std::string(kKinds[k]) == "globe" || std::string(kKinds[k]) == "bubbles";
      if (!eye_for(c,
                   figure ? 96.0f
                   : hung ? 72.0f
                          : 56.0f,
                   figure ? 24.0f
                   : hung ? 0.0f
                          : 32.0f,
                   ce, hung ? 0.0f : 16.0f))
        continue;
      const float above[3] = {c.x, c.y, c.z + 8};
      shooters_edge::models::light_under(probe, world, above, rgb);
      const float lum = rgb[0] + rgb[1] + rgb[2];
      if (found && lum <= best) continue;
      found = true;
      best = lum;
      chosen = p;
      aim = c;
      for (int q = 0; q < 3; q++) e[q] = ce[q];
    }
    if (!found) {
      lab.note(std::string("no ") + s.id + " on " + map_name + " with a clear view; not shot");
      continue;
    }
    {
      const float above[3] = {aim.x, aim.y, aim.z + 8};
      float rgb[3];
      const bool hit = shooters_edge::models::light_under(probe, world, above, rgb);
      lab.metric(std::string("light.") + s.id, hit ? (rgb[0] + rgb[1] + rgb[2]) / 3 : -1,
                 "lightmap");
    }
    lab.note(std::string(s.id) + ": eye " + std::to_string(int(e[0])) + " " +
             std::to_string(int(e[1])) + " " + std::to_string(int(e[2])) + ", the thing at " +
             std::to_string(int(aim.x)) + " " + std::to_string(int(aim.y)) + " " +
             std::to_string(int(aim.z)) + " (" + l.server->models[size_t(chosen->modelindex)] +
             " frame " + std::to_string(chosen->frame) + " skin " + std::to_string(chosen->skin) +
             " entity " + std::to_string(chosen->entity) + ")");
    if (k == kPowered) {
      // Both powers handed to him and a frame run, so the mod lights him with both.
      for (const char* f : {"super_damage_finished", "invincible_finished"}) {
        const ge::quakec::Def* def = ge::quakec::find_field(progs, f);
        if (def != nullptr)
          *ge::quakec::entity_field(shooters_edge::server::qc_of(*l.rules)->q.vm, me.entity,
                                    def->offset) =
              std::bit_cast<uint32_t>(float(l.server->sv.time + 30));
      }
      cl::listen_frame(l, {});
      t += kTic;
      me.effects = int(cl::field_named(l, me.entity, "effects"));
      lab.metric("powered.effects", me.effects, "bits");
      cl::step_fx(l, shown, fx_state, t + kFxSettle, 0, fx);
    }
    if (k >= kPlayer)
      fx.models.push_back(me);  // the window never draws its own player; the lab does
    ge::render::FrameView v = base;
    const bool hung_aim = std::string(kKinds[k]) == "globe" || std::string(kKinds[k]) == "bubbles";
    const float at_f[3] = {aim.x, aim.y, aim.z + (k >= kPlayer || hung_aim ? 0.0f : 12.0f)};
    double eye[3], at[3];
    br::to_engine(e, eye);
    br::to_engine(at_f, at);
    for (int c = 0; c < 3; c++) v.eye[c] = eye[c];
    const double dx = at[0] - eye[0], dy = at[1] - eye[1], dz = at[2] - eye[2];
    v.heading = lm::atan2(dx, dz);
    v.pitch = lm::atan2(dy, std::sqrt(dx * dx + dz * dz));
    shoot(s.id, s.title, s.caption, s.look_for, v);
    if (std::string(s.id) == "armour" || std::string(s.id) == "weapon")
      shoot_respawn(s.id, s.title, v, chosen->entity);
    if (k == kPlayer) shoot_warps(v, me);
    if (k == kPlayer) {
      // A rocket's glow hung beside him, a little toward the eye and to his right: the walls
      // and the floor take it, and so does he (the dynamic lights on the models).
      const double fw[3] = {eye[0] - at[0], 0, eye[2] - at[2]};
      const double fl = std::sqrt(fw[0] * fw[0] + fw[2] * fw[2]) + 1e-9;
      const double glow_at[3] = {at[0] + 0.3 * fw[0] - 0.8 * fw[2] / fl, at[1] + 0.4,
                                 at[2] + 0.3 * fw[2] + 0.8 * fw[0] / fl};
      fx.lights.push_back(shooters_edge::effects::rocket_light(glow_at));
      shoot("player-glow", "A ROCKET'S GLOW BESIDE HIM",
            "The player as another sees him, a rocket's glow (a dynamic light of 200 units) hung "
            "at chest height to his side, a little toward the eye. The floor and the walls take "
            "its light, and so does he: the side of him facing it brighter and warmer than the "
            "rest, as the floor under him is.",
            "the figure's near side lit warm like the floor round him; not left as dim as in the "
            "plain view beside it",
            v);
      fx.lights.pop_back();
    }
  }
  models_lab::Scene scene{lab,   device,   frame, out, look,     l,      world, placed,    progs,
                          shown, fx_state, fx,    t,   map_name, settle, base,  open_line, shoot};
  models_lab::shoot_shadows(scene);
  models_lab::shoot_movers(scene);
  if (device)
    ls::checked(lab, static_cast<int>(device->errors.load()),
                static_cast<int>(device->pipelines_after_load));
  else
    ls::checked(lab, 0, 0);
}

const gl::LabSpec kSpec{
    "se-models",
    gl::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/client/world/world_models (the packs' models, sprites and items in the "
    "world)",
    "shooter",
    "Do the items, weapons, armour, health and ammo boxes, the torches' flames, the globes and the "
    "bubbles a map places "
    "stand where the server put them, lit as the floor under them, in both looks?",
    {{"size", "960,540", "the frame's width and height, px"},
     {"pak", "", "a pack holding the map, its models and gfx/palette.lmp (empty: the fixture)"},
     {"map", "e1m1", "the pack's map to stand in (with --pak)"},
     {"models", "mdl", "the fixture's models: mdl (classic) or iqm (a skeletal model, baked)"},
     {"progs", "", "a program of ours played as a single game: campaign (empty: the arena)"},
     {"cvars", "", "picture cvars run before the frames (vid_classic is set per shot)"},
     {"settle", "48",
      "frames drawn at a new place before its pictures: the lights' cubes fill a few a frame"}},
    "--size=480,270 --settle=4",
    run,
};
GE_LAB(kSpec);

}  // namespace
