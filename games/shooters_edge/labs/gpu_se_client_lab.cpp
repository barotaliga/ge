// LAB `se-client`: THE `shooters_edge` WINDOW'S FRAME WITHOUT A WINDOW. The fixture halls
// (kits/brush) in a pack on the client's search path, the baseline mod as a listen server, the
// player spawned on a rocket launcher; he takes it, steps into the hall, looks straight down,
// jumps and fires at the floor in the same frame: a ROCKET JUMP. The frame is drawn as the window
// draws it (client/world_draw.hpp, the first-person eyes of client/present.hpp, the effects of
// client/world_fx.hpp, the weapon in hand of client/held.hpp, the HUD of hud/layout.hpp) at three
// moments: standing at the spawn, the
// blast under him (the rocket's trail, the explosion's sparks and its light on the floor, the hit's
// red flash), and the top of the jump looking down at the floor he left. The rise, the health it
// cost and the effects thrown are deterministic metrics; the pictures are measured (each adapter
// rasterises its own way).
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
// program, a coop game in which `--say="addbot"` seats a companion beside the player.
//
// `--remix=<install>` turns classic remix on with that install the other full game, so `--map` may
// name one of its maps: its walls in its own textures, its items the played game's; with
// `--remix-items=1` the played game's rules wear the other game's things (`cr_items`):
// Quake's rules its rows, Quake II's renamed by `sv_wear`.
// `--remix-models=1` draws every player as the other game's figure (`cr_models`).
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
#include "brush/read.hpp"
#include "brush/write.hpp"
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
#include "progs/file.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/rulesets.hpp"
#include "shooters_edge/classicenhance/pipeline.hpp"
#include "shooters_edge/classicenhance/texture.hpp"
#include "shooters_edge/client/corners.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/client/game_adapter.hpp"
#include "shooters_edge/client/held.hpp"
#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/client/map_line.hpp"
#include "shooters_edge/client/present.hpp"
#include "shooters_edge/client/remix.hpp"
#include "shooters_edge/client/team_chat.hpp"
#include "shooters_edge/client/view.hpp"
#include "shooters_edge/client/world_draw.hpp"
#include "shooters_edge/client/world_fx.hpp"
#include "shooters_edge/hud/classic_art.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/labs/staged.hpp"
#include "shooters_edge/labs/warp_film.hpp"
#include "shooters_edge/menu/quality.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "shooters_edge/q1/client/qw_adapter.hpp"
#include "shooters_edge/q1/net/qw_game.hpp"
#include "shooters_edge/q2/client/q2_adapter.hpp"
#include "shooters_edge/q2/client/q2_worn_bar.hpp"
#include "shooters_edge/q2/server/q2_native.hpp"
#include "shooters_edge/q2/server/q2_server.hpp"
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

constexpr const char* kShots[] = {"spawn", "blast", "peak"};

ge::brush::Entity entity(std::initializer_list<std::pair<std::string, std::string>> pairs) {
  ge::brush::Entity e;
  for (const auto& p : pairs) e.pairs.push_back(p);
  return e;
}

// The halls with a deathmatch spot facing east and a rocket launcher under it, in a pack.
bool halls_pack(std::vector<uint8_t>& out, std::string& error) {
  ge::brush::Fixture f = ge::brush::sample_fixture();
  f.entities.push_back(
      entity({{"classname", "info_player_deathmatch"}, {"origin", "128 192 40"}, {"angle", "0"}}));
  f.entities.push_back(entity({{"classname", "weapon_rocketlauncher"}, {"origin", "128 192 0"}}));
  std::vector<uint8_t> bsp;
  if (!ge::brush::write_bsp(f, ge::brush::Family::v29, &bsp, &error)) return false;
  return ge::vfs::write_pak({{"maps/halls.bsp", bsp}}, &out, &error);
}

// `--game=fixture`'s pack: a warm palette, and the halls with a deathmatch spot and two wall
// torches, one at each end wall, so their light rakes along the walls.
bool fixture_game(std::vector<uint8_t>& out, std::string& error) {
  ge::brush::Fixture f = ge::brush::sample_fixture();
  f.entities.push_back(
      entity({{"classname", "info_player_deathmatch"}, {"origin", "128 192 40"}, {"angle", "0"}}));
  f.entities.push_back(entity(
      {{"classname", "light_torch_small_walltorch"}, {"origin", "24 120 136"}, {"light", "200"}}));
  f.entities.push_back(entity(
      {{"classname", "light_torch_small_walltorch"}, {"origin", "488 264 136"}, {"light", "200"}}));
  std::vector<uint8_t> bsp, palette(768);
  if (!ge::brush::write_bsp(f, ge::brush::Family::v29, &bsp, &error)) return false;
  for (size_t i = 0; i < 256; ++i) {
    palette[i * 3] = static_cast<uint8_t>(std::min<size_t>(255, i + 30));
    palette[i * 3 + 1] = static_cast<uint8_t>(i * 7 / 8 + 20);
    palette[i * 3 + 2] = static_cast<uint8_t>(i * 3 / 4 + 10);
  }
  return ge::vfs::write_pak({{"gfx/palette.lmp", palette}, {"maps/halls.bsp", bsp}}, &out, &error);
}

// The pack's textures enhanced into `root` as the textures' stage leaves them (the kernel at 4x).
bool enhance_fixture(std::span<const uint8_t> pack, const std::filesystem::path& root,
                     std::string& error) {
  namespace ce = ge::classicenhance;
  ge::classic::Palette palette;
  std::vector<ce::PackTexture> textures;
  if (!ce::pack_textures(pack, &palette, &textures, &error)) return false;
  const std::filesystem::path dir = ge::classic::pack_dir(root, ge::assets::sha256_hex(pack));
  for (const ce::PackTexture& t : textures) {
    const ce::Enhanced e = ce::enhance_texture(t.name, t.indexed, t.width, t.height, palette);
    const std::filesystem::path at = dir / "textures" / ge::classic::safe_name(t.name);
    std::filesystem::create_directories(at);
    const std::pair<const char*, const ge::assets::Image*> maps[] = {{"albedo", &e.albedo},
                                                                     {"height", &e.height},
                                                                     {"normal", &e.normal},
                                                                     {"roughness", &e.roughness}};
    for (const auto& [name, img] : maps) {
      if (img->rgba.empty()) continue;
      if (!gl::write_png((at / (std::string(name) + ".png")).string(),
                         {img->width, img->height, img->rgba})) {
        error = "cannot write " + (at / name).string();
        return false;
      }
    }
  }
  if (!ge::classic::write_record(dir, "textures", "se-client fixture")) return false;
  // Each map's light rebaked (the lightmap stage's file), quickly: the halls are small.
  ge::vfs::Pak pak_dir;
  if (!ge::vfs::read_pak(pack, &pak_dir, &error)) return false;
  for (const ge::vfs::PakEntry& e : pak_dir.entries) {
    if (e.path.rfind("maps/", 0) != 0 || !e.path.ends_with(".bsp")) continue;
    ge::brush::Map map;
    if (!ge::brush::read_bsp(ge::vfs::pak_file(pack, e), &map, &error)) return false;
    const std::string stem = e.path.substr(5, e.path.size() - 9);
    ce::LightmapOptions o;
    o.samples = 16;
    if (!ce::light_map(map, stem, dir / "lightmaps", ce::texture_means(map, dir, palette.rgb),
                       &error, o)) {
      return false;
    }
  }
  return true;
}

// THE AXE'S SWINGS (`--swings=<n>`): from where the views left him, the player takes the axe
// (impulse 1) and holds attack for `n` swings, the world drawn in the enhanced look with the game's
// own axe in his hand a thirtieth of a second at a time. Each swing plays ONE of the axe's two
// swings (frames 1-4 or 5-8): the one the mod's weapon frame names as the swing starts. Shown as a
// sheet of the first swings' frames, a GIF of them all and a table of which swing each one was.
void film_swings(gl::Lab& lab, ge::gpu::Device& device, cl::WorldDraw& world,
                 const ge::gpu::Target& out, cl::Listen& l, cl::ViewState& shown,
                 cl::FxState& fx_state, cl::FxFrame& fx, cl::HeldState& held,
                 const shooters_edge::view::ViewSettings& settings,
                 std::span<const ge::viewmodel::HeldModel> weapons, double& t, int swings) {
  constexpr double kTic = 0.013;
  sh::MoveCmd cmd;
  cmd.msec = 13;
  cmd.angles = {l.view.x, l.view.y, 0};
  cmd.impulse = 1;  // the axe
  shooters_edge::view::HandFrame hand;
  for (int i = 0; i < 80; ++i) {  // the switch: the shotgun down, the axe up
    cl::listen_frame(l, cmd);
    cmd.impulse = 0;
    t += kTic;
    cl::frame_view(l, shown, 1, t, kTic);
    cl::step_fx(l, shown, fx_state, t, kTic, fx);
    hand = cl::step_held(l, shown, held, settings, weapons, t, kTic);
  }
  gl::LabTable table{"each swing", {"swing", "mod's weapon frame", "frames drawn", "which"}, {}};
  std::vector<gl::Picture> sheet, gif;
  std::vector<std::string> names;
  int seen = 0, firsts = 0, lo = 99, hi = 0, mod_frame = 0, last_frame = -1, shown_a = 0,
      shown_b = 0;
  bool on_sheet = false;
  const auto close_swing = [&] {
    if (seen == 0) return;
    const bool first = lo >= 1 && hi <= 4, second = lo >= 5 && hi <= 8;
    firsts += first ? 1 : 0;
    table.rows.push_back({std::to_string(seen), std::to_string(mod_frame),
                          std::to_string(lo) + ".." + std::to_string(hi),
                          first    ? "first"
                          : second ? "second"
                                   : "BOTH"});
    lab.metric("swing-" + std::to_string(seen) + ".one", first || second ? 1 : 0, "bool");
  };
  double next_draw = t;
  cmd.buttons = sh::kButtonAttack;
  const int shots_before = held.shots;
  for (int i = 0; seen < swings || held.hand.fire_t >= 0; ++i) {
    if (held.shots - shots_before >= swings) cmd.buttons = 0;
    if (i > 4000) break;
    cl::listen_frame(l, cmd);
    t += kTic;
    cl::frame_view(l, shown, 1, t, kTic);
    cl::step_fx(l, shown, fx_state, t, kTic, fx);
    hand = cl::step_held(l, shown, held, settings, weapons, t, kTic);
    if (hand.fired) {
      close_swing();
      ++seen;
      lo = 99;
      hi = 0;
      mod_frame = static_cast<int>(cl::field_named(l, 1, "weaponframe"));
      // The sheet: the first two swings of each of the two, as the program picked them.
      int& shown_of = mod_frame >= 5 ? shown_b : shown_a;
      on_sheet = shown_of++ < 2;
    }
    if (seen > 0) {
      for (const int f : {hand.frame_a, hand.frame_t > 0 ? hand.frame_b : hand.frame_a})
        if (f > 0) lo = std::min(lo, f), hi = std::max(hi, f);
    }
    if (seen == 0 || t < next_draw) continue;
    next_draw += 1.0 / 30;
    ge::render::FrameView view = cl::frame_view(l, shown, 0, t, 0);
    cl::draw_world(device, world, view, fx, &hand, 1.0 / 30, {}, out.view);
    const ge::gpu::Image img = ge::gpu::read_now(device, out);
    const gl::Picture pic{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba};
    if (seen <= 12) gif.push_back(gl::shrink(pic, 320));
    if (on_sheet && hand.frame_a != last_frame) {  // each frame a swing shows, once
      sheet.push_back(gl::shrink(pic, 320));
      names.push_back("swing " + std::to_string(seen) + " frame " + std::to_string(hand.frame_a));
      last_frame = hand.frame_a;
    }
  }
  close_swing();
  lab.metric("swings", seen, "count");
  lab.metric("swings.first", firsts, "count");
  lab.table(table);
  if (!sheet.empty())
    lab.shot({"swings",
              "the axe's swings, one at a time",
              "The player holds attack with the axe: each swing plays one of its two swings, "
              "frames 1-4 or 5-8, the one the game's own program picked, then the rest frame.",
              "each swing's frames inside one run of four, never the eight in a row (the sheet: "
              "the first two swings of each kind)",
              {{"map", lab.arg("map")}}},
             es::sheet_of(sheet, names, 4), gl::Det::measured);
  if (!gif.empty()) lab.attach("swings.gif", gl::encode_gif_frames(gif, 3), gl::Det::measured);
}

// THE JUMP AND THE DEATH (`--death=1`): from where the views left him, the player jumps once (the
// sounds the server starts for him named: the jump's own among them), then dies (the `kill`
// command), the world drawn in the enhanced look with the game's own weapon in his hand a tenth of
// a second at a time: the weapon sinks out of view as he falls (view/hand.hpp's death).
void film_death(gl::Lab& lab, ge::gpu::Device& device, cl::WorldDraw& world,
                const ge::gpu::Target& out, cl::Listen& l, cl::ViewState& shown,
                cl::FxState& fx_state, cl::FxFrame& fx, cl::HeldState& held,
                const shooters_edge::view::ViewSettings& settings,
                std::span<const ge::viewmodel::HeldModel> weapons, double& t) {
  constexpr double kTic = 0.013;
  sh::MoveCmd cmd;
  cmd.msec = 13;
  cmd.angles = {l.view.x, l.view.y, 0};
  shooters_edge::view::HandFrame hand;
  const auto tic = [&] {
    cl::listen_frame(l, cmd);
    t += kTic;
    cl::frame_view(l, shown, 1, t, kTic);
    cl::step_fx(l, shown, fx_state, t, kTic, fx);
    hand = cl::step_held(l, shown, held, settings, weapons, t, kTic);
  };
  for (int i = 0; i < 120; ++i) tic();  // a second and a half: on the ground, the weapon up
  l.sounds.clear();
  // The jump: the button held a few frames, then let go until he lands.
  int jumps = 0;
  gl::LabTable heard{"what the server played for him", {"moment", "sound", "channel"}, {}};
  const auto listen_for = [&](const char* moment) {
    for (const cl::DemoSound& d : l.sounds) {
      const std::string name =
          d.sound >= 0 && static_cast<size_t>(d.sound) < l.server->sounds.size()
              ? l.server->sounds[static_cast<size_t>(d.sound)]
              : "?";
      if (name.find("jmp") != std::string::npos) ++jumps;
      heard.rows.push_back({moment, name, std::to_string(d.channel)});
    }
    l.sounds.clear();
  };
  for (int i = 0; i < 100; ++i) {
    cmd.buttons = i < 6 ? sh::kButtonJump : 0;
    tic();
    listen_for("the jump");
  }
  lab.metric("jump.sounds", jumps, "count");
  // The death: the kill command, then a second and a half drawn a tenth of a second apart.
  l.rules->client_command(0, "kill");
  cmd.buttons = 0;
  std::vector<gl::Picture> sheet, gif;
  std::vector<std::string> names;
  int drawn_after = 0;
  for (int i = 0; i <= 120; ++i) {
    if (i > 0) tic();
    listen_for("the death");
    if (i % 3 != 0) continue;  // ~25 frames a second for the GIF
    ge::render::FrameView view = cl::frame_view(l, shown, 0, t, 0);
    cl::draw_world(device, world, view, fx, hand.drawn ? &hand : nullptr, 3 * kTic, {}, out.view);
    const ge::gpu::Image img = ge::gpu::read_now(device, out);
    const gl::Picture pic{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba};
    gif.push_back(gl::shrink(pic, 480));
    if (i % 9 == 0 && sheet.size() < 8) {  // a ninth of the frames on the sheet, 0.117 s apart
      sheet.push_back(gl::shrink(pic, 320));
      char at[32];
      std::snprintf(at, sizeof at, "%.2f s after", i * kTic);
      names.push_back(std::string(at) + (hand.drawn ? "" : ", gone"));
    }
    if (i * kTic > 1.0 && hand.drawn) ++drawn_after;
  }
  lab.metric("death.weapon-drawn-after-1s", drawn_after, "frames");
  lab.table(heard);
  if (!sheet.empty())
    lab.shot({"death",
              "the weapon as the player dies",
              "The player jumps once, then dies where he stands (the kill command), the game's own "
              "weapon in his hand: it sinks out of view as he falls, never left floating in front "
              "of a dead man's eyes.",
              "the weapon lower in each frame, gone by the time the view settles on the floor",
              {{"map", lab.arg("map")}}},
             es::sheet_of(sheet, names, 4), gl::Det::measured);
  if (!gif.empty()) lab.attach("death.gif", gl::encode_gif_frames(gif, 4), gl::Det::measured);
}

// THE WEAPON CHANGE (`--switch=1`): from where the views left him, the player is handed every
// weapon and changes twice, the world drawn in the enhanced look with the game's own weapons in
// his hand at every server tic (a 77th of a second): the shotgun put away and the rocket launcher
// raised (`r_viewmodel_switch`), then back to the shotgun with attack pressed a few tics into the
// change, so the shotgun is rushed up firing (`r_viewmodel_switch_fire`). A sheet of each change, a
// GIF of both and a chart of how far the weapon is put away against time.
void film_switch(gl::Lab& lab, ge::gpu::Device& device, cl::WorldDraw& world,
                 const ge::gpu::Target& out, cl::Listen& l, cl::ViewState& shown,
                 cl::FxState& fx_state, cl::FxFrame& fx, cl::HeldState& held,
                 const shooters_edge::view::ViewSettings& settings,
                 std::span<const ge::viewmodel::HeldModel> weapons, double& t) {
  constexpr double kTic = 0.013;
  cl::set_field_named(l, 1, "items", 1 + 2 + 4 + 8 + 16 + 32 + 64 + 4096);
  cl::set_field_named(l, 1, "ammo_shells", 100);
  cl::set_field_named(l, 1, "ammo_rockets", 100);
  sh::MoveCmd cmd;
  cmd.msec = 13;
  cmd.angles = {l.view.x, l.view.y, 0};
  shooters_edge::view::HandFrame hand;
  const auto tic = [&] {
    cl::listen_frame(l, cmd);
    cmd.impulse = 0;
    t += kTic;
    cl::frame_view(l, shown, 1, t, kTic);
    cl::step_fx(l, shown, fx_state, t, kTic, fx);
    hand = cl::step_held(l, shown, held, settings, weapons, t, kTic);
  };
  cmd.impulse = 2;  // the shotgun in hand, up, before the film starts
  for (int i = 0; i < 80; ++i) tic();
  std::vector<gl::Picture> gif;
  gl::LineChart lc;
  lc.frame = {"how far the weapon is put away through a change",
              "r_viewmodel_switch " + ge::core::num::to_fixed(settings.switch_s, 2) +
                  " s, r_viewmodel_switch_fire " +
                  ge::core::num::to_fixed(settings.switch_fire, 0) + "x",
              "t from the change (s)", "put away (0 up, 1 out of view)"};
  lc.spikes = false;
  struct Change {
    const char* id;
    const char* title;
    int impulse;
    int fire_at;  // the tic attack is pressed (-1: never)
  };
  const Change changes[2] = {{"switch", "shotgun to rocket launcher, no shot", 7, -1},
                             {"switch-fire", "rocket launcher to shotgun, attack 3 tics in", 2, 3}};
  for (const Change& c : changes) {
    cmd.impulse = static_cast<uint8_t>(c.impulse);
    gl::Trace trace{c.title, {}, {}};
    std::vector<gl::Picture> sheet;
    std::vector<std::string> names;
    double done_s = -1, first_shot_s = -1, lowered_at_shot = -1;
    for (int i = 0; i < 40; ++i) {
      cmd.buttons = c.fire_at >= 0 && i >= c.fire_at && i < c.fire_at + 2 ? sh::kButtonAttack : 0;
      tic();
      const double at = (i + 1) * kTic;
      trace.x.push_back(at);
      trace.y.push_back(hand.lowered);
      if (hand.fired && first_shot_s < 0) {
        first_shot_s = at;
        lowered_at_shot = hand.lowered;
      }
      if (done_s < 0 && i > 0 && !hand.switching) done_s = at;
      if (i < 24) {
        ge::render::FrameView view = cl::frame_view(l, shown, 0, t, 0);
        cl::draw_world(device, world, view, fx, hand.drawn ? &hand : nullptr, kTic, {}, out.view);
        const ge::gpu::Image img = ge::gpu::read_now(device, out);
        const gl::Picture pic{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba};
        gif.push_back(gl::shrink(pic, 480));
        if (sheet.size() < 16 && (done_s < 0 || at <= done_s + kTic)) {
          sheet.push_back(gl::shrink(pic, 320));
          char name[64];
          std::snprintf(name, sizeof name, "%.3f s%s%s", at, hand.fired ? ", fired" : "",
                        hand.rushed ? ", rushed" : "");
          names.push_back(name);
        }
      }
    }
    lab.metric(std::string(c.id) + ".done-s", done_s, "s");
    if (first_shot_s >= 0) {
      lab.metric(std::string(c.id) + ".shot-s", first_shot_s, "s");
      lab.metric(std::string(c.id) + ".lowered-at-shot", lowered_at_shot, "share");
      lc.marks.push_back({first_shot_s, "shot"});
    }
    lc.traces.push_back(trace);
    for (int i = 0; i < 40; ++i) tic();  // settle between the two
    if (!sheet.empty())
      lab.shot(
          {c.id,
           std::string("the weapon change: ") + c.title,
           c.fire_at < 0
               ? "The player changes from the shotgun to the rocket launcher (impulse 7) and "
                 "does nothing else, the game's own weapons in hand, a frame every server tic: "
                 "the shotgun drops out of view and the launcher comes up."
               : "The player changes back to the shotgun (impulse 2) and presses attack three "
                 "tics later, while the launcher is on its way down: the launcher is gone and "
                 "the shotgun is rushed up from low in the picture, firing as it comes.",
           c.fire_at < 0 ? "the whole change in about a fifth of a second, no frame jumping"
                         : "the shotgun up within a few tics of the shot, its flash low in the "
                           "first frames",
           {{"map", lab.arg("map")}}},
          es::sheet_of(sheet, names, 4), gl::Det::measured);
  }
  const gl::Chart chart = gl::line_chart(lc);
  lab.shot(
      {"switch-chart",
       chart.title,
       "How far the weapon in hand is put away (0 up, 1 out of view) each tic from the "
       "change: the calm change goes down and up in r_viewmodel_switch; the one fired during it "
       "jumps to the new weapon low in the picture on the shot and comes up "
       "r_viewmodel_switch_fire "
       "times faster.",
       "the fired line back at 0 well before the calm one",
       {{"map", lab.arg("map")}}},
      gl::to_picture(chart.plot), gl::Det::measured);
  if (!gif.empty()) lab.attach("switch.gif", gl::encode_gif_frames(gif, 4), gl::Det::measured);
}

// The enhanced cache the modern side reads (the window's own lookup, classic/enhance/cached.hpp)
// and the folder its packs' key names, found or not, with the switches that read it: where a
// machine's cache is not taken, the line says which folder the packs asked for.
void note_enhance_cache(gl::Lab& lab, const cl::SearchPath& files,
                        const shooters_edge::look::Picture& picture) {
  const std::vector<std::span<const uint8_t>> packs = ge::classic::content::content_packs(files);
  std::vector<std::string> digests;
  digests.reserve(packs.size());
  for (const std::span<const uint8_t> p : packs) digests.push_back(ge::assets::sha256_hex(p));
  const std::filesystem::path asked =
      packs.empty()
          ? std::filesystem::path{}
          : ge::classic::pack_dir(ge::classic::default_cache_root(), ge::classic::set_key(digests));
  const std::filesystem::path found = ge::classic::content_cache(files);
  lab.note("enhance cache: " + (found.empty() ? "none at " + asked.string() : found.string()) +
           " (" + std::to_string(packs.size()) + " packs; r_enhance " +
           (picture.enhance ? "1" : "0") + ", r_textures_upscale " +
           (picture.ce.textures ? "1" : "0") + ", r_relief " + (picture.ce.relief ? "1" : "0") +
           ")");
}

// A game folder's map from its start, four ways, classic beside enhanced (private pictures), or
// `--game=fixture`'s halls (pictures for anywhere).
void run_game(gl::Lab& lab, uint32_t w, uint32_t h) {
  const std::string folder = lab.arg("game");
  std::string error;
  cl::SearchPath files;
  ge::progs::Progs progs;
  cl::Listen l;
  if (folder == "fixture") {
    std::vector<uint8_t> pak;
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "ge_se_client_fixture_cache";
    std::filesystem::remove_all(root);
    if (!fixture_game(pak, error) || !enhance_fixture(pak, root, error) ||
        !cl::add_archive(files, "pak0.pak", std::move(pak), error)) {
      lab.fail(error, "Read the reason above. Skill: classicenhance.");
      return;
    }
    // The window finds a pack's cache under this root (shooters_edge/classic/enhance/cache.hpp).
#if defined(_WIN32)
    _putenv_s("GE_CLASSIC_CACHE", root.string().c_str());
#else
    setenv("GE_CLASSIC_CACHE", root.string().c_str(), 1);  // NOLINT(concurrency-mt-unsafe)
#endif
  } else {
    const size_t cut = folder.find_last_of('/');
    const std::string base = cut == std::string::npos ? "." : folder.substr(0, cut);
    const std::string game = cut == std::string::npos ? folder : folder.substr(cut + 1);
    if (!cl::open_game_dir(base, game, files, error)) {
      lab.fail(error, "Read the reason above. Skill: shooter.");
      return;
    }
  }
  if (!shooters_edge::labs::stage_asked(lab, files)) return;
  // `--progs`: a program of our own by name (campaign), or
  // `pack` for the packs' own progs.dat; else the arena variant.
  if (lab.arg("progs") == "pack") {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = cl::find_file(files, "progs.dat", store);
    if (!ge::progs::load_progs(bytes.data(), bytes.size(), progs, error, ge::progs::every_form())) {
      lab.fail("se-client: the pack's progs.dat: " + error,
               "Pass a game folder whose packs hold a progs.dat. Skill: progs.");
      return;
    }
  } else if (const std::string& own = lab.arg("progs"); !own.empty()) {
    if (!shooters_edge::server::own_mod(own, progs, error)) {
      lab.fail("se-client: " + error, "Pass --progs=campaign or pack. Skill: progs.");
      return;
    }
  } else if (!cl::baseline_progs(progs, error)) {
    lab.fail(error, "Read the reason above. Skill: shooter.");
    return;
  }
  cl::ListenOptions lo = shooters_edge::net::listen_options();
  lo.files = &files;  // as the window: the next map, and a brush model file's bounds
  // A mod folder's compiled module (its qwprogs.qvm) plays the match, as in the window.
  std::vector<uint8_t> module;
  if (lab.arg("progs").empty()) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> qvm = cl::find_file(files, "qwprogs.qvm", store);
    module.assign(qvm.begin(), qvm.end());
    if (!module.empty()) lab.note("the mod's compiled module qwprogs.qvm plays the match");
  }
  lo.module = &module;
  // Or its game library of Quake II's interface, as in the window.
  std::string library;
  if (std::filesystem::path lib;
      lab.arg("progs").empty() && !files.folder.empty() &&
      shooters_edge::server::find_native_library(
          std::filesystem::path(files.folder).parent_path(),
          std::filesystem::path(files.folder).filename().string(), "", lib) &&
      lib.parent_path() == std::filesystem::path(files.folder)) {
    library = lib.string();
    lab.note("the mod's game library " + lib.filename().string() + " plays the match");
  }
  lo.native_library = &library;
  // `--lobby=1`: a deathmatch lobby, as `sv_lobby 1` starts one, so `--say=addbot` seats bots.
  lo.lobby = lab.arg("lobby") == "1";
  if (cl::single_player(progs)) lo.console.emplace_back("deathmatch 0");  // as NEW GAME starts it
  // `--episodes=<done>`: a campaign as the full game, the episodes done that many bits
  // (sv_episodes_done), the start map's bars shut in front of the ones not open yet.
  if (const std::string& done = lab.arg("episodes"); !done.empty()) {
    const shooters_edge::profiles::GameProfile& game = shooters_edge::profiles::q1_game();
    lo.registered = true;
    lo.episodes.start_map = std::string(shooters_edge::profiles::content_of(game).start_map);
    lo.episodes.first_maps.assign(game.episode_maps.begin(), game.episode_maps.end());
    lo.console.emplace_back("sv_episodes_done " + done);
  }
  // `--server`: the server's lines before the map starts (`coop 1`: the campaign as a coop game,
  // as MULTIPLAYER > NEW GAME's COOPERATIVE and `coopgame` start it).
  const std::string server_lines = lab.arg("server");
  for (size_t a = 0; a < server_lines.size();) {
    const size_t b = std::min(server_lines.find(';', a), server_lines.size());
    if (b > a) lo.console.push_back(server_lines.substr(a, b - a));
    a = b + 1;
  }
  // `--remix=<install>`: classic remix on, that install the other full game (`--remix-game`, the
  // Quake II by default), so `--map` may name one of its maps, played here with this game's items.
  cl::RemixFiles remix;
  std::unique_ptr<cl::LoadedMap> map;
  if (const std::string& other = lab.arg("remix"); !other.empty() && folder != "fixture") {
    const size_t cut = folder.find_last_of('/');
    cl::RemixState state;
    state.on = true;
    state.other = lab.arg("remix-game");
    state.other_basedir = other;
    std::string said;
    std::string_view played = "q1";  // the game whose base folder `--game` names
    const std::string leaf = cut == std::string::npos ? folder : folder.substr(cut + 1);
    for (const ge::classic::content::Profile& p : ge::classic::content::kProfiles)
      if (p.base_dir == leaf) played = p.id;
    if (cl::open_remix(remix, state, played, cut == std::string::npos ? "." : folder.substr(0, cut),
                       cut == std::string::npos ? folder : folder.substr(cut + 1), error)) {
      // `--remix-monsters=1` (`cr_monsters` naming the other game): its monsters in the map.
      for (const ge::classic::content::Profile& p : ge::classic::content::kProfiles)
        if (lab.arg("remix-monsters") == "1" && p.id == state.other) remix.monsters = p.id;
      map = cl::load_remixed_map(files, lab.arg("map"), &remix, error, &said);
    }
    if (!map) {
      lab.fail(error, "Read the reason above. Skill: shooter.");
      return;
    }
    lab.note(said);
    // `--remix-items=1` (`cr_items` naming the other game): this game's rules wear its things.
    // Quake II's rules wear Quake's by name instead (`sv_wear`).
    if (lab.arg("remix-items") == "1") {
      remix.worn = shooters_edge::profiles::remix_arsenal(played, state.other);
      remix.looks = shooters_edge::profiles::remix_looks(played, state.other);
      lo.arsenal = cl::worn_lines(remix, lo.arsenal);
    }
    // `--remix-models=1` (`cr_models` naming the other game): every player its figure.
    if (lab.arg("remix-models") == "1")
      remix.figure = shooters_edge::profiles::remix_figure(played, state.other);
    if (!map->from_game.empty() || remix.from_files()) {
      files = std::move(remix.files);
      lo.files = &files;
    }
  } else {
    map = cl::load_named_map(files, lab.arg("map"), error);
  }
  if (!map || !cl::listen_start(l, progs, std::move(map), lo, error)) {
    lab.fail(error, "Read the reason above. Skill: shooter.");
    return;
  }
  if (!lab.arg("remix").empty() && l.server != nullptr) {  // what the remixed map stands up
    int shown = 0;
    for (int i = sh::kMaxClients + 1; i < l.server->sv.num_edicts; i++)
      shown +=
          !l.server->sv.edicts[size_t(i)].free && l.server->sv.edicts[size_t(i)].modelindex > 0;
    lab.metric("remix.entities_shown", shown, "entities with a model after the start");
  }
  if (!lab.arg("episodes").empty() && l.campaign_host)
    lab.metric("episodes.bars_shut", static_cast<double>(l.campaign_host->bars.shut.size()),
               "the start map's bars kept shut in front of episodes not open");
  auto device = ge::gpu::create_device({.label = "se-client", .validation = 1});
  if (!device) {
    lab.fail("no GPU device", "Install Mesa's Vulkan drivers. Skill: gpu.");
    return;
  }
  shooters_edge::look::Picture looks[2];
  ge::console::Console con[2];
  for (int k = 0; k < 2; ++k) {
    shooters_edge::look::add_picture_cvars(con[k], looks[k]);
    shooters_edge::menu::add_quality(con[k]);  // `--cvars="r_quality 5"`: a level of the preset
    if (remix.figure != nullptr) looks[k].all_figures = remix.figure->folder;
  }
  const std::string before = lab.arg("before");
  con[0].execute(before.empty() ? "r_look classic" : before);
  // `--ruleset=<name>`: the right side under that competition ruleset
  // (shooters_edge/classic/rulesets.hpp), chosen before the cvars, so a held one refuses them as
  // the console would.
  std::unique_ptr<ge::console::Rulesets> rules;
  if (const std::string rs = lab.arg("ruleset"); !rs.empty()) {
    rules = std::make_unique<ge::console::Rulesets>(con[1]);
    const bool q2 =
        folder.ends_with("/" + std::string(ge::classic::content::find_profile("q2")->base_dir));
    rules->set_book(q2 ? ge::classic::q2_rulesets() : ge::classic::qw_rulesets());
    con[1].execute("ruleset " + rs);
    rules->update();
  }
  con[1].execute(lab.arg("cvars"));
  con[1].execute(lab.cvars());  // the runner's --cvars on the modern side (`ge lab pair`)
  if (!rules) {
    for (const std::string& line : con[1].output()) lab.note(line);  // a name unknown, a refusal
  }
  note_enhance_cache(lab, files, looks[1]);
  if (rules) {
    int held = 0;
    for (const std::string& line : con[1].output()) {
      lab.note(line);
      held += line.find(" is locked by the ") != std::string::npos;
    }
    lab.metric("ruleset.refused_sets", held, "sets the ruleset refused on the right side");
  }
  // `--warp`: another player stood there warping, and the local player's own arrival through his
  // eyes with the weapon in hand (the enhanced side alone draws them).
  float warp_at[4] = {0, 0, 0, 0};
  const bool warp = std::sscanf(lab.arg("warp").c_str(), "%f,%f,%f,%f", &warp_at[0], &warp_at[1],
                                &warp_at[2], &warp_at[3]) == 4;
  // `--swings`: the player takes the axe and swings it, the game's own held weapons in his hand.
  const int swings = std::max(0, static_cast<int>(lab.arg_num("swings")));
  // `--death`: the player jumps once and dies, the game's own held weapons in his hand.
  const bool death = lab.arg("death") == "1";
  // `--switch`: the player changes weapons, calmly and firing, the game's own in his hand.
  const bool change = lab.arg("switch") == "1";
  std::vector<ge::viewmodel::HeldModel> weapons;
  // `--hand`: the weapon in hand in every view, the game's own (client/held.hpp), raised over the
  // classic status bar as the window raises it.
  const bool in_hand = lab.arg("hand") == "1";
  cl::HeldState held;
  // The played game's adapter draws: Quake II's when `--game` is its base folder.
  const cl::GameAdapter& draw_game =
      folder.ends_with("/" + std::string(ge::classic::content::find_profile("q2")->base_dir))
          ? cl::q2_adapter()
          : cl::qw_adapter();
  if (swings > 0 || death || change || in_hand) {
    // The other game's weapons in the hand while the rules wear its things (remix.hpp), from the
    // files both games' packs are in.
    // A hosted game library reads Quake II's set from the mod's folder over Quake II's packs.
    if (library.empty()) std::swap(files, remix.files);
    held.hand.at_eye =
        cl::load_worn_held(draw_game, remix, library.empty() ? remix.files : files, {}, weapons);
    if (library.empty()) std::swap(files, remix.files);
    if (!held.hand.at_eye) lab.note("no weapon is drawn: the game's held weapons did not load");
  } else if (warp && !shooters_edge::view::load_weapon_models(lab.arg("models"), weapons, &error)) {
    lab.note("no weapon is drawn: " + error);
  }
  cl::WorldDrawPtr world[2];
  for (int k = 0; k < 2; ++k) {
    const std::span<const ge::viewmodel::HeldModel> held_models =
        k == 1 || in_hand ? std::span<const ge::viewmodel::HeldModel>(weapons)
                          : std::span<const ge::viewmodel::HeldModel>();
    world[k] =
        cl::create_world_draw(*device, files, *l.map, w, h, wgpu::TextureFormat::RGBA8Unorm,
                              looks[k], held_models, error, {l.server->models, {}, {}}, draw_game);
    if (!world[k]) {
      lab.fail(error, "Read the gpu: lines above. Skill: render.");
      return;
    }
  }
  // `--loaded`: console commands the modern side runs once the map is loaded, as the server's
  // would (`fog 0.05 0.3 0.25 0.2`: a fog until the next map).
  con[1].execute(lab.arg("loaded"));
  ge::gpu::Target out = ge::gpu::create_target(*device, "se-client.final", w, h);
  // The HUD over every view, in the art `--hud` picks (auto, classic or free): the packs'
  // own status bar pictures (`auto`, `classic`) or the free set (`free`).
  se::Hud hud = se::make_hud();
  se::HudArt free_art = se::free_art();
  free_art.finish();
  se::HudArt classic_art;
  {
    const auto find = [&files](std::string_view p, std::vector<uint8_t>& store) {
      return cl::find_file(files, p, store);
    };
    std::string why;
    if (!se::classic_art_from_packs(find, &classic_art, &why)) lab.note(why);
  }
  ge::console::Console hud_con;  // `--hudcvars`: hud_style, viewsize and the hud_ cvars
  se::add_cvars(hud_con, hud);
  hud_con.execute(lab.arg("hudcvars"));
  const std::string hud_art = lab.arg("hud").empty() ? "auto" : lab.arg("hud");
  const se::HudArt& art = se::pick_art(hud_art, classic_art, free_art);
  lab.metric("hud.classic_art", &art == &classic_art ? 1 : 0, "");
  cl::ViewState shown;
  // `--locs`' places (team lines name them; `--locdraw=1` stands loc_draw's markers at them).
  ge::console::Console place_words{false};
  cl::PlaceNames places_named;
  cl::SearchPath no_files;
  cl::add_place_commands(place_words, places_named, cl::qw_adapter(), no_files,
                         [&l](sh::Vec3f& at) {
                           if (l.server == nullptr || l.server->sv.edicts.size() < 2) return false;
                           const auto& me = l.server->sv.edicts[1].origin;
                           at = {me[0], me[1], me[2]};
                           return true;
                         });
  if (l.map)
    places_named.clear_line = [&l](sh::Vec3f a, sh::Vec3f b) {
      const sh::Vec3f e = cl::line_end(l.map->bsp, a, b);
      return e.x == b.x && e.y == b.y && e.z == b.z;
    };
  const std::string locs = lab.arg("locs");
  for (size_t a = 0; a < locs.size();) {
    const size_t b = std::min(locs.find(';', a), locs.size());
    float x = 0, y = 0, z = 0;
    int used = 0;
    if (std::sscanf(locs.substr(a, b - a).c_str(), "%f,%f,%f,%n", &x, &y, &z, &used) >= 3)
      ge::classic::add_loc(places_named.locs, {x, y, z}, locs.substr(a + used, b - a - used));
    a = b + 1;
  }
  if (lab.arg("locdraw") == "1") place_words.execute("loc_draw 1");
  cl::FxState fx_state = cl::fx_state_for(&places_named);
  cl::FxFrame fx;
  const shooters_edge::view::ViewSettings view_settings;
  shooters_edge::view::HandFrame hand;
  double t = 0;
  for (int i = 0; i < 80; i++) {
    cl::listen_frame(l, {});
    t += 0.013;
    cl::frame_view(l, shown, 1, t, 0.013);
    cl::step_fx(l, shown, fx_state, t, 0.013, fx);
    if (warp || in_hand) hand = cl::step_held(l, shown, held, view_settings, weapons, t, 0.013);
  }
  // `--say`: lines the player types at the console (`vote fraglimit 30;vote rules`), half a second
  // apart, and what the server prints back in the HUD's feed as the window shows it.
  const std::string say = lab.arg("say");
  size_t told = l.prints.size();
  for (size_t a = 0; a < say.size();) {
    const size_t b = std::min(say.find(';', a), say.size());
    cl::listen_lobby(l, say.substr(a, b - a));
    for (int i = 0; i < 38; i++) {
      cl::listen_frame(l, {});
      t += 0.013;
      cl::frame_view(l, shown, 1, t, 0.013);
      cl::step_fx(l, shown, fx_state, t, 0.013, fx);
      for (; told < l.prints.size(); told++)
        hud.notify.push(l.prints[told], se::hud_style().ink, t);
    }
    a = b + 1;
  }
  if (!say.empty()) {
    lab.metric("said.prints", static_cast<double>(l.prints.size()), "");
    for (const std::string& line : l.prints) lab.note("said: " + line);
    // The centre prints over the same time (a program's welcome, a pickup's words).
    lab.metric("said.centres", static_cast<double>(l.centres.size()), "");
    for (const std::string& line : l.centres)
      if (!line.empty()) lab.note("centre: " + line);
  }
  // `--botinfo="model cyborg;skin oni911"`: those user info keys on every player but you (the
  // companions `--say=addbot` seated), as if each had set them.
  const std::string botinfo = lab.arg("botinfo");
  for (size_t a = 0; a < botinfo.size() && l.server != nullptr;) {
    const size_t b = std::min(botinfo.find(';', a), botinfo.size());
    const std::string pair = botinfo.substr(a, b - a);
    const size_t gap = pair.find(' ');
    if (gap != std::string::npos)
      for (int i = 1; i < sh::kMaxClients; i++) {
        auto& info = l.server->clients[size_t(i)].userinfo;
        if (!l.server->clients[size_t(i)].active) continue;
        const std::string key = pair.substr(0, gap), value = pair.substr(gap + 1);
        auto it =
            std::find_if(info.begin(), info.end(), [&](const auto& kv) { return kv.first == key; });
        if (it != info.end())
          it->second = value;
        else
          info.emplace_back(key, value);
      }
    a = b + 1;
  }
  // The views: `--views` (x,y,z,yaw,pitch in the map's units and degrees, ';' between), the
  // player stood there; else the start, four ways.
  struct Place {
    bool moved = false;
    float at[3] = {0, 0, 0};
    float yaw = 0, pitch = 0;
  };
  std::vector<Place> places;
  const std::string views = lab.arg("views");
  for (size_t a = 0; a < views.size();) {
    const size_t b = std::min(views.find(';', a), views.size());
    Place p;
    p.moved = std::sscanf(views.substr(a, b - a).c_str(), "%f,%f,%f,%f,%f", &p.at[0], &p.at[1],
                          &p.at[2], &p.yaw, &p.pitch) == 5;
    if (p.moved) places.push_back(p);
    a = b + 1;
  }
  if (places.empty()) {
    for (int turn = 0; turn < 4; ++turn) {
      Place p;
      p.yaw = l.view.y + static_cast<float>(90 * turn);
      p.pitch = l.view.x;
      places.push_back(p);
    }
  }
  // `--fields="items 8388735; weapon 8388608"`: the player's fields set by name before the views
  // (a mission pack's weapons and items, its `items2`), then a second and a half run so the
  // pickups' flash is over.
  if (const std::string fields = lab.arg("fields"); !fields.empty()) {
    for (size_t a = 0; a < fields.size();) {
      const size_t b = std::min(fields.find(';', a), fields.size());
      std::istringstream one(fields.substr(a, b - a));
      std::string name;
      double value = 0;
      if (one >> name >> value) cl::set_field_named(l, 1, name.c_str(), static_cast<float>(value));
      a = b + 1;
    }
    se::fill_hud(hud, cl::status_of(l, t), art);  // the HUD sees the pickups now
    for (int i = 0; i < 120; i++) {
      cl::listen_frame(l, {});
      t += 0.013;
      cl::frame_view(l, shown, 1, t, 0.013);
    }
  }
  // `--weapon=<impulse>`: every weapon and ammunition given, that one taken in hand and raised.
  if (const int impulse = static_cast<int>(lab.arg_num("weapon")); impulse > 0) {
    cl::set_field_named(l, 1, "items", 1 + 2 + 4 + 8 + 16 + 32 + 64 + 4096);
    for (const char* ammo : {"ammo_shells", "ammo_nails", "ammo_rockets", "ammo_cells"})
      cl::set_field_named(l, 1, ammo, 100);
    sh::MoveCmd cmd;
    cmd.msec = 13;
    cmd.angles = {l.view.x, l.view.y, 0};
    cmd.impulse = static_cast<uint8_t>(impulse);
    for (int i = 0; i < 60; i++) {
      cl::listen_frame(l, cmd);
      cmd.impulse = 0;
      t += 0.013;
      cl::frame_view(l, shown, 1, t, 0.013);
      if (in_hand) hand = cl::step_held(l, shown, held, view_settings, weapons, t, 0.013);
    }
  }
  const char* kLooks[2] = {before.empty() ? "classic" : "before", "enhanced"};
  for (size_t v = 0; v < places.size(); ++v) {
    const Place& p = places[v];
    auto& player = l.server->sv.edicts[1];
    if (p.moved) {
      player.origin = {p.at[0], p.at[1], p.at[2]};
      player.velocity = {};
    }
    l.view.x = p.pitch;
    l.view.y = p.yaw;
    const int settle = std::max(4, static_cast<int>(lab.arg_num("settle")));
    // Under Quake II's rules the player is its own: stood there once, then left to the rules (a
    // teleporter he is stood in takes him).
    if (shooters_edge::server::Q2Server* q2 =
            l.rules ? shooters_edge::server::q2_of(*l.rules) : nullptr;
        q2 != nullptr && p.moved)
      for (int k = 0; k < 3; k++) {
        q2->players[0].move.origin[k] = ge::core::num::to_int32(double(p.at[k]) * 8);
        q2->players[0].move.velocity[k] = 0;
      }
    for (int i = 0; i < settle; i++) {  // the eyes and the effects settle (the screen's blend, say)
      if (p.moved) player.origin = {p.at[0], p.at[1], p.at[2]};
      player.velocity = {};
      if (i >= 4) cl::listen_frame(l, {});  // the world runs on: monsters notice, move and fire
      t += 0.013;
      cl::frame_view(l, shown, 1, t, 0.013);
      cl::step_fx(l, shown, fx_state, t, 0.013, fx);
      if (warp || in_hand) hand = cl::step_held(l, shown, held, view_settings, weapons, t, 0.013);
    }
    // `--point=1`: what the player points at from here as team chat's `%t` says it, in the feed.
    // `--teamsay=<line>`: the line as say_team sends it from here, its `$` macros and percent
    // codes filled from the player's state and `--locs`' places.
    std::string pointed;
    const std::string teamsay = lab.arg("teamsay");
    if ((lab.arg("point") == "1" || !teamsay.empty()) && l.map) {
      ge::console::Console words{false};
      cl::TeamChat chat;
      cl::add_team_chat(words, chat);
      chat.scene = [&l] { return cl::point_scene(l); };
      chat.places = &places_named;
      chat.status = cl::status_of(l, t);
      chat.status.t = t;
      pointed = teamsay.empty()
                    ? cl::fill_team_codes(words, chat, "%t")
                    : cl::fun_characters(
                          cl::fill_team_codes(words, chat, words.expand_text(teamsay)), true);
      hud.notify.push("(Sailor): " + pointed, se::hud_style().ink, t - 0.05);  // shown from now
      lab.note("view " + std::to_string(v) + (teamsay.empty() ? " points at: " : " says: ") +
               pointed);
    }
    ge::render::FrameView view;
    cl::Q2Bar worn_bar, own_bar;
    worn_bar.files = &files;
    own_bar.files = &files;
    const auto shoot = [&](const std::string& tag) {
      fx.births.clear();
      view = cl::frame_view(l, shown, 0, t, 0);
      ge::ui::DrawList overlay;
      overlay.begin(static_cast<int>(w), static_cast<int>(h));
      // The window's choice (q2_worn_bar.hpp): Quake II's own bar, Quake II's over the classic
      // status, or the game's HUD (the classic bar over Quake II's player wearing its things).
      const shooters_edge::server::Q2Server* sq =
          l.rules ? shooters_edge::server::q2_of(*l.rules) : nullptr;
      const ge::hud::CrosshairSettings crosshair;  // the default mark
      if (cl::draw_q2_bars(overlay, own_bar, worn_bar, l.rules, files, remix,
                           sq != nullptr ? cl::worn_status(*sq, t) : cl::status_of(l, t),
                           !l.campaign_host, &crosshair, {}, t, static_cast<int>(w),
                           static_cast<int>(h))) {
        view.shift_y = 0;  // Quake II's bar
      } else {
        se::fill_hud(hud, sq != nullptr ? cl::worn_status(*sq, t) : cl::status_of(l, t), art);
        // Drawn twice: the first places the bars, the view's shift over them raises the crosshair.
        for (int pass = 0; pass < 2; ++pass) {
          overlay.begin(static_cast<int>(w), static_cast<int>(h));
          hud.layout.draw(
              overlay, hud.layout.frame(static_cast<int>(w), static_cast<int>(h), se::hud_style()),
              se::hud_style());
          view.shift_y = se::view_over_bars(hud, static_cast<int>(h));
        }
      }
      // The corner's readouts (scr_showspeed, scr_clock; the frame rate is the window's alone).
      const ge::platform::Pacing no_rate;
      cl::draw_corners(overlay, static_cast<int>(w), static_cast<int>(h), no_rate, hud.readouts,
                       cl::corner_readings(&l));
      const shooters_edge::view::HandFrame* shown_hand = in_hand && hand.drawn ? &hand : nullptr;
      for (int k = 0; k < 2; ++k) {
        // The flames and the bonfires' sparks run a second in, ending on the view's
        // moment.
        for (int f = 0; f < 29; ++f) {
          ge::render::FrameView run_in = view;
          run_in.time_s = view.time_s - (29 - f) / 30.0;
          cl::draw_world(*device, *world[k], run_in, fx, nullptr, 1.0 / 30, {}, out.view);
        }
        cl::draw_world(*device, *world[k], view, fx, shown_hand, 1.0 / 30, overlay, out.view);
        const ge::gpu::Image img = ge::gpu::read_now(*device, out);
        const std::string id = std::string(kLooks[k]) + "-" + std::to_string(v) + tag;
        lab.shot({id,
                  id,
                  "View " + std::to_string(v) + " in the " + kLooks[k] + " look" +
                      (tag.empty() ? std::string(".") : ", after the player fired.") +
                      (pointed.empty()
                           ? std::string()
                           : (teamsay.empty() ? " %t says: " : " The team hears: ") + pointed),
                  "the map from the player's eyes",
                  {{"map", lab.arg("map")}, {"views", views}}},
                 gl::Picture{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba},
                 gl::Det::measured);
        // THE FILM (--film=<frames>): the enhanced look run on from the view's moment, a thirtieth
        // of a second a frame, kept as an animated GIF (the flames, the sparks, the water moving).
        // With `--hand`, the weapon in hand is stepped through the film at rest (its breath), from
        // `--exertion` (0..1: how hard the body has just worked, as after a run; else as it is).
        const int film = k == 1 ? static_cast<int>(lab.arg_num("film")) : 0;
        std::vector<gl::Picture> frames;
        const double step = lab.arg_num("film-step");
        if (film > 0 && in_hand && !lab.arg("exertion").empty())
          held.hand.place.exertion = ge::core::clamp(lab.arg_num("exertion"), 0.0, 1.0);
        double film_t = t;
        for (int f = 1; f <= film; ++f) {
          ge::render::FrameView on = view;
          on.time_s = view.time_s + f * step;
          const shooters_edge::view::HandFrame* film_hand = nullptr;
          if (in_hand) {
            film_t += step;
            hand = cl::step_held(l, shown, held, view_settings, weapons, film_t, step);
            film_hand = hand.drawn ? &hand : nullptr;
          }
          cl::draw_world(*device, *world[k], on, fx, film_hand, step,
                         in_hand ? overlay : ge::ui::DrawList{}, out.view);
          const ge::gpu::Image fi = ge::gpu::read_now(*device, out);
          frames.push_back(gl::shrink(
              gl::Picture{static_cast<int>(fi.width), static_cast<int>(fi.height), fi.rgba}, 640));
        }
        if (!frames.empty())
          lab.attach(
              "film-" + std::to_string(v) + tag + ".gif",
              gl::encode_gif_frames(frames, std::max(2, static_cast<int>(std::lround(step * 100)))),
              gl::Det::measured);
      }
    };
    shoot("");
    // `--fire=<frames>`: then the player holds attack that long where he stands (the view's
    // aim), the world runs on, and the views are drawn again (`-fired`).
    if (const int fire = static_cast<int>(lab.arg_num("fire")); fire > 0) {
      const auto alive = [&] {
        int n = 0;
        for (int e = 1; e < l.server->sv.num_edicts; e++)
          n += l.server->sv.edicts[static_cast<size_t>(e)].free ? 0 : 1;
        return n;
      };
      const int alive_before = alive();
      const int fire_film = static_cast<int>(lab.arg_num("fire-film"));
      std::vector<gl::Picture> shot_film;
      std::vector<std::string> shot_names;
      size_t cases_most = 0;  // the most spent cases out at once during the film (anyone's)
      // The film's hand throws its spent cases as the window's does (r_shells, the enhanced look).
      cl::HeldFire held_fire;
      if (fire_film > 0 && in_hand && held.hand.at_eye) {
        std::string fire_error;
        if (!cl::load_held_fire(held_fire, &fire_error, draw_game.game->held_weapons))
          lab.note("no muzzle fire in the shot's film: " + fire_error);
      }
      sh::MoveCmd cmd;
      cmd.msec = 13;
      cmd.angles = {p.pitch, p.yaw, 0};
      for (int i = 0; i < std::max(fire + 40, fire_film); i++) {
        if (p.moved) player.origin = {p.at[0], p.at[1], p.at[2]};
        player.velocity = {};
        cmd.buttons = i < fire ? 1 : 0;
        cl::listen_frame(l, cmd);
        t += 0.013;
        cl::frame_view(l, shown, 1, t, 0.013);
        if (fire_film > 0) {
          // The enhanced look's switches, and its models: whose flash throws a case (a soldier's
          // gun, another player's shotgun) is read off the drawn model's kind.
          fx_state.on = cl::fx_switches(looks[1]);
          fx_state.models = &cl::world_models(*world[1]);
        }
        cl::step_fx(l, shown, fx_state, t, 0.013, fx);
        if (warp || in_hand) hand = cl::step_held(l, shown, held, view_settings, weapons, t, 0.013);
        if (fire_film > 0 && in_hand) {
          cl::fire_held(held_fire, hand, fx_state.on.muzzles, t, fx);
          cl::held_cases(fx_state.cases, held_fire, hand, fx_state.on.shells, t);
        }
        if (fire_film > 0)
          cases_most = std::max(cases_most, ge::detail::debris_count(fx_state.cases.pool));
        // --fire-film: the shot in the enhanced look, a frame every other host frame (1/38 s):
        // the flash, the kick, a spent case thrown out and landing.
        if (i < fire_film && i % 2 == 0) {
          ge::render::FrameView on = cl::frame_view(l, shown, 0, t, 0);
          on.shift_y = 0;
          cl::draw_world(*device, *world[1], on, fx, in_hand && hand.drawn ? &hand : nullptr, 0.026,
                         {}, out.view);
          const ge::gpu::Image fi = ge::gpu::read_now(*device, out);
          shot_film.push_back(gl::shrink(
              gl::Picture{static_cast<int>(fi.width), static_cast<int>(fi.height), fi.rgba}, 480));
          shot_names.push_back(ge::core::num::to_fixed(i * 0.013, 2) + " S");
        }
        // --fire-after frames on (the default: the smoke settled, the gibs down).
        if (i == fire + static_cast<int>(lab.arg_num("fire-after"))) shoot("-fired");
      }
      if (fire_film > 0)
        lab.metric("fire.cases_most_" + std::to_string(v), static_cast<double>(cases_most), "count",
                   gl::Det::measured);
      if (!shot_film.empty()) {
        std::vector<gl::Picture> picks;
        std::vector<std::string> pick_names;
        const size_t every = std::max<size_t>(1, (shot_film.size() + 7) / 8);
        for (size_t f = 0; f < shot_film.size() && picks.size() < 8; f += every) {
          picks.push_back(shot_film[f]);
          pick_names.push_back(shot_names[f]);
        }
        lab.shot({"shot-film-" + std::to_string(v),
                  "THE SHOT FROM VIEW " + std::to_string(v),
                  "The player holds attack " + std::to_string(fire) +
                      " frames in the enhanced look, a frame every other host frame from the "
                      "first: the flash, the kick and, from a gun that throws them, its spent "
                      "cases out of the breech to the right, falling and lying on the floor.",
                  "a case leaves the gun's right side as it fires, falls and comes to rest "
                  "on the floor; none from a gun that throws none",
                  {{"map", lab.arg("map")}, {"weapon", lab.arg("weapon")}}},
                 es::sheet_of(picks, pick_names, 4), gl::Det::measured);
        lab.attach("shot-film-" + std::to_string(v) + ".gif", gl::encode_gif_frames(shot_film, 3),
                   gl::Det::measured);
      }
      lab.metric("fire.entities_delta_" + std::to_string(v), alive() - alive_before, "",
                 gl::Det::measured);
    }
    if (!warp) continue;
    // Another player at --warp arriving, then leaving, from this view.
    namespace sl = shooters_edge::labs;
    std::vector<uint8_t> palette_store;  // the original's specks in the pack's own colours
    sl::WarpTake take;
    take.palette = cl::find_file(files, "gfx/palette.lmp", palette_store);
    take.figure.entity = 2;  // a client's slot the local player is not
    take.figure.modelindex = player.modelindex;
    take.figure.origin = {warp_at[0], warp_at[1], warp_at[2]};
    take.figure.angles = {0, warp_at[3], 0};
    take.figure.top = 4;
    take.figure.bottom = 12;
    for (int k = 0; k < 2; ++k) {
      // The enhanced dust, and the original beside it (the classic side: r_warps off).
      sl::WarpFilm film;
      take.enhanced = k == 1;
      take.arriving = true;
      take.moments = {0.1, 0.25, 0.4, 0.6};
      take.seed = 21;
      sl::film_warp(*device, *world[k], out, view, fx, k == 1 ? &hand : nullptr, take, film);
      take.arriving = false;
      take.moments = {0.15, 0.35, 0.55, 0.8};
      take.seed = 22;
      sl::film_warp(*device, *world[k], out, view, fx, k == 1 ? &hand : nullptr, take, film);
      lab.shot({std::string(k == 1 ? "warp-" : "warp-original-") + std::to_string(v),
                k == 1 ? "another player warping, enhanced" : "another player warping, original",
                k == 1 ? "Top, a player arriving at --warp (a spawn, a teleport's far end): ash "
                         "blown in, landing where his body appears, face and head first. Bottom, "
                         "leaving (a teleport's near end): crumbling from his back into ash the "
                         "wind takes."
                       : "The same with r_warps off, in the classic look: the teleport's fog at "
                         "his feet, the figure there at once, then gone at once.",
                k == 1 ? "the figure assembling out of grey flakes, then eaten away into ash"
                       : "the fog's column of light round a whole figure; then the fog alone",
                {{"map", lab.arg("map")}, {"warp", lab.arg("warp")}}},
               es::sheet_of(film.pics, film.names, 4), gl::Det::measured);
    }
    // His own arrival through his eyes: the view's edges touched, the weapon whole.
    sl::WarpTake own;
    own.figure.entity = 1;
    own.figure.origin = player.origin;
    own.figure.angles = {0, p.yaw, 0};
    own.first_person = true;
    own.palette = take.palette;
    own.moments = {0.03, 0.1, 0.2, 0.3, 0.5};
    own.seed = 23;
    own.film_width = 640;
    sl::WarpFilm eyes;
    sl::film_warp(*device, *world[1], out, view, fx, &hand, own, eyes);
    // A beat of the view as it stands after, so the film reads as an arrival into a place.
    for (int i = 0; i < 9; ++i) eyes.frames.push_back(eyes.frames.back());
    lab.shot({"warp-eyes-" + std::to_string(v),
              "his own arrival through his eyes, enhanced",
              "The local player spawning or coming out of a teleporter here: the view's edges "
              "streaked toward the middle and tinted in the pack's teleport colour (r_arrival), a "
              "clear disc holding the middle from the first frame and growing past the corners; "
              "no flash, no pull, no ash, the weapon whole in his hands.",
              "the middle as it is throughout; the edges tinted at first; whole by 0.3 s",
              {{"map", lab.arg("map")}, {"cvars", lab.arg("cvars")}}},
             es::sheet_of(eyes.pics, eyes.names, 4), gl::Det::measured);
    lab.attach("warp-eyes-" + std::to_string(v) + ".gif", gl::encode_gif_frames(eyes.frames, 3),
               gl::Det::measured);
  }
  if (swings > 0)
    film_swings(lab, *device, *world[1], out, l, shown, fx_state, fx, held, view_settings, weapons,
                t, swings);
  if (death)
    film_death(lab, *device, *world[1], out, l, shown, fx_state, fx, held, view_settings, weapons,
               t);
  if (change)
    film_switch(lab, *device, *world[1], out, l, shown, fx_state, fx, held, view_settings, weapons,
                t);
}

void run(gl::Lab& lab) {
  const auto size = lab.arg_nums("size");
  const uint32_t w = size.size() > 0 ? static_cast<uint32_t>(size[0]) : 960;
  const uint32_t h = size.size() > 1 ? static_cast<uint32_t>(size[1]) : 540;
  if (!lab.arg("game").empty()) {
    run_game(lab, w, h);
    return;
  }
  std::string error;
  cl::SearchPath files;
  std::vector<uint8_t> pak;
  ge::progs::Progs progs;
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
  births.clear();  // the spawn's ash (client/warps.hpp) settled two seconds ago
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
             "Read the push and the rocket's blast (games/shooters_edge/rules/common_combat.cpp). "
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
     {"game", "",
      "a game folder of packs to draw instead of the halls (private pictures only), or fixture: "
      "the halls torch-lit with their textures enhanced"},
     {"map", "start", "with --game: the map's name"},
     {"remix", "",
      "with --game: another full game's install, classic remix on: --map may name its maps, "
      "played with this game's items"},
     {"remix-game", "q2", "with --remix: that install's game (a profile id: classic or Quake II)"},
     {"remix-models", "0",
      "with --remix: 1 draws every player as the other game's figure (cr_models)"},
     {"remix-monsters", "0",
      "with --remix: 1 swaps the map's monsters for the other game's (cr_monsters)"},
     {"remix-items", "0",
      "with --remix: 1 dresses this game's rules in the other game's things: weapons, armour, "
      "ammunition and health (cr_items)"},
     {"cvars", "", "with --game: the modern side's cvars, as the console takes them"},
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
     {"fire-film", "0",
      "with --fire: this many host frames of the shot filmed in the enhanced look (a frame every "
      "other one): a sheet shot-film-<view> and a GIF (the spent cases thrown under r_shells)"},
     {"fields", "",
      "with --game: the player's fields set by name first, ';' between (`items 8388735; weapon "
      "8388608`): a mission pack's weapons and items on the status bar"},
     {"weapon", "0",
      "with --game: every weapon and its ammunition given and this impulse's taken in hand first "
      "(7: the rocket launcher)"},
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
      "game, where `--say=addbot` seats a companion)"}},
    "--size=480,270",
    run,
};
GE_LAB(kSpec);

}  // namespace
