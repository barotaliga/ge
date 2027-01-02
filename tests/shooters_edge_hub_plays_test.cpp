// The hub's games (games/shooters_edge/hub/plays.hpp, installs.hpp): a row for every game built in
// whose servers can be asked, each one's answers marked as its own, and each one's files found from
// the hub's content word: the games loaded on this machine, a folder, or one after the other.
//
// ge:summary Test: the hub's row for each game, its servers told apart, its install found
// ge:keywords test shooters-edge hub plays hub_browse_query hub_install local content-word
// ge:skill net testing
#include "shooters_edge/hub/plays.hpp"

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

#include "check.hpp"
#include "hub/browse.hpp"
#include "shooters_edge/hub/cards.hpp"
#include "shooters_edge/hub/installs.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/tv_seat.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
namespace sh = shooters_edge::hub;
namespace sn = shooters_edge::net;
namespace pf = shooters_edge::profiles;

namespace {

fs::path install(const fs::path& root, const std::string& id) {
  const fs::path at = root / id;
  fs::create_directories(at / std::string(pf::content_of(*pf::find_game(id)).base_dir));
  return at;
}

}  // namespace

TEST(every_game_whose_servers_are_asked_is_on_the_hub) {
  const std::vector<ge::hub::HubGame> plays = sh::hub_plays();
  for (const sn::NetModule* m : sn::net_modules()) {
    const auto row = std::find_if(plays.begin(), plays.end(),
                                  [&](const ge::hub::HubGame& g) { return g.id == m->id; });
    CHECK_MSG((row != plays.end()) == (m->asks.query != nullptr), m->id);
    if (row == plays.end()) continue;
    CHECK_MSG(row->name == m->name && row->browse.read_status != nullptr, m->id);
    CHECK_MSG(row->open && row->map_files && row->map_shown, m->id);
    // What a visitor's own copy is searched for: the base folder, under all the others.
    CHECK_MSG(!row->own_folders.empty() &&
                  row->own_folders.front() == pf::content_of(*pf::find_game(m->id)).base_dir,
              m->id);
    // The Play page lists only what a page can play: maps of a game with a listen server.
    CHECK_MSG(row->played_in_page == (m->listen.options != nullptr), m->id);
    CHECK_MSG(row->map_shown("dm") == (m->listen.options != nullptr), m->id);
  }
}

// Two lists in the files' own words: a name in capitals or with its folder would match no map.
TEST(a_game_names_its_maps_as_its_files_do_and_once) {
  for (const ge::hub::HubGame& g : sh::hub_plays()) {
    CHECK_MSG(!g.played_in_page || (!g.popular_maps.empty() && !g.built_in_maps.empty()), g.id);
    for (const auto& list : {g.popular_maps, g.built_in_maps}) {
      std::vector<std::string> names = list;
      std::sort(names.begin(), names.end());
      CHECK_MSG(std::adjacent_find(names.begin(), names.end()) == names.end(), g.id);
      for (const std::string& n : names)
        CHECK_MSG(
            n.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-") == n.npos && !n.empty(),
            g.id + " " + n);
    }
  }
}

TEST(a_visitor_is_told_which_game_the_hub_lacks) {
  const fs::path root = fs::temp_directory_path() / "ge_se_hub_plays_none";
  ge::test::clear_dir(root);
  for (const ge::hub::HubGame& g : sh::hub_plays()) {
    ge::vfs::SearchPath files;
    std::string error;
    CHECK(!g.open(root.string(), files, error));
    CHECK_MSG(error.find(g.name) != std::string::npos, error);
    CHECK_MSG(error.find(root.string()) == std::string::npos, error);  // no path to a visitor
  }
}

// A community server says its mod and its map and never the game: its record is Quake's all the
// same, whatever it sends more of than a record keeps, and one that names its game keeps that.
TEST(a_browsed_server_is_of_the_game_that_asked_it) {
  const ge::net::ServerQuery q = sh::hub_browse_query("q1");
  if (q.read_status == nullptr) return;  // a build without Quake
  const auto game = [&](const std::string& keys) {
    const std::string a = std::string("\xff\xff\xff\xffn", 5) + keys + "\n";
    ge::net::ServerInfo info;
    if (!q.read_status(reinterpret_cast<const uint8_t*>(a.data()), a.size(), info))
      return std::string("refused");
    return sh::hub_game_of(ge::hub::status_of(info));
  };
  CHECK(game("\\hostname\\cup duel\\*gamedir\\ktx\\map\\dm4\\maxclients\\2") == "q1");
  std::string many = "\\hostname\\long\\map\\dm3";
  for (int i = 0; i < 40; ++i) many += "\\k" + std::to_string(i) + "\\1";
  CHECK(game(many) == "q1");
  CHECK(game("\\hostname\\ours\\map\\q2dm1\\*game\\q2") == "q2");
  CHECK(game("\\hostname\\odd\\map\\dm2\\*game\\../q9") == "q1");
}

TEST(each_later_games_servers_are_marked_as_theirs) {
  const std::string words[][2] = {
      {"q2", "\xff\xff\xff\xffprint\n\\hostname\\dm\\mapname\\q2dm1\\maxclients\\8\n"},
      {"q3", "\xff\xff\xff\xffstatusResponse\n\\sv_hostname\\ffa\\mapname\\q3dm17\n"}};
  for (const auto& [id, answer] : words) {
    const ge::net::ServerQuery q = sh::hub_browse_query(id);
    if (q.read_status == nullptr) continue;  // left out of this build
    ge::net::ServerInfo info;
    CHECK_MSG(q.read_status(reinterpret_cast<const uint8_t*>(answer.data()), answer.size(), info),
              id);
    CHECK_MSG(sh::hub_game_of(ge::hub::status_of(info)) == id, id);
  }
}

// Each game's servers have words of their own for a duel; the hub's 1on1 filter finds them all, and
// a server that says it is a free for all stays one with two players on it.
TEST(a_duel_is_found_under_1on1_whatever_its_server_calls_it) {
  const std::string qw("\xff\xff\xff\xffn", 5), q2("\xff\xff\xff\xffprint\n"),
      q3("\xff\xff\xff\xffstatusResponse\n");
  const std::string two = "\n1 25 9 20 \"anna\" \"\" 4 4\n2 9 9 30 \"bo\" \"\" 13 13\n";
  const std::string words[][3] = {
      {"q1", qw + "\\deathmatch\\3\\maxclients\\2\\status\\4 min left" + two, "1on1"},
      {"q1", qw + "\\deathmatch\\3\\maxclients\\8\\mode\\1on1-midair" + two, "1on1"},
      {"q1", qw + "\\deathmatch\\3\\maxclients\\26\\serverdemo\\duel_a_vs_b[dm6].mvd" + two,
       "1on1"},
      {"q1", qw + "\\deathmatch\\3\\maxclients\\20\\mode\\ffa\\status\\Standby" + two, "ffa"},
      {"q1", qw + "\\deathmatch\\1\\teamplay\\2\\maxclients\\8\n", "4on4"},
      {"q2", q2 + "\\deathmatch\\1\\maxclients\\2\n", "1on1"},
      {"q2", q2 + "\\deathmatch\\1\\maxclients\\20\\match_type\\Duel\n", "1on1"},
      {"q2", q2 + "\\deathmatch\\1\\maxclients\\20\n", "ffa"},
      {"q3", q3 + "\\g_gametype\\1\\sv_maxclients\\16\n", "1on1"},
      {"q3", q3 + "\\g_gametype\\0\\sv_maxclients\\16\n", "ffa"}};
  for (const auto& [id, answer, mode] : words) {
    const ge::net::ServerQuery q = sh::hub_browse_query(id);
    if (q.read_status == nullptr) continue;  // left out of this build
    ge::net::ServerInfo info;
    CHECK_MSG(q.read_status(reinterpret_cast<const uint8_t*>(answer.data()), answer.size(), info),
              answer);
    CHECK_MSG(ge::hub::status_of(info).mode == mode, answer + " is " + info.mode);
  }
}

// Our TV sits on a server it watches as a spectator, and Quake II's and Quake III Arena's answers
// list it like a player with the followed player's score: on the hub it is one who watches.
TEST(our_tvs_seat_on_a_watched_server_is_no_player) {
  const std::string words[][2] = {
      {"q2",
       "\xff\xff\xff\xffprint\n\\hostname\\dm\\mapname\\q2dm1\\maxclients\\8\n"
       "12 40 \"anna\"\n12 31 \"ShootersEdge TV\"\n"},
      {"q3",
       "\xff\xff\xff\xffstatusResponse\n\\sv_hostname\\ffa\\mapname\\q3dm17\n"
       "12 40 \"anna\"\n12 31 \"Shooter's Edge TV\"\n"}};
  for (const auto& [id, answer] : words) {
    const ge::net::ServerQuery q = sh::hub_browse_query(id);
    if (q.read_status == nullptr) continue;  // left out of this build
    ge::net::ServerInfo info;
    CHECK_MSG(q.read_status(reinterpret_cast<const uint8_t*>(answer.data()), answer.size(), info),
              id);
    CHECK_MSG(info.players == 1 && info.spectators == 1, id);
    const ge::net::Status s = ge::hub::status_of(info);
    CHECK_MSG(s.players.size() == 2, id);
    if (s.players.size() != 2) continue;
    CHECK_MSG((s.players[0].flags & ge::net::kPlayerSpectator) == 0, id);
    CHECK_MSG((s.players[1].flags & ge::net::kPlayerSpectator) != 0, id);
  }
  // Whole on a server that keeps 15 letters of a name.
  CHECK(sn::is_tv_seat(sn::kTvSeatNameShort) && sn::kTvSeatNameShort.size() <= 15);
}

TEST(a_games_files_are_found_from_the_loaded_games_then_the_folder) {
  const fs::path root = fs::temp_directory_path() / "ge_se_hub_plays";
  ge::test::clear_dir(root);
  const fs::path picked = install(root / "picked", "q2");
  const fs::path q1 = install(root / "kept", "q1"), q2 = install(root / "kept", "q2");
  shooters_edge::client::BaseGame loaded;
  loaded.dirs["q2"] = picked.string();
  loaded.dirs["q3"] = (root / "gone").string();  // its drive is out
  const std::string kept = (root / "kept").string();
  CHECK(sh::hub_install("local", "q2", loaded) == picked.string());
  CHECK(sh::hub_install("local", "q1", loaded).empty());
  CHECK(sh::hub_install("local", "q3", loaded).empty());
  CHECK(fs::path(sh::hub_install("local:" + kept, "q1", loaded)) == q1);
  CHECK(sh::hub_install("local:" + kept, "q2", loaded) == picked.string());
  CHECK(fs::path(sh::hub_install(kept, "q2", loaded)) == q2);  // a folder alone is only itself
  CHECK(sh::hub_install("", "q2", loaded).empty());
}
