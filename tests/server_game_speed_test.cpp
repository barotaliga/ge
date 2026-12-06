// engine/server/server.hpp's game speed as the game and the world see it: ServerGame::speed is told
// the settings once after create and again at the frame after either changes, and the status record
// carries a `timescale` key while the scale is not 1. A game without the core's game speed sees
// neither.
//
// ge:summary Tests for the server's game speed told to the game and shown in the status record
// ge:keywords test timescale fixedtime game-speed server-info status-record speed-hook
// ge:skill testing net
#include <string>
#include <vector>

#include "check.hpp"
#include "loop/game_speed_value.hpp"
#include "net/status.hpp"
#include "server/sample.hpp"
#include "server/server.hpp"

namespace gs = ge::server;

namespace {

std::vector<ge::loop::GameSpeed> g_told;

gs::ServerGame speedy_game() {
  gs::ServerGame game = gs::sample_game();
  game.game_speed = true;
  game.speed = [](void*, const ge::loop::GameSpeed& g) { g_told.push_back(g); };
  return game;
}

gs::ServerConfig offline(const gs::ServerGame& game) {
  gs::ServerConfig c;
  c.map = game.default_map;
  c.offline = true;
  return c;
}

bool timescale_key(const ge::net::Status& st, std::string& value) {
  for (const auto& [k, v] : st.keys)
    if (k == "timescale") {
      value = v;
      return true;
    }
  return false;
}

}  // namespace

TEST(the_game_is_told_the_speed_after_create_and_at_each_change) {
  g_told.clear();
  const gs::ServerGame game = speedy_game();
  gs::ServerConfig c = offline(game);
  c.speed.timescale = 2;
  gs::Server s;
  std::string error;
  CHECK_MSG(gs::server_open(s, game, c, nullptr, nullptr, error), error);
  CHECK(g_told.size() == 1 && g_told[0].timescale == 2 && g_told[0].fixed_ms == 0);
  gs::server_frame(s);
  CHECK(g_told.size() == 1);  // nothing changed
  s.config.speed.fixed_ms = 10;
  gs::server_frame(s);
  gs::server_frame(s);
  CHECK(g_told.size() == 2 && g_told[1].fixed_ms == 10 && g_told[1].timescale == 2);
  s.config.speed.timescale = 1;
  gs::server_frame(s);
  CHECK(g_told.size() == 3 && g_told[2].timescale == 1);
  gs::server_close(s);
}

TEST(a_game_without_the_cores_game_speed_is_never_told) {
  g_told.clear();
  gs::ServerGame game = speedy_game();
  game.game_speed = false;
  gs::ServerConfig c = offline(game);
  gs::Server s;
  std::string error;
  CHECK_MSG(gs::server_open(s, game, c, nullptr, nullptr, error), error);
  s.config.speed.timescale = 3;
  gs::server_frame(s);
  CHECK(g_told.empty());
  std::string value;
  CHECK(!timescale_key(gs::server_public_status(s), value));
  gs::server_close(s);
}

TEST(the_status_record_says_a_timescale_other_than_one) {
  const gs::ServerGame game = speedy_game();
  gs::Server s;
  std::string error, value;
  CHECK_MSG(gs::server_open(s, game, offline(game), nullptr, nullptr, error), error);
  CHECK(!timescale_key(gs::server_public_status(s), value));
  s.config.speed.timescale = 0.5;
  CHECK(timescale_key(gs::server_public_status(s), value) && value == "0.5");
  s.config.speed.fixed_ms = 10;  // a fixed frame time changes nothing a viewer sees
  s.config.speed.timescale = 1;
  CHECK(!timescale_key(gs::server_public_status(s), value));
  gs::server_close(s);
}
