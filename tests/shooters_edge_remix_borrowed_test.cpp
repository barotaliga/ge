// The games classic remix borrows from, as the enhancing is told of them
// (client/remix/remix_borrowed.hpp): each once, on the screen first, `things` where models or
// sounds are lent, none while it is off.
//
// ge:summary Tests borrowed_games: a borrowed menu alone, monsters too, the remix off
// ge:keywords test remix remix_there missing_games_line borrowed_games enhance cr_menu cr_monsters
// ge:skill enhance testing
#include "check.hpp"
#include "shooters_edge/client/remix/remix_borrowed.hpp"

namespace sc = shooters_edge::client;

TEST(a_borrowed_game_is_named_once_with_what_it_lends) {
  sc::RemixSettings s;
  s.enabled = true;
  s.menu = "q2", s.crosshair = "q3", s.hurt = "q3", s.monsters = "q2";
  sc::RemixState state;
  state.on = true, state.other = "q1", state.other_basedir = "/games/one";
  state.more = {{.id = "q2", .basedir = "/games/two"}};
  const auto games = sc::borrowed_games(s, state, "q3");
  CHECK(games.size() == 1);
  CHECK(games[0].install == "/games/two" && games[0].name == "Quake II" && games[0].things);

  // A menu alone, from the game mounted first; the played game and one not set up lend nothing.
  s = {}, s.enabled = true, s.menu = "q1", s.items = "se", s.player = "q3", s.announcer = "rtcw";
  const auto screen = sc::borrowed_games(s, state, "q3");
  CHECK(screen.size() == 1 && screen[0].install == "/games/one" && !screen[0].things);

  // A map of another game, alone or of one that lends more; the played game's own is none.
  const auto map = sc::borrowed_games(s, state, "q3", "q2");
  CHECK(map.size() == 2 && !map[0].map && map[1].name == "Quake II" && map[1].map);
  CHECK(!map[1].things && sc::borrowed_games(s, state, "q3", "q1")[0].map);
  CHECK(!sc::borrowed_games(s, state, "q3", "q3")[0].map);

  state.on = false;
  CHECK(sc::borrowed_games(s, state, "q3").empty());
}

// Remix on in Quake with Quake II alone: what names Return to Castle Wolfenstein takes nothing,
// and the console says which settings, whose game and what to do.
TEST(a_game_not_loaded_lends_nothing_and_is_said) {
  sc::RemixSettings s;
  s.enabled = true;
  s.monsters = "rtcw", s.sounds = "rtcw", s.items = "q2", s.physics = "rtcw", s.menu = "se";
  sc::RemixFiles r;
  r.played = "q1";
  r.state.on = true, r.state.other = "q2", r.state.other_basedir = "/games/two";
  const sc::RemixSettings there = sc::remix_there(s, r.state, "q1");
  CHECK(there.monsters.empty() && there.sounds.empty());
  CHECK(there.items == "q2" && there.physics == "rtcw" && there.menu == "se");
  sc::remix_dress(r, s, "q1");
  CHECK(r.monsters == "q1" && r.heard == "q1" && r.worn != nullptr && r.physics != nullptr);

  const std::string own = sc::missing_games_line(s, r.state, "q1", sc::MissingFor::own);
  CHECK_MSG(own.find("Return to Castle Wolfenstein is not loaded") == 0, own);
  CHECK_MSG(own.find("cr_sounds, cr_monsters rtcw change nothing") != std::string::npos, own);
  CHECK_MSG(own.find("SELECT GAME") != std::string::npos, own);
  const std::string sv = sc::missing_games_line(s, r.state, "q1", sc::MissingFor::server);
  CHECK_MSG(sv.find("Set fs_basedir_rtcw to its folder") != std::string::npos, sv);
  CHECK(sc::missing_games_line(s, r.state, "q1", sc::MissingFor::joined).find("This server") == 0);

  // Loaded: its monsters, and no word.
  r.state.more = {{.id = "rtcw", .basedir = "/games/three"}};
  sc::remix_dress(r, s, "q1");
  CHECK(r.monsters == "rtcw" && r.heard == "rtcw");
  CHECK(sc::missing_games_line(s, r.state, "q1", sc::MissingFor::own).empty());
}
