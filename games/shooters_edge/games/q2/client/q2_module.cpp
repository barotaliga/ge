// QUAKE II'S ROW of the client's game module table (client/module/client_module.hpp): its answers
// for the shared client.
//
// ge:summary Quake II's row of the client's game module table
// ge:keywords q2 client-module module-table q2_client_module
// ge:skill shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include <algorithm>
#include <cstdint>
#include <iterator>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bsp/map.hpp"
#include "replay/recording_site.hpp"
#include "shooters_edge/classic/lent_deaths.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_metadata.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/q2/client/q2_adapter.hpp"
#include "shooters_edge/games/q2/client/q2_corpse_marks.hpp"
#include "shooters_edge/games/q2/client/q2_cvars.hpp"
#include "shooters_edge/games/q2/client/q2_demo.hpp"
#include "shooters_edge/games/q2/client/q2_demo_convert.hpp"
#include "shooters_edge/games/q2/client/q2_demo_dm2.hpp"
#include "shooters_edge/games/q2/client/q2_demo_mvd2.hpp"
#include "shooters_edge/games/q2/client/q2_film.hpp"
#include "shooters_edge/games/q2/client/q2_front_faces.hpp"
#include "shooters_edge/games/q2/client/q2_game_screen.hpp"
#include "shooters_edge/games/q2/client/q2_held.hpp"
#include "shooters_edge/games/q2/client/q2_listen.hpp"
#include "shooters_edge/games/q2/client/q2_live_eye.hpp"
#include "shooters_edge/games/q2/client/q2_metadata.hpp"
#include "shooters_edge/games/q2/client/q2_missile.hpp"
#include "shooters_edge/games/q2/client/q2_record.hpp"
#include "shooters_edge/games/q2/client/q2_session.hpp"
#include "shooters_edge/games/q2/client/q2_shells.hpp"
#include "shooters_edge/games/q2/client/q2_skies.hpp"
#include "shooters_edge/games/q2/client/q2_view.hpp"
#include "shooters_edge/games/q2/client/q2_watched.hpp"
#include "shooters_edge/games/q2/client/q2_windows.hpp"
#include "shooters_edge/games/q2/client/q2_worn_bar.hpp"
#include "shooters_edge/games/q2/defs/q2_look.hpp"
#include "shooters_edge/games/q2/defs/q2_told_shot.hpp"
#include "shooters_edge/games/q2/net/q2_tv.hpp"
#include "shooters_edge/games/q2/net/q2_tv_picture.hpp"
#include "shooters_edge/games/q2/server/q2_combat.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_items.hpp"
#include "shooters_edge/games/q2/server/q2_lent_arms.hpp"
#include "shooters_edge/games/q2/server/q2_mvd2.hpp"
#include "shooters_edge/games/q2/server/q2_native.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/games/q2/server/q2_team_info.hpp"
#include "shooters_edge/games/q2/server/q2_wire.hpp"

namespace shooters_edge::client {

namespace {

// Its capture-the-flag servers mark whoever has a flag with an effect bit of its colour.
constexpr CarrierMark kFlags[] = {{.effect = 0x40000, .picture = int(SignArt::red_flag)},
                                  {.effect = 0x80000, .picture = int(SignArt::blue_flag)}};

// Its rules' weapons' view models, in their weapon order.
void q2_held_view_models(std::vector<std::string_view>& out) {
  for (const server::SqWeaponRow& row : server::kSqWeapons) out.emplace_back(row.view_model);
}

// One of Quake II's items that turns where it lies, by its model.
bool q2_item_turns(std::string_view model) {
  for (int item = 0; item < server::kSqItemCount; item++)
    if (model == server::kSqItems[item].model && server::sq_turns(item)) return true;
  return false;
}

// One of Quake II's items, by its model: every one glows where it lies.
bool q2_item_glows(std::string_view model) {
  return !model.empty() && std::any_of(std::begin(server::kSqItems), std::end(server::kSqItems),
                                       [model](const auto& item) { return model == item.model; });
}

// A piece of flesh its bodies come apart into, by its model; its machines' metal is none.
bool q2_bleeding_piece(std::string_view model) {
  return model.starts_with("models/objects/gekkgib/") ||
         (model.starts_with("models/objects/gibs/") &&
          model.find("/gear/") == std::string_view::npos &&
          model.find("/sm_metal/") == std::string_view::npos);
}

}  // namespace

namespace {

// A multiview recording (.mvd2): the lowest playing player's view, the recording kept to follow
// another.
int demo_unwrap(std::vector<uint8_t>& bytes, Demo& out, std::string& error) {
  if (!server::is_mvd2(bytes)) return 0;
  std::vector<uint8_t> view;
  if (!mvd2_view(bytes, -1, view, error, true)) {
    error = "the multiview recording does not open: " + error;
    return -1;
  }
  out.multiview_source = std::move(bytes);
  bytes = std::move(view);
  return 1;
}

// The multiview recording's bytes in a frame our server broadcast.
bool broadcast_part(std::span<const uint8_t> frame, std::span<const uint8_t>& recording) {
  size_t size = 0;
  return net::q2_tv_picture(frame, recording, size) && size > 0;
}

void demo_sites(ge::replay::SiteReading& out) {
  out.known.push_back({"archive:Challenge-TV_challenge-tv.com_demostorage_Quake_2",
                       "Quake II matches Challenge-TV kept, at archive.org"});
}

bool demo_begin(std::span<const uint8_t> bytes, Demo& out) {
  if (!is_q2_demo(bytes)) return false;
  q2_stream_begin(out);
  return true;
}

// Quake II's own player on the HUD, its weapon keys too.
bool status(const Listen& l, double t, hud::Status& out) {
  const server::Q2Server* sq = l.rules != nullptr ? server::q2_of(*l.rules) : nullptr;
  if (sq == nullptr) return false;
  out = worn_status(*sq, t);
  return true;
}

// A player's team line off Quake II's rules hosted in the window (its servers send the same).
bool listen_team(const Listen& l, int slot, ge::shooter::TeamInfo& out) {
  const server::Q2Server* sq = l.rules != nullptr ? server::q2_of(*l.rules) : nullptr;
  if (sq == nullptr || slot < 0 || slot >= ge::shooter::kMaxClients) return false;
  out = server::sq_team_info(*sq, slot);
  return true;
}

// Quake II's rules and its game libraries hold the view to the field of view they are told.
bool sent_fov(const Listen& l, double fov, double& sent) {
  if (l.rules == nullptr ||
      (server::q2_of(*l.rules) == nullptr && server::native_q2_of(*l.rules) == nullptr))
    return false;
  sent = q2_own_fov(fov);
  return true;
}

// A map of Quake II's family's sky: its world entity's keys, or the sky a Quake II server sends.
bool map_sky(const ge::bsp::Map& map, std::string& name, std::string& axis, std::string& rotate) {
  if (map.family != ge::bsp::Family::v38) return false;
  server::Q2WireOptions sent;
  server::q2_sky(map, sent);
  name = sent.sky;
  axis = sent.sky_axis;
  rotate = sent.sky_rotate;
  return true;
}

// Two players on one side: capture the flag's skins, else what our server says a team is made by
// (server info `teams_by`, games/q2/server/q2_fight.hpp). Another's server never says.
bool team_mates(const DemoState& s, int a, int b) {
  if (a < 0 || b < 0 || a >= static_cast<int>(s.looks.size()) ||
      b >= static_cast<int>(s.looks.size()))
    return false;
  const std::string_view la = s.looks[static_cast<size_t>(a)], lb = s.looks[static_cast<size_t>(b)];
  for (const char* side : {"/ctf_r", "/ctf_b"})
    if (la.ends_with(side)) return lb.ends_with(side);
  const std::string by = server::info_value(s.serverinfo, "teams_by");
  if (by == "all") return true;
  const size_t ca = la.find('/'), cb = lb.find('/');
  if (ca == std::string_view::npos || cb == std::string_view::npos) return false;
  if (by == "model") return la.substr(0, ca) == lb.substr(0, cb);
  return by == "skin" && la.substr(ca) == lb.substr(cb);
}

bool joined_status(const DemoState& s, double t, hud::Status& out) {
  out = q2_joined_status(s, t);
  return true;
}

// Another game's lent things in Quake II's places (q2_lent_arms.hpp).
const profiles::RemixArms* lent_arms(std::string_view items) {
  const server::SqLent* lent = server::sq_lent(items);
  if (lent == nullptr) return nullptr;
  static std::map<const server::SqLent*, profiles::RemixArms> made;
  return &made.try_emplace(
                  lent,
                  profiles::RemixArms{.played = "q2", .items = lent->items, .looks = lent->looks})
              .first->second;
}

// THE DEATH LINES its servers print, as the frag feed's templates: every weapon and cause said
// each way it lands, by himself or by another, for each of the three genders, the victim written
// as %1 and the killer as %2. The feed's word for each weapon is its short name.
void obituaries(ge::shooter::ObituaryBook& book) {
  static constexpr const char* kWords[] = {
      "bl",      "sg",  "ssg",  "mg",   "cg",        "gl",  "rl",   "hb",   "rg",   "bfg",
      "grenade", "ion", "phal", "trap", "chainfist", "etf", "prox", "beam", "disr", "tesla",
      "grapple", "axe", "sg",   "ssg",  "ng",        "sng", "gl",   "rl",   "lg",   "gauntlet",
      "mg",      "sg",  "gl",   "rl",   "lg",        "rg",  "pg",   "bfg"};
  static_assert(std::size(kWords) == server::kSqWeaponCount, "a word for every weapon");
  std::vector<std::string> seen;
  const auto add = [&](int weapon, const char* word, bool self) {
    for (int how = 0; how < 4; ++how)
      for (const char* gender : {"male", "female", ""}) {
        bool by_killer = false;
        const std::string line =
            server::sq_obituary("%1", self ? "" : "%2", self, weapon, how, gender, &by_killer);
        if (std::find(seen.begin(), seen.end(), line) != seen.end()) continue;
        seen.push_back(line);
        const bool named = line.find("%2") != std::string::npos;
        const std::string key = std::string(named  ? "obit_"
                                            : self ? "self_"
                                                   : "world_") +
                                (named || self ? word : "");
        book.add(key, line);
      }
  };
  for (int w = 0; w < server::kSqWeaponCount; ++w)
    add(w, kWords[w], false), add(w, kWords[w], true);
  add(-1, "", true);
  for (int cause = 100; cause < 120; ++cause) add(cause, "", false), add(cause, "", true);
  // Another game's weapons in their places (`cr_items`), under their own names.
  if (const server::SqLent* lent = server::sq_lent("rtcw"))
    for (const server::SqLentArm& a : lent->arms)
      if (a.row != nullptr) {
        const std::string word(a.row->name);
        book.add("obit_" + word, ge::classic::lent_death_line(*a.row, "%1", "%2", false));
        book.add("self_" + word, ge::classic::lent_death_line(*a.row, "%1", "", true));
      }
}

}  // namespace

constexpr std::string_view kMetadataGames[] = {"quake2"};
constexpr const ge::replay::metadata::DemoReader* kMetadata[] = {&kQ2MetadataReader};
void q2_demo_board(const DemoState& s, DemoBoard& b);  // q2_demo_board.cpp
bool q2_trim(const std::vector<uint8_t>& recording, const TrimRange& range,
             std::vector<uint8_t>& out, std::string& error);  // q2_trim.cpp
const char* q2_demo_power(const DemoState& s, int slot);      // q2_demo_board.cpp
void q2_still_player(DemoState& s);                           // q2_still_player.cpp
extern const ClientModule q2_client_module;
const ClientModule q2_client_module{
    .id = "q2",
    .flash_ejection = &q2_flash_ejection,
    .demo_unwrap = &demo_unwrap,
    .demo_begin = &demo_begin,
    .demo_next = &next_q2,
    .demo_board = &q2_demo_board,
    .metadata_readers = kMetadata,
    .metadata_games = kMetadataGames,
    .metadata_words = &q2_metadata_words,
    .demo_trim = &q2_trim,
    .demo_power = &q2_demo_power,
    .demo_words = "Quake II's recording (a block's length and the server data)",
    .demo_sites = &demo_sites,
    .modelless_is_hidden = true,
    .sample_recording = &q2_sample_recording,
    .demo_follow = &mvd2_follow,
    .broadcast_part = &broadcast_part,
    .live_eye = &q2_live_eye,
    .effects_missile = &q2_missile,
    .effects_mark = &q2_effects_mark,
    .listen_named = &q2_listen_named,
    .listen_blast = &q2_listen_blast,
    .listen_puff = &q2_listen_puff,
    .told_own = &ge::classic::q2_told_te,
    .listen_point = &q2_listen_point,
    .listen_frame_fx = &q2_listen_frame_fx,
    .held = &q2_held,
    .status = &status,
    .sent_fov = &sent_fov,
    .listen_team = &listen_team,
    .map_version = &q2_map_version,
    .map_sky = &map_sky,
    .adapter = &q2_adapter,
    .film_cast = &q2_film_cast,
    .open_guest = &q2_open_guest,
    .sky_rows = &q2_sky_rows,
    .window_rows = &q2_window_rows,
    .still_player = &q2_still_player,
    .demo_weapon = &q2_demo_weapon,
    .demo_lit = &q2_demo_lit,
    .demo_frame = &q2_demo_frame,
    .lent_arms = &lent_arms,
    .demo_fires = &q2_demo_fires,
    .make_screen = &make_q2_screen,
    .joined_status = &joined_status,
    .shot_colour = &server::sq_shot_colour,
    .team_mates = &team_mates,
    .add_cvars = &add_q2_cvars,
    .obituaries = &obituaries,
    .listen_recording = &q2_listen_recording,
    .recording_extension = "dm2",
    .joined_record = &q2_joined_record,
    .convert_stream = &q2_convert_stream,
    .convert_words =
        "a .dm2 to a protocol 34 .dm2 or a .mvd2, and a .mvd2 to a .dm2 of one "
        "player's view",
    .replay = &kQ2Replay,
    .q2_look_bits = true,
    .item_turns = &q2_item_turns,
    .item_glows = &q2_item_glows,
    .bleeding_piece = &q2_bleeding_piece,
    .corpse_marks = &q2_corpse_marks,
    .front_face = &q2_front_face,
    .dying_acts = kQ2DyingActs,
    .held_view_models = &q2_held_view_models,
    .carriers = kFlags,
    .rules_words = true,
    .fires_q2_arms = true,
    // His deep chest's front is some 9 units ahead of his middle where the eye sinks to; his neck
    // meets the shoulders 6 under it.
    .own_body =
        {.ahead = 9, .neck_below = 6, .neck_behind = 4, .nod_below = 2, .nod_behind = 3, .hide = 5},
    .watched = &kQ2WatchedRow};

namespace {

// The rows Quake II's recordings and connections begin with (q2_demo_dm2.hpp).
[[maybe_unused]] const bool kNamesStream = (q2_stream_module = &q2_client_module, true);

}  // namespace

}  // namespace shooters_edge::client
