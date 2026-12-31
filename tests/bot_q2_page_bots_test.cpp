// bot/squad/page_bots.hpp with Quake II's row: a Quake II match hosted in one process as the hub's
// Play page hosts it takes bots at the page's button, they learn the map from the page's files, and
// one more joins while the match runs. With the warmup the page asks for, the match waits for the
// player's `ready`, `break` takes it back, and the countdown restarts the map as the match.
//
// ge:summary Test: Quake II's bots added to a match a page hosts, one while it runs; the warmup
// ge:summary waits for ready
// ge:keywords test page_bots q2 quake-ii addbot play-in-browser ready break warmup
// ge:skill bots net testing
// test-links: bot_page bot_games
#include <memory>
#include <string>
#include <vector>

#include "bot/squad/page_bots.hpp"
#include "bot/squad/squad_games.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "shooters_edge/net/module_listen.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "vfs/pak.hpp"

namespace br = ge::brush;
namespace cl = shooters_edge::client;
namespace se = shooters_edge::net;
namespace sh = ge::shooter;

namespace {

br::WorldBrush box(float x0, float y0, float z0, float x1, float y1, float z1) {
  const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
  return br::box_brush(lo, hi, sh::kSqSolid, "world/wall");
}

br::Entity entity(std::vector<std::pair<std::string, std::string>> pairs) {
  br::Entity e;
  e.pairs = std::move(pairs);
  return e;
}

// A walled hall with four deathmatch spots, a rocket launcher and rockets: the map's bytes.
std::vector<uint8_t> hall() {
  br::BrushWorld w;
  w.models.resize(1);
  auto& m = w.models[0];
  m.push_back(box(-512, -512, -16, 512, 512, 0));
  m.push_back(box(-528, -512, -16, -512, 512, 256));
  m.push_back(box(512, -512, -16, 528, 512, 256));
  m.push_back(box(-528, 512, -16, 528, 528, 256));
  m.push_back(box(-528, -528, -16, 528, -512, 256));
  w.entities.push_back(entity({{"classname", "worldspawn"}}));
  for (const char* at : {"-300 -300 24", "300 300 24", "-300 300 24", "300 -300 24"})
    w.entities.push_back(
        entity({{"classname", "info_player_deathmatch"}, {"origin", at}, {"angle", "0"}}));
  w.entities.push_back(entity({{"classname", "weapon_rocketlauncher"}, {"origin", "0 0 16"}}));
  w.entities.push_back(entity({{"classname", "ammo_rockets"}, {"origin", "64 0 16"}}));
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
  return bytes;
}

}  // namespace

TEST(quake_iis_bots_join_a_pages_match_at_a_button) {
  std::string error;
  std::vector<uint8_t> pak;
  CHECK_MSG(ge::vfs::write_pak({{"maps/hall.bsp", hall()}}, &pak, &error), error);
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "hall.pak", std::move(pak), error), error);
  ge::progs::Progs progs;
  CHECK_MSG(cl::baseline_progs(progs, error), error);

  se::PageBots bots;  // before the match: a closing match still sends on the bots' network
  cl::Listen l;
  cl::ListenOptions opt = se::game_listen_options("q2");
  opt.files = &files;
  opt.lobby = false;  // the match runs at once
  se::page_bots_open(bots, se::squad_game("q2"), files, opt);
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "hall", error);
  CHECK_MSG(map != nullptr, error);
  CHECK_MSG(cl::listen_start(l, progs, std::move(map), opt, error), error);

  CHECK_MSG(se::page_bots_add(bots, l, "", error), error);
  CHECK_MSG(se::page_bots_add(bots, l, "", error), error);
  const auto run = [&](int s) {
    for (int i = 0; i < s * 50; i++) se::page_bots_advance(bots, l, 0.02, {});
  };
  run(5);
  int on = 0;
  for (const auto& s : bots.team->seats) on += s->set_up ? 1 : 0;
  CHECK_MSG(on == 2, std::to_string(on) + " of 2 bots play");
  run(10);  // a bot more while it runs
  CHECK_MSG(se::page_bots_add(bots, l, "expert", error), error);
  run(5);
  on = 0;
  for (const auto& s : bots.team->seats) on += s->set_up ? 1 : 0;
  CHECK_MSG(on == 3, std::to_string(on) + " of 3 bots play");
}

TEST(a_quake_ii_match_on_a_page_waits_for_the_players_ready) {
  std::string error;
  std::vector<uint8_t> pak;
  CHECK_MSG(ge::vfs::write_pak({{"maps/hall.bsp", hall()}}, &pak, &error), error);
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "hall.pak", std::move(pak), error), error);
  ge::progs::Progs progs;
  CHECK_MSG(cl::baseline_progs(progs, error), error);

  se::PageBots bots;
  cl::Listen l;
  cl::ListenOptions opt = se::game_listen_options("q2");
  opt.files = &files;
  opt.lobby = se::net_module("q2")->listen.seats_host;
  CHECK(opt.lobby);
  opt.lobby_settings.min_players = 1;
  opt.lobby_settings.countdown_s = 3;
  se::page_bots_open(bots, se::squad_game("q2"), files, opt);
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "hall", error);
  CHECK_MSG(map != nullptr, error);
  CHECK_MSG(cl::listen_start(l, progs, std::move(map), opt, error), error);
  const auto run = [&](int s) {
    for (int i = 0; i < s * 50; i++) {
      se::page_bots_advance(bots, l, 0.02, {});
      if (l.pending_map.empty()) continue;  // the window reads the map its server asks for
      std::unique_ptr<cl::LoadedMap> next = cl::load_named_map(files, l.pending_map, error);
      l.pending_map.clear();
      CHECK_MSG(next != nullptr && cl::listen_change(l, std::move(next), error), error);
    }
  };
  const auto phase = [&] { return cl::listen_seats(l)->phase; };
  using Phase = ge::server::LobbyPhase;

  CHECK_MSG(se::page_bots_add(bots, l, "", error), error);
  run(8);
  CHECK(cl::listen_seats(l) != nullptr);
  CHECK(cl::listen_seats(l)->seats[0].used && !cl::listen_seats(l)->seats[0].ready);
  CHECK(cl::listen_seats(l)->seats[1].used && cl::listen_seats(l)->seats[1].ready);
  CHECK(phase() == Phase::warmup);  // the bot is ready, the player is not
  const shooters_edge::hud::LobbyView shown = cl::listen_lobby_view(l);  // the page's banner
  CHECK(shown.phase == shooters_edge::hud::LobbyShown::warmup && shown.rows.size() == 2);
  CHECK(shown.rows[0].me && !shown.rows[0].ready && shown.rows[1].ready && !shown.screen);

  CHECK(cl::listen_lobby(l, "ready"));
  run(1);
  CHECK(cl::listen_seats(l)->seats[0].ready && phase() == Phase::countdown);
  CHECK(cl::listen_lobby(l, "break"));
  run(1);
  CHECK(!cl::listen_seats(l)->seats[0].ready && phase() == Phase::warmup);

  const int entries = l.entries;
  CHECK(cl::listen_lobby(l, "ready"));
  run(6);
  CHECK(phase() == Phase::match);
  CHECK(l.entries > entries);  // the map again, every score new
  CHECK(cl::listen_seats(l)->seats[0].used && l.server->clients[0].active);
  CHECK(!se::page_bots_add(bots, l, "", error));  // bots join in the warmup
}
