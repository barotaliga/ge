// Return to Castle Wolfenstein's settings and words in the window, all registered here: the parts
// are in the files named after what they set.
//
// ge:summary Every setting and word of Return to Castle Wolfenstein's window registered
// ge:keywords rtcw add_rtcw_cvars settings console-words register-settings r_mode view-size
// ge:keywords join-settings r_intensity
// ge:skill console variables
// ge:test tests/shooters_edge_cvar_layers_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_cvars.hpp"

#include <algorithm>
#include <array>

#include "console/binds.hpp"
#include "console/console.hpp"
#include "shooters_edge/classic/gen3_map_switches.hpp"
#include "shooters_edge/classic/gen3_spellings.hpp"
#include "shooters_edge/classic/gen3_video_modes.hpp"
#include "shooters_edge/classic/target_words.hpp"
#include "shooters_edge/client/join/gen3_join_cvars.hpp"
#include "shooters_edge/client/window/cvar_layers.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_cvars_map.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_cvars_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_effects.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_game_screen.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_own_hands.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_play_words.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_list.hpp"
#include "shooters_edge/hud/layout.hpp"

namespace shooters_edge::client {

namespace {

// Its modes by number: its generation's, and one wide size more.
constexpr auto kModes = [] {
  std::array<ge::classic::ClassicMode, ge::classic::kGen3VideoModes.size() + 1> modes{};
  std::ranges::copy(ge::classic::kGen3VideoModes, modes.begin());
  modes.back() = {1920, 1200, "wide"};
  return modes;
}();

}  // namespace

void add_rtcw_cvars(ge::console::Console& c, GameCvarValues& values, const GameBindings& b) {
  if (b.q3fx != nullptr) {
    add_rtcw_map_cvars(c.cvars(), *b.q3fx);
    add_rtcw_blood_cvar(c.cvars(), *b.q3fx);
  }
  if (b.light_intensity != nullptr)
    ge::classic::bind_gen3_texture_light(c.cvars(), *b.light_intensity);
  ge::classic::add_classic_mode_settings(c, {.table = kModes});
  // Its own HUD while it is loaded, and Quake's status bar over Quake's things (`cr_items`), as at
  // home (the shell's own is the corners).
  if (c.cvars().find("hud_style") != nullptr)
    hud::add_game_look(c.cvars(), "Return to Castle Wolfenstein", true);
  if (b.sbar_fill != nullptr) *b.sbar_fill = 0;  // Quake's tiles beside its status bar set aside
  if (b.crosshair != nullptr) {
    std::ranges::fill(b.crosshair->shade, 1);
    b.crosshair->by_health = false;
    // A shared crosshair pasted in shows its own colour, and a crosshair put away comes back.
    b.crosshair->plain_colour = [vars = &c.cvars()] {
      const auto put = [vars](const char* name, const char* to) {
        vars->set(name, to, ge::console::Source::local);
      };
      put("cg_crosshairHealth", "0");
      if (const auto* shown = vars->find("cg_drawCrosshair");
          shown != nullptr && shown->number == 0)
        put("cg_drawCrosshair", shown->fallback.c_str());
    };
  }
  if (b.controls != nullptr) {
    // A move or turn key counts for the share of the frame it was held, so a tap shorter than a
    // frame moves by its length; the mouse's acceleration goes by the frame's whole milliseconds.
    b.controls->held_parts = true;
    b.controls->mouse.rule = ge::shooter::AccelRule::per_whole_ms;
    rtcw_own_hands().toggles = &b.controls->toggles;
  }
  add_gen3_join_cvars(c);
  add_gen3_predict_cvars(c);
  net::add_rtcw_list_cvars(c.cvars());
  add_rtcw_hand_words(c);
  add_rtcw_hand_cvars(c.cvars(), rtcw_own_hands());
  add_rtcw_play_words(c, rtcw_own_hands().playing);
  add_rtcw_view_cvars(c.cvars(), rtcw_own_view());
  add_rtcw_effect_cvars(c.cvars(), rtcw_effects());
  for (const auto& screen : values.screens)
    if (auto* ours = dynamic_cast<RtcwGameScreen*>(screen.get())) {
      add_rtcw_hud_cvars(c.cvars(), ours->on);
      ge::classic::bind_gen3_view_size(c.cvars(), ours->view_share);
      ge::classic::add_target_words(c, rtcw_target_words(ours->match), b.console_view);
    }
  ge::classic::add_gen3_spellings(c);
  ge::classic::add_gen3_buttons(c);
  ge::console::set_game_key_names(&ge::classic::gen3_key_spelling);
}

}  // namespace shooters_edge::client
