// Return to Castle Wolfenstein's settings and words in the window, all registered here: the parts
// are in the files named after what they set.
//
// ge:summary Every setting and word of Return to Castle Wolfenstein's window registered
// ge:keywords rtcw add_rtcw_cvars settings console-words register-settings
// ge:skill console variables
// ge:test tests/shooters_edge_cvar_layers_test.cpp
#include "shooters_edge/rtcw/client/rtcw_cvars.hpp"

#include "console/binds.hpp"
#include "console/console.hpp"
#include "shooters_edge/classic/gen3_spellings.hpp"
#include "shooters_edge/client/cvar_layers.hpp"
#include "shooters_edge/rtcw/client/rtcw_cvars_map.hpp"
#include "shooters_edge/rtcw/client/rtcw_cvars_play.hpp"
#include "shooters_edge/rtcw/client/rtcw_effects.hpp"
#include "shooters_edge/rtcw/client/rtcw_game_screen.hpp"
#include "shooters_edge/rtcw/client/rtcw_own_hands.hpp"
#include "shooters_edge/rtcw/client/rtcw_play_words.hpp"
#include "shooters_edge/rtcw/client/rtcw_talk_words.hpp"

namespace shooters_edge::client {

void add_rtcw_cvars(ge::console::Console& c, GameCvarValues& values, const GameBindings& b) {
  if (b.q3fx != nullptr) {
    add_rtcw_map_cvars(c.cvars(), *b.q3fx);
    add_rtcw_blood_cvar(c.cvars(), *b.q3fx);
  }
  add_rtcw_hand_words(c);
  add_rtcw_hand_cvars(c.cvars(), rtcw_own_hands());
  add_rtcw_play_words(c, rtcw_own_hands().playing);
  add_rtcw_view_cvars(c.cvars(), rtcw_own_view());
  add_rtcw_effect_cvars(c.cvars(), rtcw_effects());
  for (const auto& screen : values.screens)
    if (auto* ours = dynamic_cast<RtcwGameScreen*>(screen.get())) {
      add_rtcw_hud_cvars(c.cvars(), ours->on);
      add_rtcw_talk_words(c, ours->match, b.console_view);
    }
  ge::classic::add_gen3_spellings(c);
  ge::console::set_game_key_names(&ge::classic::gen3_key_spelling);
}

}  // namespace shooters_edge::client
