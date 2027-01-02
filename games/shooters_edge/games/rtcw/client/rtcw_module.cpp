// Return to Castle Wolfenstein's client row: its adapter and its settings, found by the
// game's id.
//
// ge:summary Return to Castle Wolfenstein's client module row: its id, adapter and settings
// ge:keywords rtcw client-module client_module rtcw_client_module adapter registration
// ge:skill shooter
// ge:test tests/rtcw_adapter_test.cpp

#include "shooters_edge/client/demos/demo_trim.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_adapter.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_cvars.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_film.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_film_guests.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_game_screen.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_heard_as.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_match_eyes.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_metadata.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_own_gun.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_sample_match.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_shared_fx.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_skies.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_watched.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_windows.hpp"

namespace shooters_edge::client {

void rtcw_demo_board(const DemoState& s, DemoBoard& b);  // rtcw_demo_board.cpp
bool rtcw_trim(const std::vector<uint8_t>& recording, const TrimRange& range,
               std::vector<uint8_t>& out, std::string& error);  // rtcw_trim.cpp
void rtcw_still_player(DemoState& s);                           // rtcw_still_player.cpp

namespace {

// Two players on one side, Axis or Allies: nobody is who only watches.
bool team_mates(const DemoState& s, int a, int b) {
  const auto side = [&](int k) -> std::string_view {
    return k >= 0 && size_t(k) < s.teams.size() ? std::string_view(s.teams[size_t(k)])
                                                : std::string_view();
  };
  return !side(a).empty() && side(a) == side(b);
}

}  // namespace

constexpr std::string_view kMetadataGames[] = {"rtcw"};
constexpr const ge::replay::metadata::DemoReader* kMetadata[] = {&kRtcwMetadataReader};

extern const ClientModule rtcw_client_module;
const ClientModule rtcw_client_module{.id = "rtcw",
                                      .demo_unwrap = &RtcwDemoEyes::unwrap,
                                      .demo_begin = &rtcw_play_open,
                                      .demo_next = &rtcw_play_next,
                                      .demo_board = &rtcw_demo_board,
                                      .metadata_readers = kMetadata,
                                      .metadata_games = kMetadataGames,
                                      .metadata_words = &rtcw_metadata_words,
                                      .demo_trim = &rtcw_trim,
                                      .sample_recording = &rtcw_sample_match,
                                      .demo_follow = &rtcw_demo_follow,
                                      .live_eye = &RtcwDemoEyes::live_eye,
                                      .effects_frame = &rtcw_effects_frame,
                                      .missiles_at = &rtcw_missiles_at,
                                      .told_round = &rtcw_round_name,
                                      .adapter = &rtcw_adapter,
                                      .film_cast = &rtcw_film_cast,
                                      .open_guest = &rtcw_open_guest,
                                      .sky_rows = &rtcw_sky_rows,
                                      .window_rows = &rtcw_window_rows,
                                      .still_player = &rtcw_still_player,
                                      .demo_weapon = &rtcw_demo_weapon,
                                      .heard_as = &rtcw_heard_as,
                                      .voice_standing = &rtcw_voice_standing,
                                      .demo_reload = &rtcw_demo_reload,
                                      .frame_things = &rtcw_frame_things,
                                      .view_between = &rtcw_view_between,
                                      .view_late = &rtcw_view_late,
                                      .make_screen = &make_rtcw_screen,
                                      .team_mates = &team_mates,
                                      .add_cvars = &add_rtcw_cvars,
                                      .corpse_marks = &rtcw_file_marks,
                                      .watched = &kRtcwWatchedRow};

}  // namespace shooters_edge::client
