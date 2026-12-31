// Tests: what the scores key shows, read off the listen server (games/shooters_edge/client/
// scores.hpp): a match's board of the local player and a second client off their user info and
// their entities' frags, teamplay off the server's cvar, the minutes on the server; which screen
// the key and the player's state pick in a match; a joined co-op game's level end drawn (the
// intermission, the finale), a match's not.
//
// ge:summary Tests: the scoreboard's rows off the listen server and which screen the key shows
// ge:keywords test scores scores_of scores_screen listen-server frags userinfo teamplay
// ge:skill ui shooter testing
#include <algorithm>
#include <bit>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "quakec/vm.hpp"
#include "shooters_edge/client/hud/scores.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace sv = shooters_edge::server;
namespace pg = ge::quakec;

bool start(cl::Listen& l, const pg::Progs& progs) {
  cl::SearchPath files;
  std::string error;
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "arena", error);
  CHECK_MSG(map != nullptr, error);
  if (!map) return false;
  const bool ok =
      cl::listen_start(l, progs, std::move(map), shooters_edge::net::listen_options(), error);
  CHECK_MSG(ok, error);
  return ok;
}

void set_frags(cl::Listen& l, int entity, float frags) {
  const pg::Def* d = pg::find_field(*l.progs, "frags");
  CHECK(d != nullptr);
  if (d != nullptr)
    *pg::entity_field(*cl::program_vm(l), entity, d->offset) = std::bit_cast<uint32_t>(frags);
}

}  // namespace

TEST(a_matchs_board_lists_its_clients_off_their_user_info_and_frags) {
  pg::Progs progs;
  std::string error;
  CHECK_MSG(cl::baseline_progs(progs, error), error);
  cl::Listen l;
  if (!start(l, progs)) return;
  l.rules->connect(1, "rival", false, true);
  std::string old;
  sv::set_info_value(l.server->clients[1].userinfo, "topcolor", "4", old);
  sv::set_info_value(l.server->clients[1].userinfo, "bottomcolor", "12", old);
  sv::set_info_value(l.server->clients[1].userinfo, "team", "red", old);
  l.server->clients[1].ping_ms = 33;
  for (int i = 0; i < 10; i++) cl::listen_frame(l, {});
  set_frags(l, 1, 3);
  set_frags(l, 2, 7);
  const shooters_edge::menu::Scoreboard b = cl::scores_of(l);
  CHECK(b.rows.size() == 2);
  if (b.rows.size() != 2) return;
  CHECK(b.rows[0].name == "player" && b.rows[0].local && b.rows[0].score == 3);
  CHECK(b.rows[1].name == "rival" && !b.rows[1].local && b.rows[1].score == 7);
  CHECK(b.colour(1).top == 4 && b.colour(1).bottom == 12 && b.rows[1].team == "red");
  CHECK(b.rows[1].ping_ms == 33 && b.rows[1].minutes == 0);
  CHECK(!b.teamplay);
  l.server->cvars.set("teamplay", "1", ge::console::Source::code);
  CHECK(cl::scores_of(l).teamplay);
  // The key held shows the players' board; nothing without it while the player lives.
  CHECK(cl::scores_screen(l, true) == cl::ScoresScreen::players);
  CHECK(cl::scores_screen(l, false) == cl::ScoresScreen::none);
  // +showteamscores shows the teams' board, over +showscores.
  CHECK(cl::scores_screen(l, false, true) == cl::ScoresScreen::teams);
  CHECK(cl::scores_screen(l, true, true) == cl::ScoresScreen::teams);
}

TEST(a_teammate_is_another_player_on_the_same_team) {
  shooters_edge::menu::Scoreboard b;
  b.rows = {{.name = "me", .team = "red", .local = true},
            {.name = "foe", .team = "blue"},
            {.name = "watcher", .team = "red", .spectator = true}};
  CHECK_MSG(!cl::teammate_in_game(b), "teamplay off: no teammate");
  b.teamplay = true;
  CHECK_MSG(!cl::teammate_in_game(b), "an enemy and a spectator are not teammates");
  b.rows.push_back({.name = "mate", .team = "red"});
  CHECK_MSG(cl::teammate_in_game(b), "a red player is a teammate");
}

TEST(a_joined_co_op_game_draws_its_level_end_and_a_match_does_not) {
  cl::DemoState ds;
  shooters_edge::menu::ClassicArt art;  // no pictures: the engine's type
  ge::ui::DrawList dl;
  dl.begin(640, 400);
  CHECK(!cl::draw_joined_level_end(dl, ds, art, 640, 400));  // no level end yet
  ds.intermission = true;
  ds.ended_at = 187;
  ds.stats[12] = 52;
  ds.stats[14] = 41;
  CHECK(cl::draw_joined_level_end(dl, ds, art, 640, 400));  // the intermission's figures
  ds.finale = "The last gate folds shut.";
  ds.finale_at = 190;
  ds.time = 192;
  CHECK(cl::draw_joined_level_end(dl, ds, art, 640, 400));  // the finale, typed
  ds.serverinfo = {{"deathmatch", "1"}};
  CHECK(!cl::draw_joined_level_end(dl, ds, art, 640, 400));  // a match: its scoreboard's
}

TEST(the_scores_key_over_a_watched_demo_shows_its_strip_or_its_board) {
  cl::DemoState ds;
  shooters_edge::menu::ClassicArt art;  // no pictures: the engine's type
  shooters_edge::menu::BoardView board;
  ge::ui::DrawList dl;
  const auto texts = [&dl] {
    std::vector<std::string> out;
    for (const ge::ui::Cmd& c : dl.cmds())
      if (c.kind == ge::ui::CmdKind::text) out.push_back(c.text.text);
    return out;
  };
  // A single-player recording (one client, no `deathmatch`): the solo strip off its stats.
  ds.map = "e1m3";
  ds.title = "the Necropolis";
  ds.time = 125.5;
  ds.stats[cl::kStatTotalMonsters] = 30;
  ds.stats[cl::kStatMonsters] = 7;
  ds.stats[cl::kStatHealth] = 100;  // alive
  CHECK(!cl::watched_match(ds));
  dl.begin(640, 400);
  cl::draw_watched_scores(dl, ds, art, 640, 400, false, false, board);
  CHECK(dl.cmds().empty());  // the key up: nothing
  dl.begin(640, 400);
  cl::draw_watched_scores(dl, ds, art, 640, 400, true, false, board);
  std::vector<std::string> t = texts();
  CHECK(std::find(t.begin(), t.end(), "the Necropolis") != t.end());
  CHECK(std::find(t.begin(), t.end(), "2:05") != t.end());
  // The level's end draws its own screen: nothing from the key, and the intermission's figures
  // over a demo as over a game joined.
  ds.intermission = true;
  ds.ended_at = 130;
  dl.begin(640, 400);
  cl::draw_watched_scores(dl, ds, art, 640, 400, true, false, board);
  CHECK(dl.cmds().empty());
  const cl::ControlSettings keys;  // no key held
  cl::draw_watched_screens(dl, ds, art, 640, 400, cl::kPrintSpeed, keys, board, 0);
  CHECK(!dl.cmds().empty());
  ds.intermission = false;
  ds.ended_at = -1;
  // A match: the players' board of every named slot, the recording's own marked.
  ds.serverinfo = {{"deathmatch", "1"}, {"teamplay", "0"}};
  ds.names[0] = "anna";
  ds.names[3] = "bo";
  ds.frags[3] = 12;
  ds.player = 3;
  CHECK(cl::watched_match(ds));
  const shooters_edge::menu::Scoreboard b = cl::scores_of(ds);
  CHECK(b.rows.size() == 2 && !b.rows[0].local && b.rows[1].local && b.rows[1].score == 12);
  dl.begin(640, 400);
  cl::draw_watched_scores(dl, ds, art, 640, 400, true, false, board);
  t = texts();
  CHECK(std::find(t.begin(), t.end(), "bo") != t.end());
  // Nothing held: none while it is played, the same board by itself at its end.
  const auto watched = [&](bool scores_on) {
    dl.begin(640, 400);
    cl::draw_watched_screens(dl, ds, art, 640, 400, cl::kPrintSpeed, keys, board, 0, scores_on);
    const std::vector<std::string> now = texts();
    return std::find(now.begin(), now.end(), "bo") != now.end();
  };
  CHECK(!watched(true));
  ds.intermission = true;
  CHECK(watched(true) && !watched(false));
  ds.ended_at = 600;
  CHECK(watched(true));
  ds.protocol = 34;  // Quake II's own layout stands there
  CHECK(!watched(true));
}

// Unasked, the board comes up for a player who dies and at a match's end; a watcher of a recording
// of everyone sees none over the player he follows, and a game with its own board none of these.
TEST(a_joined_match_shows_its_board_on_death_and_at_its_end) {
  using Screen = cl::ScoresScreen;
  cl::DemoState ds;
  ds.format = cl::DemoFormat::client;
  ds.map = "dm4";
  ds.serverinfo = {{"deathmatch", "1"}};
  ds.stats[cl::kStatHealth] = 100;
  CHECK(cl::watched_scores_screen(ds, false) == Screen::none);
  CHECK(cl::watched_scores_screen(ds, true) == Screen::players);
  ds.stats[cl::kStatHealth] = 0;
  CHECK(cl::watched_scores_screen(ds, false) == Screen::teams);
  CHECK(cl::watched_scores_screen(ds, true) == Screen::players);
  cl::DemoState followed = ds;
  followed.format = cl::DemoFormat::multiview;
  CHECK(cl::watched_scores_screen(followed, false) == Screen::none);
  ds.spectator[0] = true;
  CHECK(cl::watched_scores_screen(ds, false) == Screen::none);
  ds.stats[cl::kStatHealth] = 100;
  ds.intermission = true;
  CHECK(cl::watched_scores_screen(ds, false) == Screen::teams);
  ds.serverinfo = {{"deathmatch", "0"}};  // a level's end is the level's own screen
  CHECK(cl::watched_scores_screen(ds, false) == Screen::none);
  ds.protocol = 34;
  CHECK(cl::watched_scores_screen(ds, true) == Screen::none);
}
