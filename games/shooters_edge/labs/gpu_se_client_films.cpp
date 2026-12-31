// LAB `se-client`'S FILMS OF THE WEAPON IN HAND: from where the views left the player, the axe's
// swings (`--swings=<n>`), the jump and the death (`--death=1`) and the weapon change
// (`--switch=1`), each drawn in the enhanced look with the game's own weapons in hand: sheets,
// GIFs and a chart. The lab is gpu_se_client_lab.cpp.
//
// ge:summary Lab se-client's films: the axe's swings, the jump and death, the weapon change
// ge:keywords lab se-client axe-swing swings two-swings weaponframe film_swings breath exertion
// ge:keywords film_death death jump-sound film_switch weapon-change r_viewmodel_switch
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

namespace shooters_edge::labs::client_lab {

namespace gl = ge::lab;
namespace cl = shooters_edge::client;
namespace se = shooters_edge::hud;
namespace sh = ge::shooter;
namespace ls = ge::lab::liquid_scene;
namespace es = ge::lab::explosion_scene;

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

}  // namespace shooters_edge::labs::client_lab
