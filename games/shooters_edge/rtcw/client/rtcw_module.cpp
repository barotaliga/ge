// Return to Castle Wolfenstein's client row: its adapter and its settings, found by the
// game's id.
//
// ge:summary Return to Castle Wolfenstein's client module row: its id, adapter and settings
// ge:keywords rtcw client-module client_module rtcw_client_module adapter registration
// ge:keywords video-mode r_mode modelist mode-table
// ge:skill shooter
// ge:test tests/rtcw_adapter_test.cpp

#include <array>

#include "console/binds.hpp"
#include "console/console.hpp"
#include "shooters_edge/classic/gen3_spellings.hpp"
#include "shooters_edge/classic/video_modes.hpp"
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/cvar_layers.hpp"
#include "shooters_edge/rtcw/client/rtcw_adapter.hpp"
#include "shooters_edge/rtcw/client/rtcw_cvars_map.hpp"
#include "shooters_edge/rtcw/client/rtcw_cvars_play.hpp"
#include "shooters_edge/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/rtcw/client/rtcw_effects.hpp"
#include "shooters_edge/rtcw/client/rtcw_game_screen.hpp"
#include "shooters_edge/rtcw/client/rtcw_own_hands.hpp"
#include "shooters_edge/rtcw/client/rtcw_play_words.hpp"

namespace shooters_edge::client {

namespace {

// The window's sizes by the game's mode numbers, from 0: the last is its one wide mode.
constexpr std::array<ge::classic::ClassicMode, 12> kSizes = {{{320, 240, ""},
                                                              {400, 300, ""},
                                                              {512, 384, ""},
                                                              {640, 480, ""},
                                                              {800, 600, ""},
                                                              {960, 720, ""},
                                                              {1024, 768, ""},
                                                              {1152, 864, ""},
                                                              {1280, 1024, ""},
                                                              {1600, 1200, ""},
                                                              {2048, 1536, ""},
                                                              {856, 480, "wide"}}};

void add_settings(ge::console::Console& c, GameCvarValues& values, const GameBindings& b) {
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
    if (auto* ours = dynamic_cast<RtcwGameScreen*>(screen.get()))
      add_rtcw_hud_cvars(c.cvars(), ours->on);
  ge::classic::add_classic_mode_settings(c, {.table = kSizes});
  ge::classic::add_gen3_spellings(c);
  ge::console::set_game_key_names(&ge::classic::gen3_key_spelling);
}

}  // namespace

extern const ClientModule rtcw_client_module;
const ClientModule rtcw_client_module{.id = "rtcw",
                                      .demo_next = &rtcw_play_next,
                                      .adapter = &rtcw_adapter,
                                      .frame_things = &rtcw_frame_things,
                                      .view_between = &rtcw_view_between,
                                      .view_late = &rtcw_view_late,
                                      .make_screen = &make_rtcw_screen,
                                      .add_cvars = &add_settings};

}  // namespace shooters_edge::client
