// The games classic remix borrows from, as the enhancing is told of them
// (client/remix_borrowed.hpp): each once, on the screen first, `things` where models or sounds are
// lent, none while it is off.
//
// ge:summary Tests borrowed_games: a borrowed menu alone, monsters too, the remix off
// ge:keywords test remix borrowed_games enhance cr_menu cr_monsters
// ge:skill classicenhance testing
#include "check.hpp"
#include "shooters_edge/client/remix_borrowed.hpp"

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
