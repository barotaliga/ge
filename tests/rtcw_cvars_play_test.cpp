// Return to Castle Wolfenstein's HUD, view and blood settings
// (games/rtcw/client/rtcw_cvars_play.hpp): each at the game's default, each written through, and
// its names for what every window has.
//
// ge:summary Tests of Return to Castle Wolfenstein's HUD, view, steps and blood settings
// ge:keywords test rtcw add_rtcw_hud_cvars add_rtcw_view_cvars add_rtcw_blood_cvar spelling
// ge:skill testing console
#include "shooters_edge/games/rtcw/client/rtcw_cvars_play.hpp"

#include <string>

#include "check.hpp"
#include "console/console.hpp"
#include "hud/crosshair.hpp"
#include "shooter/controls.hpp"
#include "shooters_edge/client/window/cvar_layers.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_cvars.hpp"

namespace {

namespace cl = shooters_edge::client;

TEST(the_huds_switches_start_at_the_games_and_follow_the_player) {
  ge::console::Console c;
  shooters_edge::hud::RtcwHudSwitches on, made;
  on.hints = 3;
  on.alpha = 0;  // left behind
  cl::add_rtcw_hud_cvars(c.cvars(), on);
  CHECK(on.hints == made.hints && on.hint_fade_ms == made.hint_fade_ms);
  CHECK(on.alpha == made.alpha && on.night_sight == made.night_sight);
  CHECK(on.crosshair == made.crosshair && on.steadiness == made.steadiness);
  CHECK(on.centre_seconds == made.centre_seconds);
  CHECK(on.status && on.icons && on.crosshair_health);
  CHECK(on.names && on.compass && on.watcher_help && on.side_page && on.say_by_number);
  CHECK(on.side_list == made.side_list && on.chat_ms == made.chat_ms &&
        on.chat_rows == made.chat_rows);
  c.execute("cg_cursorHints 4");
  c.execute("cg_hudAlpha 0.3");
  c.execute("cg_drawStatus 0");
  c.execute("cg_drawCrosshair 12");  // there are ten
  CHECK(on.hints == 4 && on.alpha == 0.3f && !on.status && on.crosshair == 10);
  // The corner's lines: the match's own at first, the ones for the curious not.
  CHECK(on.notices == made.notices && on.timer == made.timer);
  CHECK(!on.frame_rate && !on.snapshot && !on.connection);
  c.execute("cg_lagometer 1");
  CHECK(on.connection);
  c.execute("cg_drawFPS 1");
  c.execute("cg_drawSnapshot 1");
  c.execute("cg_drawTimer 0");
  c.execute("cg_drawNotifyText 0");
  CHECK(on.frame_rate && on.snapshot && !on.timer && !on.notices);
}

TEST(the_window_reads_keys_mouse_and_crosshair_as_the_game_does) {
  ge::console::Console c;
  ge::shooter::Controls controls;
  ge::hud::CrosshairSettings mark;
  shooters_edge::hud::RtcwHudSwitches on;
  c.cvars().set_layer("game:rtcw");
  cl::add_rtcw_hud_cvars(c.cvars(), on);
  cl::GameCvarValues values;
  cl::GameBindings b;
  b.controls = &controls;
  b.crosshair = &mark;
  cl::add_rtcw_cvars(c, values, b);
  // A key held for a part of a frame moves by that part, and the mouse speeds up by the counts
  // over the frame's whole milliseconds.
  CHECK(controls.held_parts && controls.mouse.rule == ge::shooter::AccelRule::per_whole_ms);
  // A crosshair pasted in keeps its own colour, and shows though the game's was put away.
  c.execute("cg_drawCrosshair 0");
  CHECK(on.crosshair == 0 && on.crosshair_health && mark.plain_colour != nullptr);
  if (mark.plain_colour == nullptr) return;
  mark.plain_colour();
  CHECK(on.crosshair == 4 && !on.crosshair_health);
}

TEST(the_menus_start_on_the_games_own_pointer) {
  ge::console::Console c;
  double worn = 0;
  c.cvars().bind({.name = "m_pointer", .fallback = "1", .help = "Which pointer."}, &worn);
  shooters_edge::hud::RtcwHudSwitches on;
  c.cvars().set_layer("game:rtcw");
  cl::add_rtcw_hud_cvars(c.cvars(), on);
  CHECK(c.cvars().clashes().empty() && worn == 0);
  c.execute("m_pointer 2");
  CHECK(worn == 2);
}

TEST(the_crosshair_is_half_seen_and_goes_by_the_games_name_too) {
  for (const bool told : {false, true}) {
    ge::console::Console c;
    ge::hud::CrosshairSettings mark;
    ge::hud::add_crosshair_cvars(c.cvars(), mark);
    if (told) c.execute("set cg_crosshairAlpha 0.25");  // a config read before the game was loaded
    shooters_edge::hud::RtcwHudSwitches on;
    c.cvars().set_layer("game:rtcw");
    cl::add_rtcw_hud_cvars(c.cvars(), on);
    CHECK(c.cvars().clashes().empty());
    CHECK(mark.alpha == (told ? 0.25 : 0.5));
    if (told) continue;
    c.execute("cg_crosshairAlpha 1");
    CHECK(mark.alpha == 1);
  }
}

TEST(the_views_stride_and_the_steps_heard_are_set) {
  ge::console::Console c;
  cl::RtcwOwnView view;
  view.stride.run_pitch = 1;
  view.footsteps = false;
  cl::add_rtcw_view_cvars(c.cvars(), view);
  CHECK(view.stride.run_pitch == 0.002f && view.footsteps);
  CHECK(view.stride.run_roll == 0);  // a strafe leaves the view level
  // and a walk leaves it still, until the player asks for the game's own bob.
  CHECK(view.stride.bob_up == 0 && view.stride.bob_pitch == 0 && view.stride.bob_roll == 0);
  c.execute("cg_bobup 0.005");
  c.execute("cg_bobpitch 0.002");
  c.execute("cg_bobroll 0.002");
  c.execute("cg_runroll 0.01");
  CHECK(view.stride.bob_up == 0.005f && view.stride.bob_pitch == 0.002f);
  CHECK(view.stride.bob_roll == 0.002f && view.stride.run_roll == 0.01f);
  CHECK(view.finds == 1);
  c.execute("cg_drawCrosshairPickups 2");
  CHECK(view.finds == 2);
}

TEST(blood_is_on_until_it_is_turned_off) {
  ge::console::Console c;
  ge::classic::Q3FxSwitches on;
  cl::add_rtcw_blood_cvar(c.cvars(), on);
  CHECK(on.blood);
  c.execute("com_blood 0");
  CHECK(!on.blood);
  c.execute("cg_showblood 1");
  CHECK(on.blood);
}

}  // namespace
