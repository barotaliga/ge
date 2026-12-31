// LAB `se-client`: THE `shooters_edge` WINDOW'S FRAME WITHOUT A WINDOW. The fixture halls
// (kits/bsp) in a pack on the client's search path, the baseline mod as a listen server, the
// player spawned on a rocket launcher; he takes it, steps into the hall, looks straight down,
// jumps and fires at the floor in the same frame: a ROCKET JUMP. The frame is drawn as the window
// draws it (client/world/world_draw.hpp, the first-person eyes of client/view/present.hpp, the
// effects of client/effects/world_fx.hpp, the weapon in hand of client/held/held.hpp, the HUD of
// hud/layout.hpp) at three moments: standing at the spawn, the blast under him (the rocket's trail,
// the explosion's sparks and its light on the floor, the hit's red flash), and the top of the jump
// looking down at the floor he left. The rise, the health it cost and the effects thrown are
// deterministic metrics; the pictures are measured (each adapter rasterises its own way).
//
// With `--game=<folder>` (a game folder of packs, `--map=<name>` its map) the
// lab draws that map instead, for PRIVATE pictures only: the player at the map's start looking
// four ways, each in the classic look and in the modern look with every classic-enhance switch on
// (the enhanced textures when the pack's cache has them); `--cvars="r_water 0"` sets the modern
// side's cvars as the console would, and `--loaded="fog 0.05 0.3 0.25 0.2"` runs commands once the
// map is loaded. The server's models (items, monsters, the other players)
// stand where it put them. `--progs=<progs.src>` runs a program of our own there (the campaign
// variant: its monsters; `pack` the packs' own), and `--settle=<frames>` lets the world run at
// each view, and `--fire=<frames>` has the player hold attack that long at each view and draws it
// again (`-fired`: an exploding box shot, say). `--before="<cvars>"` draws the left side in the
// modern look with those cvars in place of the classic look (`--before="r_relief 0; r_parallax
// 0"`: one switch's before and after). `--swings=<n>` then has the player take the axe and swing it
// n times with the game's own held weapons in hand: a sheet, a GIF and which of the axe's two
// swings each one played. `--death=1` has the player jump once (the sounds heard, the jump's among
// them) and die, the weapon sinking out of view: a sheet and a GIF. `--switch=1` has him change
// weapons twice, calmly and with a shot during the change: sheets, a GIF and a chart.
// `--film=<n> --hand=1` films the weapon in hand at rest; `--fire-film=<frames>` films the shot.
// `--episodes=<done>` plays the campaign as the full game with those episodes done (a bit each),
// so the start map's bars stand shut in front of the episodes not yet open and open for the next.
// `--say="vote fraglimit 30;vote rules"` has the player type those lines at the console first,
// what the server prints back shown in the HUD's feed (a vote on the settings, say).
// `--point=1` writes what the player points at from each view, as team chat's `%t` says it, in the
// feed and the caption; `--teamsay="$health $bestweapon at %l"` a team line from each view, its
// macros and codes filled (`--locs="x,y,z,name;..."` the places it names, `--locdraw=1` their
// markers).
// `--server="coop 1"` gives the server those lines before the map starts: with the packs' own
// program, a coop game (its companions are sebot clients, which this lab starts none of).
//
// `--remix=<install>` turns classic remix on with that install the other full game, so `--map` may
// name one of its maps: its walls in its own textures, its items the played game's; with
// `--remix-items=1` the played game's rules wear the other game's things (`cr_items`);
// `--remix-items=se`: our own things in Quake or Quake II, with no `--remix`.
// `--remix-player=1` draws every player as the other game's figure (`cr_player`).
// `--remix-monsters=1` swaps the map's monsters for the other game's (`cr_monsters`).
//
// `--game=fixture` is that path on our own data, so its pictures may go anywhere: the halls lit by
// two wall torches, their textures enhanced into a cache of the lab's own (classic-enhance's
// texture enhancer, the kernel at 4x, its height, normal and roughness maps) as the in-game menu's
// ENHANCE leaves the pack's.
//
// ge:summary Lab: the window's frame drawn headless: the halls, a rocket jump, its effects, the HUD
// ge:keywords lab se-client listen-server window frame rocket-jump hud effects trail explosion
// ge:keywords before-after relief parallax enhanced-textures fixture-cache r_viewmodel_switch
// ge:keywords axe-swing swings two-swings weaponframe film_swings breath exertion film-hand
// ge:keywords fire explobox film_death death jump-sound film_switch weapon-change
// ge:keywords say vote notify-feed episodes bars sv_episodes_done start-map point-at
// ge:keywords coop-server-lines addbot remix classic-remix other-game-map ruleset smackdown
// ge:skill shooter render labs
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <span>
#include <sstream>
#include <string>
#include <vector>

#include "assets/sha256.hpp"
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "console/console.hpp"
#include "console/ruleset.hpp"
#include "core/math.hpp"
#include "core/num_text.hpp"
#include "detail/debris.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/chart.hpp"
#include "lab/gif.hpp"
#include "lab/lab.hpp"
#include "lab/labs/explosion_scene.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "lab/png.hpp"
#include "quakec/file.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classic/rulesets.hpp"
#include "shooters_edge/client/chat/team_chat.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/held/held.hpp"
#include "shooters_edge/client/hud/corners.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/world/map_line.hpp"
#include "shooters_edge/client/world/own_maps_job.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/enhance/pipeline.hpp"
#include "shooters_edge/enhance/texture.hpp"
#include "shooters_edge/games/q1/client/qw_adapter.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q2/client/q2_adapter.hpp"
#include "shooters_edge/games/q2/client/q2_worn_bar.hpp"
#include "shooters_edge/games/q2/server/q2_native.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/hud/art.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/labs/gpu_se_client.hpp"
#include "shooters_edge/labs/staged.hpp"
#include "shooters_edge/labs/warp_film.hpp"
#include "shooters_edge/menu/quality.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "shooters_edge/view/weapons.hpp"
#include "vfs/pak.hpp"

namespace {

namespace gl = ge::lab;
namespace cl = shooters_edge::client;
namespace se = shooters_edge::hud;
namespace sh = ge::shooter;
namespace ls = ge::lab::liquid_scene;
namespace es = ge::lab::explosion_scene;

using namespace shooters_edge::labs::client_lab;

constexpr const char* kShots[] = {"spawn", "blast", "peak"};

// The halls with a deathmatch spot facing east and a rocket launcher under it, in a pack.
bool halls_pack(std::vector<uint8_t>& out, std::string& error) {
  ge::bsp::Fixture f = ge::bsp::sample_fixture();
  f.entities.push_back(
      entity({{"classname", "info_player_deathmatch"}, {"origin", "128 192 40"}, {"angle", "0"}}));
  f.entities.push_back(entity({{"classname", "weapon_rocketlauncher"}, {"origin", "128 192 0"}}));
  std::vector<uint8_t> bsp;
  if (!ge::bsp::write_bsp(f, ge::bsp::Family::v29, &bsp, &error)) return false;
  return ge::vfs::write_pak({{"maps/halls.bsp", bsp}}, &out, &error);
}

void run(gl::Lab& lab) {
  const auto size = lab.arg_nums("size");
  const uint32_t w = size.size() > 0 ? static_cast<uint32_t>(size[0]) : 960;
  const uint32_t h = size.size() > 1 ? static_cast<uint32_t>(size[1]) : 540;
  cl::own_maps_at_once(true);  // a player's textures drawn whole in the first picture
  if (!lab.arg("game").empty()) {
    run_game(lab, w, h);
    return;
  }
  std::string error;
  cl::SearchPath files;
  std::vector<uint8_t> pak;
  ge::quakec::Progs progs;
  if (!halls_pack(pak, error) || !cl::add_archive(files, "pak0.pak", std::move(pak), error) ||
      !cl::baseline_progs(progs, error)) {
    lab.fail(error, "Read the reason above. Skill: shooter.");
    return;
  }
  if (!shooters_edge::labs::stage_asked(lab, files)) return;
  cl::Listen l;
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "halls", error);
  if (!map ||
      !cl::listen_start(l, progs, std::move(map), shooters_edge::net::listen_options(), error)) {
    lab.fail(error, "The fixture map should load under the baseline mod. Skill: shooter.");
    return;
  }

  auto device = ge::gpu::create_device({.label = "se-client", .validation = 1});
  if (!device && ls::gpu_required()) {
    lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
             "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
  }
  const shooters_edge::look::Picture look;
  std::vector<ge::viewmodel::HeldModel> weapons;
  if (!shooters_edge::view::load_weapon_models(lab.arg("models"), weapons, &error))
    lab.note("no weapon is drawn: " + error);
  cl::WorldDrawPtr world;
  ge::gpu::Target out;
  if (device) {
    world = cl::create_world_draw(*device, files, *l.map, w, h, wgpu::TextureFormat::RGBA8Unorm,
                                  look, weapons, error);
    if (!world) {
      lab.fail(error, "Read the gpu: lines above. Skill: render.");
      return;
    }
    out = ge::gpu::create_target(*device, "se-client.final", w, h);
  } else {
    lab.note("No GPU adapter on this machine: no pictures.");
  }

  se::Hud hud = se::make_hud();
  se::HudArt art = se::free_art();
  art.finish();
  cl::ViewState shown;
  cl::FxState fx_state;
  cl::FxFrame fx;
  cl::HeldState held;
  const shooters_edge::view::ViewSettings view_settings;
  shooters_edge::view::HandFrame hand;
  shooters_edge::effects::Particles births;  // thrown since the last picture
  double births_total = 0;
  constexpr double kTic = 0.013;
  double t = 0;
  float ground = 0, peak = 0, health_before = 0;
  int shot = 0;
  // `frames` server frames of `cmd`, each drawn into the eyes; a moment's picture after them.
  const auto play = [&](int frames, sh::MoveCmd cmd) {
    for (int i = 0; i < frames; i++) {
      cl::listen_frame(l, cmd);
      cmd.impulse = 0;
      t += kTic;
      peak = std::max(peak, l.server->sv.edicts[1].origin.z);
      cl::frame_view(l, shown, 1, t, kTic);
      cl::step_fx(l, shown, fx_state, t, kTic, fx);
      hand = cl::step_held(l, shown, held, view_settings, weapons, t, kTic);
      births.insert(births.end(), fx.births.begin(), fx.births.end());
      births_total += static_cast<double>(fx.births.size());
    }
  };
  const auto picture = [&](const char* title, const char* caption, const char* look_for) {
    const char* id = kShots[shot++];
    // The view is taken with or without an adapter, so the run's state is the same on every row.
    ge::render::FrameView view = cl::frame_view(l, shown, 0, t, 0);
    cl::step_fx(l, shown, fx_state, t, 0, fx);
    fx.births = births;  // every effect thrown since the last picture, flown a moment below
    births.clear();
    if (!device) {
      ls::placeholders(lab, {id});
      return;
    }
    ge::ui::DrawList overlay;
    overlay.begin(static_cast<int>(w), static_cast<int>(h));
    se::fill_hud(hud, cl::status_of(l, t), art);
    hud.layout.draw(overlay,
                    hud.layout.frame(static_cast<int>(w), static_cast<int>(h), se::hud_style()),
                    se::hud_style());
    cl::draw_world(*device, *world, view, fx, &hand, 0.08, {}, out.view);  // births flown a moment
    fx.births.clear();
    cl::draw_world(*device, *world, view, fx, &hand, 0, overlay, out.view);
    const ge::gpu::Image img = ge::gpu::read_now(*device, out);
    lab.shot({id, title, caption, look_for, {{"map", "halls"}, {"size", lab.arg("size")}}},
             gl::Picture{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba},
             gl::Det::measured);
  };

  play(80, {});  // the spawn, the fall onto the launcher, picked up
  l.impulse = 7;
  play(80, {});
  births.clear();  // the spawn's ash (client/view/warps.hpp) settled two seconds ago
  ground = l.server->sv.edicts[1].origin.z;
  picture("AT THE SPAWN",
          "The fixture hall from the player's eyes at the deathmatch spot, facing east, the "
          "rocket launcher in hand at the lower right; the classic HUD along the bottom.",
          "the floor level under the eyes; the HUD's rockets and the launcher lit");
  sh::MoveCmd walk;
  walk.forward = 400;
  play(15, walk);
  play(60, {});
  health_before = l.server->sv.edicts[1].health;
  l.view.x = 89;
  sh::MoveCmd both;
  both.buttons = sh::kButtonJump | sh::kButtonAttack;
  peak = ground;
  int blast_at = -1;
  for (int i = 0; i < 40 && blast_at < 0; i++) {
    play(1, i < 2 ? both : sh::MoveCmd{});
    if (!shown.blasts.empty()) blast_at = i;
  }
  picture("THE BLAST UNDER HIM",
          "Looking straight down the frame the rocket hit the floor: the explosion's sparks and "
          "smoke under the player as he leaves the ground, its light on the floor, the rocket's "
          "short trail, and the screen tinted red by the hit.",
          "the burst of sparks on the floor below the eyes, the floor lit round it, a red tint");
  sh::Vec3f top = l.server->sv.edicts[1].origin;
  for (int i = 0; i < 120; i++) {
    play(1, {});
    const sh::Vec3f now = l.server->sv.edicts[1].origin;
    if (now.z < top.z) break;
    top = now;
  }
  l.view.x = 60;
  picture("THE TOP OF THE JUMP",
          "At the top of the rocket jump, looking down at the hall floor he left; the health the "
          "blast cost on the HUD, the hit's red flash fading.",
          "the floor well below the eyes; the health under 100");
  lab.metric("rocket-jump.rise", peak - ground, "units");
  lab.metric("rocket-jump.blast-frame", blast_at, "frames");
  lab.metric("rocket-jump.health-lost", health_before - l.server->sv.edicts[1].health, "hp");
  lab.metric("effects.births", births_total, "particles");
  lab.metric("effects.explosions", static_cast<double>(fx_state.explosions_seen), "count");
  lab.metric("hand.shots", held.shots, "count");
  if (peak - ground < 100)
    lab.fail("the rocket jump rose only " + std::to_string(peak - ground) + " units",
             "Read the push and the rocket's blast "
             "(games/shooters_edge/games/q1/server/rules_common_combat.cpp). "
             "Skill: "
             "shooter.");
  // With no adapter the same two metrics are written as zero, so the digest is one on every row.
  if (device)
    ls::checked(lab, static_cast<int>(device->errors.load()),
                static_cast<int>(device->pipelines_after_load));
  else
    ls::checked(lab, 0, 0);
}

const gl::LabSpec kSpec{
    "se-client",
    gl::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/client (the listen server, the eyes, the effects, the world's frame)",
    "shooter",
    "Does the window's frame show the map from the player's eyes with the HUD, and does a "
    "rocket jump lift him?",
    {{"size", "960,540", "the frame's width and height, px"},
     {"models", "games/shooters_edge/content/models/view", "the held weapons' folder"},
     {"hand", "0", "with --game: 1 draws the game's own weapon in hand in every view"},
     {"body", "0",
      "with --game: 1 shows the player's own body under the eye in every view (v_body on the "
      "game's figure's build)"},
     {"game", "",
      "a game folder of packs to draw instead of the halls (private pictures only), or fixture: "
      "the halls torch-lit with their textures enhanced"},
     {"map", "start", "with --game: the map's name"},
     {"remix", "",
      "with --game: another full game's install, classic remix on: --map may name its maps, "
      "played with this game's items"},
     {"remix-game", "q2", "with --remix: that install's game (a profile id: classic or Quake II)"},
     {"remix-player", "0",
      "with --remix: 1 draws every player as the other game's figure (cr_player)"},
     {"remix-crosshair", "0",
      "with --remix: 1 draws the other game's first crosshair as Quake's own (cr_crosshair)"},
     {"remix-monsters", "0",
      "with --remix: 1 swaps the map's monsters for the other game's (cr_monsters; a game whose "
      "module lends none yet: three samples on the labs' own numbers)"},
     {"remix-items", "0",
      "with --remix: 1 dresses this game's rules in the other game's things: weapons, armour, "
      "ammunition and health (cr_items; a game whose module lends none yet: its models on the "
      "labs' own numbers); se, with no --remix: Shooter's Edge's own"},
     {"cvars", "", "with --game: the modern side's cvars, as the console takes them"},
     {"held", "",
      "with --game: the held weapon's cvars on both sides (`r_viewmodel_x 8; r_viewmodel_y -4`)"},
     {"ruleset", "",
      "with --game: the right side under that competition ruleset (smackdown, duel)"},
     {"views", "", "with --game: x,y,z,yaw,pitch;... where to stand the player (else the start)"},
     {"hud", "auto", "with --game: the HUD's art: auto, classic or free"},
     {"hudcvars", "",
      "with --game: the HUD's cvars (hud_style, viewsize, hud_*), as the console takes them"},
     {"progs", "", "with --game: a program of ours run instead of the arena (campaign), or pack"},
     {"settle", "4", "with --game: host frames run at each view before it is drawn (at least 4)"},
     {"fire", "0",
      "with --game: the player then holds attack this many frames at each view and it is drawn "
      "again (<look>-<view>-fired; fire.entities_delta_<view>: entities after less before)"},
     {"fire-after", "15",
      "with --fire: frames after attack is let go that the -fired views are drawn (0: as it is let "
      "go, the shot in the air)"},
     {"spans", "0",
      "with --game: this many frames of each view timed in either look: the GPU's span and its "
      "passes (a slow spot a player reports, its --views off getpos)"},
     {"fire-film", "0",
      "with --fire: this many host frames of the shot filmed in the enhanced look (a frame every "
      "other one): a sheet shot-film-<view> and a GIF (the spent cases thrown under r_shells)"},
     {"fire-frames", "0",
      "with --fire-film: 1 keeps every frame of it whole, shot-<view>-<n>.png (38 a second), to "
      "make a video of"},
     {"film-look", "enhanced",
      "with --fire-film: classic films the shot at quality 0, where another game's weapon draws "
      "its "
      "own flash, hits and blood"},
     {"film-width", "480", "with --fire-film: the film's width in pixels, up to --size's"},
     {"swim", "",
      "with --fire: vx,vy,vz in units/s the player is carried at through the frames from the "
      "view's place (a swimmer's wake and ripples on the water)"},
     {"watch", "",
      "with --fire-film: the film's camera held where its first frame stood, raised this many "
      "units, so the player is seen moving off (with --swim: the wake behind him)"},
     {"fields", "",
      "with --game: the player's fields set by name first, ';' between (`items 8388735; weapon "
      "8388608`): a mission pack's weapons and items on the status bar; `items 524288; "
      "invisible_finished 40` the ring worn until the server's second 40"},
     {"weapon", "0",
      "with --game: every weapon and its ammunition given and this impulse's taken in hand first "
      "(7: the rocket launcher; Quake II: its weapon key's, 3 the super shotgun)"},
     {"film", "0",
      "with --game: the enhanced look run on this many frames (--film-step apart) from each view, "
      "attached as film-<view>.gif (the flames and the sparks moving)"},
     {"film-step", "0.0333333",
      "with --film: seconds between the film's frames (0.2: the lava's crust over 12 s in 60)"},
     {"exertion", "",
      "with --film and --hand: how hard the body has just worked as the film starts, 0..1 (1: as "
      "after a run), the weapon's breath settling from it"},
     {"warp", "",
      "with --game: x,y,z,yaw where another player warps in and out, filmed from each view in the "
      "enhanced look, then the local player's own arrival through his eyes"},
     {"warp-teleport", "",
      "with --warp: they come out of a teleporter: out of its water where the map has it at their "
      "backs, else built up on a dry pad"},
     {"light-match", "0",
      "with --game: a share (0.05 = 5 %): each view's mean brightness in the modern look against "
      "r_quality 0's (the left side, unless --before) as a metric, the lab failing past it (0: "
      "off)"},
     {"before", "",
      "with --game: the left side's cvars in the modern look instead of the classic look"},
     {"loaded", "",
      "with --game: console commands the modern side runs once the map is loaded (`fog ...`)"},
     {"swings", "0",
      "with --game: after the views, the player takes the axe and swings it this many times, the "
      "game's own held weapons in hand (a sheet, a GIF and which swing each one played)"},
     {"death", "0",
      "with --game: 1, after the views the player jumps once (the sounds heard) and dies, the "
      "game's own weapon in hand sinking out of view (a sheet and a GIF)"},
     {"switch", "0",
      "with --game: 1, after the views the player changes weapons twice, calmly and with a shot "
      "during the change, the game's own weapons in hand (sheets, a GIF and a chart)"},
     {"episodes", "",
      "with --game and --progs: the full game's campaign with these episodes done (a bit each: "
      "0 none, 1 the first...), the start map's bars shut in front of those not open"},
     {"say", "",
      "with --game: console lines the player types first, ';' between (`vote fraglimit 30`), "
      "the server's answers in the HUD's feed"},
     {"teamsay", "",
      "with --game: a team line from each view, its $ macros and % codes filled from the "
      "player's state (`$health $armortype $bestweapon at %l`), in the feed and the caption"},
     {"locdraw", "",
      "with --locs: 1 stands loc_draw's markers at the places, the nearest bobbing in its light"},
     {"locs", "",
      "with --teamsay: place names, 'x,y,z,name' and ';' between, for $location and %l"},
     {"point", "",
      "with --game: 1 writes what the player points at from each view (team chat's %t) in the "
      "feed and the caption"},
     {"botinfo", "",
      "with --say=addbot: user info keys on every player but you, ';' between (`model cyborg`)"},
     {"lobby", "0",
      "with --game: 1 runs the deathmatch with a lobby (sv_lobby), where `--say=addbot` seats bots "
      "who fight in the warmup"},
     {"server", "",
      "with --game: the server's lines before the map starts, ';' between (`coop 1`: a coop "
      "game)"}},
    "--size=480,270",
    run,
};
GE_LAB(kSpec);

}  // namespace
