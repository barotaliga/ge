// Quake III Arena's row of the client's game module table (client/module/client_module.hpp): what
// the shared client asks the game. Today its recordings: one begun by its first bytes and read
// frame by frame into the shared demo state (q3_demo_play.hpp).
//
// ge:summary Quake III Arena's client module row: its recordings for the shared demo reader
// ge:keywords q3 client-module q3_client_module demo_begin demo_next dm_68 recording-extension
// ge:skill shooter replay
// ge:test tests/shooters_edge_q3_demo_play_test.cpp
#include <iterator>
#include <map>
#include <span>
#include <string_view>

#include "replay/recording_site.hpp"
#include "shooters_edge/classic/own_arsenal.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_metadata.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/q3/client/q3_adapter.hpp"
#include "shooters_edge/games/q3/client/q3_corpse_marks.hpp"
#include "shooters_edge/games/q3/client/q3_cvars.hpp"
#include "shooters_edge/games/q3/client/q3_demo_dm68.hpp"
#include "shooters_edge/games/q3/client/q3_demo_fx.hpp"
#include "shooters_edge/games/q3/client/q3_demo_play.hpp"
#include "shooters_edge/games/q3/client/q3_demo_script.hpp"
#include "shooters_edge/games/q3/client/q3_film.hpp"
#include "shooters_edge/games/q3/client/q3_front_faces.hpp"
#include "shooters_edge/games/q3/client/q3_game_screen.hpp"
#include "shooters_edge/games/q3/client/q3_heard.hpp"
#include "shooters_edge/games/q3/client/q3_metadata.hpp"
#include "shooters_edge/games/q3/client/q3_obituary.hpp"
#include "shooters_edge/games/q3/client/q3_skies.hpp"
#include "shooters_edge/games/q3/client/q3_watched.hpp"
#include "shooters_edge/games/q3/client/q3_windows.hpp"
#include "shooters_edge/games/q3/server/q3_lent_wear.hpp"
#include "shooters_edge/games/q3/server/q3_worn_arms.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "shooters_edge/view/weapons.hpp"

namespace shooters_edge::client {

namespace {

void demo_sites(ge::replay::SiteReading& out) {
  out.known.push_back({"archive:Challenge-TV_challenge-tv.com_demostorage_Quake_3",
                       "Quake III Arena matches Challenge-TV kept, at archive.org"});
  out.known.push_back({"archive:Challenge-TV_challenge-tv.com_demostorage_Promode",
                       "matches of its ProMode mod Challenge-TV kept, at archive.org"});
}

bool demo_begin(std::span<const uint8_t> bytes, Demo& out) {
  if (!is_q3_demo(bytes)) return false;
  q3_play_begin(out);
  return true;
}

// The frame's scene and each client's look, for the drawer of the game's things.
FrameThings frame_things(const DemoState& s) {
  const Q3DemoView* view = q3_demo_view(s);
  if (view == nullptr) return {};
  // His feet fall where his stride's counter passes a quarter and three quarters of its round (his
  // footsteps' sounds): which half it is in changes with each.
  int own_steps = -1;
  for (const Q3SceneFigure& fig : view->scene.figures)
    if (fig.own) own_steps = ((fig.bob_cycle + 64) >> 7) & 1;
  return {.q3 = &view->scene,
          .figures = s.figure_keys,
          .skins = s.skins,
          .material_swaps = view->material_swaps,
          .own_steps = own_steps};
}

// The weapon held's place in our held set (classic/own_arsenal.hpp's kOwnInQ3: the gauntlet's
// first, in the game's own order; Team Arena's three after them).
int q3_demo_weapon(const DemoState& s) {
  const int32_t held = s.stats[kStatActiveWeapon];
  constexpr int32_t kGames = int32_t(std::size(ge::classic::kOwnInQ3));
  if (held >= ge::classic::kQ3WeaponCount && held < ge::classic::kQ3TeamArenaWeaponCount)
    return kGames + held - ge::classic::kQ3WeaponCount;
  return held > 0 && held <= kGames ? held - 1 : 0;
}

// Another game's lent things in Quake III Arena's places (server/q3_lent_wear.hpp).
const profiles::RemixArms* lent_arms(std::string_view items) {
  const server::Q3Wear* wear = server::q3_lent_wear(items);
  if (wear == nullptr) return nullptr;
  static std::map<const server::Q3Wear*, profiles::RemixArms> made;
  return &made.try_emplace(wear, profiles::RemixArms{.played = "q3", .items = wear->id})
              .first->second;
}

// Two players on one side: the configstrings' teams, none in a free for all.
bool team_mates(const DemoState& s, int a, int b) {
  const auto team = [&](int k) -> std::string_view {
    return k >= 0 && static_cast<size_t>(k) < s.teams.size()
               ? std::string_view(s.teams[static_cast<size_t>(k)])
               : std::string_view();
  };
  return !team(a).empty() && team(a) == team(b);
}

}  // namespace

constexpr std::string_view kMetadataGames[] = {"quake3"};
constexpr const ge::replay::metadata::DemoReader* kMetadata[] = {&kQ3MetadataReader};
void q3_demo_board(const DemoState& s, DemoBoard& b);  // q3_demo_board.cpp
bool q3_trim(const std::vector<uint8_t>& recording, const TrimRange& range,
             std::vector<uint8_t>& out, std::string& error);  // q3_trim.cpp
const char* q3_demo_power(const DemoState& s, int slot);      // q3_demo_board.cpp
void q3_still_player(DemoState& s);                           // q3_still_player.cpp
extern const ClientModule q3_client_module;
const ClientModule q3_client_module{
    .id = "q3",
    .beeps_on_hit = true,
    .demo_unwrap = &Q3DemoEyes::unwrap,
    .demo_begin = &demo_begin,
    .demo_next = &next_q3,
    .demo_board = &q3_demo_board,
    .metadata_readers = kMetadata,
    .metadata_games = kMetadataGames,
    .metadata_words = &q3_metadata_words,
    .demo_trim = &q3_trim,
    .demo_power = &q3_demo_power,
    .demo_sites = &demo_sites,
    .sample_recording = &q3_sample_recording,
    .demo_follow = &Q3DemoEyes::follow,
    .live_eye = &Q3DemoEyes::live_eye,
    .effects_frame = &q3_effects_frame,
    .missiles_at = &q3_missiles_at,
    .told_round = &q3_round_name,
    .adapter = &q3_adapter,
    .film_cast = &q3_film_cast,
    .open_guest = &q3_open_guest,
    .sky_rows = &q3_sky_rows,
    .window_rows = &q3_window_rows,
    .still_player = &q3_still_player,
    .demo_weapon = &q3_demo_weapon,
    .lent_arms = &lent_arms,
    .heard_as = &q3_heard_as,
    .frame_things = &frame_things,
    .view_between = &q3_view_between,
    .view_late = &q3_view_late,
    .make_screen = &make_q3_screen,
    .team_mates = &team_mates,
    .add_cvars = &add_q3_cvars,
    .obituaries = &q3_obituaries,
    .corpse_marks = &q3_file_marks,
    .front_face = &q3_front_face,
    // Its figures carry the eye 26 over the origin and their head on a tag of its own, so only the
    // neck's bend matters: the torso's neck ends 8 under the eye.
    .own_body =
        {.ahead = 6, .neck_below = 8, .neck_behind = 3, .nod_below = 2, .nod_behind = 4, .hide = 6},
    .watched = &kQ3WatchedRow,
};

}  // namespace shooters_edge::client
