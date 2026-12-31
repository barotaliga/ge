// RETURN TO CASTLE WOLFENSTEIN'S SETTINGS OVER WHAT ITS PLAYER SEES AND HEARS OF THEMSELVES: the
// HUD's switches, how the view moves with the stride, the steps heard, and blood.
//
//   add_rtcw_hud_cvars(c.cvars(), screen->on);       // the game's screen, while it is loaded
//   add_rtcw_view_cvars(c.cvars(), rtcw_own_view());  // read by a recording and a joined game
//   add_rtcw_blood_cvar(c.cvars(), picture.q3fx);
//
// One setting is one setting: where every game's window has it already (the crosshair's size,
// place and solidity, the weapon in hand drawn or moved), the game's name is a spelling of that
// one. What only this game means is its own.
//
// ge:summary Return to Castle Wolfenstein's settings of the HUD, the view's stride, steps, blood
// ge:keywords rtcw add_rtcw_hud_cvars add_rtcw_view_cvars rtcw_own_view cg_cursorhints cg_hudalpha
// ge:keywords cg_drawcrosshair cg_crosshairalpha cg_reticlebrightness cg_drawspreadscale
// ge:keywords cg_bobup cg_runpitch cg_footsteps com_blood cg_drawgun
// ge:keywords cg_drawtimer cg_drawfps cg_drawsnapshot cg_drawnotifytext
// ge:skill console ui
// ge:test tests/rtcw_cvars_play_test.cpp
#pragma once

#include "shooters_edge/classic/app/q3_fx_switches.hpp"
#include "shooters_edge/classic/stride_view.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_hud.hpp"

namespace ge::console {
class Cvars;
}  // namespace ge::console

namespace shooters_edge::client {

// What of a match's callouts (rtcw_voices.hpp) and chat reaches the player.
struct RtcwCallSwitches {
  int32_t sign_ms = 6000;  // the usual sign; one with a meaning of its own stays twice that
  bool side_only = false;  // nothing said to everyone
  bool no_taunts = false, no_voices = false, no_lines = false;
};

struct RtcwOwnView {
  RtcwCallSwitches calls;
  ge::classic::StrideFeel stride;
  int32_t finds = 1;      // an item looked at brightens: 0 never, 1 yes, 2 looked at or not
  bool fog = true;        // the air's fog, thicker with distance, and the water's
  bool footsteps = true;  // steps, splashes and strokes in water heard
};

// The one the settings write and every playback reads.
RtcwOwnView& rtcw_own_view();

// Each registers its settings on `v` in the layer now open, bound onto what it is handed, which
// starts at its defaults and must outlive them.
void add_rtcw_hud_cvars(ge::console::Cvars& v, hud::RtcwHudSwitches& on);
void add_rtcw_view_cvars(ge::console::Cvars& v, RtcwOwnView& view);
// After add_rtcw_map_cvars, which clears `on`.
void add_rtcw_blood_cvar(ge::console::Cvars& v, ge::classic::Q3FxSwitches& on);

}  // namespace shooters_edge::client
